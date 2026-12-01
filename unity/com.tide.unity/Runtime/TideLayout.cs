using System;
using System.Collections.Generic;
using System.Reflection;
using Unity.Collections.LowLevel.Unsafe;
using UnityEngine;
using UnityEngine.Scripting;

namespace Tide.Unity
{
    // How a struct of the game's own C# is read from a value as the game's C lays it out. A type the game declares in
    // C# (notes/csharp-front-end.md, In Unity) has no class or Value of tide's: TideEntity.Get<Body>() and
    // TideRunner.TryGetSingleton<T>() read the project's own struct, which C# laid out as it likes. Its fields are
    // found in the schema's type by name and copied where C# has them; a struct C# lays out as the schema does is
    // copied whole. What holds references (text, lists, sets, maps, Unity's objects, a struct holding any) is read,
    // written and compared by a TideHeld each, into the references the value read before has (notes/unity.md).
    internal static class TideLayout
    {
        // The copies that read `type` from the schema's type `index`: triples of the field's place in C#, its place in
        // the schema's bytes and its size (-1 for a Texture, which holds one of Unity's or none). Null where the whole
        // value is the schema's bytes as they are. With `local`, its local fields' ([Local]) from its local part;
        // `names` gets each triple's field, by its path, and `held` what holds references.
        internal static int[] Plan(Type type, TideSchema schema, int index, bool local = false, List<string> names = null,
            List<TideHeld> held = null)
        {
            var laid = schema.Type(index);
            if (laid == null) return Array.Empty<int>();
            var copies = new List<int>();
            var same = Add(type, schema, laid, 0, 0, copies, type.Name, local, names, held, true);
            return same && !local && UnsafeUtility.IsUnmanaged(type) && UnsafeUtility.SizeOf(type) == laid.size ? null : copies.ToArray();
        }

        // Whether each field of `type` is where the schema's `laid` has it, adding the copies that read them: its
        // [Local] fields alone with `local` (a nested struct's, all of them). `top`: the value's own fields, not a
        // nested struct's, which a local part's Unity objects are handed over by.
        static bool Add(Type type, TideSchema schema, TideSchemaType laid, int to, int from, List<int> copies, string path, bool local,
            List<string> names, List<TideHeld> held, bool top)
        {
            var same = true;
            var fields = type.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
            if (fields.Length != laid.fields.Length) same = false;
            foreach (var field in fields)
            {
                var at = UnsafeUtility.GetFieldOffset(field);
                if (local && !Local(field))
                {
                    same = false;
                    continue;
                }
                var tide = laid.Field(field.Name);
                if (tide == null)
                {
                    // A local field ([Local]) is the type's local part's, which the match's value hasn't
                    if (!Local(field) || local) Say($"Tide: {path}.{field.Name} isn't a field of Tide's {laid.name}, so it reads as zero");
                    same = false;
                    continue;
                }
                if (tide.offset != at) same = false;
                // A Texture holds one of Unity's textures, by its number among those Tide.Api has held: read back as the
                // one the field has, and handed over as one is (tide_embed_local_texture)
                if (field.FieldType.FullName == "Tide.Texture" && tide.size == 48)
                {
                    copies.Add(to + at);
                    copies.Add(from + (int)tide.offset);
                    copies.Add(-1);
                    names?.Add(Relative(path + "." + field.Name));
                    same = false;
                    continue;
                }
                var inner = tide.kind == "struct" ? schema.Type(tide.@ref) : null;
                var nested = inner != null && field.FieldType.IsValueType && !field.FieldType.IsPrimitive && !field.FieldType.IsEnum &&
                             field.FieldType.Namespace != "UnityEngine" && !IsNullable(field.FieldType);
                // Text, lists and what holds them are handles in the schema's bytes and references in C#: read and
                // written by what they hold, never copied into one
                if (!UnsafeUtility.IsUnmanaged(field.FieldType) && !nested)
                {
                    var made = held != null ? TideHeld.Make(field.FieldType, tide.type, tide.element, schema, path + "." + field.Name) : null;
                    if (made == null)
                    {
                        Say($"Tide: {path}.{field.Name} is a {field.FieldType.Name}, which isn't read from the match in Unity, so it reads as nothing");
                    }
                    else
                    {
                        made.To = to + at;
                        made.From = from + (int)tide.offset;
                        made.Top = top;
                        made.Name = Relative(path + "." + field.Name);
                        held.Add(made);
                    }
                    same = false;
                    continue;
                }
                if (nested)
                {
                    same &= Add(field.FieldType, schema, inner, to + at, from + (int)tide.offset, copies, path + "." + field.Name, false, names, held,
                                false);
                    continue;
                }
                var size = UnsafeUtility.SizeOf(field.FieldType);
                if (size != tide.size)
                {
                    Say($"Tide: {path}.{field.Name} is {size} bytes in C# and Tide's {tide.type} is {tide.size}, so it reads as zero");
                    same = false;
                    continue;
                }
                copies.Add(to + at);
                copies.Add(from + (int)tide.offset);
                copies.Add(size);
                names?.Add(Relative(path + "." + field.Name));
            }
            return same;
        }

        // A field's path without the type it's in, as the Console names it after the type (Thrower.tossed)
        static string Relative(string path) => path.Substring(path.IndexOf('.') + 1);

        static bool IsNullable(Type type) => type.IsGenericType && type.GetGenericTypeDefinition() == typeof(Nullable<>);

        static bool Local(FieldInfo field) => Tide(field.GetCustomAttributes(false));

        // Whether a struct is local state as a whole: Tide.LocalAttribute on it (a local singleton's data struct, or the
        // game's own C#'s)
        internal static bool LocalType(Type type) => Tide(type.GetCustomAttributes(false));

