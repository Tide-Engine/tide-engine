// docs/examples/instances.tide in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Random = Tide.Random;
using Screen = Tide.Screen;

[assembly: Settings(title = "Instances")]

[Local]
public struct Main : IScene { }

public struct Corner
{
    public float2 position;
    public float2 uv;
}

// One of these for each copy of the mesh. No entities are involved.
public struct Mote
{
    public float2 center;
    public float size;
    public float phase;
    public Color tint;
}

[Local]
public struct Swarm : ISingleton
{
    public List<Corner> quad;
    public List<int> faces;
    public List<Mote> motes;
    public Random random;
    [Default(600)] public int count;
    public float clock;
}

public static class InstancesExample
{
    // The GPU runs this for each corner of each mote, with that mote's own fields.
    [Vert]
    static void Place(ref Corner corner, in Mote mote, in Swarm swarm)
    {
        float angle = swarm.clock + mote.phase;
        float2 drift = new float2(Math.Cos(angle), Math.Sin(angle * 1.7f)) * 0.25f;
        corner.position = mote.center + drift + corner.position * mote.size;
    }

    // And this for each pixel: a soft dot, from how far the pixel is from the middle.
    [Frag]
    static void Glow(in Corner corner, out Color color, in Mote mote)
    {
        float away = Math.Length(corner.uv - 0.5f) * 2;
        color = mote.tint;
        color.a = Math.Saturate(1 - away) * Math.Saturate(1 - away);
    }

    [View]
    static void Show(ref Swarm swarm)
    {
        if (swarm.quad.Count == 0)
        {
            swarm.quad = new List<Corner> { new Corner { position = new float2(-1, -1), uv = new float2(0, 0) }, new Corner { position = new float2(1, -1), uv = new float2(1, 0) },
                                            new Corner { position = new float2(1, 1), uv = new float2(1, 1) }, new Corner { position = new float2(-1, 1), uv = new float2(0, 1) } };
            swarm.faces = new List<int> { 0, 1, 2, 0, 2, 3 };
        }
        // The list is ordinary state: add to it and the next frame draws more.
        while (swarm.motes.Count < swarm.count)
        {
            swarm.motes.Add(new Mote { center = swarm.random.NextFloat2(new float2(-1.8f, -1.6f), new float2(1.8f, 1.9f)),
                                       size = swarm.random.NextFloat(0.05f, 0.16f), phase = swarm.random.NextFloat(Math.TAU),
                                       tint = new Color(1, swarm.random.NextFloat(0.45f, 0.85f), swarm.random.NextFloat(0.1f, 0.4f)) });
        }
        while (swarm.motes.Count > swarm.count) swarm.motes.RemoveAt(swarm.motes.Count - 1);
        swarm.clock += Math.Min(Frame.dt, 0.05f);
        if (swarm.clock > Math.TAU * 10) swarm.clock -= Math.TAU * 10;

        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));
        Draw.SetCamera(new float2(0), 2.2f);
        // One draw, however many. Its colors add to what's there, as light does.
        using (Draw.Blend(Blend.Add))
        {
            Draw.Instanced(swarm.quad, swarm.faces, swarm.motes, TideShaders.Place, TideShaders.Glow);
        }

        Draw.SetScreen();
        Draw.Text($"{swarm.motes.Count} motes, in one draw", new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.IntSlider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Motes", ref swarm.count, 1, 5000);
    }
}
