// docs/examples/local-state.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Random = Tide.Random;
using Screen = Tide.Screen;

[assembly: Settings(title = "Local state")]

[Local]
public struct Main : IScene { } // No match at all: everything here is this machine's own

public struct Spark : IComponent
{
    public float2 position;
    public float2 velocity;
    public float age;
}

[Local]
public struct Trail : ISingleton
{
    public Random random; // This machine's own numbers, for effects
    public float2 last;
    [Default(0.9f)] public float life;
    public int sparks;
}

public static class LocalState
{
    // Views change local state: this one spawns local entities.
    [View]
    static void Emit(in Devices devices, ref Trail trail)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        var at = Screen.Flip(devices.pointer.position);
        if (Math.Distance(at, trail.last) > 6)
        {
            var push = (at - trail.last) * 2 + trail.random.NextFloat2Direction() * 40;
            Local.Spawn(new Spark { position = at, velocity = push });
            trail.last = at;
        }
        trail.sparks = 0;
    }

    // Once for each local entity, every frame: `entity` is a LocalEntity.
    [View]
    static void Sparks([Local] ref Spark spark, ref Trail trail, LocalEntity entity)
    {
        var dt = Math.Min(Frame.dt, 0.05f); // A frame's length, never a tick's
        spark.age += dt;
        if (spark.age >= trail.life)
        {
            entity.Destroy();
            return;
        }
        spark.velocity.y += 260 * dt;
        spark.position += spark.velocity * dt;
        var left = 1 - spark.age / trail.life;
        Draw.Circle(spark.position, 2 + 6 * left, new Color(1, 0.55f + 0.4f * left, 0.25f, left));
        trail.sparks += 1;
    }

    [View]
    static void Hud(ref Trail trail)
    {
        Draw.Text($"{trail.sparks} local entities", new float2(16, 14), 18, Color.white);
        Draw.Text("Move the pointer, or drag a finger", new float2(16, 40), 13, new Color(0.64f, 0.64f, 0.68f));
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.Slider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Life", ref trail.life, 0.2f, 2);
    }
}
