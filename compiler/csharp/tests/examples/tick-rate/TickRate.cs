// docs/examples/tick-rate.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;
using static Tide.Match;

[assembly: Settings(title = "Tick rate", tickRate = 5, maxPlayers = 1)] // Five ticks a second

public struct Mover : IComponent
{
    public float angle;
    public float2 position;       // A view sees it blended between the last two ticks
    [Snap] public float2 stepped; // Kept out of blending: as the last tick left it
}

public struct Main : IScene { }

public static class TickRate
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned) =>
        Spawn(new Mover { position = new float2(1.3f, 0), stepped = new float2(1.3f, 0) });

    // The match only moves five times a second.
    [System]
    static void Orbit(ref Mover mover, in Time time)
    {
        mover.angle += time.dt * 1.6f;
        mover.position = new float2(Math.Cos(mover.angle), Math.Sin(mover.angle)) * 1.3f;
        mover.stepped = mover.position;
    }

    // Views run every frame, and draw the same match.
    [View]
    static void Show(in Mover mover, in Time time)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.1f), 2.2f);
        Draw.WireCircle(new float2(0), 1.3f, 0.02f, new Color(0.24f, 0.25f, 0.27f));
        Draw.Circle(mover.stepped, 0.2f, new Color(0.18f, 0.83f, 0.75f));
        Draw.Circle(mover.position, 0.14f, new Color(0.98f, 0.75f, 0.14f));

        Draw.SetScreen();
        Draw.Text($"tick {time.tick}, at {time.tickRate} ticks a second", new float2(16, 14), 18, Color.white);
        Draw.Text("float2 position: blended", new float2(16, Screen.height - 50), 14, new Color(0.98f, 0.75f, 0.14f));
        Draw.Text("[Snap] float2 stepped: as the tick left it", new float2(16, Screen.height - 30), 14, new Color(0.18f, 0.83f, 0.75f));
    }
}