        static bool Tide(object[] attributes)
        {
            foreach (var attribute in attributes)
            {
                var kind = attribute.GetType();
                if (kind.Name == "LocalAttribute" && kind.Namespace == "Tide") return true;
            }
            return false;
        }

        static readonly HashSet<string> said = new HashSet<string>();

        internal static void Say(string text)
        {
            if (said.Add(text)) Debug.LogWarning(text);
        }

        // How many bytes the Value of `type` is, where its C# lays out the schema's bytes whole
        internal static int SizeOf(Type type) => UnsafeUtility.SizeOf(type);

        // `bytes` (the schema's value) into `into` by the copies Plan made: a Texture as the Unity texture the field has
        // (none, or Texture.Kept for one of Tide's own), as `runner` numbered it
        internal static unsafe void Copy(int[] copies, byte* bytes, uint stride, byte* into, TideRunner runner = null)
        {
            for (var i = 0; i + 2 < copies.Length; i += 3)
            {
                var from = copies[i + 1];
                var size = copies[i + 2];
                if (size == -1)
                {
                    if (from >= 0 && (uint)(from + 48) <= stride) *(int*)(into + copies[i]) = TextureRead(runner, bytes + from);
                    continue;
                }
                if (from < 0 || (uint)(from + size) > stride) continue;
                UnsafeUtility.MemCpy(into + copies[i], bytes + from, size);
            }
        }

        // ...and the other way: C#'s `value` into the schema's value at `into` (`stride` bytes), a Texture holding one of
        // Unity's textures handed over after it (TideLocalWriter.Texture), one holding none clearing the field, and one a
        // read gave of Tide's own (Texture.Kept) leaving it as it is
        internal static unsafe void Put(int[] copies, byte* value, byte* into, uint stride, TideLocalWriter writer)
        {
            for (var i = 0; i + 2 < copies.Length; i += 3)
            {
                var from = copies[i + 1];
                var size = copies[i + 2];
                if (size == -1)
                {
                    var number = *(int*)(value + copies[i]);
                    if (from < 0 || (uint)(from + 48) > stride || number == TextureKept) continue;
                    var texture = TextureOf(number);
                    writer.Texture((uint)from, texture != null ? texture : null);
                    continue;
                }
                if (from < 0 || (uint)(from + size) > stride) continue;
                UnsafeUtility.MemCpy(into + from, value + copies[i], size);
            }
        }

        // The first copy whose bytes differ between two of C#'s values, by its name among `names`, then the first of
        // `held` that holds another value; null for none
        internal static unsafe string Changed(int[] copies, List<string> names, TideHeld[] held, byte* value, byte* now)
        {
            for (var i = 0; copies != null && i + 2 < copies.Length; i += 3)
            {
                if (copies[i + 2] > 0 && UnsafeUtility.MemCmp(value + copies[i], now + copies[i], copies[i + 2]) != 0)
                {
                    return names != null && i / 3 < names.Count ? names[i / 3] : "?";
                }
            }
            for (var i = 0; held != null && i < held.Length; i++)
            {
                if (!held[i].Same(value, now)) return held[i].Name;
            }
            return null;
        }

        // Tide.Api's numbers of Unity's textures (a Tide.Texture holds one), which Tide.Runtime.CSharp says: the runtime
        // doesn't reference Tide.Api
        internal static Func<Texture, int> TextureNumber = texture => 0;
        internal static Func<int, Texture> TextureOf = number => null;

        // Tide.Texture.Kept: what a field holding one of Tide's own textures reads as, which a write leaves as it is
        internal const int TextureKept = -1;

        // The number a Tide.Texture holds for the local Texture field at `reference` (the game's C's tide_texture_ref): the
        // Unity texture the runner handed it, Kept for one of Tide's own (a render target's image, a pack's), or 0 for none
        internal static unsafe int TextureRead(TideRunner runner, byte* reference)
        {
            var unity = TideRunner.UnityTexture(runner, reference);
            if (unity != null) return TextureNumber(unity);
            if (reference == null) return 0;
            // Its image (pixels, size and name) and its target's: all zeros for none
            for (var i = 0; i < 32; i++)
            {
                if (reference[i] != 0) return TextureKept;
            }
            return 0;
        }
    }

    // A field of a struct of the game's own C# that holds references (text, a list, a set, a map, one of Unity's objects),
    // read, written and compared by what it holds (TideLayout.Plan), at its place `To` in C#'s value and `From` in the
    // schema's. Each is made once a type and a schema, and reads into the references the value had, so a value read
    // every frame makes nothing new where nothing changed.
    internal abstract unsafe class TideHeld
    {
        internal int To, From;
        internal bool Top; // One of the value's own fields, which a local part's Unity object is handed over by
        internal string Name;

        // Its bytes in the schema's value
        internal abstract int Size { get; }
        internal abstract void Read(byte* value, byte* bytes, uint stride, TidePacket packet, TideRunner runner);
        internal abstract void Put(byte* value, byte* into, uint stride, TideLocalWriter writer);
        internal abstract bool Same(byte* a, byte* b);
        // Where nothing reads it: what it holds emptied, a reference kept
        internal abstract void Clear(byte* value);

        // What reads `cs` (a field's C# type) from Tide's `tide` (as the schema writes its type: "List<Pin>"), or null
        // for one it can't: a list's elements `element` bytes each where the schema says
        internal static TideHeld Make(Type cs, string tide, uint element, TideSchema schema, string path)
        {
            var codec = TideCodecs.Make(cs, tide, schema, element);
            if (codec == null) return null;
            return (TideHeld)Activator.CreateInstance(typeof(TideHeldField<>).MakeGenericType(cs), codec);
        }
    }

