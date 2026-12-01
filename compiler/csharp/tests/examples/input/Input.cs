// docs/examples/input.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Math = Tide.Math;
using Time = Tide.Time;
using Screen = Tide.Screen;

[assembly: Settings(title = "Input", tickRate = 30, maxPlayers = 1)]

// A drag of the pointer, which a view turns into a stick for the input.
[Local]
public struct Stick : ISingleton
{
    public float2 start;
    public float2 drag;
    public bool up;
}

// What a player does in one tick. It's the only thing a machine sends the others.
public struct Pad : IInput
{
    [Clamp(-1, 1)] public float2 move;
    public bool jump;

    void Sample(in Devices devices, in Stick stick)
    {
        var keys = devices.keyboard;
        if (keys.d.pressed || keys.rightArrow.pressed) move.x += 1;
        if (keys.a.pressed || keys.leftArrow.pressed) move.x -= 1;
        move += devices.gamepad.leftStick + stick.drag;
        jump = keys.space.pressed || keys.w.pressed || keys.upArrow.pressed
            || devices.gamepad.buttonSouth.pressed || stick.up;
    }
}

public struct Hero : IComponent
{
    public float2 position;
    public float2 velocity;
    public float2 move; // What the views show of the input, which only the match reads
    public bool jump;
    public int jumps;
}

public struct Main : IScene { }

public static class InputExample
{
    // The hero is its player's, so it reads that player's input.
    [On]
    static void GiveHero(PlayerJoined joined)
    {
        Spawn(new Hero(), new Owner { player = joined.player });
    }

    [System]
    static void Walk(in Pad pad, ref Hero hero, in Time time)
    {
        hero.velocity.x = pad.move.x * 3;
        // The input says held. The match works out `down` against the tick before.
        if (pad.jump.Down() && hero.position.y <= 0)
        {
            hero.velocity.y = 6;
            hero.jumps += 1;
        }
        hero.velocity.y -= 16 * time.dt;
        hero.position += hero.velocity * time.dt;
        if (hero.position.y < 0)
        {
            hero.position.y = 0;
            hero.velocity.y = 0;
        }
        hero.position.x = Math.Clamp(hero.position.x, -1.7f, 1.7f);
        hero.move = pad.move;
        hero.jump = pad.jump;
    }

    [View]
    static void Drag(in Devices devices, ref Stick stick)
    {
        var pointer = devices.pointer;
        if (pointer.press.down) stick.start = pointer.position;
        var pull = pointer.press.pressed ? pointer.position - stick.start : new float2(0);
        stick.drag = new float2(Math.Clamp(pull.x / 50, -1, 1), 0);
        stick.up = pull.y > 40; // The devices count y up
    }

    [View]
    static void DrawHero(in Hero hero)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 1), 2.2f);
        Draw.Line(new float2(-2.2f, -0.3f), new float2(2.2f, -0.3f), 0.04f, new Color(0.24f, 0.25f, 0.27f));
        Draw.RoundRect(hero.position + new float2(0, 0.05f), new float2(0.5f, 0.7f), 0.16f, new Color(0.98f, 0.75f, 0.14f));
        Draw.Line(hero.position + new float2(0, 0.6f), hero.position + new float2(hero.move.x * 0.6f, 0.6f), 0.06f, new Color(0.18f, 0.83f, 0.75f));

        Draw.SetScreen();
        Draw.Text($"move.x = {hero.move.x:F1}   jump = {hero.jump}   jumps: {hero.jumps}", new float2(16, 14), 16, Color.white);
        Draw.Text("Click here, then A and D or the arrows, and space.\nOn a touchscreen, drag sideways, and up to jump.",
                  new float2(16, Screen.height - 46), 13, new Color(0.64f, 0.64f, 0.68f));
    }
}
