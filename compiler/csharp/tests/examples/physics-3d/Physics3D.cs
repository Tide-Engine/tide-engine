// docs/examples/physics-3d.tide, written in C#. Box3D's types and functions are its package's, which tide.txt gives
// tide-cs (`--tide`): `using Tide.Game.Box3D;` is Tide's `using Box3D;`.

using Tide;
using Tide.Game.Box3D;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Screen = Tide.Screen;

[assembly: Settings(title = "Physics in 3D", maxPlayers = 1)]

public struct Crate : IComponent { }
public struct Ball : IComponent { }

public struct Main : IScene { }

public static class Physics3D
{
    [On, With(typeof(Main))]
    static void Build(Spawned spawned)
    {
        // A body that never moves: the floor, a box as wide as what's drawn.
        Spawn(new Body { type = BodyType.Static, position = new float3(0, -0.5f, 0) }, new Box { size = new float3(12, 1, 12) });
        // A wall of crates, five wide and four high. A body is dynamic unless it says otherwise.
        for (var i = 0; i < 20; i++)
            Spawn(new Body { position = new float3(-2.2f + 1.1f * (i % 5), 0.5f + i / 5, 0) }, new Box(), new Crate());
    }

    // What a tap asks of the match.
    [Command]
    static void Throw(float3 from, float3 towards, [Sender] PlayerID sender)
    {
        Spawn(new Body { position = from, velocity = towards * 30 }, new Sphere { radius = 0.35f, density = 2000 }, new Ball());
    }

    // What falls off the floor goes, and its body with it.
    [System]
    static void Fall(in Body body, Entity entity)
    {
        if (body.position.y < -10) entity.Destroy();
    }

    [View]
    static void Look(in Devices devices)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float3(0, 5, -10), quaternion.Euler(new float3(0.34f, 0, 0)), 50);
        Draw.Plane(new float3(0), new float2(12, 12), new Color(0.13f, 0.13f, 0.15f));
        if (!devices.pointer.press.down) return;
        // A tap throws a ball from the camera, through the pixel it's on.
        var screen = Screen.Flip(devices.pointer.position);
        TideCommands.Throw(Draw.ScreenRayOrigin(screen), Draw.ScreenRayDirection(screen));
    }

    // A view sees a body where the last step left it, blended between ticks. No
    // lighting is built in, so a crate is three boxes, each a little longer one
    // way: its faces come out in three shades.
    [View, With(typeof(Crate))]
    static void Crates(in Body body, in Box box)
    {
        Draw.Cube(body.position, box.size * new float3(0.98f, 1, 0.98f), body.rotation, new Color(0.98f, 0.75f, 0.14f));
        Draw.Cube(body.position, box.size * new float3(0.98f, 0.98f, 1), body.rotation, new Color(0.8f, 0.58f, 0.1f));
        Draw.Cube(body.position, box.size * new float3(1, 0.98f, 0.98f), body.rotation, new Color(0.6f, 0.42f, 0.07f));
    }

    [View]
    static void Balls(in Body body, in Sphere sphere)
    {
        Draw.Sphere(body.position, sphere.radius, new Color(0.18f, 0.83f, 0.75f));
    }

    [View]
    static void Hud()
    {
        Draw.SetScreen();
        Draw.Text("Tap to throw a ball", new float2(16, 14), 16, Color.white);
    }
}
