// What com.tide.game's readers of data structs call for what only game C#'s types hold (notes/csharp-front-end.md, In
// Unity): a grid, read from the view packet into Tide.Api's Grid2/Grid3. Here because the runtime doesn't reference
// Tide.Api, and Tide.Api doesn't reference the runtime.

using System;

namespace Tide.Unity
{
    public static unsafe class TideGameRead
    {
        // The grid `handle` names into `into`'s cells, each made game C#'s by `conv`: the cells it had are filled again
        // (a chunk it had keeps its array), so a grid read every frame makes nothing new once its chunks are there.
        public static global::Tide.Grid2<C> Grid2<L, C>(TidePacket packet, TideRunner runner, uint handle, Func<L, TidePacket, TideRunner, C> conv,
            global::Tide.Grid2<C> into) where L : unmanaged where C : struct
        {
            into.cells = Fill(into.cells, packet, runner, handle, conv);
            return into;
        }

        public static global::Tide.Grid3<C> Grid3<L, C>(TidePacket packet, TideRunner runner, uint handle, Func<L, TidePacket, TideRunner, C> conv,
            global::Tide.Grid3<C> into) where L : unmanaged where C : struct
        {
            into.cells = Fill(into.cells, packet, runner, handle, conv);
            return into;
        }

        static global::Tide.GridCells<C> Fill<L, C>(global::Tide.GridCells<C> cells, TidePacket packet, TideRunner runner, uint handle,
            Func<L, TidePacket, TideRunner, C> conv) where L : unmanaged where C : struct
        {
            if (!TideRead.GridEntry(packet, handle, (uint)sizeof(L), out var at, out var count, out var perChunk, out var bytes, out var shift,
                    out var size))
            {
                cells?.Empty();
                return cells;
            }
            cells ??= new global::Tide.GridCells<C>(0, 0, 0, shift.x, shift.y, shift.z);
            cells.Begin(shift.x, shift.y, shift.z, new global::Unity.Mathematics.int3(size.x, size.y, size.z));
            var same = typeof(L) == typeof(C);
            for (var c = 0; c < count; c++)
            {
                var chunk = at + 48 + (long)c * bytes;
                var place = (int*)chunk;
                var from = (L*)(chunk + 16);
                var values = cells.Chunk(place[0], place[1], place[2], perChunk);
                if (same)
                {
                    fixed (L* to = (L[])(object)values) Buffer.MemoryCopy(from, to, (long)perChunk * sizeof(L), (long)perChunk * sizeof(L));
                    continue;
                }
                for (var i = 0; i < perChunk; i++) values[i] = conv(from[i], packet, runner);
            }
            cells.End(count);
            return cells;
        }
    }
}
