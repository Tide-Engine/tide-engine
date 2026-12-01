// docs/examples/physics-2d.tide, written in C#. Box2D's types are its package's, which tide.txt gives tide-cs
// (`--tide`): `using Tide.Game.Box2D;` is Tide's `using Box2D;`.

using Tide;
using Tide.Game.Box2D;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Physics in 2D", maxPlayers = 1)]

public struct Crate : IComponent { }
public struct Ball : IComponent { public int ticks; }
public struct Tally : ISingleton { public int touches; }

public struct Main : IScene { }

[With(typeof(Crate))]
public struct CrateRow : IRow
{
    public Entity entity;
    public Body body;
}

public static class Physics2D
{
    [On, With(typeof(Main))]
    static void Build(Spawned spawned)
    {
        // Bodies that never move: the floor and two walls, a box on each.
        Spawn(new Body { type = BodyType.Static, position = new float2(0, -0.5f) }, new Box { size = new float2(11, 1) });
        Spawn(new Body { type = BodyType.Static, position = new float2(-4.8f, 6) }, new Box { size = new float2(1, 12) });
        Spawn(new Body { type = BodyType.Static, position = new float2(4.8f, 6) }, new Box { size = new float2(1, 12) });
        // Three stacks of crates. A body is dynamic unless it says otherwise.
        for (var i = 0; i < 12; i++)
            Spawn(new Body { position = new float2(-2.5f + 2.5f * (i / 4), 0.5f + i % 4) }, new Box(), new Crate());
    }

    // What a tap asks of the match.
    [Command]
    static void Drop(float2 at, [Sender] PlayerID sender)
    {
        Spawn(new Body { position = at }, new Circle { radius = 0.3f, bounce = 0.5f }, new Ball());
    }

    // Code moves a body by writing its component: the next step pushes it, once.
    [Command, With(typeof(Crate))]
    static void Kick(ref Body body, [Sender] PlayerID sender)
    {
        body.impulse = new float2(2, 7);
    }

    // A ball goes after ten seconds, and its body with it.
    [System]
    static void Expire(ref Ball ball, in Time time, Entity entity)
    {
        ball.ticks += 1;
        if (ball.ticks > 10 * time.tickRate) entity.Destroy();
    }

    // Sent to a body when it starts touching another.
    [On, With(typeof(Ball))]
    static void Count(Touched touched, ref Tally tally)
    {
        tally.touches += 1;
    }

    [View]
    static void Play(in Devices devices, Query<CrateRow> crates)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 4.5f), 5);
        if (!devices.pointer.press.down) return;
        // A tap on a crate kicks it, and a tap anywhere else drops a ball there.
        var at = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        var kicked = false;
        foreach (var crate in crates)
        {
            if (kicked || Math.Distance(at, crate.body.position) > 0.5f) continue;
            crate.entity.Kick();
            kicked = true;
        }
        if (!kicked) TideCommands.Drop(at);
    }

    // A view sees a body where the last step left it, blended between ticks.
    [View, Without(typeof(Crate))]
    static void Walls(in Body body, in Box box)
    {
        Draw.Rect(body.position, box.size, new Color(0.24f, 0.25f, 0.27f));
    }

    [View, With(typeof(Crate))]
    static void Crates(in Body body, in Box box)
    {
        Draw.RoundRect(body.position, box.size - new float2(0.06f), 0.1f, body.angle, new Color(0.98f, 0.75f, 0.14f));
    }

    // A ball has a spoke, from its middle to its edge, to show how it's turned.
    [View]
    static void Balls(in Body body, in Circle circle)
    {
        Draw.Circle(body.position, circle.radius, new Color(0.18f, 0.83f, 0.75f));
        var spoke = new float2(Math.Cos(body.angle), Math.Sin(body.angle)) * circle.radius;
        Draw.Line(body.position, body.position + spoke, 0.07f, new Color(0.086f, 0.086f, 0.094f));
    }

    [View]
    static void Hud(in Tally tally)
    {
        Draw.SetScreen();
        Draw.Text("Tap a crate to kick it, or anywhere else to drop a ball", new float2(16, 14), 13, Color.white);
        Draw.Text($"Balls touched something {tally.touches} times", new float2(16, 34), 13, new Color(0.64f, 0.64f, 0.68f));
    }
}
