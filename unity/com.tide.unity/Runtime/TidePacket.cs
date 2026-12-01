using System;
using System.Collections.Generic;
using System.Text;

namespace Tide.Unity
{
    // What a section of a view packet holds (tide/embed.h, the view packet).
    public enum TideSectionKind : uint
    {
        Component = 1,      // Rows (indices into the entities), then their values: the match's, then local entities'
        Singleton = 2,      // One value
        ComponentLocal = 3, // A match component's local fields: rows, then values
        SingletonLocal = 4, // A match singleton's local fields: one value
        Strings = 5,        // Text and lists: {offset, length} entries, then their bytes
        Events = 6,         // The match's events this machine heard since the last packet: records, each its own size
    }

    // An event a packet's EVENTS holds: heard as this machine's local handlers hear it.
    public struct TideHeard
    {
        public uint Type;   // The schema's type index
        public uint Flags;  // 1: heard as predicted; 2: once the server confirmed its tick
        public uint Tick;   // The tick that sent it
        public ulong TargetBirth, TargetLineage; // The entity it was sent to (zeros: the world)
        public uint TargetPlace;                   // ...its index among the packet's entities, uint.MaxValue for none
        public uint Value;  // Where its value is in the packet
        public uint Size;   // ...and its bytes

        public bool Verified => (Flags & 2u) != 0;
        public bool HasTarget => TargetPlace != uint.MaxValue;
    }

    // One entity the view packet holds.
    public struct TideEntityRow
    {
        public ulong Birth;
        public ulong Lineage;
        public uint Flags;  // TideEntityFlags
        public uint Prefab; // The schema's prefab index, or uint.MaxValue for none
        public uint Parent; // Its parent's index among the packet's entities, or uint.MaxValue for a root
        // Optional presentation metadata; identity is solely the complete Birth/Lineage key.
        public uint Born;

        public bool Mine => (Flags & 1u) != 0;  // This machine owns it
        public bool Owned => (Flags & 2u) != 0; // Some player owns it
        // One of this machine's local entities (a view rule shows it), after the match's: its Birth and Lineage are the
        // local world's, a namespace of their own, and its parent is a local entity
        public bool Local => (Flags & 4u) != 0;
        // The prefab it's the root of (the schema's prefabs, by number): a local entity says where local code spawned or
        // loaded one; a match entity says none yet
        public bool HasPrefab => Prefab != uint.MaxValue;
        public bool HasParent => Parent != uint.MaxValue;
        // Which entity it is, by its world: a match entity's handle (none for a local entity), or a local entity's (none
        // for a match entity). The two worlds' handles are namespaces of their own, so neither is ever the other.
        public TideEntityId Id => Local ? default : new TideEntityId { birth = Birth, lineage = Lineage };
        public TideLocalEntityId LocalId => Local ? new TideLocalEntityId { birth = Birth, lineage = Lineage } : default;
        // ...and its two words whatever its world, for what keeps the worlds apart itself
        internal TideEntityId Key => new TideEntityId { birth = Birth, lineage = Lineage };
    }

    // A frame's view packet, read in place: what Tide's views would see this
    // frame, blended between ticks. Every read is checked against the packet's
    // size, and a packet whose schema isn't the bindings' isn't read at all.
    public sealed unsafe class TidePacket
    {
        public const uint Magic = 0x56444954; // "TIDV"
        public const uint Version = 6;
        const int HeaderSize = 48;
        const int EntitySize = 32;
        const int SectionHeaderSize = 24;
        const uint MaxTypes = 1u << 20; // A schema's types are far fewer: a packet saying more is read without its table

        byte* bytes;
        uint size;

        public ulong SchemaHash { get; private set; }
        public bool InMatch { get; private set; }
        public uint Tick { get; private set; }
        public uint VerifiedTick { get; private set; }
        public float Alpha { get; private set; }
        public int EntityCount { get; private set; }

        // The packet's bytes: what the game's frame wrote for Unity to read
        public uint Size => size;

        struct Section
        {
            public uint Kind, Type, Count, Stride, Bytes;
            public uint Data; // Where its payload starts
        }

        readonly List<Section> sections = new List<Section>();
        readonly List<TideHeard> heard = new List<TideHeard>();
        uint entities; // Where the entities start
        int strings = -1;

        // Which section holds each type's rows or value: byType[kind - 1][type] is its index in `sections` plus one, 0
        // for none, for the four kinds a type has one of. Found once a packet, as every row's read asks.
        readonly int[][] byType = { Array.Empty<int>(), Array.Empty<int>(), Array.Empty<int>(), Array.Empty<int>() };

