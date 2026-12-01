// docs/examples/wrap.tide, written in C#. Its grid and its wrap are fields' defaults that aren't numbers, which
// need C# 10's field initializers (csc.rsp): [Default] takes numbers only.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUILayout = Tide.GUILayout;
using GUI = Tide.GUI;
using Screen = Tide.Screen;

[assembly: Settings(title = "Wrap")]

[Local]
public struct Main : IScene { }

[Local]
public struct Tiles : ISingleton
{
    public Grid2<Color> tile = new Grid2<Color>(8, 8);
    public bool ready;
    public Wrap wrap = Wrap.Repeat;
    public bool scroll;
    public float slide;

    public Tiles() { }
}

public static class WrapExample
{
    [View]
    static void Show(ref Tiles tiles)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.1f), 2);
        if (!tiles.ready)
        {
            // A frame, an L and a dot: each copy shows which way round it is.
            foreach (var at in tiles.tile)
            {
                bool frame = at.x == 0 || at.y == 0 || at.x == 7 || at.y == 7;
                bool letter = (at.x == 2 && at.y >= 2 && at.y <= 5) || (at.y == 5 && at.x >= 2 && at.x <= 5);
                bool dot = at.x == 5 && at.y == 2;
                tiles.tile[at] = letter ? new Color(0.98f, 0.75f, 0.14f) : dot ? new Color(0.18f, 0.83f, 0.75f)
                               : frame ? new Color(0.24f, 0.25f, 0.27f) : new Color(0.13f, 0.13f, 0.15f);
            }
            tiles.ready = true;
        }
        if (tiles.scroll) tiles.slide += Frame.dt * 0.25f;
        if (tiles.slide >= 2) tiles.slide -= 2;

        // Its uvs go three times across and three times down. The grid's own cells
        // are where they go from 0 to 1, and the wrap says what the rest reads.
        var first = new float2(tiles.slide - 1, -1);
        var last = first + new float2(3, 3);
        var corners = new List<Vertex>
        {
            new Vertex { position = new float2(-1.5f, 1.5f), uv = first },
            new Vertex { position = new float2(1.5f, 1.5f), uv = new float2(last.x, first.y) },
            new Vertex { position = new float2(1.5f, -1.5f), uv = last },
            new Vertex { position = new float2(-1.5f, -1.5f), uv = new float2(first.x, last.y) },
        };
        Draw.Mesh(corners, new List<int> { 0, 1, 2, 0, 2, 3 }, tiles.tile, Filter.Point, tiles.wrap);

        // Where the uvs are from 0 to 1.
        using (Draw.Clip(new Rect(-1.5f, -1.5f, 3, 3)))
        {
            Draw.WireRect(new float2(-tiles.slide, 0), new float2(1, 1), 0.03f, Color.white);
        }

        Draw.SetScreen();
        Draw.Text($"Wrap.{tiles.wrap}", new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 52, Screen.width - 24, 40)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Clamp")) tiles.wrap = Wrap.Clamp;
                if (GUILayout.Button("Repeat")) tiles.wrap = Wrap.Repeat;
                if (GUILayout.Button("Mirror")) tiles.wrap = Wrap.Mirror;
                GUILayout.Toggle("Scroll", ref tiles.scroll);
            }
        }
    }
}
