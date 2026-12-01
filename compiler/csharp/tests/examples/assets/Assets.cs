// docs/examples/assets.tide, written in C#. Its sprite is docs/examples/art/sprite.png, found next to the lowered file.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using Time = Tide.Time;

[assembly: Settings(title = "A sprite from a file", maxPlayers = 1)]

public static class Art
{
    // The file is read as the game is built and packed with it: every machine has
    // the same pixels, so match code can read them too.
    [Asset("art/sprite.png")] public static readonly Grid2<Color> sprite;
}

public struct Bouncer : IComponent
{
    public float2 position;
    public float2 velocity;
}

public struct Arena : ISingleton
{
    [Default(5f, 4f)] public float2 half;
}

public struct Main : IScene { }

public static class Assets
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned)
    {
        Spawn(new Bouncer { position = new float2(-2, 1), velocity = new float2(3, 2) });
        Spawn(new Bouncer { position = new float2(2, -1), velocity = new float2(-2, 3) });
    }

    // The match reads the sprite like any grid: here its size, to bounce by its edges.
    [System]
    static void Move(ref Bouncer bouncer, in Arena arena, in Time time)
    {
        var extent = new float2(Art.sprite.size.x, Art.sprite.size.y) / 24 * 0.5f;
        bouncer.position += bouncer.velocity * time.dt;
        if (bouncer.position.x < -arena.half.x + extent.x || bouncer.position.x > arena.half.x - extent.x) bouncer.velocity.x = -bouncer.velocity.x;
        if (bouncer.position.y < -arena.half.y + extent.y || bouncer.position.y > arena.half.y - extent.y) bouncer.velocity.y = -bouncer.velocity.y;
    }

    [View]
    static void Background(in Arena arena)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0), arena.half.y * 2);
        Draw.WireRect(new float2(0), arena.half * 2, new Color(0.24f, 0.25f, 0.27f));
    }

    // A view draws it as a texture, point-sampled so its pixels stay crisp.
    [View]
    static void Sprites(in Bouncer bouncer)
    {
        var p = bouncer.position;
        var h = 0.5f;
        Draw.Mesh(new List<Vertex>
                  {
                      new Vertex { position = p + new float2(-h, h), uv = new float2(0, 0), color = Color.white },
                      new Vertex { position = p + new float2(h, h), uv = new float2(1, 0), color = Color.white },
                      new Vertex { position = p + new float2(h, -h), uv = new float2(1, 1), color = Color.white },
                      new Vertex { position = p + new float2(-h, -h), uv = new float2(0, 1), color = Color.white },
                  },
                  new List<int> { 0, 1, 2, 0, 2, 3 }, Art.sprite, Filter.Point);
    }
}
