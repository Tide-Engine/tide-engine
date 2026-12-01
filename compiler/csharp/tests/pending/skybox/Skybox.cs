// docs/examples/skybox.tide in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using Cubemap = Tide.Cubemap;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Skybox and reflections")]

[Local]
public struct Main : IScene { }

// A vertex of our own: the engine has no lighting, so the normal is ours.
public struct Corner
{
    public float3 position;
    public float3 normal;
}

// One for each ball that goes round: where it is, and its color.
public struct Moon
{
    public float4x4 transform;
    public Color paint;
}

[Local]
public struct Room : ISingleton
{
    public Cubemap around;   // What the ball in the middle sees, drawn again each frame
    public List<Corner> ball;
    public List<int> faces;
    public List<Moon> moons;
    public float3 eye;
    public float turn;
    [Default(0.5f)] public float look;
    [Default(0.2f)] public float tilt;
    [Default(true)] public bool live;
}

public static class SkyboxExample
{
    // Six files, a face each, which the glob matches: sky_px.png is the face +x
    // points at, sky_nx.png the one behind it, then py, ny, pz and nz.
    [Asset("art/sky_??.png")] public static readonly Cubemap sky;

    // The sky: a ball around the camera, each pixel read towards where it is.
    [Frag]
    static void Sky(in Corner corner, out Color color)
    {
        color = sky.Sample(corner.position);
    }

    // A moon: lit from where the sky is brightest, and by the sky above it.
    [Frag]
    static void Painted(in Corner corner, out Color color, in Instance instance, in Moon moon)
    {
        float3 normal = instance.Normal(corner.normal);
        float lit = Math.Max(Math.Dot(normal, Math.Normalize(new float3(0.45f, 0.35f, 0.82f))), 0);
        Color above = sky.Sample(normal);
        color = new Color(moon.paint.r * (0.25f + 0.75f * lit) + above.r * 0.3f, moon.paint.g * (0.25f + 0.75f * lit) + above.g * 0.3f,
                          moon.paint.b * (0.25f + 0.75f * lit) + above.b * 0.3f);
    }

    // The mirror: each pixel reads the cube towards where a ray from the eye bounces.
    [Frag]
    static void Mirror(in Corner corner, out Color color, in Pixel pixel, in Room room)
    {
        float3 from = Math.Normalize(pixel.world - room.eye);
        float3 away = Math.Reflect(from, corner.normal);
        // The cube a view drew, with the moons in it, or the sky's own files
        Color seen = sky.Sample(away);
        if (room.live) seen = room.around.Sample(away);
        float edge = Math.Pow(1 - Math.Max(Math.Dot(-from, corner.normal), 0), 3);
        color = new Color(seen.r * (0.82f + 0.18f * edge), seen.g * (0.82f + 0.18f * edge), seen.b * (0.82f + 0.18f * edge));
    }

    // The way a camera looks to fill a face: along the face's axis with +y up,
    // and for the faces above and below, with -z and +z up.
    static quaternion Facing(int face)
    {
        if (face == 0) return quaternion.LookRotation(new float3(1, 0, 0), new float3(0, 1, 0));
        if (face == 1) return quaternion.LookRotation(new float3(-1, 0, 0), new float3(0, 1, 0));
        if (face == 2) return quaternion.LookRotation(new float3(0, 1, 0), new float3(0, 0, -1));
        if (face == 3) return quaternion.LookRotation(new float3(0, -1, 0), new float3(0, 0, 1));
        if (face == 4) return quaternion.LookRotation(new float3(0, 0, 1), new float3(0, 1, 0));
        return quaternion.LookRotation(new float3(0, 0, -1), new float3(0, 1, 0));
    }