        // Reads `size` bytes at `data`, the packet tide_embed_view gave: false for one that isn't whole or isn't one.
        public bool Read(byte* data, uint length)
        {
            bytes = null;
            size = 0;
            foreach (var had in sections)
            {
                if (had.Kind >= 1 && had.Kind <= 4 && had.Type < (uint)byType[had.Kind - 1].Length) byType[had.Kind - 1][had.Type] = 0;
            }
            sections.Clear();
            heard.Clear();
            strings = -1;
            EntityCount = 0;
            if (data == null || length < HeaderSize) return false;
            if (U32(data, 0) != Magic || U32(data, 4) != Version) return false;
            var declared = U32(data, 16);
            if (declared > length || declared < HeaderSize) return false;
            var entityCount = U32(data, 36);
            var sectionCount = U32(data, 40);
            if ((ulong)HeaderSize + (ulong)entityCount * EntitySize > declared) return false;
            SchemaHash = *(ulong*)(data + 8);
            InMatch = (U32(data, 20) & 1u) != 0;
            Tick = U32(data, 24);
            VerifiedTick = U32(data, 28);
            Alpha = *(float*)(data + 32);
            entities = HeaderSize;
            var at = (ulong)HeaderSize + (ulong)entityCount * EntitySize;
            for (uint i = 0; i < sectionCount; i++)
            {
                at = (at + 7) & ~7ul;
                if (at + SectionHeaderSize > declared) return false;
                var s = new Section
                {
                    Kind = U32(data, (uint)at), Type = U32(data, (uint)at + 4), Count = U32(data, (uint)at + 8),
                    Stride = U32(data, (uint)at + 12), Bytes = U32(data, (uint)at + 16), Data = (uint)at + SectionHeaderSize,
                };
                if ((ulong)s.Data + s.Bytes > declared) return false;
                if (!Fits(s)) return false;
                if (s.Kind == (uint)TideSectionKind.Strings) strings = sections.Count;
                if (s.Kind == (uint)TideSectionKind.Events && !ReadHeard(data, s, entityCount)) return false;
                sections.Add(s);
                if (s.Kind >= 1 && s.Kind <= 4 && s.Type < MaxTypes)
                {
                    ref var table = ref byType[s.Kind - 1];
                    if (s.Type >= (uint)table.Length) Array.Resize(ref table, Math.Max((int)s.Type + 1, table.Length * 2));
                    if (table[s.Type] == 0) table[s.Type] = sections.Count; // The first of a type, as a search would find
                }
                at = (ulong)s.Data + s.Bytes;
            }
            bytes = data;
            size = declared;
            EntityCount = (int)entityCount;
            return true;
        }

        // An EVENTS section's records, each a 40-byte header and its value: false where one isn't whole.
        bool ReadHeard(byte* data, Section s, uint entityCount)
        {
            const uint head = 40;
            uint at = 0;
            for (uint i = 0; i < s.Count; i++)
            {
                if ((ulong)at + head > s.Bytes) return false;
                var p = (uint*)(data + s.Data + at);
                var record = p[0];
                if (record < head || (record & 7u) != 0 || (ulong)at + record > s.Bytes) return false;
                heard.Add(new TideHeard
                {
                    Type = p[1], Flags = p[2], Tick = p[3], TargetBirth = (ulong)p[4] | (ulong)p[5] << 32, TargetLineage = (ulong)p[6] | (ulong)p[7] << 32,
                    TargetPlace = p[8] < entityCount ? p[8] : uint.MaxValue, Value = s.Data + at + head, Size = record - head,
                });
                at += record;
            }
            return true;
        }

        // The events this packet holds, in the order they were heard.
        public int HeardCount => heard.Count;

        public TideHeard Heard(int i)
        {
            return heard[i];
        }

        // An event's value: its bytes in the packet, or null where it's smaller than `size`.
        public byte* HeardValue(in TideHeard e, uint size)
        {
            return bytes != null && e.Size >= size && (ulong)e.Value + size <= this.size ? bytes + e.Value : null;
        }

        // Whether a section's counts fit in its bytes.
        static bool Fits(Section s)
        {
            switch ((TideSectionKind)s.Kind)
            {
                case TideSectionKind.Component:
                case TideSectionKind.ComponentLocal:
                    var rows = ((ulong)s.Count * 4 + 7) & ~7ul;
                    return rows + (ulong)s.Count * s.Stride <= s.Bytes;
                case TideSectionKind.Singleton:
                case TideSectionKind.SingletonLocal:
                    return s.Stride <= s.Bytes;
                case TideSectionKind.Strings:
                    return (ulong)s.Count * 8 <= s.Bytes;
                default:
                    return true; // A kind of a newer tide: skipped
            }
        }

        static uint U32(byte* data, uint at) => *(uint*)(data + at);

        public TideEntityRow Entity(int i)
        {
            if ((uint)i >= (uint)EntityCount) throw new ArgumentOutOfRangeException(nameof(i));
            var p = (uint*)(bytes + entities + (uint)i * EntitySize);
            return new TideEntityRow { Birth = (ulong)p[0] | (ulong)p[1] << 32, Lineage = (ulong)p[2] | (ulong)p[3] << 32, Flags = p[4], Prefab = p[5], Parent = p[6], Born = p[7] };
        }

        int Find(TideSectionKind kind, uint type)
        {
            var table = byType[(int)kind - 1];
            return type < (uint)table.Length ? table[type] - 1 : -1;
        }

