// docs/examples/textures.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Textures")]

[Local]
public struct Main : IScene { }

// A grid of colors is a texture. There's nothing to create, upload or free.
[Local]
public struct Canvas : ISingleton
{
    [Default(16, 16)] public Grid2<Color> pixels;
    public bool ready;
    [Default(true)] public bool point;
    public float hue;
}

public static class Textures
{
    [View]
    static void Paint(in Devices devices, ref Canvas canvas)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0), 1.4f);
        if (!canvas.ready)
        {
            foreach (var at in canvas.pixels)
                canvas.pixels[at] = (at.x + at.y) % 2 == 0 ? new Color(0.13f, 0.13f, 0.15f) : new Color(0.17f, 0.17f, 0.19f);
            canvas.ready = true;
        }

        // The quad covers -1 to 1, and the grid's first row is its top one.
        var pointer = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (devices.pointer.press.pressed && Math.Abs(pointer.x) < 1 && Math.Abs(pointer.y) < 1)
        {
            canvas.hue += Frame.dt * 2;
            var cell = (int2)Math.Floor((pointer + 1) * 8);
            canvas.pixels[cell.x, 15 - cell.y] = new Color(0.6f + 0.4f * Math.Sin(canvas.hue), 0.6f + 0.4f * Math.Sin(canvas.hue + 2),
                                                           0.6f + 0.4f * Math.Sin(canvas.hue + 4));
        }

        var corners = new List<Vertex>
        {
            new Vertex { position = new float2(-1, 1), uv = new float2(0, 0) },
            new Vertex { position = new float2(1, 1), uv = new float2(1, 0) },
            new Vertex { position = new float2(1, -1), uv = new float2(1, 1) },
            new Vertex { position = new float2(-1, -1), uv = new float2(0, 1) },
        };
        // The next frame draws whatever the cells hold by then.
        Draw.Mesh(corners, new List<int> { 0, 1, 2, 0, 2, 3 }, canvas.pixels, canvas.point ? Filter.Point : Filter.Bilinear);

        Draw.SetScreen();
        Draw.Text("Drag on the grid to paint its cells", new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 52, Screen.width - 24, 40)))
        {
            using (GUILayout.Horizontal())
            {
                GUILayout.Toggle("Filter.Point", ref canvas.point);
                if (GUILayout.Button("Clear")) canvas.ready = false;
            }
        }
    }
}