    internal sealed unsafe class TideHeldField<F> : TideHeld
    {
        readonly TideCodec<F> codec;

        [Preserve]
        public TideHeldField(TideCodec<F> codec)
        {
            this.codec = codec;
        }

        internal override int Size => codec.Size;

        internal override void Read(byte* value, byte* bytes, uint stride, TidePacket packet, TideRunner runner)
        {
            ref var field = ref UnsafeUtility.As<byte, F>(ref *(value + To));
            if (From < 0 || (uint)(From + codec.Size) > stride) return;
            field = codec.Read(bytes + From, packet, runner, field);
        }

        internal override void Put(byte* value, byte* into, uint stride, TideLocalWriter writer)
        {
            if (From < 0 || (uint)(From + codec.Size) > stride) return;
            codec.Write(UnsafeUtility.As<byte, F>(ref *(value + To)), into + From, writer, Top ? From : -1);
        }

        internal override bool Same(byte* a, byte* b)
        {
            return codec.Same(UnsafeUtility.As<byte, F>(ref *(a + To)), UnsafeUtility.As<byte, F>(ref *(b + To)));
        }

        internal override void Clear(byte* value)
        {
            ref var field = ref UnsafeUtility.As<byte, F>(ref *(value + To));
            field = codec.Read(null, null, null, field);
        }
    }

    // A value of `F` as the schema lays it out, `Size` bytes: read from the packet into what was read before (`had`),
    // written for tide_embed_local_value (`offset` its place where it's a local part's own field, -1 inside a value or
    // a container), compared
    internal abstract class TideCodec
    {
        internal int Size;
    }

    internal abstract unsafe class TideCodec<F> : TideCodec
    {
        // `at` null: nothing there, which empties what `had` holds
        internal abstract F Read(byte* at, TidePacket packet, TideRunner runner, F had);
        internal abstract void Write(in F value, byte* at, TideLocalWriter writer, int offset);
        internal abstract bool Same(in F a, in F b);
    }

    internal static class TideCodecs
    {
        // The sizes of Tide's plain types as the game's C lays them out, which C#'s own of that size reads as they are
        static readonly Dictionary<string, int> plain = new Dictionary<string, int>
        {
            { "bool", 1 }, { "byte", 1 }, { "int", 4 }, { "long", 8 }, { "float", 4 }, { "double", 8 }, { "PlayerID", 4 },
            { "float2", 8 }, { "float3", 12 }, { "float4", 16 }, { "int2", 8 }, { "int3", 12 }, { "int4", 16 },
            { "double2", 16 }, { "double3", 24 }, { "double4", 32 }, { "quaternion", 16 }, { "Color", 16 }, { "Rect", 16 },
            { "float2x2", 16 }, { "float3x3", 36 }, { "float4x4", 64 }, { "Entity", 16 }, { "LocalEntity", 16 },
        };

        // What reads a value of `cs` that Tide has as `tide`, or null for none; `element` a list's element size the
        // schema says (0 where it doesn't)
        internal static object Make(Type cs, string tide, TideSchema schema, uint element = 0)
        {
            // A struct holding a list of itself would make its codec without end: that deep, none
            if (tide == null || depth > 16) return null;
            depth++;
            try
            {
                return Made(cs, tide, schema, element);
            }
            finally
            {
                depth--;
            }
        }

        [ThreadStatic] static int depth;

        static object Made(Type cs, string tide, TideSchema schema, uint element)
        {
            var cut = tide.IndexOf('#');
            if (cut >= 0) tide = tide.Substring(0, cut);
            tide = tide.Trim();
            object made = null;
            if (cs == typeof(string))
            {
                if (tide == "string") made = new TideTextCodec();
            }
            else if (cs.IsGenericType && cs.GetGenericTypeDefinition() == typeof(List<>) && Generic(tide, "List", out var args) && args.Count == 1)
            {
                var e = cs.GetGenericArguments()[0];
                var inner = Make(e, args[0], schema);
                if (inner != null && (element == 0 || element == SizeOf(inner))) made = Of(typeof(TideListCodec<>), e, inner);
            }
            else if (cs.IsGenericType && cs.GetGenericTypeDefinition() == typeof(HashSet<>) && Generic(tide, "Set", out args) && args.Count == 1)
            {
                var e = cs.GetGenericArguments()[0];
                var inner = Make(e, args[0], schema);
                if (inner != null) made = Of(typeof(TideSetCodec<>), e, inner);
            }
            else if (cs.IsGenericType && cs.GetGenericTypeDefinition() == typeof(Dictionary<,>) && Generic(tide, "Map", out args) && args.Count == 2)
            {
                var kv = cs.GetGenericArguments();
                var key = Make(kv[0], args[0], schema);
                var value = Make(kv[1], args[1], schema);
                if (key != null && value != null)
                {
                    made = Activator.CreateInstance(typeof(TideMapCodec<,>).MakeGenericType(kv[0], kv[1]), key, value);
                }
            }
            else if (typeof(UnityEngine.Object).IsAssignableFrom(cs))
            {
                if (tide.StartsWith("UnityEngine.", StringComparison.Ordinal)) made = Activator.CreateInstance(typeof(TideObjectCodec<>).MakeGenericType(cs));
            }
            else if (cs.IsValueType && !cs.IsPrimitive && !cs.IsEnum && cs.Namespace != "UnityEngine" && schema.TypeIndex(tide) is var index &&
                     index >= 0 && schema.types[index].kind == "struct" && !tide.EndsWith("?", StringComparison.Ordinal))
            {
                // A struct of the game's, by its fields
                var names = new List<string>();
                var held = new List<TideHeld>();
                var plan = TideLayout.Plan(cs, schema, index, false, names, held);
                made = Activator.CreateInstance(typeof(TideStructCodec<>).MakeGenericType(cs), plan, held.ToArray(), (int)schema.types[index].size,
                                                UnsafeUtility.SizeOf(cs));
            }
            else if (cs.IsValueType && UnsafeUtility.IsUnmanaged(cs))
            {
                // A number, a vector, an entity, an enum: its bytes, where they're as many as Tide's
                var size = UnsafeUtility.SizeOf(cs);
                var known = plain.TryGetValue(tide, out var bytes);
                var named = !known && Enum(schema, tide);
                if ((known && bytes == size) || (named && cs.IsEnum)) made = Activator.CreateInstance(typeof(TidePlainCodec<>).MakeGenericType(cs));
            }
            return made;
        }

