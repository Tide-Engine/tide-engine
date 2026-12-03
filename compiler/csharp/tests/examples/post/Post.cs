// docs/examples/post.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Texture = Tide.Texture;

[assembly: Settings(title = "Render targets")]

[Local]
public struct Main : IScene { }

[Local]
public struct Post : ISingleton
{
    public RenderTarget scene; // An image the GPU holds, which views draw into
    public bool made;
    [Default(40f)] public float blocks;
    [Default(0.5f)] public float split;
    public float turn;
}

public static class PostProcess
{
    // Runs for every pixel of the window, with the scene's image as its source.
    [Frag]
    static void Pixelate(in Vertex vertex, out Color color, in Texture source, in Post post)
    {
        var uv = vertex.uv;
        if (uv.x > post.split) uv = (Math.Floor(uv * post.blocks) + 0.5f) / post.blocks;
        color = source.Sample(uv, Filter.Point);
        if (Math.Abs(vertex.uv.x - post.split) < 0.004f) color = Color.white;
    }

    [View]
    static void DrawScene(ref Post post)
    {
        if (!post.made)
        {
            post.scene = new RenderTarget(512, 512);
            post.made = true;
        }
        post.turn += Math.Min(Frame.dt, 0.05f);
        if (post.turn > Math.TAU) post.turn -= Math.TAU;

        // A target has the drawing methods Draw has, and settings of its own.
        post.scene.Clear(new Color(0.039f, 0.043f, 0.051f));
        post.scene.SetCamera(new float2(0), 2);
        for (var i = 0; i < 7; i++)
        {
            var angle = post.turn + i * 0.9f;
            var at = new float2(Math.Cos(angle), Math.Sin(angle * 2)) * (0.5f + i * 0.18f);
            post.scene.Circle(at, 0.16f + i * 0.03f, new Color(0.98f - i * 0.13f, 0.75f + i * 0.013f, 0.14f + i * 0.1f));
        }
        post.scene.Line(new float2(-1.8f, -1.6f), new float2(1.8f, 1.6f), 0.05f, new Color(0.98f, 0.44f, 0.52f));

        // The window gets the scene through the frag.
        Draw.Blit(post.scene.color, Draw.window, TideShaders.Pixelate);
    }

    [View]
    static void Controls(ref Post post)
    {
        Draw.SetScreen();
        Draw.Text("As drawn", new float2(16, 14), 16, Color.white);
        Draw.Text("Through the frag", new float2(Screen.width - 16, 14), 16, Color.white, Anchor.UpperRight);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 86, Screen.width - 24, 74)))
        {
            GUILayout.Slider("Blocks", ref post.blocks, 8, 128);
            GUILayout.Slider("Split", ref post.split, 0, 1);
        }
    }
}
