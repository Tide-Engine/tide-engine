// docs/examples/first-game.tide in C#, with Unity.Mathematics and Tide's Math so it lowers to the same game.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Time = Tide.Time;

public struct Body : IComponent
{
    [Position] public float2 position;
    public float2 velocity;
    [Default(20f)] public float radius;
}

public struct Ball : IComponent { }

public struct Controls : IInput
{
    public float2 move;

    void Sample(in Devices devices)
    {
        var keys = devices.keyboard;
        if (keys.d.pressed) move.x += 1;
        if (keys.a.pressed) move.x -= 1;
        if (keys.w.pressed) move.y += 1;
        if (keys.s.pressed) move.y -= 1;
    }
}

public struct Main : IScene { }

public static class FirstGame
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned) =>
        Spawn(new Body { velocity = new float2(160, 120) }, new Ball());

    [On]
    static void AddPlayer(PlayerJoined joined) =>
        Spawn(new Body { radius = 16 }, new Owner { player = joined.player });

    [System, With(typeof(Owner))]
    static void Steer(in Controls input, ref Body body) =>
        body.velocity = Math.Normalize(input.move) * 250;

    [System]
    static void Move(ref Body body, in Time time) =>
        body.position += body.velocity * time.dt;

    [System, With(typeof(Ball))]
    static void Bounce(ref Body body)
    {
        if (Math.Abs(body.position.x) > 160) body.velocity.x = -body.velocity.x;
        if (Math.Abs(body.position.y) > 160) body.velocity.y = -body.velocity.y;
    }

    [View, With(typeof(Ball))]
    static void DrawBalls(in Body body) =>
        Draw.Circle(body.position, body.radius, Color.red);

    [View]
    static void DrawPlayers(in Body body, in Owner owner, in Session session)
    {
        var color = owner.player == session.player ? Color.yellow : Color.gray;
        Draw.Circle(body.position, body.radius, color);
    }
}
