// docs/examples/shadows.tide in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Shadows")]

[Local]
public struct Main : IScene { }

// A vertex of our own: the engine has no lighting, so the normal is ours.
public struct Corner
{
    public float3 position;
    public float3 normal;
}

// One for each thing drawn: where it is, and its color.
public struct Block
{
    public float4x4 transform;
    public Color paint;
}

[Local]
public struct Stage : ISingleton
{
    public RenderTarget map;        // What's nearest the lamp: depth alone, 1024 pixels a side on any display
    public DepthTexture shadow;     // ...as the frags read it
    public float4x4 toLamp;         // From the world to the lamp's clip space
    public float3 lampDirection;
    public List<Corner> cube;
    public List<int> faces;
    public List<Block> blocks;
    public List<Vertex> corner;     // Where the lamp's depth is shown
    public float turn;
    [Default(0.9f)] public float lampAngle;
    [Default(true)] public bool soft;
    public bool showDepth;
}

public static class ShadowsExample
{
    // Once for each pixel: its own light, and whether the lamp sees it.
    [Frag]
    static void Lit(in Corner corner, out Color color, in Pixel pixel, in Instance instance, in Block block, in Stage stage)
    {
        float3 normal = instance.Normal(corner.normal);
        float facing = Math.Max(Math.Dot(normal, -stage.lampDirection), 0);

        // Where this pixel is in the lamp's image, and how far from the lamp
        float4 seen = Math.Mul(stage.toLamp, new float4(pixel.world, 1));
        float2 uv = new float2(seen.x * 0.5f + 0.5f, 0.5f - seen.y * 0.5f);
        // A little nearer than it is, so what the lamp sees isn't in its own shadow
        float depth = seen.z * 0.5f + 0.5f - 0.003f;

        // 1 where nothing is nearer the lamp, 0 in shadow: the GPU blends the edge
        float lit = stage.shadow.Compare(uv, depth);
        if (stage.soft)
        {
            // ...and four of those, a pixel of the lamp's image apart, blend it wider
            float step = 1.5f / 1024;
            lit = (stage.shadow.Compare(uv + new float2(-step, -step), depth) + stage.shadow.Compare(uv + new float2(step, -step), depth)
                 + stage.shadow.Compare(uv + new float2(-step, step), depth) + stage.shadow.Compare(uv + new float2(step, step), depth)) * 0.25f;
        }
        float shade = 0.22f + 0.78f * facing * lit;
        color = new Color(block.paint.r * shade, block.paint.g * shade, block.paint.b * shade);
    }

    // The lamp's image itself: near is dark, and what nothing was drawn on is white.
    [Frag]
    static void LampDepth(in Vertex vertex, out Color color, in Stage stage)
    {
        float depth = stage.shadow.Sample(vertex.uv);
        color = new Color(depth, depth, depth);
    }

    // A unit cube's side: four corners that share a normal, and two triangles,
    // their corners clockwise as they're seen from outside: a triangle is drawn
    // from that side alone.
    static void AddSide(ref Stage stage, float3 normal, float3 right, float3 up)
    {
        int first = stage.cube.Count;
        stage.cube.Add(new Corner { position = (normal - right - up) * 0.5f, normal = normal });
        stage.cube.Add(new Corner { position = (normal + right - up) * 0.5f, normal = normal });
        stage.cube.Add(new Corner { position = (normal + right + up) * 0.5f, normal = normal });
        stage.cube.Add(new Corner { position = (normal - right + up) * 0.5f, normal = normal });
        stage.faces.Add(first);
        stage.faces.Add(first + 2);
        stage.faces.Add(first + 1);
        stage.faces.Add(first);
        stage.faces.Add(first + 3);
        stage.faces.Add(first + 2);
    }

