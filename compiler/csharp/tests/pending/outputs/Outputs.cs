// docs/examples/outputs.tide, written in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Texture = Tide.Texture;

[assembly: Settings(title = "Several colors")]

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
    public RenderTarget scene;      // Three color images, each the window's size
    public Texture normals;         // The second, as the frag that lights reads it
    public Texture places;          // ...and the third
    public List<Corner> cube;
    public List<int> faces;
    public List<Block> blocks;
    public float2 at;               // Where the lamp is on the screen
    public float3 lamp;             // ...and in the world
    [Default(1.2f)] public float height;
    public float turn;
    public int show;                // 0: lit. 1 to 3: one of the images, as it is
    public bool moved;              // Not before the pointer was ever on this window
}

public static class Outputs
{
    // One pass over the scene, and each pixel leaves three things: its paint, which
    // way it faces, and where it is. Each `out Color` goes to the target's image
    // that's its place among them. The last two aren't colors: their images are floats.
    [Frag]
    static void Fill(in Corner corner, out Color paint, out Color normal, out Color place, in Instance instance, in Block block, in Pixel pixel)
    {
        float3 facing = instance.Normal(corner.normal);
        paint = block.paint;
        normal = new Color(facing.x, facing.y, facing.z);
        place = new Color(pixel.world.x, pixel.world.y, pixel.world.z);
    }

