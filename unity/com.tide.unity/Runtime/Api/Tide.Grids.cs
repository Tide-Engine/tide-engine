// Tide's grids as C# holds them, for what reads a grid outside lowered code: a script reading a data struct's grid
// (TideRunner.Get<Tide.Game.Extras>().board), filled from the match by the package, and a grid a script makes. Lowered
// code never runs these bodies: the lowering reads the members' signatures (Tide.Builtins.g.cs) and Tide compiles
// the grid. Cells are kept as Tide keeps them, in chunks of whole powers of two along each axis, so a grid with an
// open axis holds the cells something set and no others.

using System.Collections.Generic;
using Unity.Mathematics;

namespace Tide
{
    public partial struct Grid2<T> where T : struct
    {
        // The cells; null for a grid that has none (default, or never set)
        internal GridCells<T> cells;

        static Grid2<T> Made(int width, int height) => new Grid2<T> { cells = new GridCells<T>(width, height, 0, 4, 4, 0) };

        T Cell(int x, int y) => cells != null ? cells.At(x, y, 0) : default;

        void SetCell(int x, int y, T value)
        {
            cells ??= new GridCells<T>(0, 0, 0, 4, 4, 0);
            cells.Set(x, y, 0, value);
        }

        int2 Size() => cells != null ? new int2(cells.size.x, cells.size.y) : default;

        void ClearCells() => cells?.Clear();

        IEnumerator<int2> Places()
        {
            if (cells == null) yield break;
            foreach (var at in cells.Places()) yield return at.xy;
        }
    }

    public partial struct Grid3<T> where T : struct
    {
        internal GridCells<T> cells;

        static Grid3<T> Made(int width, int height, int depth) =>
            new Grid3<T> { cells = new GridCells<T>(width, height, depth, 3, 3, 3) };

        T Cell(int x, int y, int z) => cells != null ? cells.At(x, y, z) : default;

        void SetCell(int x, int y, int z, T value)
        {
            cells ??= new GridCells<T>(0, 0, 0, 3, 3, 3);
            cells.Set(x, y, z, value);
        }

        int3 Size() => cells != null ? cells.size : default;

        void ClearCells() => cells?.Clear();
    }

    // A grid's cells: its size (0 on an open axis), and its chunks by their place, each 1 << shift cells along each
    // axis. A cell past a sized axis is none: it reads as zero and takes no value.
    internal sealed class GridCells<T> where T : struct
    {
        internal sealed class Held
        {
            internal T[] values;
            internal int read; // The fill that last had it
        }

        internal int3 size;
        internal int shiftX, shiftY, shiftZ;
        internal readonly Dictionary<(int, int, int), Held> chunks = new Dictionary<(int, int, int), Held>();
        readonly List<(int, int, int)> gone = new List<(int, int, int)>();
        int fills;

        internal GridCells(int width, int height, int depth, int shiftX, int shiftY, int shiftZ)
        {
            size = new int3(math.max(width, 0), math.max(height, 0), math.max(depth, 0));
            this.shiftX = shiftX;
            this.shiftY = shiftY;
            this.shiftZ = shiftZ;
        }

        bool Outside(int x, int y, int z)
        {
            return (size.x > 0 && (uint)x >= (uint)size.x) || (size.y > 0 && (uint)y >= (uint)size.y) || (size.z > 0 && (uint)z >= (uint)size.z);
        }

        int Place(int x, int y, int z)
        {
            return (x & ((1 << shiftX) - 1)) | (y & ((1 << shiftY) - 1)) << shiftX | (z & ((1 << shiftZ) - 1)) << (shiftX + shiftY);
        }

        internal T At(int x, int y, int z)
        {
            if (Outside(x, y, z) || !chunks.TryGetValue((x >> shiftX, y >> shiftY, z >> shiftZ), out var held)) return default;
            return held.values[Place(x, y, z)];
        }

        internal void Set(int x, int y, int z, T value)
        {
            if (Outside(x, y, z)) return;
            var key = (x >> shiftX, y >> shiftY, z >> shiftZ);
            if (!chunks.TryGetValue(key, out var held))
            {
                chunks[key] = held = new Held { values = new T[1 << (shiftX + shiftY + shiftZ)] };
            }
            held.values[Place(x, y, z)] = value;
        }

        internal void Clear()
        {
            foreach (var held in chunks.Values) System.Array.Clear(held.values, 0, held.values.Length);
        }

        // The places of its cells, rows from the first: every cell within a grid sized on every axis, and where an axis
        // is open, the cells of the chunks it has (as Tide's foreach goes through a grid)
        internal IEnumerable<int3> Places()
        {
            if (size.x > 0 && size.y > 0 && (size.z > 0 || shiftZ == 0))
            {
                var depth = math.max(size.z, 1);
                for (var z = 0; z < depth; z++)
                for (var y = 0; y < size.y; y++)
                for (var x = 0; x < size.x; x++)
                    yield return new int3(x, y, z);
                yield break;
            }
            var keys = new List<(int, int, int)>(chunks.Keys);
            keys.Sort((a, b) => a.Item3 != b.Item3 ? a.Item3.CompareTo(b.Item3) : a.Item2 != b.Item2 ? a.Item2.CompareTo(b.Item2) : a.Item1.CompareTo(b.Item1));
            for (var first = 0; first < keys.Count;)
            {
                // The chunks of one band of rows (one chunk's y and z), side by side
                var last = first;
                while (last + 1 < keys.Count && keys[last + 1].Item2 == keys[first].Item2 && keys[last + 1].Item3 == keys[first].Item3) last++;
                var (_, cy, cz) = keys[first];
                for (var lz = 0; lz < 1 << shiftZ; lz++)
                {
                    var z = (cz << shiftZ) + lz;
                    for (var ly = 0; ly < 1 << shiftY; ly++)
                    {
                        var y = (cy << shiftY) + ly;
                        for (var k = first; k <= last; k++)
                        {
                            for (var lx = 0; lx < 1 << shiftX; lx++)
                            {
                                var x = (keys[k].Item1 << shiftX) + lx;
                                if (!Outside(x, y, z)) yield return new int3(x, y, z);
                            }
                        }
                    }
                }
                first = last + 1;
            }
        }

        // Filling it from the match (the package's reader of a data struct): a fill's start, with the packet's chunks'
        // shape and the grid's size. Chunks of another shape go.
        internal void Begin(int shiftX, int shiftY, int shiftZ, int3 size)
        {
            if (shiftX != this.shiftX || shiftY != this.shiftY || shiftZ != this.shiftZ) chunks.Clear();
            this.shiftX = shiftX;
            this.shiftY = shiftY;
            this.shiftZ = shiftZ;
            this.size = size;
            fills++;
        }

        // The cells of the chunk at a place, for this fill to write: the array it had, or a new one
        internal T[] Chunk(int x, int y, int z, int cells)
        {
            if (!chunks.TryGetValue((x, y, z), out var held) || held.values.Length != cells)
            {
                chunks[(x, y, z)] = held = new Held { values = new T[cells] };
            }
            held.read = fills;
            return held.values;
        }

        // A fill's end, having written `count` chunks: those it didn't write go
        internal void End(int count)
        {
            if (chunks.Count == count) return;
            gone.Clear();
            foreach (var pair in chunks)
            {
                if (pair.Value.read != fills) gone.Add(pair.Key);
            }
            foreach (var key in gone) chunks.Remove(key);
        }

        // A fill with nothing: the grid's none
        internal void Empty()
        {
            chunks.Clear();
            size = default;
        }
    }
}
