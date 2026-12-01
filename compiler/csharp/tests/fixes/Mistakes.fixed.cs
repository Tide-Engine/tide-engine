using System.Collections.Generic;
using Tide;
using UnityEngine;
using Time = Tide.Time;

public struct Body : IComponent
{
    public Vector2 position;
    public float speed;
}

public struct Bag : IComponent
{
    public List<int> items;
    public List<int> spare;
}

public static class Game
{
    [System]
    static void Move(ref Body body, in Time time) => body.position.x += time.dt;

    [System]
    static void Share(ref Bag bag) => bag.spare = new List<int>(bag.items);

    [Command]
    static void Rename(string name, ref Body body, [Sender] PlayerID sender) { }
}

public struct Wheel : IComponent
{
    public float turn;
}

// Sparks a local entity carries
public struct Spark : IComponent
{
    public int count;
}