        static object Of(Type codec, Type element, object inner)
        {
            return Activator.CreateInstance(codec.MakeGenericType(element), inner);
        }

        static bool Enum(TideSchema schema, string name)
        {
            foreach (var e in schema.enums)
            {
                if (e.name == name) return true;
            }
            return false;
        }

        // A codec's Size, whatever it reads
        internal static int SizeOf(object codec) => codec is TideCodec c ? c.Size : -1;

        // `tide` as `name<...>`: its arguments, split at the commas outside brackets
        static bool Generic(string tide, string name, out List<string> args)
        {
            args = null;
            if (!tide.StartsWith(name + "<", StringComparison.Ordinal) || !tide.EndsWith(">", StringComparison.Ordinal)) return false;
            args = new List<string>();
            var depth = 0;
            var start = name.Length + 1;
            for (var i = start; i < tide.Length - 1; i++)
            {
                var c = tide[i];
                if (c == '<' || c == '[' || c == '(') depth++;
                else if (c == '>' || c == ']' || c == ')') depth--;
                else if (c == ',' && depth == 0)
                {
                    args.Add(tide.Substring(start, i - start).Trim());
                    start = i + 1;
                }
            }
            args.Add(tide.Substring(start, tide.Length - 1 - start).Trim());
            return true;
        }
    }

    internal sealed unsafe class TideTextCodec : TideCodec<string>
    {
        [Preserve]
        public TideTextCodec()
        {
            Size = 8;
        }

        internal override string Read(byte* at, TidePacket packet, TideRunner runner, string had)
        {
            if (at == null) return null;
            return ((TideText*)at)->Read(packet, had);
        }

        internal override void Write(in string value, byte* at, TideLocalWriter writer, int offset)
        {
            *(TideText*)at = writer.Text(value);
        }

        internal override bool Same(in string a, in string b) => TideSame.Text(a, b);
    }

    // A value whose bytes are Tide's as they are (a number, a vector, an entity, an enum)
    internal sealed unsafe class TidePlainCodec<E> : TideCodec<E> where E : struct
    {
        [Preserve]
        public TidePlainCodec()
        {
            Size = UnsafeUtility.SizeOf<E>();
        }

        internal override E Read(byte* at, TidePacket packet, TideRunner runner, E had)
        {
            return at != null ? UnsafeUtility.As<byte, E>(ref *at) : default;
        }

        internal override void Write(in E value, byte* at, TideLocalWriter writer, int offset)
        {
            UnsafeUtility.As<byte, E>(ref *at) = value;
        }

        internal override bool Same(in E a, in E b)
        {
            var x = a;
            var y = b;
            return UnsafeUtility.MemCmp(UnsafeUtility.AddressOf(ref x), UnsafeUtility.AddressOf(ref y), Size) == 0;
        }
    }

    // A struct of the game's own C# inside another value or a container: its plain fields by the copies TideLayout.Plan
    // made of it, and what holds references by theirs
    internal sealed unsafe class TideStructCodec<E> : TideCodec<E> where E : struct
    {
        readonly int[] copies; // Null: its bytes are Tide's as they are
        readonly TideHeld[] held;
        readonly int csSize;

        [Preserve]
        public TideStructCodec(int[] copies, TideHeld[] held, int size, int csSize)
        {
            this.copies = copies;
            this.held = held;
            this.csSize = csSize;
            Size = size;
        }

        internal override E Read(byte* at, TidePacket packet, TideRunner runner, E had)
        {
            var value = held.Length > 0 ? had : default;
            ref var start = ref UnsafeUtility.As<E, byte>(ref value);
            fixed (byte* into = &start)
            {
                if (at == null)
                {
                    foreach (var h in held) h.Clear(into);
                    return held.Length > 0 ? value : default;
                }
                if (copies != null) TideLayout.Copy(copies, at, (uint)Size, into, runner);
                else if (Size == csSize) UnsafeUtility.MemCpy(into, at, Size);
                foreach (var h in held) h.Read(into, at, (uint)Size, packet, runner);
            }
            return value;
        }

        internal override void Write(in E value, byte* at, TideLocalWriter writer, int offset)
        {
            var copy = value;
            ref var start = ref UnsafeUtility.As<E, byte>(ref copy);
            fixed (byte* from = &start)
            {
                if (copies != null)
                {
                    // Its plain fields (a Texture inside a value is the game's to make: left zero)
                    for (var i = 0; i + 2 < copies.Length; i += 3)
                    {
                        if (copies[i + 2] > 0 && copies[i + 1] >= 0 && copies[i + 1] + copies[i + 2] <= Size)
                        {
                            UnsafeUtility.MemCpy(at + copies[i + 1], from + copies[i], copies[i + 2]);
                        }
                    }
                }
                else if (Size == csSize)
                {
                    UnsafeUtility.MemCpy(at, from, Size);
                }
                foreach (var h in held) h.Put(from, at, (uint)Size, writer);
            }
        }

