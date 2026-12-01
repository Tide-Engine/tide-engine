// docs/examples/grain.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Random = Tide.Random;

[assembly: Settings(title = "Grain")]

[Local]
public struct Main : IScene { }

public struct FilmVertex
{
    public float2 position;
    public float2 uv;
}

[Local]
public struct Film : ISingleton
{
    public List<FilmVertex> corners;
    public List<int> faces;
    [Default(0.35f)] public float grain;
    [Default(0.02f)] public float sparks;
    public bool still;
}

public static class Grain
{
    // Every pixel of the quad: a sky in the site's colors, with grain and sparks rolled for the pixel.
    [Frag]
    static void Develop(in FilmVertex vertex, out Color color, in Film film, Pixel pixel)
    {
        float3 dark = new float3(0.086f, 0.086f, 0.094f);
        float3 warm = new float3(0.98f, 0.75f, 0.14f);
        float3 rgb = Math.Lerp(dark, warm, vertex.uv.y * vertex.uv.y * 0.6f);

        // A roll is another number at each pixel, and at each frame. A hash of the pixel's place is the same
        // number every frame: it holds still.
        float rolled = Random.NextFloat();
        float hashed = (float)(Math.Hash((int2)pixel.position) % 4096) / 4095;
        float speck = film.still ? hashed : rolled;
        rgb += (speck - 0.5f) * film.grain;

        // About one pixel in fifty lights up, another fifty the next frame
        if (!film.still && Random.NextFloat() < film.sparks) rgb = new float3(0.18f, 0.83f, 0.75f);
        color = new Color(rgb.x, rgb.y, rgb.z, 1);
    }

    [View]
    static void Show(ref Film film)
    {
        if (film.corners.Count == 0)
        {
            film.corners = new List<FilmVertex>
            {
                new FilmVertex { position = new float2(-1, -1.55f), uv = new float2(0, 0) },
                new FilmVertex { position = new float2(1, -1.55f), uv = new float2(1, 0) },
                new FilmVertex { position = new float2(1, -0.1f), uv = new float2(1, 1) },
                new FilmVertex { position = new float2(-1, -0.1f), uv = new float2(0, 1) },
            };
            film.faces = new List<int> { 0, 1, 2, 0, 2, 3 };
        }

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.6f), 1.25f);
        Draw.Mesh(film.corners, film.faces, TideShaders.Develop);

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(Anchor.UpperLeft))
        {
            GUILayout.Slider("Grain", ref film.grain, 0, 1);
            GUILayout.Slider("Sparks", ref film.sparks, 0, 0.2f);
            GUILayout.Toggle("Hold still (a hash)", ref film.still);
        }
    }
}
