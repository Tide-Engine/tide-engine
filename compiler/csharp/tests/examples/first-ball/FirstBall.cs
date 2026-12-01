// docs/examples/first-ball.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Time = Tide.Time;

public struct Body : IComponent
{
    public float2 position;
    public float2 velocity;
    [Default(20f)] public float radius;
}

public struct Ball : IComponent { }

public struct Main : IScene { }

public static class FirstBall
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Body { velocity = new float2(160, 120) }, new Ball());
    }

    [System]
    static void Move(ref Body body, in Time time)
    {
        body.position += body.velocity * time.dt;
    }

    [System, With(typeof(Ball))]
    static void Bounce(ref Body body)
    {
        if (Math.Abs(body.position.x) > 160) body.velocity.x = -body.velocity.x;
        if (Math.Abs(body.position.y) > 160) body.velocity.y = -body.velocity.y;
    }

    [View, With(typeof(Ball))]
    static void DrawBalls(in Body body)
    {
        Draw.Circle(body.position, body.radius, Color.red);
    }
}
