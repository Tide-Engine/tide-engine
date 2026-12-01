// docs/examples/rooms.tide, written in C# the way a Unity developer would.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Rooms", tickRate = 30, maxPlayers = 4)]

[Local]
public struct Main : IScene { } // The program starts in its menu, in no match

public struct Arena : IScene { }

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

[Local]
public struct Menu : ISingleton
{
    public string code;
    [Default("Not in a match")] public string message;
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

public static class Rooms
{
    // The match, the same on every machine in it: a body for each player.
    [On]
    static void Arrive(PlayerJoined joined, ref Roster roster)
    {
        var seat = roster.arrivals % 4;
        roster.arrivals += 1;
        var color = seat == 0 ? new Color(0.98f, 0.75f, 0.14f) : seat == 1 ? new Color(0.18f, 0.83f, 0.75f) : seat == 2 ? new Color(0.98f, 0.44f, 0.52f) : new Color(0.47f, 0.72f, 1);
        roster.bodies[joined.player] = Spawn(new Body { position = new float2(seat - 1.5f, 0), color = color }, new Owner { player = joined.player });
    }

    [On]
    static void Depart(PlayerLeft left, ref Roster roster)
    {
        roster.bodies[left.player].Destroy();
        roster.bodies.Remove(left.player);
    }

    [System]
    static void Follow(in Steer steer, ref Body body, in Time time)
    {
        if (steer.steering) body.position += (steer.target - body.position) * Math.Min(1, 6 * time.dt);
    }

    // This machine's side of it: which match it's in is local code's to say.
    [View]
    static void Lobby(in Session session, ref Menu menu)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(8, 8, Screen.width - 16, session.state == SessionState.Offline ? 118 : 86)))
        {
            if (session.state == SessionState.Offline)
            {
                GUILayout.Label(menu.message);
                if (GUILayout.Button("Start a match")) Session.Start(new Arena());
                using (GUILayout.Horizontal())
                {
                    GUILayout.TextField("Code", ref menu.code, out var entered);
                    if ((GUILayout.Button("Join") || entered) && menu.code != "") Session.Join(menu.code);
                }
            }
            else if (session.state == SessionState.Connecting)
            {
                GUILayout.Label($"Joining room {menu.code}...");
                if (GUILayout.Button("Cancel")) Session.Leave();
            }
            else if (session.server)
            {
                GUILayout.Label(session.open ? $"Open, in room {session.room}" : "Closed: nobody else can join");
                using (GUILayout.Horizontal())
                {
                    if (session.open)
                    {
                        if (GUILayout.Button("Close")) Session.Close();
                        if (GUILayout.Button("Copy code")) Clipboard.Copy(session.room);
                    }
                    else if (GUILayout.Button("Open")) Session.Open();
                    if (GUILayout.Button("Kick all")) Session.KickAll("The host cleared the room");
                    if (GUILayout.Button("End")) Session.End();
                }
            }
            else
            {
                GUILayout.Label($"In room {session.room}, {session.ping} ms from its host");
                if (GUILayout.Button("Leave")) Session.Leave();
            }
        }
    }

    [On, Local]
    static void Say(Disconnected gone, ref Menu menu)
    {
        menu.message = gone.reason == DisconnectReason.Kicked ? $"Kicked: {gone.message}" : $"Out of the match: {gone.reason}";
    }

    [View]
    static void Point(in Devices devices, ref Aim aim)
    {
        Draw.SetCamera(new float2(0, 0.6f), 2.4f);
        aim.world = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        if (Math.LengthSq(devices.pointer.delta) > 0) aim.moved = true;
    }

    [View, WithoutOwnership]
    static void Others(in Body body)
    {
        Draw.Circle(body.position, 0.22f, body.color);
    }

    [View, WithOwnership]
    static void Mine(in Body body)
    {
        Draw.Circle(body.position, 0.22f, body.color);
        Draw.WireCircle(body.position, 0.32f, 0.04f, Color.white);
        Draw.Text("you", body.position + new float2(0, 0.4f), 0.22f, Color.white, Anchor.LowerCenter);
    }
}