        internal override bool Same(in E a, in E b)
        {
            var x = a;
            var y = b;
            ref var p = ref UnsafeUtility.As<E, byte>(ref x);
            ref var q = ref UnsafeUtility.As<E, byte>(ref y);
            fixed (byte* one = &p)
            fixed (byte* two = &q)
            {
                if (copies == null) return held.Length > 0 ? TideLayout.Changed(null, null, held, one, two) == null : UnsafeUtility.MemCmp(one, two, csSize) == 0;
                return TideLayout.Changed(copies, null, held, one, two) == null;
            }
        }
    }

    // A list: its elements side by side, each `inner.Size` bytes
    internal sealed unsafe class TideListCodec<E> : TideCodec<List<E>>
    {
        readonly TideCodec<E> inner;

        [Preserve]
        public TideListCodec(TideCodec<E> inner)
        {
            this.inner = inner;
            Size = 8;
        }

        internal override List<E> Read(byte* at, TidePacket packet, TideRunner runner, List<E> had)
        {
            var count = 0;
            var items = packet != null && at != null ? (byte*)packet.List(((TideText*)at)->handle, (uint)inner.Size, out count) : null;
            if (items == null) count = 0;
            var list = had ?? new List<E>(count);
            for (var i = 0; i < count; i++)
            {
                if (i < list.Count) list[i] = inner.Read(items + (long)i * inner.Size, packet, runner, list[i]);
                else list.Add(inner.Read(items + (long)i * inner.Size, packet, runner, default));
            }
            if (list.Count > count) list.RemoveRange(count, list.Count - count);
            return list;
        }

        internal override void Write(in List<E> value, byte* at, TideLocalWriter writer, int offset)
        {
            *(ulong*)at = 0;
            if (value == null || value.Count == 0) return;
            if (inner.Size > 4096) return; // An element bigger than any Tide makes a list of
            var each = inner.Size;
            var handle = writer.Reserve(value.Count * each, out var place);
            var one = stackalloc byte[each];
            for (var i = 0; i < value.Count; i++)
            {
                for (var b = 0; b < each; b++) one[b] = 0;
                inner.Write(value[i], one, writer, -1);
                // Where the list's bytes are once the element's own text and containers are written
                UnsafeUtility.MemCpy(writer.HeldAt(place + i * each), one, each);
            }
            *(uint*)at = handle;
        }

        internal override bool Same(in List<E> a, in List<E> b)
        {
            var count = a?.Count ?? 0;
            if (count != (b?.Count ?? 0)) return false;
            for (var i = 0; i < count; i++)
            {
                if (!inner.Same(a[i], b[i])) return false;
            }
            return true;
        }
    }

    // A set: its count, 0, then its keys (to 8 bytes)
    internal sealed unsafe class TideSetCodec<E> : TideCodec<HashSet<E>>
    {
        readonly TideCodec<E> inner;
        readonly List<E> before = new List<E>(); // What the set had, while a read makes it again

        [Preserve]
        public TideSetCodec(TideCodec<E> inner)
        {
            this.inner = inner;
            Size = 32;
        }

        internal override HashSet<E> Read(byte* at, TidePacket packet, TideRunner runner, HashSet<E> had)
        {
            byte* keys = null;
            var count = at != null ? Counted(packet, *(uint*)at, (uint)inner.Size, 0, out keys, out _) : 0;
            var set = had ?? new HashSet<E>();
            var start = before.Count;
            foreach (var item in set) before.Add(item);
            set.Clear();
            for (var i = 0; i < count; i++)
            {
                set.Add(inner.Read(keys + (long)i * inner.Size, packet, runner, start + i < before.Count ? before[start + i] : default));
            }
            before.RemoveRange(start, before.Count - start);
            return set;
        }

        internal override void Write(in HashSet<E> value, byte* at, TideLocalWriter writer, int offset)
        {
            for (var b = 0; b < Size; b++) at[b] = 0;
            if (value == null || value.Count == 0 || inner.Size > 4096) return;
            var each = inner.Size;
            var keys = (value.Count * each + 7) & ~7;
            var handle = writer.Reserve(8 + keys, out var place);
            *(uint*)writer.HeldAt(place) = (uint)value.Count;
            var one = stackalloc byte[each];
            var i = 0;
            foreach (var item in value)
            {
                for (var b = 0; b < each; b++) one[b] = 0;
                inner.Write(item, one, writer, -1);
                UnsafeUtility.MemCpy(writer.HeldAt(place + 8 + i++ * each), one, each);
            }
            *(uint*)at = handle;
        }

        internal override bool Same(in HashSet<E> a, in HashSet<E> b) => TideSame.Set(a, b);

        // A map's or set's entry: its count, its keys after 8 bytes, its values after them (to 8 bytes); 0 where it
        // doesn't hold what it says
        internal static int Counted(TidePacket packet, uint handle, uint keySize, uint valueSize, out byte* keys, out byte* values)
        {
            keys = values = null;
            uint length = 0;
            var at = packet != null ? packet.Bytes(handle, out length) : null;
            if (at == null || length < 8) return 0;
            var count = *(uint*)at;
            var keyBytes = ((ulong)count * keySize + 7) & ~7ul;
            if (8 + keyBytes + (ulong)count * valueSize > length) return 0;
            keys = at + 8;
            values = at + 8 + keyBytes;
            return (int)count;
        }
    }

