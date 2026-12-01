// docs/examples/model.tide, written in C#. Its model is docs/examples/art/rocket.glb, found next to the lowered file.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "A model from a file")]

[Local]
public struct Main : IScene { }

// What the file fills, by these names: where each corner is, which way its
// face looks, and the color of the part it's in.
public struct Corner
{
    public float3 position;
    public float3 normal;
    public Color color;
}

public static class Art
{
    // A glTF: five meshes in it, a color each, placed by its nodes. Here it's one mesh.
    [Asset("art/rocket.glb")] public static readonly Mesh<Corner> rocket;
}

[Local]
public struct Stand : ISingleton
{
    [Default(2.4f)] public float turn;
    [Default(0.8f)] public float lightAngle;
    [Default(true)] public bool spin;
}

public static class Model
{
    // The engine has no lighting, so this is ours: the file's normal against a light.
    [Frag]
    static void Lit(in Corner corner, out Color color, in Instance instance, in Stand stand)
    {
        float3 normal = instance.Normal(corner.normal);
        float3 toLight = Math.Normalize(new float3(Math.Cos(stand.lightAngle), 0.6f, -Math.Sin(stand.lightAngle)));
        color = corner.color * (0.25f + 0.75f * Math.Max(Math.Dot(normal, toLight), 0));
        color.a = 1;
    }

    [View]
    static void Show(ref Stand stand)
    {
        if (stand.spin) stand.turn += Math.Min(Frame.dt, 0.05f) * 0.6f;
        if (stand.turn > Math.TAU) stand.turn -= Math.TAU;

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float3(0, 0.7f, -7), quaternion.identity, 45);
        var turned = quaternion.AxisAngle(new float3(0, 1, 0), stand.turn);
        // The mesh where its vertices and its indices would go
        Draw.Mesh(Art.rocket, float4x4.TRS(new float3(0, 1.2f, 0), turned, new float3(0.85f)), TideShaders.Lit);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 124, Screen.width - 24, 112)))
        {
            // Its two lists are there to read, like any list
            GUILayout.Label(Art.rocket.vertices.Count + " vertices, " + Art.rocket.indices.Count / 3 + " triangles");
            GUILayout.Slider("Light", ref stand.lightAngle, 0, Math.TAU);
            GUILayout.Toggle("Spin", ref stand.spin);
        }
    }
}
