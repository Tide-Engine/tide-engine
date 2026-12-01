// docs/examples/scenes.tide in C#. A list's default has no C# 9 spelling ([Default] takes numbers), so this one is
// written as a project on C# 12 would (csc.rsp): a field initializer with a constructor.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Time = Tide.Time;

[assembly: Settings(title = "Scenes", tickRate = 30, maxPlayers = 1)]

public struct Main : IScene { }

// A scene's fields are its state. Each loaded Room is an entity with a Room.
public struct Room : IScene
{
    public int slot;
}

public struct Ball : IComponent
{
    public float2 position;
    public float2 velocity;
    public int slot;
}

public struct Slots : ISingleton
{
    public List<Entity> rooms = new List<Entity> { default, default, default };

    public Slots() { }
}

[Local]
public struct Count : ISingleton
{
    public int balls;
}

public static class ScenesExample
{
    static float2 Center(int slot)
    {
        return new float2((slot - 1) * 1.3f, 0);
    }

    [Command]
    static void Toggle(int slot, ref Slots slots, [Sender] PlayerID sender)
    {
        if (slot < 0 || slot > 2) return;
        if (slots.rooms[slot] == default)
            slots.rooms[slot] = Scene.Load(new Room { slot = slot });
        else
        {
            // Unloading destroys the room and every entity spawned into it.
            Scene.Unload(slots.rooms[slot]);
            slots.rooms[slot] = default;
        }
    }

    // Sets each room up as it loads. These spawns join that room.
    [On]
    static void Furnish(Spawned spawned, in Room room)
    {
        for (var i = 0; i < 4; i++)
        {
            Spawn(new Ball { position = Center(room.slot), slot = room.slot,
                             velocity = new float2(Math.Cos(i * 1.9f + room.slot), Math.Sin(i * 1.9f + room.slot)) * 0.9f });
        }
    }

    [System]
    static void Bounce(ref Ball ball, in Time time)
    {
        ball.position += ball.velocity * time.dt;
        var offset = ball.position - Center(ball.slot);
        if (Math.Abs(offset.x) > 0.4f) ball.velocity.x = -Math.Sign(offset.x) * Math.Abs(ball.velocity.x);
        if (Math.Abs(offset.y) > 1) ball.velocity.y = -Math.Sign(offset.y) * Math.Abs(ball.velocity.y);
    }

    [View]
    static void Buttons(in Slots slots, ref Count count)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 0.2f), 2.2f);
        count.balls = 0;
        GUI.SetTheme(new GUITheme { radius = 6 });
        for (var slot = 0; slot < 3; slot++)
        {
            var loaded = slots.rooms[slot] != default;
            Draw.WireRoundRect(Center(slot), new float2(1.1f, 2.3f), 0.1f, 0.03f, loaded ? new Color(0.98f, 0.75f, 0.14f) : new Color(0.24f, 0.25f, 0.27f));
            var corner = Draw.WorldToScreen(Center(slot) + new float2(-0.55f, -1.3f));
            var width = Draw.WorldToScreen(Center(slot) + new float2(0.55f, 0)).x - corner.x;
            if (GUI.Button(new Rect(corner.x, corner.y, width, 32), loaded ? "Unload" : "Load")) TideCommands.Toggle(slot);
        }
    }

    [View]
    static void Balls(in Ball ball, ref Count count)
    {
        Draw.Circle(ball.position, 0.1f, new Color(0.18f, 0.83f, 0.75f));
        count.balls += 1;
    }

    [View]
    static void Total(in Count count)
    {
        Draw.SetScreen();
        Draw.Text($"{count.balls} balls, in the rooms that are loaded", new float2(16, 14), 16, Color.white);
    }
}
