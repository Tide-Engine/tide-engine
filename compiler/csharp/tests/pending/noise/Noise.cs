// docs/examples/noise.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;

[assembly: Settings(title = "Noise")]

[Local]
public struct Main : IScene { }

public struct FieldVertex
{
    public float2 position;
    public float2 uv;
}

[Local]
public struct Field : ISingleton
{
    public List<FieldVertex> corners;
    public List<int> faces;
    public int kind;          // 0 Perlin, 1 Simplex, 2 Cellular
    public int seed;
    [Default(4f)] public float scale;
    [Default(1f)] public float octaves; // More octaves, each twice as fine and half as strong, for detail
    public float drift;
}

public static class Noise
{
    // The noise at a point, in the kind the buttons picked: from 0 to 1.
    static float FieldAt(float2 at, int kind, int seed)
    {
        if (kind == 0) return Math.Perlin(at, seed) * 0.5f + 0.5f;
        if (kind == 1) return Math.Simplex(at, seed) * 0.5f + 0.5f;
        float2 cells = Math.Cellular(at, seed);
        return cells.y - cells.x; // 0 on the borders between cells
    }

    // Every pixel of the quad: octaves of noise, summed, in the site's colors.
    [Frag]
    static void Shade(in FieldVertex vertex, out Color color, in Field field)
    {
        float2 at = vertex.uv * field.scale + field.drift;
        float sum = 0;
        float weight = 1;
        float total = 0;
        for (int octave = 0; octave < (int)field.octaves; octave++)
        {
            sum += FieldAt(at, field.kind, field.seed + octave) * weight;
            total += weight;
            at *= 2;
            weight *= 0.5f;
        }
        float3 dark = new float3(0.086f, 0.086f, 0.094f);
        float3 light = field.kind == 2 ? new float3(0.18f, 0.83f, 0.75f) : new float3(0.98f, 0.75f, 0.14f);
        float3 rgb = Math.Lerp(dark, light, sum / total);
        color = new Color(rgb.x, rgb.y, rgb.z, 1);
    }

    [View]
    static void Show(ref Field field)
    {
        if (field.corners.Count == 0)
        {
            // A quad under the controls, its uv in units of its width, so the noise isn't stretched
            field.corners = new List<FieldVertex>
            {
                new FieldVertex { position = new float2(-1, -1.55f), uv = new float2(0, 0) },
                new FieldVertex { position = new float2(1, -1.55f), uv = new float2(1, 0) },
                new FieldVertex { position = new float2(1, -0.1f), uv = new float2(1, 0.725f) },
                new FieldVertex { position = new float2(-1, -0.1f), uv = new float2(0, 0.725f) },
            };
            field.faces = new List<int> { 0, 1, 2, 0, 2, 3 };
        }
        field.drift += Math.Min(Frame.dt, 0.05f) * 0.2f;

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.6f), 1.25f);
        Draw.Mesh(field.corners, field.faces, TideShaders.Shade);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(Anchor.UpperLeft))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Perlin")) field.kind = 0;
                if (GUILayout.Button("Simplex")) field.kind = 1;
                if (GUILayout.Button("Cellular")) field.kind = 2;
                if (GUILayout.Button("New seed")) field.seed += 1;
            }
            GUILayout.Slider("Scale", ref field.scale, 1, 16);
            GUILayout.Slider("Octaves", ref field.octaves, 1, 6);
        }
    }
}
