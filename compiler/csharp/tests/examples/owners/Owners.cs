// docs/examples/owners.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Owners", tickRate = 30, maxPlayers = 4)]

public struct Main : IScene { }

public struct Body : IComponent
{
    [Position] public float2 position; // Drawn gliding to where a correction put it
    public Color color;
    [Default(2.5f)] public float speed;
}

public struct Roster : ISingleton
{
    public Dictionary<PlayerID, Entity> bodies;
    public int arrivals;
}

// Where this machine's pointer is in the arena, which its input sends.
[Local]
public struct Aim : ISingleton
{
    public float2 world;
    public bool moved;
}

public struct Steer : IInput
{
    // A place, not something a player does: what another machine guesses of it stays
    [Absolute, Clamp(-3, 3)] public float2 target;
    [Absolute] public bool steering;

    void Sample(in Devices devices, in Aim aim)
    {
        target = aim.world;
        steering = aim.moved;
    }
}

public static class Owners
{
    // A body nobody owns. It reads the server's input: the machine hosting the match.
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Body { position = new float2(0, 1.4f), color = new Color(0.64f, 0.64f, 0.68f), speed = 0.8f });
    }

    // Owner ties an entity to a player, so it reads that player's input.
    [On]
    static void Arrive(PlayerJoined joined, ref Roster roster)
    {
        var first = roster.arrivals % 2 == 0;
        roster.arrivals += 1;
        roster.bodies[joined.player] = Spawn(
            new Body { position = new float2(first ? -1 : 1, 0), color = first ? new Color(0.98f, 0.75f, 0.14f) : new Color(0.18f, 0.83f, 0.75f) },
            new Owner { player = joined.player });
    }

    [On]
    static void Depart(PlayerLeft left, ref Roster roster)
    {
        roster.bodies[left.player].Destroy();
        roster.bodies.Remove(left.player);
    }

    // One system for every body. `steer` is the input of whoever owns the one it runs for.
    [System]
    static void Follow(in Steer steer, ref Body body, in Time time)
    {
        if (!steer.steering) return;
        var way = steer.target - body.position;
        var step = body.speed * time.dt;
        body.position += Math.Length(way) > step ? Math.Normalize(way) * step : way;
    }

    // Owner is a component like any other: writing it hands control over.
    [Command]
    static void Trade(ref Roster roster, [Sender] PlayerID sender)
    {
        PlayerID other = sender;
        foreach (var seat in roster.bodies)
        {
            if (seat.Key != sender) other = seat.Key;
        }
        if (other == sender) return; // Nobody to trade with
        var mine = roster.bodies[sender];
        var theirs = roster.bodies[other];
        mine.Add(new Owner { player = other });
        theirs.Add(new Owner { player = sender });
        roster.bodies[sender] = theirs;
        roster.bodies[other] = mine;
    }

    [View]
    static void Point(in Devices devices, ref Aim aim)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 0.2f), 2.4f);
        aim.world = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (Math.LengthSq(devices.pointer.delta) > 0) aim.moved = true;
        GUI.SetTheme(new GUITheme { radius = 6 });
        if (GUI.Button(new Rect(12, Screen.height - 44, Screen.width - 24, 32), "Trade bodies")) TideCommands.Trade();
    }

    // Every body this machine's player doesn't own: the other player's, and nobody's.
    [View, WithoutOwnership]
    static void Others(in Body body)
    {
        Draw.Circle(body.position, 0.2f, body.color);
    }

    [View, Without(typeof(Owner))]
    static void Unowned(in Body body)
    {
        Draw.Text("no Owner", body.position + new float2(0, 0.3f), 0.17f, new Color(0.64f, 0.64f, 0.68f), Anchor.LowerCenter);
    }

    [View, WithOwnership]
    static void Mine(in Body body)
    {
        Draw.Circle(body.position, 0.2f, body.color);
        Draw.WireCircle(body.position, 0.32f, 0.04f, Color.white);
        Draw.Text("yours", body.position + new float2(0, 0.4f), 0.2f, Color.white, Anchor.LowerCenter);
    }
}