    // A second pass, over the whole window, with nothing of the scene drawn again:
    // each pixel is lit from what the first left there. The Blit's source is the
    // first image, and the other two are the singleton's.
    [Frag]
    static void Light(in Vertex vertex, out Color color, in Texture source, in Stage stage)
    {
        Color paint = source.Sample(vertex.uv, Filter.Point);
        Color normal = stage.normals.Sample(vertex.uv, Filter.Point);
        Color place = stage.places.Sample(vertex.uv, Filter.Point);

        float3 toLamp = stage.lamp - new float3(place.r, place.g, place.b);
        float facing = Math.Max(Math.Dot(new float3(normal.r, normal.g, normal.b), Math.Normalize(toLamp)), 0);
        float reach = 1 / (1 + Math.Dot(toLamp, toLamp) * 0.15f); // Dimmer the further the lamp is
        float shade = 0.3f + 1.6f * facing * reach;
        color = new Color(paint.r * shade, paint.g * shade, paint.b * shade);

        if (stage.show == 1) color = paint;
        // A normal's parts go from -1 to 1, so half of each, from the middle
        if (stage.show == 2) color = new Color(normal.r * 0.5f + 0.5f, normal.g * 0.5f + 0.5f, normal.b * 0.5f + 0.5f);
        // A place is in meters, and goes much further: an eighth of each, from the middle
        if (stage.show == 3) color = new Color(place.r * 0.125f + 0.5f, place.g * 0.125f + 0.5f, place.b * 0.125f + 0.5f);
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
    static void Show(ref Stage stage, in Devices devices)
    {
        if (stage.cube.Count == 0)
        {
            AddSide(ref stage, new float3(1, 0, 0), new float3(0, 0, 1), new float3(0, 1, 0));
            AddSide(ref stage, new float3(-1, 0, 0), new float3(0, 0, -1), new float3(0, 1, 0));
            AddSide(ref stage, new float3(0, 1, 0), new float3(1, 0, 0), new float3(0, 0, 1));
            AddSide(ref stage, new float3(0, -1, 0), new float3(1, 0, 0), new float3(0, 0, -1));
            AddSide(ref stage, new float3(0, 0, 1), new float3(-1, 0, 0), new float3(0, 1, 0));
            AddSide(ref stage, new float3(0, 0, -1), new float3(1, 0, 0), new float3(0, 1, 0));
            // A color as it's looked at, and beside it two images of floats
            stage.scene = RenderTarget.Window(Format.Rgba8, Format.Rgba16f, Format.Rgba16f);
            stage.normals = stage.scene.colors[1];
            stage.places = stage.scene.colors[2];
        }
        stage.turn += Math.Min(Frame.dt, 0.05f) * 0.6f;
        if (stage.turn > Math.TAU) stage.turn -= Math.TAU;

        // A floor that goes past every edge of the picture, and blocks on it and over it
        var spin = quaternion.AxisAngle(new float3(0, 1, 0), stage.turn);
        stage.blocks.Clear();
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(0, -0.1f, 0), quaternion.identity, new float3(80, 0.2f, 80)), paint = new Color(0.29f, 0.29f, 0.31f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(-1.6f, 0.6f, 0.4f), spin, new float3(1.2f)), paint = new Color(0.98f, 0.75f, 0.14f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(1.3f, 0.4f, -0.6f), quaternion.identity, new float3(0.8f)), paint = new Color(0.18f, 0.83f, 0.75f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(1.3f, 1.5f + Math.Sin(stage.turn * 2) * 0.4f, -0.6f), spin, new float3(1.4f, 0.2f, 1.4f)),
                                     paint = new Color(0.98f, 0.44f, 0.52f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(-0.2f, 0.25f, -2.2f), quaternion.identity, new float3(2.6f, 0.5f, 0.5f)), paint = new Color(0.5f, 0.5f, 0.54f) });
        stage.blocks.Add(new Block { transform = float4x4.TRS(new float3(0.4f, 1, 2.6f), quaternion.identity, new float3(0.5f, 2, 0.5f)), paint = new Color(0.5f, 0.5f, 0.54f) });

        // The first pass: a clear fills every image, and one draw writes all three
        var eye = new float3(0, 6.5f, -9.5f);
        stage.scene.Clear(Color.black);
        stage.scene.SetCamera(eye, quaternion.LookRotation(Math.Normalize(new float3(0, -1.6f, 0) - eye), new float3(0, 1, 0)), 45);
        stage.scene.Instanced(stage.cube, stage.faces, stage.blocks, TideShaders.Fill);

        // The lamp follows the pointer, and goes round by itself until there is one.
        // It's on the ray through its pixel, where that's as high over the floor as the slider says.
        var pointer = Screen.Flip(devices.pointer.position);
        if (Math.LengthSq(devices.pointer.delta) > 0 || devices.pointer.press.pressed) stage.moved = true;
        if (!stage.moved) stage.at = new float2(Screen.width * (0.5f + Math.Cos(stage.turn * 2) * 0.3f), Screen.height * (0.34f + Math.Sin(stage.turn * 2) * 0.14f));
        else if (pointer.y < Screen.height - 132) stage.at = pointer;
        var from = stage.scene.ScreenRayOrigin(stage.at);
        var along = stage.scene.ScreenRayDirection(stage.at);
        if (along.y < -0.01f) stage.lamp = from + along * ((stage.height - from.y) / along.y);

        // The second pass: the window gets the three images through the frag that lights
        Draw.Blit(stage.scene.color, Draw.window, TideShaders.Light);

        // The lamp, and the spot on the floor right under it
        Draw.SetScreen();
        var under = stage.scene.WorldToScreen(new float3(stage.lamp.x, 0, stage.lamp.z));
        Draw.Line(new float2(under.x, under.y), stage.at, 1, new Color(0.64f, 0.64f, 0.68f));
        Draw.Circle(stage.at, 7, new Color(0.086f, 0.086f, 0.094f));
        Draw.Circle(stage.at, 5, new Color(0.98f, 0.75f, 0.14f));

        string shown = "Lit, from all three images";
        if (stage.show == 1) shown = "The first image: paint";
        if (stage.show == 2) shown = "The second image: which way it faces";
        if (stage.show == 3) shown = "The third image: where it is";

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 124, Screen.width - 24, 112)))
        {
            GUILayout.Label(shown);
            GUILayout.Slider("Lamp height", ref stage.height, 0.3f, 3);
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Lit")) stage.show = 0;
                if (GUILayout.Button("Paint")) stage.show = 1;
                if (GUILayout.Button("Normals")) stage.show = 2;
                if (GUILayout.Button("Places")) stage.show = 3;
            }
        }
    }
}
