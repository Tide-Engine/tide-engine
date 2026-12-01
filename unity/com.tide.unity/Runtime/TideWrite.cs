using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using UnityEngine;

namespace Tide.Unity
{
    // What writes a data struct of com.tide.game's into the layout of the game's C (its PutN and PutLocalN): `into` the
    // value's bytes, which hold what the local state has now, its text and containers left as they are
    // (TideLocalWriter.Keep), and `writer` where the text and containers written go.
    public unsafe delegate void TideDataWriter<T>(in T value, byte* into, TideLocalWriter writer);

    // ...and what finds the first of a data struct's match fields that differs between two values: its name, or null.
    public delegate string TideDataChanged<T>(in T value, in T now);

    // A script's write of local state (TideEntity.Set, TideRunner.Set) as tide_embed_local_value takes it: the local
    // fields' value as the game's C lays it out, then its text and containers as the view packet's STRINGS has them
    // (a count, each one's {offset, length}, their bytes), each field holding its entry's place + 1, 0 for empty, and
    // Keep for one left as it is. Its memory is its own, written again by each write, so a write makes nothing new
    // once it's had room for the biggest.
    public sealed unsafe class TideLocalWriter
    {
        // A text's or a container's handle that leaves the field as it is
        public const uint Keep = 0xFFFFFFFFu;

        byte* value;
        int valueCapacity, valueSize;
        byte* held; // The text and containers' bytes, one after another
        int heldCapacity, heldSize;
        int[] entries = new int[16]; // Each one's offset and length in `held`
        int entryCount;
        byte* packed;
        int packedCapacity;
        readonly TideRunner runner;

        // What goes to Tide another way, after the value: Unity's textures for Texture fields, and Unity's objects for
        // fields of their own, by their places in the value
        internal int TextureCount;
        internal uint[] TextureOffsets = new uint[4];
        internal Texture[] Textures = new Texture[4];
        internal int ObjectCount;
        internal uint[] ObjectOffsets = new uint[4];
        internal UnityEngine.Object[] Objects = new UnityEngine.Object[4];

        internal TideLocalWriter(TideRunner runner)
        {
            this.runner = runner;
        }

        ~TideLocalWriter()
        {
            if (value != null) Marshal.FreeHGlobal((IntPtr)value);
            if (held != null) Marshal.FreeHGlobal((IntPtr)held);
            if (packed != null) Marshal.FreeHGlobal((IntPtr)packed);
        }

        static void Room(ref byte* memory, ref int capacity, int size, int keep)
        {
            if (size <= capacity) return;
            var grown = Math.Max(size, Math.Max(256, capacity * 2));
            var made = (byte*)Marshal.AllocHGlobal(grown);
            if (memory != null)
            {
                if (keep > 0) Buffer.MemoryCopy(memory, made, grown, keep);
                Marshal.FreeHGlobal((IntPtr)memory);
            }
            memory = made;
            capacity = grown;
        }

        // A write's start: `size` bytes of the value, as `current` has them (zeros for none), with each text and
        // container of the schema's type `laid` (its structs' too) left as it is till something's written there.
        internal byte* Begin(byte* current, int size, TideSchema schema, TideSchemaType laid)
        {
            Room(ref value, ref valueCapacity, Math.Max(size, 1), 0);
            valueSize = size;
            if (current != null) Buffer.MemoryCopy(current, value, valueCapacity, size);
            else for (var i = 0; i < size; i++) value[i] = 0;
            heldSize = entryCount = 0;
            for (var i = 0; i < TextureCount; i++) Textures[i] = null;
            for (var i = 0; i < ObjectCount; i++) Objects[i] = null;
            TextureCount = ObjectCount = 0;
            Kept(value, size, schema, laid, 0);
            return value;
        }

        static void Kept(byte* at, int size, TideSchema schema, TideSchemaType laid, int depth)
        {
            if (laid == null || depth > 16) return;
            foreach (var f in laid.fields)
            {
                if (f.offset + 4 > size) continue;
                switch (f.kind)
                {
                    case "text":
                    case "list":
                    case "map":
                    case "grid":
                        *(uint*)(at + f.offset) = Keep;
                        break;
                    case "struct":
                        var inner = schema.Type(f.@ref);
                        if (inner != null && f.offset + inner.size <= size) Kept(at + f.offset, (int)inner.size, schema, inner, depth + 1);
                        break;
                }
            }
        }

        // The bytes for tide_embed_local_value, valid until the next write
        internal byte* Bytes(out uint size)
        {
            var table = 4 + entryCount * 8;
            var whole = valueSize + table + heldSize;
            Room(ref packed, ref packedCapacity, whole, 0);
            Buffer.MemoryCopy(value, packed, packedCapacity, valueSize);
            var head = (uint*)(packed + valueSize);
            head[0] = (uint)entryCount;
            for (var i = 0; i < entryCount; i++)
            {
                head[1 + i * 2] = (uint)entries[i * 2];
                head[2 + i * 2] = (uint)entries[i * 2 + 1];
            }
            if (heldSize > 0) Buffer.MemoryCopy(held, packed + valueSize + table, packedCapacity - valueSize - table, heldSize);
            size = (uint)whole;
            return packed;
        }

