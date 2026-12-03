// docs/examples/views.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Views and coordinates", maxPlayers = 1)]

public struct Dot : IComponent
{
    public float2 position;
    public Color color;
    [Local] public bool selected;
}

[Local]
public struct CameraSettings : ISingleton
{
    [Default(3f)] public float size;
}

public struct Main : IScene { }

public static class ViewsExample
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Dot { position = new float2(-1.5f, 0.6f), color = new Color(0.98f, 0.75f, 0.14f) });
        Spawn(new Dot { position = new float2(0, -0.6f), color = new Color(0.98f, 0.44f, 0.52f) });
        Spawn(new Dot { position = new float2(1.5f, 0.6f), color = new Color(0.18f, 0.83f, 0.75f) });
    }

    // The camera applies to every view that draws after this one.
    [View]
    static void Background(in CameraSettings camera)
    {
        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));
        Draw.SetCamera(new float2(0), camera.size);
        for (var i = -6; i <= 6; i++)
        {
            Draw.Line(new float2(i, -6), new float2(i, 6), new Color(0.15f, 0.15f, 0.17f));
            Draw.Line(new float2(-6, i), new float2(6, i), new Color(0.15f, 0.15f, 0.17f));
        }
        Draw.Line(new float2(-6, 0), new float2(6, 0), new Color(0.3f, 0.3f, 0.33f));
        Draw.Line(new float2(0, -6), new float2(0, 6), new Color(0.3f, 0.3f, 0.33f));
    }

    // Run once for each Dot. Only selected, a local field, can change here.
    [View]
    static void Dots(ref Dot dot, in Devices devices)
    {
        var pointer = devices.pointer;
        var screen = new float2(pointer.position.x, Screen.height - pointer.position.y);
        var world = Draw.ScreenToWorld(screen);
        var hovered = Math.Length(world - dot.position) < 0.4f;
        if (hovered && pointer.press.down) dot.selected = !dot.selected;
        Draw.Circle(dot.position, 0.32f, dot.color);
        if (hovered || dot.selected)
            Draw.WireCircle(dot.position, 0.43f, 0.035f, Color.white);
    }

    [View]
    static void Pointer(in Devices devices)
    {
        var pointer = devices.pointer;
        var screen = new float2(pointer.position.x, Screen.height - pointer.position.y);
        var world = Draw.ScreenToWorld(screen);
        Draw.Line(world - new float2(0.12f, 0), world + new float2(0.12f, 0), Color.white);
        Draw.Line(world - new float2(0, 0.12f), world + new float2(0, 0.12f), Color.white);
    }

    // Screen-space text keeps its pixel size when the camera zooms.
    [View]
    static void Controls(ref CameraSettings camera)
    {
        Draw.SetScreen();
        Draw.Text("Tap a circle to select it", new float2(16, 14), 18, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.Slider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Camera size", ref camera.size, 2.5f, 4.5f);
    }
}
