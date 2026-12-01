using System.Collections.Generic;
using Tide;
using UnityEngine;

public struct Body : IComponent
{
    public Vector2 position;
    float speed;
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
    static void Share(ref Bag bag) => bag.spare = bag.items;

    [Command]
    static void Rename(string name, ref Body body) { }
}

public class Wheel : IComponent
{
    public float turn;
}

// Sparks a local entity carries
[Local]
public struct Spark : IComponent
{
    public int count;
}
