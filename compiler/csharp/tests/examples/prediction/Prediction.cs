// docs/examples/prediction.tide in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Predicted and confirmed", tickRate = 30, maxPlayers = 4)]

public struct Main : IScene { } // The match's own scene: one machine hosts it, the others join

public struct Body : IComponent
{
    [Position] public float2 position; // Drawn gliding to where a correction put it
    public Color color;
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
        steering = aim.moved; // Not before the pointer was ever on this window
    }
}

public static class PredictionExample
{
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

    // Each body walks to where its owner points, on every machine alike.
    [System]
    static void Follow(in Steer steer, ref Body body, in Time time)
    {
        if (!steer.steering) return;
        var way = steer.target - body.position;
        var step = 2.5f * time.dt;
        body.position += Math.Length(way) > step ? Math.Normalize(way) * step : way;
    }

    [View]
    static void Point(in Devices devices, ref Aim aim)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 0.3f), 2.4f);
        aim.world = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (Math.LengthSq(devices.pointer.delta) > 0) aim.moved = true;
    }

    // The ring: where the server has confirmed the body is. It trails what this
    // machine predicts by as far as the machine runs ahead of the server.
    [View]
    static void Confirmed([Verified] in Body body)
    {
        Draw.WireCircle(body.position, 0.34f, 0.035f, body.color);
    }

    // The disc: the world as this machine predicts it. Its own input applies at
    // once, and the other player's is guessed from the last one that arrived.
    [View]
    static void Predicted(in Body body)
    {
        Draw.Circle(body.position, 0.2f, body.color);
    }

    [View, WithOwnership]
    static void Mine(in Body body)
    {
        Draw.Text("you", body.position + new float2(0, 0.42f), 0.2f, Color.white, Anchor.LowerCenter);
    }

    [View]
    static void Hud(in Session session)
    {
        Draw.SetScreen();
        Draw.Text(session.server ? "This machine runs the server" : $"{session.ping} ms round trip to the server",
                  new float2(12, 10), 15, Color.white);
        Draw.Text("disc: predicted here   ring: confirmed", new float2(12, 30), 13, new Color(0.64f, 0.64f, 0.68f));
    }
}