        // `size` more bytes of the held, as an entry: its handle, and where its bytes start among the held (what
        // HeldAt points at, until the next entry)
        public uint Reserve(int size, out int at)
        {
            Room(ref held, ref heldCapacity, heldSize + size, heldSize);
            if (entries.Length < (entryCount + 1) * 2) System.Array.Resize(ref entries, entries.Length * 2);
            at = heldSize;
            entries[entryCount * 2] = heldSize;
            entries[entryCount * 2 + 1] = size;
            entryCount++;
            heldSize += size;
            for (var i = at; i < heldSize; i++) held[i] = 0;
            return (uint)entryCount;
        }

        public byte* HeldAt(int at) => held + at;

        public TideText Text(string text)
        {
            if (string.IsNullOrEmpty(text)) return default;
            var size = Encoding.UTF8.GetByteCount(text);
            var handle = Reserve(size, out var at);
            fixed (char* chars = text) Encoding.UTF8.GetBytes(chars, text.Length, held + at, size);
            return new TideText { handle = handle };
        }

        // A list of values laid out as Unity code has them
        public TideList List<T>(List<T> items) where T : unmanaged
        {
            if (items == null || items.Count == 0) return default;
            var handle = Reserve(items.Count * sizeof(T), out var at);
            var to = (T*)(held + at);
            for (var i = 0; i < items.Count; i++) to[i] = items[i];
            return new TideList { handle = handle };
        }

        // ...or each made the game's by `conv`, which may write text and containers of its own
        public TideList List<C, L>(List<C> items, Func<C, TideLocalWriter, L> conv) where L : unmanaged
        {
            if (items == null || items.Count == 0) return default;
            var handle = Reserve(items.Count * sizeof(L), out var at);
            for (var i = 0; i < items.Count; i++)
            {
                var e = conv(items[i], this);
                *(L*)(held + at + i * sizeof(L)) = e;
            }
            return new TideList { handle = handle };
        }

        public TideList Texts(List<string> items)
        {
            if (items == null || items.Count == 0) return default;
            var handle = Reserve(items.Count * sizeof(TideText), out var at);
            for (var i = 0; i < items.Count; i++)
            {
                var e = Text(items[i]);
                *(TideText*)(held + at + i * sizeof(TideText)) = e;
            }
            return new TideList { handle = handle };
        }

        // A set: its count, 0, then its keys (to 8 bytes), in the order C# goes through them
        public TideMap Set<C, L>(HashSet<C> items, Func<C, TideLocalWriter, L> conv) where L : unmanaged
        {
            if (items == null || items.Count == 0) return default;
            var keys = (items.Count * sizeof(L) + 7) & ~7;
            var handle = Reserve(8 + keys, out var at);
            *(uint*)(held + at) = (uint)items.Count;
            var i = 0;
            foreach (var item in items)
            {
                var e = conv(item, this);
                *(L*)(held + at + 8 + i++ * sizeof(L)) = e;
            }
            return new TideMap { handle = handle };
        }

        // ...or a set as Unity code authors it (a local singleton's component), in its order, a key it has twice once
        public TideMap Set<C, L>(TideSet<C> items, Func<C, TideLocalWriter, L> conv) where L : unmanaged
        {
            if (items == null || items.Count == 0) return default;
            var list = items.Items;
            var count = 0;
            for (var i = 0; i < list.Count; i++) count += list.IndexOf(list[i]) == i ? 1 : 0;
            var keys = (count * sizeof(L) + 7) & ~7;
            var handle = Reserve(8 + keys, out var at);
            *(uint*)(held + at) = (uint)count;
            var n = 0;
            for (var i = 0; i < list.Count; i++)
            {
                if (list.IndexOf(list[i]) != i) continue;
                var e = conv(list[i], this);
                *(L*)(held + at + 8 + n++ * sizeof(L)) = e;
            }
            return new TideMap { handle = handle };
        }

        // An entity field's handle: the match entity a GameObject shows this frame (none for null, or one that shows none
        // or a local entity), or this machine's local entity one shows (LocalEntity: none for a match entity's)
        public TideEntityId Entity(GameObject shown) => runner != null ? runner.EntityOf(shown) : default;
        public TideLocalEntityId LocalEntity(GameObject shown) => runner != null ? runner.LocalEntityOf(shown) : default;

