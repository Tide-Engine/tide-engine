// docs/examples/tasks.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Font = Tide.Font;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Tasks", tickRate = 30, maxPlayers = 1)]

public struct Runner : IComponent
{
    public float angle;
    [Default(1f)] public float speed;
}

public struct Round : ISingleton
{
    public int count;     // 3, 2, 1 while it counts down
    public bool running;
    public bool busy;
}

public struct RoundStarted : IEvent { }
public struct Boost : IEvent { }

public struct Main : IScene { }

public static class TasksExample
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        for (var i = 0; i < 3; i++) Spawn(new Runner { angle = i * 2.1f });
    }

    [Command]
    static void StartRound(ref Round round, [Sender] PlayerID sender)
    {
        if (round.busy) return;
        round.busy = true;
        Send(new RoundStarted { });
    }

    // One task for the whole round: it waits, and goes on where it stopped.
    [On]
    static async TideTask Countdown(RoundStarted started, ref Round round)
    {
        for (var i = 3; i > 0; i--)
        {
            round.count = i;
            await Wait.Seconds(1);
        }
        round.count = 0;
        round.running = true;
        await Wait.Seconds(5);
        round.running = false;
        round.busy = false;
    }

    [Command, With(typeof(Runner))]
    static void Dash([Sender] PlayerID sender, Entity entity)
    {
        entity.Send(new Boost { });
    }

    // A task for each runner that dashes. It gets the runner again after the
    // wait, as it is then, and ends by itself if the runner is gone.
    [On]
    static async TideTask Sprint(Boost boost, ref Runner runner)
    {
        runner.speed = 4;
        await Wait.Seconds(0.6f);
        runner.speed = 1;
    }

    [System]
    static void Run(ref Runner runner, in Round round, in Time time)
    {
        if (round.running) runner.angle += runner.speed * time.dt;
    }

    [View]
    static void Track(in Round round)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.2f), 2.3f);
        Draw.WireCircle(new float2(0), 1.5f, 0.03f, new Color(0.24f, 0.25f, 0.27f));
        var word = round.count > 0 ? $"{round.count}" : round.running ? "GO" : "";
        Draw.Text(word, new float2(0), 0.9f, Color.white, Anchor.MiddleCenter, Font.Bold);
    }

    [View]
    static void Runners(in Runner runner, in Round round, in Devices devices)
    {
        var at = new float2(Math.Cos(runner.angle), Math.Sin(runner.angle)) * 1.5f;
        Draw.Circle(at, 0.16f, runner.speed > 1 ? Color.white : new Color(0.98f, 0.75f, 0.14f));
        var pointer = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (round.running && devices.pointer.press.down && Math.Distance(pointer, at) < 0.4f) TideCommands.Dash();
    }

    [View]
    static void Controls(in Round round)
    {
        Draw.SetScreen();
        Draw.Text(round.running ? "Tap a runner to make it dash" : "A round is a task that waits",
                  new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUI.Disabled(round.busy))
        {
            if (GUI.Button(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Start the round")) TideCommands.StartRound();
        }
    }
}
