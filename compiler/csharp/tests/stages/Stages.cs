// A game's own configured stage: a frag with a Func parameter is a type of its name, chosen per draw or kept in
// local state (Tide's `Shade { tint = Warm }`).

using System;
using System.Collections.Generic;
using Unity.Mathematics;
using UnityEngine;

namespace Stages
{
    using Tide;
    using static Tide.Match;

    public struct Corner
    {
        public float2 position;
        public float2 uv;
    }

    [Local]
    public struct Look : ISingleton
    {
        public List<Corner> corners;
        public List<int> faces;
        public Shade shade;
    }

    [Local]
    public struct Main : IScene { }

    public static class Game
    {
        [Frag]
        static void Shade(in Corner corner, out Color color, Func<float2, Color> tint) => color = tint(corner.uv);

        static Color Warm(float2 uv) => new Color(uv.x, 0.5f, 0.2f, 1);

        [View]
        static void Paint(ref Look look)
        {
            if (look.faces.Count == 0)
            {
                look.corners.Add(new Corner { position = new float2(0, 0), uv = new float2(0, 0) });
                look.corners.Add(new Corner { position = new float2(1, 0), uv = new float2(1, 0) });
                look.corners.Add(new Corner { position = new float2(0, 1), uv = new float2(0, 1) });
                look.faces.Add(0);
                look.faces.Add(1);
                look.faces.Add(2);
                look.shade = new Shade { tint = Warm };
            }
            Draw.Mesh(look.corners, look.faces, look.shade);
        }
    }
}