        // A map: its count, 0, its keys (to 8 bytes), then its values, in the order C# goes through them (the order they
        // were added in, for a Dictionary nothing was taken out of)
        public TideMap Map<CK, CV, LK, LV>(Dictionary<CK, CV> items, Func<CK, TideLocalWriter, LK> key, Func<CV, TideLocalWriter, LV> value)
            where LK : unmanaged where LV : unmanaged
        {
            if (items == null || items.Count == 0) return default;
            var keys = (items.Count * sizeof(LK) + 7) & ~7;
            var handle = Reserve(8 + keys + items.Count * sizeof(LV), out var at);
            *(uint*)(held + at) = (uint)items.Count;
            var i = 0;
            foreach (var pair in items)
            {
                var k = key(pair.Key, this);
                var v = value(pair.Value, this);
                *(LK*)(held + at + 8 + i * sizeof(LK)) = k;
                *(LV*)(held + at + 8 + keys + i * sizeof(LV)) = v;
                i++;
            }
            return new TideMap { handle = handle };
        }

        // A fixed-length array's elements into its bytes in the value: `length` of them, zeros past what `items` has
        public void Array<C, L>(C[] items, byte* into, int length, Func<C, TideLocalWriter, L> conv) where L : unmanaged
        {
            for (var i = 0; i < length; i++) ((L*)into)[i] = items != null && i < items.Length ? conv(items[i], this) : default;
        }

        // One of Unity's objects (a Mesh, a Material, an AudioClip) for a field of its own: the number Tide holds it by
        public ulong Object(UnityEngine.Object item) => runner != null ? runner.ObjectNumber(item) : 0;

        // ...a local part's own, which Tide is handed too (tide_embed_local_object), as an Inspector's is: a tick time
        // travel shows again has it
        public ulong Object(uint offset, UnityEngine.Object item)
        {
            if (ObjectCount == Objects.Length)
            {
                System.Array.Resize(ref Objects, ObjectCount * 2);
                System.Array.Resize(ref ObjectOffsets, ObjectCount * 2);
            }
            ObjectOffsets[ObjectCount] = offset;
            Objects[ObjectCount++] = item;
            return Object(item);
        }

        // One of Unity's textures for a local Texture field of its own, at `offset` in the value: handed to Tide after
        // the value (tide_embed_local_texture). None (null) clears the field; a field a write leaves as it is
        // (a Tide.Texture a read gave of Tide's own) isn't given here at all.
        public void Texture(uint offset, Texture texture)
        {
            if (TextureCount == Textures.Length)
            {
                System.Array.Resize(ref Textures, TextureCount * 2);
                System.Array.Resize(ref TextureOffsets, TextureCount * 2);
            }
            TextureOffsets[TextureCount] = offset;
            Textures[TextureCount++] = texture;
        }
    }

    // Whether two values a data struct holds are the same, for what tells match fields apart (TideDataChanged): text,
    // containers and arrays by what they hold, an empty one the same as none. Elements are compared by `same`, which a
    // lambda that takes nothing from around it is (C# makes it once).
    public static class TideSame
    {
        public static bool Text(string a, string b)
        {
            return string.IsNullOrEmpty(a) ? string.IsNullOrEmpty(b) : string.Equals(a, b, StringComparison.Ordinal);
        }

        public static bool List<T>(List<T> a, List<T> b, Func<T, T, bool> same)
        {
            var count = a?.Count ?? 0;
            if (count != (b?.Count ?? 0)) return false;
            for (var i = 0; i < count; i++)
            {
                if (!same(a[i], b[i])) return false;
            }
            return true;
        }

        public static bool Set<T>(HashSet<T> a, HashSet<T> b)
        {
            var count = a?.Count ?? 0;
            if (count != (b?.Count ?? 0)) return false;
            if (count == 0) return true;
            foreach (var item in a)
            {
                if (!b.Contains(item)) return false;
            }
            return true;
        }

        public static bool Map<K, V>(Dictionary<K, V> a, Dictionary<K, V> b, Func<V, V, bool> same)
        {
            var count = a?.Count ?? 0;
            if (count != (b?.Count ?? 0)) return false;
            if (count == 0) return true;
            foreach (var pair in a)
            {
                if (!b.TryGetValue(pair.Key, out var other) || !same(pair.Value, other)) return false;
            }
            return true;
        }

        public static bool Array<T>(T[] a, T[] b, Func<T, T, bool> same)
        {
            var count = a?.Length ?? 0;
            if (count != (b?.Length ?? 0)) return false;
            for (var i = 0; i < count; i++)
            {
                if (!same(a[i], b[i])) return false;
            }
            return true;
        }

        public static bool Optional<T>(T? a, T? b, Func<T, T, bool> same) where T : struct
        {
            if (a.HasValue != b.HasValue) return false;
            return !a.HasValue || same(a.Value, b.Value);
        }

        // Unity's objects: the same object, or none for both
        public static bool Object(UnityEngine.Object a, UnityEngine.Object b) => ReferenceEquals(a, b) || (a == null && b == null);
    }
}