    // A map: its count, 0, its keys (to 8 bytes), then its values
    internal sealed unsafe class TideMapCodec<K, V> : TideCodec<Dictionary<K, V>>
    {
        readonly TideCodec<K> key;
        readonly TideCodec<V> value;
        readonly List<K> keysBefore = new List<K>();
        readonly List<V> valuesBefore = new List<V>();

        [Preserve]
        public TideMapCodec(TideCodec<K> key, TideCodec<V> value)
        {
            this.key = key;
            this.value = value;
            Size = 32;
        }

        internal override Dictionary<K, V> Read(byte* at, TidePacket packet, TideRunner runner, Dictionary<K, V> had)
        {
            byte* keys = null, values = null;
            var count = at != null ? TideSetCodec<K>.Counted(packet, *(uint*)at, (uint)key.Size, (uint)value.Size, out keys, out values) : 0;
            var map = had ?? new Dictionary<K, V>();
            var keyStart = keysBefore.Count;
            var valueStart = valuesBefore.Count;
            foreach (var pair in map)
            {
                keysBefore.Add(pair.Key);
                valuesBefore.Add(pair.Value);
            }
            var was = keysBefore.Count - keyStart;
            map.Clear();
            for (var i = 0; i < count; i++)
            {
                var k = key.Read(keys + (long)i * key.Size, packet, runner, i < was ? keysBefore[keyStart + i] : default);
                if (k == null) continue;
                map[k] = value.Read(values + (long)i * value.Size, packet, runner, i < was ? valuesBefore[valueStart + i] : default);
            }
            keysBefore.RemoveRange(keyStart, keysBefore.Count - keyStart);
            valuesBefore.RemoveRange(valueStart, valuesBefore.Count - valueStart);
            return map;
        }

        internal override void Write(in Dictionary<K, V> items, byte* at, TideLocalWriter writer, int offset)
        {
            for (var b = 0; b < Size; b++) at[b] = 0;
            if (items == null || items.Count == 0 || key.Size > 4096 || value.Size > 4096) return;
            var keys = (items.Count * key.Size + 7) & ~7;
            var handle = writer.Reserve(8 + keys + items.Count * value.Size, out var place);
            *(uint*)writer.HeldAt(place) = (uint)items.Count;
            var k = stackalloc byte[key.Size];
            var v = stackalloc byte[value.Size];
            var i = 0;
            foreach (var pair in items)
            {
                for (var b = 0; b < key.Size; b++) k[b] = 0;
                for (var b = 0; b < value.Size; b++) v[b] = 0;
                key.Write(pair.Key, k, writer, -1);
                value.Write(pair.Value, v, writer, -1);
                UnsafeUtility.MemCpy(writer.HeldAt(place + 8 + i * key.Size), k, key.Size);
                UnsafeUtility.MemCpy(writer.HeldAt(place + 8 + keys + i * value.Size), v, value.Size);
                i++;
            }
            *(uint*)at = handle;
        }

        internal override bool Same(in Dictionary<K, V> a, in Dictionary<K, V> b)
        {
            var count = a?.Count ?? 0;
            if (count != (b?.Count ?? 0)) return false;
            if (count == 0) return true;
            foreach (var pair in a)
            {
                if (!b.TryGetValue(pair.Key, out var other) || !value.Same(pair.Value, other)) return false;
            }
            return true;
        }
    }

    // One of Unity's objects (a Mesh, a Material, an AudioClip): the number the runner holds it by
    internal sealed unsafe class TideObjectCodec<O> : TideCodec<O> where O : UnityEngine.Object
    {
        [Preserve]
        public TideObjectCodec()
        {
            Size = 8;
        }

        internal override O Read(byte* at, TidePacket packet, TideRunner runner, O had)
        {
            return at != null ? TideRunner.UnityObject<O>(runner, *(ulong*)at) : null;
        }

        internal override void Write(in O value, byte* at, TideLocalWriter writer, int offset)
        {
            // A local part's own is handed over by its place too, as an Inspector's is
            *(ulong*)at = offset >= 0 ? writer.Object((uint)offset, value) : writer.Object(value);
        }

        internal override bool Same(in O a, in O b) => TideSame.Object(a, b);
    }

    // A command's payload values from C# (TideRunner.SendCommand), each into its field of the command's value as the
    // schema lays it out
    internal static unsafe class TideCommandValues
    {
        // Null once `value` is in `bytes` at `field`'s place; else what's wrong, said after the field's name
        internal static string Pack(byte[] bytes, TideSchemaField field, object value, TideCommandWriter writer)
        {
            if (field.offset + field.size > bytes.Length) return "is past the command's value";
            fixed (byte* start = bytes)
            {
                var at = start + field.offset;
                if (field.kind == "text")
                {
                    if (value != null && !(value is string)) return $"is text, and a {value.GetType().Name} was given";
                    *(TideText*)at = writer.Text((string)value);
                    return null;
                }
                if (field.kind == "list") return "is a list, which a command called from C# can't carry yet";
                if (value == null) return "was given nothing";
                if (value is IConvertible number && !(value is string))
                {
                    try
                    {
                        switch (field.type)
                        {
                            case "float": *(float*)at = Convert.ToSingle(number); return null;
                            case "double": *(double*)at = Convert.ToDouble(number); return null;
                            case "bool": *at = Convert.ToBoolean(number) ? (byte)1 : (byte)0; return null;
                            case "byte": *at = Convert.ToByte(number); return null;
                            case "long": *(long*)at = Convert.ToInt64(number); return null;
                        }
                        if (field.size == 4 && (field.kind == "int" || field.kind == "enum"))
                        {
                            *(int*)at = value is Enum ? Convert.ToInt32(number) : unchecked((int)Convert.ToInt64(number));
                            return null;
                        }
                        // An enum stored as a byte or a ushort (`enum Voxel : byte`)
                        if (field.kind == "enum" && (field.size == 1 || field.size == 2))
                        {
                            var n = Convert.ToInt64(number);
                            if (n < 0 || n >= 1L << (int)(field.size * 8)) return $"is a {field.type}, and {value} isn't one";
                            if (field.size == 1) *at = (byte)n;
                            else *(ushort*)at = (ushort)n;
                            return null;
                        }
                    }
                    catch (Exception e) when (e is InvalidCastException || e is OverflowException || e is FormatException)
                    {
                        return $"is a {field.type}, and {value} isn't one";
                    }
                    return $"is a {field.type}, and a {value.GetType().Name} was given";
                }
                // A struct laid out as Tide's is: vectors, colors, quaternions, a PlayerID, an Entity
                var size = System.Runtime.InteropServices.Marshal.SizeOf(value.GetType());
                if (size != field.size) return $"is a {field.type} of {field.size} bytes, and a {value.GetType().Name} of {size} was given";
                System.Runtime.InteropServices.Marshal.StructureToPtr(value, (IntPtr)at, false);
                return null;
            }
        }
    }

