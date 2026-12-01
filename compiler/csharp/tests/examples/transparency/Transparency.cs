// docs/examples/transparency.tide, written in C#. Its pane's corners are a field's default, a list, which needs
// C# 10's field initializers (csc.rsp): [Default] takes numbers only.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Screen = Tide.Screen;

[assembly: Settings(title = "Transparency")]

[Local]
public struct Main : IScene { }

[Local]
public struct Glass : ISingleton
{
    public float opacity = 0.5f;
    public List<Vertex3> pane = new List<Vertex3>
    {
        new Vertex3 { position = new float3(-1.3f, -1.4f, 0) },
        new Vertex3 { position = new float3(-1.3f, 0.5f, 0) },
        new Vertex3 { position = new float3(1.3f, 0.5f, 0) },
        new Vertex3 { position = new float3(1.3f, -1.4f, 0) },
    };
    public List<int> faces = new List<int> { 0, 1, 2, 0, 2, 3 };

    public Glass() { }
}

public static class Transparency
{
    [View]
    static void Solid()
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float3(0, 0, -7), quaternion.identity, 50);

        // Solid geometry comes first, with the default Depth.ReadWrite.
        Draw.Cube(new float3(-0.5f, -0.35f, 2), new float3(1.5f),
                  quaternion.Euler(new float3(0, 0.35f, 0)), new Color(0.98f, 0.75f, 0.14f));
        Draw.Cube(new float3(0.8f, -0.45f, -1), new float3(0.5f, 1.8f, 0.5f), new Color(0.64f, 0.64f, 0.68f));
    }

    [View]
    static void Panes(in Glass glass)
    {
        // The camera is fixed: z = 1 is farther away than z = 0.
        // Read opaque depth, but let later translucent draws show through.
        using (Draw.Depth(Depth.Read))
        {
            using (Draw.Tint(new Color(0.98f, 0.44f, 0.52f, glass.opacity)))
            {
                Draw.Mesh(glass.pane, glass.faces, float4x4.Translate(new float3(-0.2f, 0.15f, 1)));
            }
            using (Draw.Tint(new Color(0.18f, 0.83f, 0.75f, glass.opacity)))
            {
                Draw.Mesh(glass.pane, glass.faces, float4x4.Translate(new float3(0.2f, 0, 0)));
            }
        }
    }

    [View]
    static void Overlay(ref Glass glass)
    {
        Draw.SetScreen();
        Draw.Text("2D: alpha blends over the background", new float2(16, 16), 16, Color.white);
        var width = (Screen.width - 32) / 8;
        for (var i = 0; i < 8; i++)
        {
            var shade = i % 2 == 0 ? 0.2f : 0.35f;
            Draw.Rect(new float2(16 + (i + 0.5f) * width, 85), new float2(width, 54), new Color(shade, shade, shade));
        }
        Draw.Rect(new float2(Screen.width * 0.5f, 85), new float2(Screen.width - 64, 36),
                  new Color(0.98f, 0.44f, 0.52f, glass.opacity));

        Draw.Text("3D: solids, then panes from far to near", new float2(16, 132), 16, Color.white);
        Draw.Text("The pillar hides both panes", new float2(16, Screen.height - 80), 14, new Color(0.64f, 0.64f, 0.68f));
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.Slider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Opacity", ref glass.opacity, 0, 1);
    }
}
