// The newer spelling, in a project that turned on C# 12: field initializers with a constructor, and generic filters.

using Tide;
using UnityEngine;
using static Tide.Match;
using Time = Tide.Time;

public struct Body : IComponent
{
    [Position] public Vector2 position;
    public Vector2 velocity;
    public float radius = 20;

    public Body() { }
}

public struct Ball : IComponent { }

public struct Main : IScene { }

public static class Game
{
    [On, With<Main>]
    static void Setup(Spawned spawned) => Spawn(new Body { velocity = new Vector2(160, 120) }, new Ball());

    [System, With<Ball>]
    static void Move(ref Body body, in Time time) => body.position += body.velocity * time.dt;
}