    // The last value of `T` read by something that reads it again (an entity's Get<T>, the runner's Get<T>), whose
    // lists, maps, sets, grids and text the next read fills where they are: held in a class, so keeping it boxes
    // nothing
    internal sealed class TideKept<T>
    {
        internal T Value;
    }

    // What reads a data struct of com.tide.game's (Tide.Game.Ball) from the schema's bytes, as tide writes it
    public unsafe delegate T TideDataReader<T>(byte* bytes, TidePacket packet, TideRunner runner, T had);

    internal static class TideData<T>
    {
        internal static string Name;
        internal static TideDataReader<T> Read;
        internal static TideDataReader<T> ReadLocal; // Its local fields, from its type's local part
        internal static TideDataWriter<T> Write;      // All of it, into its type's layout (a local singleton's)
        internal static TideDataWriter<T> WriteLocal; // Its local fields, into its type's local part
        internal static TideDataChanged<T> Changed;   // Which of its match fields two values differ in
    }

    // What com.tide.game's readers call
    public static unsafe class TideConvert
    {
        // A value as another type of its size, bit for bit: a layout's Vector2 as Unity.Mathematics' float2, a uint as
        // a PlayerID
        public static To Bits<From, To>(From value) where From : unmanaged where To : unmanaged
        {
            return sizeof(From) == sizeof(To) ? *(To*)&value : default;
        }

        // A value of any type of the schema's (Tide's own built-in structs, as Tide.Api has them) from its bytes
        public static T Value<T>(byte* bytes, uint size, TidePacket packet, TideRunner runner)
        {
            return TideValue<T>.Read(runner != null ? runner.Schema : null, bytes, size, packet, runner, default);
        }
    }

    // A struct's value read from the schema's bytes, for what takes any type (TideRunner.Get<T>, On<T>): a Value of
    // tide's (TideTypeAttribute names its type) whole, a struct of the game's own C# by TideLayout.
    internal static unsafe class TideValue<T>
    {
        static TideSchema seen;
        static int index = -1;
        static int[] copies;
        static TideHeld[] held = Array.Empty<TideHeld>(); // What holds references, of a struct of the game's own C#
        static readonly bool Own;
        internal static readonly bool Local;
        internal static readonly string Name, Qualified;
        static readonly int Size;
        static readonly bool Unmanaged;
        // Whether a value of it holds references (text, lists, maps, sets, grids, Unity's objects), which a read fills
        // where the value read before has them: what reads one again keeps that value (TideKept)
        internal static readonly bool Holds;

        static TideValue()
        {
            Unmanaged = typeof(T).IsValueType && UnsafeUtility.IsUnmanaged(typeof(T));
            Holds = typeof(T).IsValueType && !Unmanaged;
            var attribute = (TideTypeAttribute)Attribute.GetCustomAttribute(typeof(T), typeof(TideTypeAttribute));
            Name = attribute?.Name ?? typeof(T).Name;
            Local = attribute?.Local ?? false;
            Own = attribute == null;
            Qualified = typeof(T).Namespace != null ? typeof(T).Namespace + "." + typeof(T).Name : typeof(T).Name;
            Size = typeof(T).IsValueType ? TideLayout.SizeOf(typeof(T)) : 0;
        }

        // Its Tide name: a data struct's of com.tide.game as registered (TideTypes.Data), a Value's by its attribute, else
        // a C# struct's own name
        internal static string TideName => TideData<T>.Name ?? Name;

        // The schema's type of `T`, or -1
        internal static int Index(TideSchema schema)
        {
            if (schema == null || !typeof(T).IsValueType) return -1;
            if (schema != seen || registered != TideData<T>.Read)
            {
                seen = schema;
                registered = TideData<T>.Read;
                var i = schema.TypeIndex(TideName);
                if (i < 0 && Own && registered == null) i = schema.TypeIndex(Qualified);
                index = Local && i >= 0 ? schema.types[i].local : i;
                var own = Own && registered == null && index >= 0;
                names = own ? new List<string>() : null;
                var holding = own ? new List<TideHeld>() : null;
                copies = own ? TideLayout.Plan(typeof(T), schema, index, false, names, holding) : null;
                held = holding != null ? holding.ToArray() : Array.Empty<TideHeld>();
                // A struct of the game's own C# reads and writes its [Local] fields from its local part, by name
                var part = !Local && index >= 0 ? schema.types[index].local : -1;
                var localHolding = own && part >= 0 ? new List<TideHeld>() : null;
                localCopies = own && part >= 0 ? TideLayout.Plan(typeof(T), schema, part, true, null, localHolding) : null;
                localHeld = localHolding != null ? localHolding.ToArray() : Array.Empty<TideHeld>();
                local = part >= 0 && (TideData<T>.ReadLocal != null || (localCopies != null && localCopies.Length > 0) || localHeld.Length > 0)
                    ? part
                    : -1;
            }
            return index;
        }

