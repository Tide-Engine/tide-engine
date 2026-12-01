// docs/examples/stencil.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Stencil")]

[Local]
public struct Main : IScene { }

[Local]
public struct Lens : ISingleton
{
    [Default(188f, 170f)] public float2 at;
    [Default(70f)] public float radius;
    public bool outside; // Show what's behind everywhere but in the lens
    public float time;
}

public static class StencilExample
{
    // The wall: rows of bricks, each row half a brick along from the last.
    static void Wall()
    {
        Draw.Rect(new float2(Screen.width, Screen.height) * 0.5f, new float2(Screen.width, Screen.height), new Color(0.24f, 0.25f, 0.27f));
        for (var row = 0; row < 17; row++)
        {
            for (var column = -1; column < 8; column++)
            {
                var corner = new float2(column * 56 + (row % 2) * 28, row * 24);
                Draw.RoundRect(corner + new float2(28, 12), new float2(52, 20), 3, new Color(0.13f, 0.13f, 0.15f));
            }
        }
    }

    // What's behind it: pipes, and what flows through them.
    static void Pipes(float time)
    {
        Draw.Rect(new float2(Screen.width, Screen.height) * 0.5f, new float2(Screen.width, Screen.height), new Color(0.05f, 0.05f, 0.06f));
        for (var pipe = 0; pipe < 4; pipe++)
        {
            var y = 60 + pipe * 80;
            var color = pipe % 2 == 0 ? new Color(0.18f, 0.83f, 0.75f) : new Color(0.98f, 0.44f, 0.52f);
            Draw.Line(new float2(0, y), new float2(Screen.width, y), 18, new Color(0.24f, 0.25f, 0.27f));
            for (var drop = 0; drop < 6; drop++)
            {
                var along = Math.Frac(time * (0.12f + pipe * 0.03f) + drop / 6.0f);
                var x = pipe % 2 == 0 ? along * Screen.width : (1 - along) * Screen.width;
                Draw.Circle(new float2(x, y), 6, color);
            }
        }
    }

    [View]
    static void Show(ref Lens lens, in Devices devices)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        lens.time += Frame.dt;
        var pointer = Screen.Flip(devices.pointer.position);
        if (pointer.y < Screen.height - 64) lens.at = pointer;

        // Every pixel has a number, 0 after a clear. The lens stores 1 where it is.
        // It's drawn clear, so nothing of it shows: it's there for what it stores.
        using (Draw.Stencil(StencilTest.Always, 1, StencilOp.Replace))
        {
            Draw.Circle(lens.at, lens.radius, Color.clear);
        }
        // The wall is drawn where the number isn't the lens's...
        using (Draw.Stencil(lens.outside ? StencilTest.Equal : StencilTest.NotEqual, 1))
        {
            Wall();
        }
        // ...and the pipes where it is.
        using (Draw.Stencil(lens.outside ? StencilTest.NotEqual : StencilTest.Equal, 1))
        {
            Pipes(lens.time);
        }
        // With no test again: the lens's rim, over both.
        Draw.WireCircle(lens.at, lens.radius, 3, new Color(0.98f, 0.75f, 0.14f));

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 52, Screen.width - 24, 40)))
        {
            using (GUILayout.Horizontal())
            {
                GUILayout.Slider("Lens", ref lens.radius, 20, 140);
                GUILayout.Toggle("Outside", ref lens.outside);
            }
        }
    }
}
