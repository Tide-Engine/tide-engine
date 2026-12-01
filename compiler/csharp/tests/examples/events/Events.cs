// docs/examples/events.tide, written in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Time = Tide.Time;
using Screen = Tide.Screen;

[assembly: Settings(title = "Events", tickRate = 30, maxPlayers = 1)]

public struct Ball : IComponent
{
    public float2 position;
    public float2 velocity;
    [Default(3)] public int health;
    [Local] public float flash; // This machine's: how long a hit still shows
}

public struct Hit : IEvent { public int damage; }    // Sent to a ball
public struct Bounced : IEvent { public float2 at; } // Sent to the world, only for what's shown

public struct Main : IScene { }

// Local handlers show what happened, on each machine, and never change the match.
public struct Spark
{
    public float2 position;
    public float2 velocity;
    public float age;
}

[Local]
public struct Fx : ISingleton { public List<Spark> sparks; }

public static class Events
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Ball { position = new float2(-1, 0.5f), velocity = new float2(1.6f, 1.1f) });
        Spawn(new Ball { position = new float2(0.8f, -0.4f), velocity = new float2(-1.2f, 1.5f) });
        Spawn(new Ball { position = new float2(0, 1), velocity = new float2(0.9f, -1.7f) });
    }

    [System]
    static void Fly(ref Ball ball, in Time time)
    {
        ball.position += ball.velocity * time.dt;
        if (Math.Abs(ball.position.x) > 1.5f)
        {
            ball.position.x = Math.Sign(ball.position.x) * 1.5f;
            ball.velocity.x = -ball.velocity.x;
            Send(new Bounced { at = ball.position });
        }
        if (Math.Abs(ball.position.y) > 1.5f)
        {
            ball.position.y = Math.Sign(ball.position.y) * 1.5f;
            ball.velocity.y = -ball.velocity.y;
            Send(new Bounced { at = ball.position });
        }
    }

    // A tap pokes a ball, and the match answers with an event sent to it.
    [Command, With(typeof(Ball))]
    static void Poke([Sender] PlayerID sender, Entity entity)
    {
        entity.Send(new Hit { damage = 1 });
    }

    // The match's handler changes the match, at the end of the tick...
    [On]
    static void TakeHit(Hit hit, ref Ball ball, Entity entity)
    {
        ball.health -= hit.damage;
        if (ball.health <= 0) entity.Destroy();
    }

    // ...and another ball takes the place of one that's gone.
    [On]
    static void Replace(Destroyed destroyed, in Ball ball)
    {
        Spawn(new Ball { velocity = new float2(-ball.velocity.y, ball.velocity.x) });
    }

    [On, Local]
    static void ShowHit(Hit hit, ref Ball ball)
    {
        ball.flash = 0.25f; // A local field of the ball that was hit
    }

    [On, Local]
    static void ShowBounce(Bounced bounced, ref Fx fx)
    {
        for (var i = 0; i < 6; i++)
            fx.sparks.Add(new Spark { position = bounced.at, velocity = new float2(Math.Cos(i * 1.05f), Math.Sin(i * 1.05f)) });
    }

    // The ball as it was when it went, though it's gone by the frame.
    [On, Local]
    static void Burst(Destroyed destroyed, in Ball ball, ref Fx fx)
    {
        for (var i = 0; i < 24; i++)
            fx.sparks.Add(new Spark { position = ball.position, velocity = new float2(Math.Cos(i * 0.26f), Math.Sin(i * 0.26f)) * (1 + i % 3) });
    }

    [View]
    static void Arena()
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 0.15f), 2.3f);
        Draw.WireRect(new float2(0), new float2(3.8f, 3.8f), 0.03f, new Color(0.24f, 0.25f, 0.27f));
    }

    [View]
    static void Balls(ref Ball ball, in Devices devices, Entity entity)
    {
        ball.flash = Math.Max(0, ball.flash - Frame.dt);
        var pointer = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (devices.pointer.press.down && Math.Distance(pointer, ball.position) < 0.45f) entity.Poke();
        Draw.Circle(ball.position, 0.14f + ball.health * 0.07f, ball.flash > 0 ? Color.white : new Color(0.98f, 0.75f, 0.14f));
    }

    [View]
    static void Sparks(ref Fx fx)
    {
        var i = 0;
        while (i < fx.sparks.Count)
        {
            var spark = fx.sparks[i];
            spark.age += Frame.dt;
            if (spark.age >= 0.5f)
            {
                fx.sparks.RemoveAt(i);
                continue;
            }
            spark.position += spark.velocity * Frame.dt;
            fx.sparks[i] = spark;
            Draw.Circle(spark.position, 0.04f, new Color(1, 0.9f, 0.5f, 1 - spark.age * 2));
            i++;
        }
        Draw.SetScreen();
        Draw.Text("Tap a ball three times", new float2(16, 14), 18, Color.white);
    }
}
