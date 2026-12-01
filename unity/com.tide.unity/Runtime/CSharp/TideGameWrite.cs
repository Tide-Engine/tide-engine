// What com.tide.game's writers of data structs call for what only game C#'s types hold (notes/unity.md, Scripts write
// local state): a grid, written from Tide.Api's Grid2/Grid3, and a Texture, which holds one of Unity's textures. Here
// because the runtime doesn't reference Tide.Api, and Tide.Api doesn't reference the runtime.

using System;

namespace Tide.Unity
{
    public static unsafe class TideGameWrite
    {
        // A Texture field's Unity texture (null where it holds none), for the writer to hand over
        public static UnityEngine.Texture UnityTexture(global::Tide.Texture texture) => UnityTextures.At(texture.unity);

        // ...and the Texture a local Texture field reads as: the Unity texture the runner handed it (`reference` the
        // game's C's tide_texture_ref), one that keeps what's there for one of Tide's own (a target's image, a pack's),
        // or none
        public static global::Tide.Texture Texture(TideRunner runner, byte* reference)
        {
            return new global::Tide.Texture { unity = TideLayout.TextureRead(runner, reference) };
        }

        // A local Texture field at `offset` from a script's value: one of Unity's textures handed over, none clearing it,
        // and one a read gave of Tide's own leaving it as it is
        public static void PutTexture(TideLocalWriter writer, uint offset, global::Tide.Texture texture)
        {
            if (texture.unity == global::Tide.Texture.Kept) return;
            var unity = UnityTextures.At(texture.unity);
            writer.Texture(offset, unity != null ? unity : null);
        }

        // A grid's cells for the local state, as the view packet has a grid (TideRead.GridEntry): its header, then each
        // chunk it has, its place and its cells (to 8 bytes), each made the game's by `conv`. In the chunks the grid has
        // (the game's own where it was read from the match, others where a script made it): the game takes either.
        public static TideGrid Grid2<C, L>(TideLocalWriter writer, global::Tide.Grid2<C> grid, Func<C, TideLocalWriter, L> conv)
            where C : struct where L : unmanaged
        {
            return Grid(writer, grid.cells, 2, conv);
        }

        public static TideGrid Grid3<C, L>(TideLocalWriter writer, global::Tide.Grid3<C> grid, Func<C, TideLocalWriter, L> conv)
            where C : struct where L : unmanaged
        {
            return Grid(writer, grid.cells, 3, conv);
        }

        static TideGrid Grid<C, L>(TideLocalWriter writer, global::Tide.GridCells<C> cells, int dims, Func<C, TideLocalWriter, L> conv)
            where C : struct where L : unmanaged
        {
            if (cells == null) return default;
            var perChunk = 1 << (cells.shiftX + cells.shiftY + cells.shiftZ);
            var each = 16 + ((perChunk * sizeof(L) + 7) & ~7);
            var count = cells.chunks.Count;
            var handle = writer.Reserve(48 + count * each, out var at);
            var head = (int*)writer.HeldAt(at);
            head[0] = dims;
            head[1] = sizeof(L);
            head[2] = cells.shiftX;
            head[3] = cells.shiftY;
            head[4] = cells.shiftZ;
            head[5] = cells.size.x;
            head[6] = cells.size.y;
            head[7] = dims == 3 ? cells.size.z : 0;
            head[8] = count;
            var r = 0;
            foreach (var pair in cells.chunks)
            {
                var chunk = at + 48 + r++ * each;
                var place = (int*)writer.HeldAt(chunk);
                place[0] = pair.Key.Item1;
                place[1] = pair.Key.Item2;
                place[2] = pair.Key.Item3;
                var values = pair.Value.values;
                for (var i = 0; i < perChunk && i < values.Length; i++)
                {
                    var cell = conv(values[i], writer);
                    ((L*)writer.HeldAt(chunk + 16))[i] = cell; // Where the cells are once `conv` is done
                }
            }
            return new TideGrid { handle = handle };
        }

        // Whether two grids hold the same: their sizes, and every cell either has, by `same` (none the same as zero)
        public static bool SameGrid2<C>(global::Tide.Grid2<C> a, global::Tide.Grid2<C> b, Func<C, C, bool> same) where C : struct
        {
            return SameCells(a.cells, b.cells, same);
        }

        public static bool SameGrid3<C>(global::Tide.Grid3<C> a, global::Tide.Grid3<C> b, Func<C, C, bool> same) where C : struct
        {
            return SameCells(a.cells, b.cells, same);
        }

        static bool SameCells<C>(global::Tide.GridCells<C> a, global::Tide.GridCells<C> b, Func<C, C, bool> same) where C : struct
        {
            var sizeA = a?.size ?? default;
            var sizeB = b?.size ?? default;
            if (!sizeA.Equals(sizeB)) return false;
            return Within(a, b, same) && Within(b, a, same);
        }

        // Whether each cell `a`'s chunks have is the one `b` has there
        static bool Within<C>(global::Tide.GridCells<C> a, global::Tide.GridCells<C> b, Func<C, C, bool> same) where C : struct
        {
            if (a == null) return true;
            foreach (var pair in a.chunks)
            {
                var values = pair.Value.values;
                for (var i = 0; i < values.Length; i++)
                {
                    var x = (pair.Key.Item1 << a.shiftX) + (i & ((1 << a.shiftX) - 1));
                    var y = (pair.Key.Item2 << a.shiftY) + ((i >> a.shiftX) & ((1 << a.shiftY) - 1));
                    var z = (pair.Key.Item3 << a.shiftZ) + (i >> (a.shiftX + a.shiftY));
                    if (!same(values[i], b != null ? b.At(x, y, z) : default)) return false;
                }
            }
            return true;
        }
    }
}
