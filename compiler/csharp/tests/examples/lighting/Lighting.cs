// docs/examples/lighting.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Lighting")]

[Local]
public struct Main : IScene { }

// A vertex of our own: the engine has no lighting, so the normal is ours.
public struct Corner
{
    public float3 position;
    public float3 normal;
}

[Local]
public struct Globe : ISingleton
{
    public List<Corner> corners;
    public List<int> faces;
    public float turn;
    [Default(0.8f)] public float lightAngle;
    [Default(1f)] public float squash;
    public bool bands;
}

public static class Lighting
{
    // Once for each pixel: its normal, blended across the triangle, against a light.
    // instance.Normal gives the normal as it is in the world, however the draw's
    // transform scales the mesh: squash the globe, and its light stays right.
    [Frag]
    static void Lit(in Corner corner, out Color color, in Instance instance, in Globe globe)
    {
        float3 normal = instance.Normal(corner.normal);
        float3 toLight = Math.Normalize(new float3(Math.Cos(globe.lightAngle), 0.6f, -Math.Sin(globe.lightAngle)));
        float diffuse = Math.Max(Math.Dot(normal, toLight), 0);
        if (globe.bands) diffuse = Math.Floor(diffuse * 4) / 4; // Steps, as a cartoon's
        float3 halfway = Math.Normalize(toLight + new float3(0, 0, -1));
        float glint = Math.Pow(Math.Max(Math.Dot(normal, halfway), 0), 40);
        // A checker from where the pixel is on the mesh, so its turning shows.
        float tile = Math.Floor(corner.position.y * 3) + Math.Floor(Math.Atan2(corner.position.z, corner.position.x) * 6 / Math.PI);
        Color paint = Math.Frac(tile * 0.5f) < 0.25f ? new Color(0.98f, 0.75f, 0.14f) : new Color(0.8f, 0.52f, 0.08f);
        color = paint * (0.12f + diffuse * 0.88f) + new Color(1, 1, 1, 0) * glint;
        // A color times a number scales its alpha too, and a pixel is blended by
        // its alpha: left so, the dark side would be see-through.
        color.a = 1;
    }

    [View]
    static void Show(ref Globe globe)
    {
        if (globe.corners.Count == 0)
        {
            // A sphere of rings, built once. Each corner's normal is its position.
            // A triangle is drawn from the side its corners go clockwise on, so
            // each is listed that way round as it's seen from outside.
            for (var ring = 0; ring <= 16; ring++)
            {
                for (var step = 0; step <= 32; step++)
                {
                    float across = step * Math.TAU / 32;
                    float down = ring * Math.PI / 16;
                    var at = new float3(Math.Sin(down) * Math.Cos(across), Math.Cos(down), Math.Sin(down) * Math.Sin(across));
                    globe.corners.Add(new Corner { position = at, normal = at });
                    if (ring < 16 && step < 32)
                    {
                        int first = ring * 33 + step;
                        globe.faces.Add(first);
                        globe.faces.Add(first + 1);
                        globe.faces.Add(first + 33);
                        globe.faces.Add(first + 1);
                        globe.faces.Add(first + 34);
                        globe.faces.Add(first + 33);
                    }
                }
            }
        }
        globe.turn += Math.Min(Frame.dt, 0.05f) * 0.4f;
        if (globe.turn > Math.TAU) globe.turn -= Math.TAU;

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float3(0, -0.32f, -4.4f), quaternion.identity, 45);
        var spin = quaternion.AxisAngle(new float3(0, 1, 0), globe.turn);
        Draw.Mesh(globe.corners, globe.faces, float4x4.TRS(new float3(0), spin, new float3(1, globe.squash, 1)), TideShaders.Lit);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 124, Screen.width - 24, 112)))
        {
            GUILayout.Slider("Light", ref globe.lightAngle, 0, Math.TAU);
            GUILayout.Slider("Squash", ref globe.squash, 0.25f, 1);
            GUILayout.Toggle("Bands", ref globe.bands);
        }
    }
}