    [View]
    static void Show(ref Stage stage)
    {
        if (stage.cube.Count == 0)
        {
            AddSide(ref stage, new float3(1, 0, 0), new float3(0, 0, 1), new float3(0, 1, 0));
            AddSide(ref stage, new float3(-1, 0, 0), new float3(0, 0, -1), new float3(0, 1, 0));
            AddSide(ref stage, new float3(0, 1, 0), new float3(1, 0, 0), new float3(0, 0, 1));
            AddSide(ref stage, new float3(0, -1, 0), new float3(1, 0, 0), new float3(0, 0, -1));
            AddSide(ref stage, new float3(0, 0, 1), new float3(-1, 0, 0), new float3(0, 1, 0));
            AddSide(ref stage, new float3(0, 0, -1), new float3(1, 0, 0), new float3(0, 1, 0));
            // Depth alone: nothing looks at this target but the frags that read its depth
            stage.map = new RenderTarget(1024, 1024, 1, Format.Depth);
            stage.shadow = stage.map.depth;
            stage.corner = new List<Vertex> { new Vertex { position = new float2(12, 12) }, new Vertex { position = new float2(108, 12), uv = new float2(1, 0) },
                                              new Vertex { position = new float2(108, 108), uv = new float2(1, 1) }, new Vertex { position = new float2(12, 108), uv = new float2(0, 1) } };
        }
        stage.turn += Math.Min(Frame.dt, 0.05f) * 0.6f;
        if (stage.turn > Math.TAU) stage.turn -= Math.TAU;

        // A floor, and blocks on it and over it: one of them turns, one bobs
        var spin = quaternion.AxisAngle(new float3(0, 1, 0), stage.turn);
        stage.blocks.Clear();
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(0, -0.1f, 0), quaternion.identity, new float3(9, 0.2f, 9)), paint = new Color(0.24f, 0.25f, 0.27f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(-1.6f, 0.6f, 0.4f), spin, new float3(1.2f)), paint = new Color(0.98f, 0.75f, 0.14f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(1.3f, 0.4f, -0.6f), quaternion.identity, new float3(0.8f)), paint = new Color(0.18f, 0.83f, 0.75f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(1.3f, 1.5f + Math.Sin(stage.turn * 2) * 0.4f, -0.6f), spin, new float3(1.4f, 0.2f, 1.4f)),
                                     paint = new Color(0.98f, 0.44f, 0.52f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(-0.2f, 0.25f, -2.2f), quaternion.identity, new float3(2.6f, 0.5f, 0.5f)), paint = new Color(0.64f, 0.64f, 0.68f) });

        // The lamp looks down at the middle from 12 away, and sees a box 12 by 12 with no perspective
        stage.lampDirection = Math.Normalize(new float3(Math.Cos(stage.lampAngle), -1.2f, Math.Sin(stage.lampAngle)));
        var lamp = float4x4.TRS(stage.lampDirection * -12, quaternion.LookRotation(stage.lampDirection, new float3(0, 1, 0)), new float3(1));
        var sees = float4x4.Ortho(12, 12, 0.1f, 30);

        // What casts, through the lamp's camera: no frag, as there's no color to write there
        stage.map.Clear(Color.white);
        stage.map.SetCamera(lamp, sees);
        // ...and that camera as a matrix, from the world to the lamp's clip space, for the frag that lights
        stage.toLamp = stage.map.WorldToClip();
        stage.map.Instanced(stage.cube, stage.faces, stage.blocks);

        // Then the picture: every pixel asks the lamp's image whether the lamp sees it
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        var eye = new float3(0, 6.5f, -9.5f);
        Draw.SetCamera(eye, quaternion.LookRotation(Math.Normalize(new float3(0, -1.6f, 0) - eye), new float3(0, 1, 0)), 45);
        Draw.Instanced(stage.cube, stage.faces, stage.blocks, TideShaders.Lit);

        Draw.SetScreen();
        if (stage.showDepth) Draw.Mesh(stage.corner, new List<int> { 0, 1, 2, 0, 2, 3 }, TideShaders.LampDepth);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 124, Screen.width - 24, 112)))
        {
            GUILayout.Slider("Lamp", ref stage.lampAngle, 0, Math.TAU);
            GUILayout.Toggle("Soft edges", ref stage.soft);
            GUILayout.Toggle("The lamp's depth", ref stage.showDepth);
        }
    }
}
