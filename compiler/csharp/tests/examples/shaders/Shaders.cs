// docs/examples/shaders.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;

public struct Main : IScene { }

public struct RibbonVertex
{
    public float2 position;
    public float2 uv;
}

[Local]
public struct Ribbon : ISingleton
{
    public List<RibbonVertex> vertices;
    public List<int> indices;
    [Default(0.3f)] public float amplitude;
    [Default(1.5f)] public float speed;
    [Default(6f)] public float bands;
    public float phase;
    [Default(true)] public bool animate;
}

public static class Shaders
{
    // The GPU changes its copy of each vertex, leaving the mesh list untouched.
    [Vert]
    static void Wave(ref RibbonVertex vertex, in Ribbon ribbon)
    {
        vertex.position.y += Math.Sin(vertex.uv.x * 6.283185f + ribbon.phase) * ribbon.amplitude;
    }

    // UVs blend across each triangle, giving every pixel its own stripe color.
    [Frag]
    static void Stripes(in RibbonVertex vertex, out Color color, in Ribbon ribbon)
    {
        float stripe = 0.5f + 0.5f * Math.Sin(vertex.uv.x * ribbon.bands * 6.283185f);
        color = new Color(0.18f + stripe * 0.8f, 0.83f - stripe * 0.08f, 0.75f - stripe * 0.61f);
    }

    [View]
    static void Preview(ref Ribbon ribbon)
    {
        if (ribbon.vertices.Count == 0)
        {
            // A strip of quads supplies enough vertices for the vert to bend.
            for (int i = 0; i <= 48; i++)
            {
                float u = i / 48f;
                float x = (u - 0.5f) * 3;
                ribbon.vertices.Add(new RibbonVertex { position = new float2(x, -0.2f), uv = new float2(u, 0) });
                ribbon.vertices.Add(new RibbonVertex { position = new float2(x, -0.9f), uv = new float2(u, 1) });
                if (i < 48)
                {
                    int start = i * 2;
                    ribbon.indices.Add(start);
                    ribbon.indices.Add(start + 1);
                    ribbon.indices.Add(start + 2);
                    ribbon.indices.Add(start + 2);
                    ribbon.indices.Add(start + 1);
                    ribbon.indices.Add(start + 3);
                }
            }
        }

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(Anchor.UpperLeft))
        {
            GUILayout.Slider("Wave height", ref ribbon.amplitude, 0, 0.6f);
            GUILayout.Slider("Speed", ref ribbon.speed, 0, 4);
            GUILayout.Slider("Stripes", ref ribbon.bands, 1, 12);
            GUILayout.Toggle("Animate", ref ribbon.animate);
        }
        if (ribbon.animate)
        {
            ribbon.phase += Math.Min(Frame.dt, 0.05f) * ribbon.speed;
            if (ribbon.phase > 6.283185f) ribbon.phase -= 6.283185f;
        }

        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));
        Draw.SetCamera(new float2(0, 0.3f), 2.2f);
        Draw.Mesh(ribbon.vertices, ribbon.indices, TideShaders.Wave, TideShaders.Stripes);
    }
}
