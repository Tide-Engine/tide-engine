// docs/examples/entities.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Entities", tickRate = 30, maxPlayers = 1)]

public struct Ball : IComponent
{
    public float2 position;
    [Default(0.3f)] public float radius;
}

public struct Health : IComponent
{
    [Default(100)] public int value;
}

public struct Poisoned : IComponent { } // No fields: it only marks an entity

public struct Main : IScene { }

// This machine's side: what the pointer is on, and the counts to show.
[Local]
public struct Pointing : ISingleton
{
    public float2 world;
    public bool down;
    public bool onBall;
    public int balls;
    public int poisoned;
}

public static class Entities
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Ball { position = new float2(-1.2f, 0.4f) }, new Health());
        Spawn(new Ball { position = new float2(0, -0.3f) }, new Health(), new Poisoned());
        Spawn(new Ball { position = new float2(1.2f, 0.5f) }, new Health());
    }

    // What a tap asks of the match. Views can't change it themselves.
    [Command]
    static void Drop(float2 at, [Sender] PlayerID sender)
    {
        Spawn(new Ball { position = at }, new Health { value = 40 });
    }

    // `entity` is the entity the command was called for. Add and Remove wait for the
    // end of the tick, and so does Destroy.
    [Command, With(typeof(Ball))]
    static void Poison([Sender] PlayerID sender, Entity entity) => entity.Add(new Poisoned());

    [Command, With(typeof(Ball))]
    static void Cure([Sender] PlayerID sender, Entity entity) => entity.Remove<Poisoned>();

    [System, With(typeof(Poisoned))]
    static void Sicken(ref Health health, Entity entity)
    {
        health.value -= 1;
        if (health.value <= 0) entity.Destroy();
    }

    [System, Without(typeof(Poisoned))]
    static void Recover(ref Health health)
    {
        health.value = Math.Min(health.value + 1, 100);
    }

    [View]
    static void Begin(in Devices devices, ref Pointing pointing)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0), 2.2f);
        pointing.world = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        pointing.down = devices.pointer.press.down;
        pointing.onBall = false;
        pointing.balls = 0;
        pointing.poisoned = 0;
    }

    [View, Without(typeof(Poisoned))]
    static void Healthy(in Ball ball, in Health health, ref Pointing pointing)
    {
        var size = ball.radius * (0.4f + health.value * 0.006f);
        Draw.Circle(ball.position, size, new Color(0.98f, 0.75f, 0.14f));
        pointing.balls += 1;
        if (Math.Distance(pointing.world, ball.position) > ball.radius) return;
        pointing.onBall = true;
        if (pointing.down) TideCommands.Poison();
    }

    [View, With(typeof(Poisoned))]
    static void Sick(in Ball ball, in Health health, ref Pointing pointing)
    {
        var size = ball.radius * (0.4f + health.value * 0.006f);
        Draw.Circle(ball.position, size, new Color(0.18f, 0.83f, 0.75f));
        Draw.WireCircle(ball.position, ball.radius, 0.03f, new Color(0.18f, 0.83f, 0.75f));
        pointing.balls += 1;
        pointing.poisoned += 1;
        if (Math.Distance(pointing.world, ball.position) > ball.radius) return;
        pointing.onBall = true;
        if (pointing.down) TideCommands.Cure();
    }

    [View]
    static void Ground(in Pointing pointing)
    {
        if (pointing.down && !pointing.onBall) TideCommands.Drop(pointing.world);
        Draw.SetScreen();
        Draw.Text($"{pointing.balls} entities, {pointing.poisoned} with Poisoned", new float2(16, 14), 18, Color.white);
        Draw.Text("Tap a ball to poison or cure it. Tap the ground to spawn one.",
                  new float2(16, Screen.height - 30), 13, new Color(0.64f, 0.64f, 0.68f));
    }
}
