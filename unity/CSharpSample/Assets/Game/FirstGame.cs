// docs/examples/first-game.tide, written in C# the way a Unity developer would: compiler/csharp/tests/first-game's
// FirstGame.cs, with Tide's Time singleton written whole (Tide.Time), as UnityEngine has a Time too. Unity compiles
// it; com.tide.unity's analyzer lowers it to Tide (Library/Tide/csharp/CSharpSample.Game.tide), which tide builds.

using Tide;
using UnityEngine;
using static Tide.Match;

public struct Body : IComponent
{
    [Position] public Vector2 position;
    public Vector2 velocity;
    [Default(20f)] public float radius;
}

public struct Ball : IComponent { }

public struct Controls : IInput
{
    public Vector2 move;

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
        Spawn(new Body { velocity = new Vector2(160, 120) }, new Ball());

    [On]
    static void AddPlayer(PlayerJoined joined) =>
        Spawn(new Body { radius = 16 }, new Owner { player = joined.player });

    [System, With(typeof(Owner))]
    static void Steer(in Controls input, ref Body body) =>
        body.velocity = input.move.normalized * 250;

    [System]
    static void Move(ref Body body, in Tide.Time time) =>
        body.position += body.velocity * time.dt;

    [System, With(typeof(Ball))]
    static void Bounce(ref Body body)
    {
        if (Mathf.Abs(body.position.x) > 160) body.velocity.x = -body.velocity.x;
        if (Mathf.Abs(body.position.y) > 160) body.velocity.y = -body.velocity.y;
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