    [View]
    static void Show(in Devices devices, ref Room room)
    {
        if (room.ball.Count == 0)
        {
            // A sphere of rings, built once: each corner's normal is its position.
            for (var ring = 0; ring <= 24; ring++)
            {
                for (var step = 0; step <= 48; step++)
                {
                    float across = step * Math.TAU / 48;
                    float down = ring * Math.PI / 24;
                    var at = new float3(Math.Sin(down) * Math.Cos(across), Math.Cos(down), Math.Sin(down) * Math.Sin(across));
                    room.ball.Add(new Corner { position = at, normal = at });
                    if (ring < 24 && step < 48)
                    {
                        int first = ring * 49 + step;
                        room.faces.Add(first);
                        room.faces.Add(first + 1);
                        room.faces.Add(first + 49);
                        room.faces.Add(first + 1);
                        room.faces.Add(first + 50);
                        room.faces.Add(first + 49);
                    }
                }
            }
            // Six images of 256 pixels a side, each a target to draw into
            room.around = new Cubemap(256);
        }
        room.turn += Math.Min(Frame.dt, 0.05f) * 0.5f;
        if (room.turn > Math.TAU * 6) room.turn -= Math.TAU * 6;

        // Three moons go round the middle, each its own way
        room.moons.Clear();
        for (var i = 0; i < 3; i++)
        {
            float angle = room.turn * (1 + i * 0.5f) + i * 2.1f;
            var at = new float3(Math.Cos(angle) * 2.5f, Math.Sin(angle * 0.5f + i) * 0.9f, Math.Sin(angle) * 2.5f);
            var paint = i == 0 ? new Color(0.98f, 0.75f, 0.14f) : i == 1 ? new Color(0.18f, 0.83f, 0.75f) : new Color(0.98f, 0.44f, 0.52f);
            room.moons.Add(new Moon { transform = float4x4.TRS(at, quaternion.identity, new float3(0.42f)), paint = paint });
        }

        // What the middle sees, a face at a time: the sky, from inside its ball, and the moons
        var all = float4x4.TRS(new float3(0), quaternion.identity, new float3(20));
        for (var face = 0; face < 6; face++)
        {
            var into = room.around.faces[face];
            into.SetCamera(new float3(0), Facing(face), 90);
            // A face keeps its depth from frame to frame, and the last frame's moons would hide this one's
            into.Clear(Color.black);
            using (into.Cull(Cull.Front))
            using (into.Depth(Depth.None))
            {
                into.Mesh(room.ball, room.faces, all, TideShaders.Sky);
            }
            into.Instanced(room.ball, room.faces, room.moons, TideShaders.Painted);
        }

        // Then the picture. A drag looks around
        var pointer = devices.pointer;
        if (pointer.press.pressed)
        {
            room.look -= pointer.delta.x * 0.01f;
            room.tilt = Math.Clamp(room.tilt + pointer.delta.y * 0.01f, -1.2f, 1.2f);
        }
        else
        {
            room.look += Math.Min(Frame.dt, 0.05f) * 0.12f;
        }
        room.eye = new float3(Math.Sin(room.look) * Math.Cos(room.tilt), Math.Sin(room.tilt), -Math.Cos(room.look) * Math.Cos(room.tilt)) * 5.2f;
        Draw.SetCamera(room.eye, quaternion.LookRotation(Math.Normalize(-room.eye), new float3(0, 1, 0)), 50);
        // The sky is behind everything: its ball is around the eye, seen from inside, and writes no depth
        using (Draw.Cull(Cull.Front))
        using (Draw.Depth(Depth.None))
        {
            Draw.Mesh(room.ball, room.faces, float4x4.TRS(room.eye, quaternion.identity, new float3(1)), TideShaders.Sky);
        }
        Draw.Instanced(room.ball, room.faces, room.moons, TideShaders.Painted);
        Draw.Mesh(room.ball, room.faces, float4x4.TRS(new float3(0), quaternion.identity, new float3(1.3f)), TideShaders.Mirror);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 52, Screen.width - 24, 40)))
        {
            GUILayout.Toggle("Reflect the moons", ref room.live);
        }
    }
}