        // Component `type`'s rows at once, for reading every one: how many, each value's size, each row's entity (its
        // index among the packet's entities, to be checked against EntityCount) and the first value. 0 for none.
        public int Rows(uint type, out uint stride, out uint* rowEntities, out byte* values, bool local = false)
        {
            stride = 0;
            rowEntities = null;
            values = null;
            var i = Find(local ? TideSectionKind.ComponentLocal : TideSectionKind.Component, type);
            if (i < 0 || bytes == null) return 0;
            var s = sections[i];
            stride = s.Stride;
            rowEntities = (uint*)(bytes + s.Data);
            values = bytes + s.Data + (uint)(((ulong)s.Count * 4 + 7) & ~7ul);
            return (int)s.Count;
        }

        // How many entities have component `type` (the schema's type index), and the stride of its values.
        public int Count(uint type, out uint stride, bool local = false)
        {
            var i = Find(local ? TideSectionKind.ComponentLocal : TideSectionKind.Component, type);
            stride = i < 0 ? 0 : sections[i].Stride;
            return i < 0 ? 0 : (int)sections[i].Count;
        }

        // The `row`th entity with component `type`: its index among the packet's entities, and its value's bytes.
        public byte* Row(uint type, int row, out int entity, bool local = false)
        {
            entity = -1;
            var i = Find(local ? TideSectionKind.ComponentLocal : TideSectionKind.Component, type);
            if (i < 0 || (uint)row >= sections[i].Count) return null;
            var s = sections[i];
            entity = (int)U32(bytes, s.Data + (uint)row * 4);
            if ((uint)entity >= (uint)EntityCount) entity = -1;
            var values = s.Data + (uint)(((ulong)s.Count * 4 + 7) & ~7ul);
            return bytes + values + (uint)row * s.Stride;
        }

        // A singleton's value (the schema's type index), or null outside a match or for one the packet hasn't.
        public byte* Singleton(uint type, out uint stride, bool local = false)
        {
            var i = Find(local ? TideSectionKind.SingletonLocal : TideSectionKind.Singleton, type);
            stride = i < 0 ? 0 : sections[i].Stride;
            return i < 0 ? null : bytes + sections[i].Data;
        }

        // A text field's value: the packet's handle for it (0 for empty).
        public string Text(uint handle)
        {
            if (!Entry(handle, out var at, out var length)) return string.Empty;
            return Encoding.UTF8.GetString(bytes + at, (int)length);
        }

        // ...or `had` itself where that's what the text is, so a value read every frame makes a string only as it
        // changes.
        public string Text(uint handle, string had)
        {
            if (!Entry(handle, out var at, out var length)) return string.Empty;
            if (had != null && Same(bytes + at, (int)length, had)) return had;
            return Encoding.UTF8.GetString(bytes + at, (int)length);
        }

        // Whether `text` is the UTF-8 at `utf8`.
        static bool Same(byte* utf8, int length, string text)
        {
            if (text.Length > length) return false; // Each character is at least a byte
            var i = 0;
            for (; i < length && i < text.Length && utf8[i] < 0x80; i++)
            {
                if (utf8[i] != text[i]) return false;
            }
            if (i == length) return i == text.Length;
            // Past plain ASCII: decoded, a part at a time
            const int part = 256;
            var chars = stackalloc char[part + 2];
            var at = i;
            while (at < length)
            {
                // Whole sequences only: stop before one that would run past this part
                var end = Math.Min(length, at + part);
                if (end < length)
                {
                    while (end > at && (utf8[end] & 0xC0) == 0x80) end--;
                    if (end == at) end = Math.Min(length, at + part); // Not UTF-8: decoded as it comes
                }
                var n = Encoding.UTF8.GetChars(utf8 + at, end - at, chars, part + 2);
                if (i + n > text.Length) return false;
                for (var k = 0; k < n; k++)
                {
                    if (chars[k] != text[i + k]) return false;
                }
                i += n;
                at = end;
            }
            return i == text.Length;
        }

        // A list field's elements: the packet's handle for it, and each element's size.
        public byte* List(uint handle, uint elementSize, out int count)
        {
            count = 0;
            if (elementSize == 0 || !Entry(handle, out var at, out var length)) return null;
            count = (int)(length / elementSize);
            return bytes + at;
        }

        // A text's, list's, map's, set's or grid's entry: its bytes, as tide/embed_game.h's STRINGS lays it out, or null.
        public byte* Bytes(uint handle, out uint length)
        {
            if (!Entry(handle, out var at, out length)) return null;
            return bytes + at;
        }

        bool Entry(uint handle, out uint at, out uint length)
        {
            at = length = 0;
            if (handle == 0 || strings < 0) return false;
            var s = sections[strings];
            if (handle > s.Count) return false;
            var entry = (uint*)(bytes + s.Data + (handle - 1) * 8);
            var area = s.Data + s.Count * 8;
            if ((ulong)entry[0] + entry[1] > s.Bytes - s.Count * 8) return false;
            at = area + entry[0];
            length = entry[1];
            return true;
        }
    }
}
