// docs/examples/grids.tide in C#. A grid's default has no C# 9 spelling ([Default] takes numbers), so this one is
// written as a project on C# 12 would (csc.rsp): a field initializer with a constructor.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using Math = Tide.Math;
using Screen = Tide.Screen;
using Time = Tide.Time;

[assembly: Settings(title = "Grids", tickRate = 30, maxPlayers = 1)]

public static class Constants
{
    public const int SIZE = 40;
}

// A cell is an int here: how hot it is.
public struct Heat : ISingleton
{
    public Grid2<int> cells = new Grid2<int>(Constants.SIZE, Constants.SIZE);

    public Heat() { }
}

[Local]
public struct Brush : ISingleton
{
    public int2 cell;
    public bool down;
}

public struct Paint : IInput
{
    // A cell, not something a player does: what another machine guesses of it stays
    [Absolute, Clamp(0, 39)] public int x;
    [Absolute, Clamp(0, 39)] public int y;
    public bool down;

    void Sample(in Devices devices, in Brush brush)
    {
        x = brush.cell.x;
        y = brush.cell.y;
        down = brush.down;
    }
}

public struct Main : IScene { }

public static class GridsExample
{
    [System]
    static void Warm(in Paint paint, ref Heat heat, in Time time)
    {
        // An ember that circles by itself, and the player's brush.
        var ember = new float2(Math.Cos(time.t), Math.Sin(time.t)) * 12 + Constants.SIZE * 0.5f;
        heat.cells[(int2)ember] = 4000;
        if (!paint.down) return;
        // Writes past the grid's size do nothing, so the edges need no checks.
        for (var dx = -1; dx <= 1; dx++)
        {
            for (var dy = -1; dy <= 1; dy++) heat.cells[paint.x + dx, paint.y + dy] = 4000;
        }
    }

    // Every cell at once, on threads: each becomes the average of itself and the
    // four beside it, less a little. A step reads the grid as the loop found it,
    // and changes only its own cell.
    [System]
    static void Spread(ref Heat heat)
    {
        foreach (var at in heat.cells.Parallel())
        {
            var sum = heat.cells[at] * 4 + heat.cells[at + new int2(1, 0)] + heat.cells[at + new int2(-1, 0)]
                    + heat.cells[at + new int2(0, 1)] + heat.cells[at + new int2(0, -1)];
            heat.cells[at] = Math.Max(sum / 8 - 3, 0);
        }
    }

    [View]
    static void Show(in Devices devices, in Heat heat, ref Brush brush)
    {
        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));
        Draw.SetCamera(new float2(Constants.SIZE * 0.5f, Constants.SIZE * 0.5f + 2), Constants.SIZE * 0.58f); // A cell is one unit
        var pointer = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        brush.cell = (int2)Math.Floor(pointer);
        brush.down = devices.pointer.press.pressed && pointer.x >= 0 && pointer.x < Constants.SIZE && pointer.y >= 0 && pointer.y < Constants.SIZE;

        Draw.Rect(new float2(Constants.SIZE * 0.5f), new float2(Constants.SIZE), new Color(0.11f, 0.11f, 0.13f));
        foreach (var at in heat.cells)
        {
            float hot = heat.cells[at] / 4000.0f;
            if (hot > 0.004f) Draw.Rect((float2)at + 0.5f, new float2(1), new Color(Math.Sqrt(hot), hot * hot * 0.75f, 0.14f - hot * 0.1f));
        }
        Draw.SetScreen();
        Draw.Text("Drag to heat the cells", new float2(16, 14), 16, Color.white);
    }
}