        static TideDataReader<T> registered;
        static int local = -1;
        static int[] localCopies; // A struct of the game's own C#'s [Local] fields, from its local part (TideLayout.Plan)
        static TideHeld[] localHeld = Array.Empty<TideHeld>(); // ...and those of them that hold references
        static List<string> names; // ...and the fields of `copies`, by name

        // Whether a read fills the references the value read before has (a struct of the game's own C# holding text,
        // lists, maps, sets or Unity's objects), rather than starting from zero
        static bool Fills => held.Length > 0 || localHeld.Length > 0;

        // Whether the struct is local state as a whole ([Local] on it): a local singleton of the game's
        internal static readonly bool WhollyLocal = typeof(T).IsValueType && TideLayout.LocalType(typeof(T));

        // The schema's type of `T`'s local fields, for a data struct of com.tide.game's with any, or a struct of the
        // game's own C# with [Local] fields; else -1
        internal static int LocalIndex(TideSchema schema)
        {
            return Index(schema) >= 0 ? local : -1;
        }

        // `had` with its local fields read from the local part's value at `bytes` (`stride` bytes): none, for a struct of
        // the game's own C#, where there are none
        internal static T ReadLocal(byte* bytes, uint stride, TidePacket packet, TideRunner runner, T had)
        {
            var read = TideData<T>.ReadLocal;
            if (read != null) return bytes != null ? read(bytes, packet, runner, had) : had;
            if (localCopies == null) return had;
            var value = had;
            ref var start = ref UnsafeUtility.As<T, byte>(ref value);
            fixed (byte* into = &start)
            {
                if (bytes == null)
                {
                    for (var i = 0; i + 2 < localCopies.Length; i += 3) UnsafeUtility.MemClear(into + localCopies[i], localCopies[i + 2] < 0 ? 4 : localCopies[i + 2]);
                    foreach (var h in localHeld) h.Clear(into);
                    return value;
                }
                TideLayout.Copy(localCopies, bytes, stride, into, runner);
                foreach (var h in localHeld) h.Read(into, bytes, stride, packet, runner);
            }
            return value;
        }

        // Whether `T`'s values can be written into the local state: a data struct of com.tide.game's, or a struct of the
        // game's own C#
        internal static bool Writes(bool whole)
        {
            if (registered != null) return whole ? TideData<T>.Write != null : TideData<T>.WriteLocal != null;
            if (!typeof(T).IsValueType) return false;
            return whole ? copies != null || (Unmanaged && Size > 0) : localCopies != null;
        }

        // `value` into the local state's value at `into` (`stride` bytes, holding what the local state has now): all of
        // it (`whole`, a local singleton's), or its local fields
        internal static void Write(in T value, byte* into, uint stride, TideLocalWriter writer, bool whole)
        {
            if (registered != null)
            {
                (whole ? TideData<T>.Write : TideData<T>.WriteLocal)?.Invoke(value, into, writer);
                return;
            }
            if (!typeof(T).IsValueType) return;
            var plan = whole ? copies : localCopies;
            var holding = whole ? held : localHeld;
            var copy = value;
            ref var start = ref UnsafeUtility.As<T, byte>(ref copy);
            fixed (byte* from = &start)
            {
                if (plan != null) TideLayout.Put(plan, from, into, stride, writer);
                else if (whole && Unmanaged && stride == (uint)Size) UnsafeUtility.MemCpy(into, from, Size);
                foreach (var h in holding) h.Put(from, into, stride, writer);
            }
        }

        // The first of the match fields `value` and `now` differ in, by its name; null where they're the same
        internal static string Changed(in T value, in T now)
        {
            if (registered != null) return TideData<T>.Changed?.Invoke(value, now);
            if (!typeof(T).IsValueType || (!Unmanaged && copies == null)) return null;
            var a = value;
            var b = now;
            ref var x = ref UnsafeUtility.As<T, byte>(ref a);
            ref var y = ref UnsafeUtility.As<T, byte>(ref b);
            fixed (byte* p = &x)
            fixed (byte* q = &y)
            {
                if (copies != null) return TideLayout.Changed(copies, names, held, p, q);
                return UnsafeUtility.MemCmp(p, q, Size) != 0 ? Name : null;
            }
        }

        // The schema's value of `T`, `stride` bytes; zero for none, or a Value of another size. A data struct of
        // com.tide.game's reads its text and containers from `packet`, filling `had`'s, and so does a struct of the
        // game's own C# that holds any.
        internal static T Read(TideSchema schema, byte* bytes, uint stride, TidePacket packet, TideRunner runner, T had)
        {
            T value = default;
            if (bytes == null || Index(schema) < 0) return value;
            if (registered != null) return registered(bytes, packet, runner, had);
            if (copies == null && !Unmanaged) return value;
            if (Fills) value = had;
            ref var start = ref UnsafeUtility.As<T, byte>(ref value);
            fixed (byte* into = &start)
            {
                if (copies != null) TideLayout.Copy(copies, bytes, stride, into, runner);
                else if (stride == (uint)Size) UnsafeUtility.MemCpy(into, bytes, Size);
                foreach (var h in held) h.Read(into, bytes, stride, packet, runner);
            }
            return value;
        }
    }
}
