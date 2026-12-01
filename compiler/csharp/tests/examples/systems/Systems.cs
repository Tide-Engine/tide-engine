// docs/examples/systems.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Time = Tide.Time;
using Screen = Tide.Screen;
using GUI = Tide.GUI;

[assembly: Settings(title = "System queries", tickRate = 30, maxPlayers = 1)]

public struct Body : IComponent
{
    public float2 position;
    [Default(1f)] public float speed;
}

public struct Moving : IComponent { }

public struct Frozen : IComponent { }

public struct Demo : ISingleton
{
    [Default(true)] public bool running;
}

public struct Main : IScene { }

public static class Systems
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        for (var i = 0; i < 3; i++)
        {
            Spawn(new Body { position = new float2(i * 1.2f - 1.2f, 1) }, new Moving());
            Spawn(new Body { position = new float2(i * 1.2f - 1.2f, 0) }, new Moving(), new Frozen());
            Spawn(new Body { position = new float2(i * 1.2f - 1.2f, -1) });
        }
    }

    // Only the first row matches both filters.
    [System, With(typeof(Moving)), Without(typeof(Frozen))]
    static void Move(ref Body body, in Time time, in Demo demo, Entity entity)
    {
        if (!demo.running) return;
        body.position.x += body.speed * time.dt;
        if (body.position.x > 2)
        {
            body.position.x -= 4;
            entity.Snap(); // Wrap immediately instead of interpolating across the lane.
        }
    }

    // The button calls a command instead of changing match state in a view.
    [Command]
    static void SetRunning(bool value, ref Demo demo, [Sender] PlayerID sender)
    {
        demo.running = value;
    }

    [View]
    static void Background()
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0), 3);
        for (var i = -1; i <= 1; i++)
            Draw.Line(new float2(-2.1f, i), new float2(2.1f, i), 0.025f, new Color(0.24f, 0.25f, 0.27f));
    }

    [View, With(typeof(Moving)), Without(typeof(Frozen))]
    static void Active(in Body body)
    {
        Draw.Circle(body.position, 0.19f, new Color(0.98f, 0.75f, 0.14f));
    }

    [View, With(typeof(Moving)), With(typeof(Frozen))]
    static void Blocked(in Body body)
    {
        Draw.Circle(body.position, 0.19f, new Color(0.98f, 0.44f, 0.52f));
    }

    [View, Without(typeof(Moving))]
    static void Excluded(in Body body)
    {
        Draw.Circle(body.position, 0.19f, new Color(0.64f, 0.64f, 0.68f));
    }

    [View]
    static void Labels(in Demo demo)
    {
        var first = Draw.WorldToScreen(new float2(0, 1));
        var second = Draw.WorldToScreen(new float2(0, 0));
        var third = Draw.WorldToScreen(new float2(0, -1));
        Draw.SetScreen();
        Draw.Text("Systems run every tick", new float2(16, 14), 18, Color.white);
        Draw.Text("with Moving, without Frozen", new float2(16, first.y - 34), 14, new Color(0.98f, 0.75f, 0.14f));
        Draw.Text("Moving + Frozen: excluded", new float2(16, second.y - 34), 14, new Color(0.98f, 0.44f, 0.52f));
        Draw.Text("No Moving: excluded", new float2(16, third.y - 34), 14, new Color(0.64f, 0.64f, 0.68f));
        GUI.SetTheme(new GUITheme { radius = 6 });
        if (GUI.Button(new Rect(16, Screen.height - 48, Screen.width - 32, 32), demo.running ? "Pause the match" : "Resume the match"))
            TideCommands.SetRunning(!demo.running);
    }
}
