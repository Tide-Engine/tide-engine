// docs/examples/pointer.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Pointer and touch")]

[Local]
public struct Main : IScene { } // Device inspection needs no match

[Local]
public struct Trace : ISingleton
{
    public int presses;
    public float flash;
    public float2 last;
    [Default("Move the pointer, then press")] public string edge;
}

public static class PointerExample
{
    [View]
    static void Inspect(in Devices devices, ref Trace trace)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        var quiet = new Color(0.64f, 0.64f, 0.68f);
        var amber = new Color(0.98f, 0.75f, 0.14f);
        var teal = new Color(0.18f, 0.83f, 0.75f);
        var pointer = devices.pointer;
        var at = Screen.Flip(pointer.position); // Devices count from the bottom left

        trace.flash = Math.Max(0, trace.flash - Frame.dt);
        if (pointer.press.down)
        {
            trace.presses += 1;
            trace.last = at;
            trace.flash = 0.7f;
            trace.edge = "down: the press began";
        }
        if (pointer.press.up) trace.edge = "up: the press ended";

        Draw.Text("Pointer and touch", new float2(16, 14), 20, Color.white);
        Draw.Text($"held: {pointer.press.pressed}    presses: {trace.presses}",
            new float2(16, 44), 14, amber);
        Draw.Text(trace.edge, new float2(16, 68), 13, quiet);

        // A touch never moves the mouse. Its outline stays at the mouse's position.
        Draw.WireCircle(Screen.Flip(devices.mouse.position), 9, 2, quiet);
        var held = 0;
        for (var i = 0; i < devices.touchscreen.touches.Length; i++)
        {
            var touch = devices.touchscreen.touches[i];
            var center = new float2(16 + (i + 0.5f) * (Screen.width - 32) / 10, Screen.height - 88);
            Draw.Circle(center, 10, touch.press.pressed ? teal : new Color(0.24f, 0.25f, 0.27f));
            Draw.Text($"{i}", center, 12, Color.white, Anchor.MiddleCenter);
            if (!touch.press.pressed) continue;

            held += 1;
            var finger = Screen.Flip(touch.position);
            Draw.Line(Screen.Flip(touch.startPosition), finger, 2, teal);
            Draw.Circle(finger, 12, new Color(teal.r, teal.g, teal.b, 0.3f));
            Draw.Text($"id {touch.id}", finger + new float2(16, 0), 13, teal);
        }

        Draw.WireCircle(at, pointer.press.pressed ? 20 : 15, 3, amber);
        if (trace.flash > 0)
            Draw.WireCircle(trace.last, 20 + (0.7f - trace.flash) * 60, 2,
                new Color(amber.r, amber.g, amber.b, trace.flash / 0.7f));

        Draw.Text($"{held} fingers held; slots 0 to 9", new float2(16, Screen.height - 62), 13, quiet);
        Draw.Text("Amber: pointer   Teal: touch   Gray: mouse\nTap here first, then try dragging several fingers.",
            new float2(16, Screen.height - 40), 12, quiet);
    }
}
