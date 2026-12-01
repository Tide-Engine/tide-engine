// docs/examples/commands.tide, written in C#. Its names' defaults are text, which needs C# 10's field initializers
// (csc.rsp): [Default] takes numbers only.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using Screen = Tide.Screen;

[assembly: Settings(title = "Commands", tickRate = 30, maxPlayers = 4)]

public struct Main : IScene { }

public struct Badge : IComponent
{
    public string name = "Player";
    public int seat;

    public Badge() { }
}

public struct Roster : ISingleton
{
    public Dictionary<PlayerID, Entity> badges;
    public int arrivals;
    public int refused;
}

public static partial class Commands
{
    [On]
    static void Arrive(PlayerJoined joined, ref Roster roster)
    {
        roster.badges[joined.player] = Spawn(new Badge { seat = roster.arrivals % 2 }, new Owner { player = joined.player });
        roster.arrivals += 1;
    }

    [On]
    static void Depart(PlayerLeft left, ref Roster roster)
    {
        roster.badges[left.player].Destroy();
        roster.badges.Remove(left.player);
    }

    // An action a player submits. A call passes what the player says, never who
    // they are: `sender` comes from the player's connection. The badge is the one
    // the command was called for, and being called for a badge isn't permission to
    // change it.
    [Command]
    static void Rename(string name, in Owner owner, ref Badge badge, ref Roster roster, [Sender] PlayerID sender)
    {
        if (sender != owner.player)
        {
            roster.refused += 1;
            return;
        }
        if (name.Length == 0 || name.Length > 12) return;
        badge.name = name;
    }
}

// What's typed stays on this machine until a command takes it to the match.
[Local]
public struct Draft : ISingleton
{
    public string name = "Ada";

    public Draft() { }
}

public static partial class Commands
{
    static float2 Seat(int seat)
    {
        return new float2(Screen.width * (0.27f + seat * 0.46f), 190);
    }

    [View]
    static void Backdrop(in Roster roster)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        GUI.SetTheme(new GUITheme { radius = 6 }); // For the views after this one too
        Draw.Text($"Commands the match refused: {roster.refused}", new float2(16, Screen.height - 30), 14, new Color(0.64f, 0.64f, 0.68f));
    }

    [View, WithOwnership]
    static void Mine(in Badge badge, ref Draft draft)
    {
        var at = Seat(badge.seat);
        Draw.RoundRect(at, new float2(150, 64), 12, new Color(0.36f, 0.26f, 0.04f));
        Draw.WireRoundRect(at, new float2(150, 64), 12, 2, Color.white);
        Draw.Text(badge.name, at, 20, Color.white, Anchor.MiddleCenter);
        Draw.Text("yours", at + new float2(0, 48), 13, new Color(0.64f, 0.64f, 0.68f), Anchor.MiddleCenter);
        GUI.TextField(new Rect(12, 12, Screen.width - 24, 32), "Name", ref draft.name);
        if (GUI.Button(new Rect(12, 52, Screen.width - 24, 32), "Rename my badge")) TideCommands.Rename(draft.name);
    }

    [View, WithoutOwnership]
    static void Theirs(in Badge badge)
    {
        var at = Seat(badge.seat);
        Draw.RoundRect(at, new float2(150, 64), 12, new Color(0.2f, 0.2f, 0.23f));
        Draw.Text(badge.name, at, 20, Color.white, Anchor.MiddleCenter);
        // Nothing stops a machine from calling this. The command's code refuses it.
        if (GUI.Button(new Rect(at.x - 75, at.y + 42, 150, 30), "Rename theirs")) TideCommands.Rename("Mine now");
    }
}
