// More of the spelling reference: ordering phases, C functions, local entities, indexed loops, out and named
// arguments, Funcs, calls that take a block, an input with Sanitize, scene fields, and names across namespaces.

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using Tide;
using UnityEngine;
using static Tide.Match;
using Time = Tide.Time;

namespace Shared
{
    public enum Stages
    {
        Input,
        Physics,
        Late,
    }

    public struct Spark : IComponent
    {
        public Vector2 position;
        [Default(30)] public int framesLeft;
    }

    public static class Numbers
    {
        public static float Twice(float x) => x * 2;

        public static bool TryHalf(int value, out int half)
        {
            half = value / 2;
            return value % 2 == 0;
        }
    }
}

namespace Game
{
    using Shared;

    public struct Controls : IInput
    {
        [Clamp(-1, 1)] public Vector2 move;
        [Min(0), Max(3)] public int gear;
        public bool boost;

        void Sample(in Devices devices)
        {
            if (devices.keyboard.d.pressed) move.x += 1;
            if (devices.keyboard.space.pressed) boost = true;
        }

        void Sanitize()
        {
            if (gear == 0) boost = false;
        }
    }

    public struct Main : IScene
    {
        [Default(20)] public int size;
    }

    public struct Mover : IComponent
    {
        public Vector2 position;
        public Vector2 velocity;
        public List<int> trail;
    }

    public struct Wall : IComponent
    {
        public Vector2 position;
    }

    public struct WallRow : IRow
    {
        public Wall wall;
    }

    public static class Play
    {
        [DllImport("__Internal", EntryPoint = "stb_perlin_noise3")]
        static extern float Noise(float x, float y, float z, int xWrap, int yWrap, int zWrap);

        [On]
        static void SetupArena(Spawned spawned, in Main arena) =>
            Spawn(new Mover { velocity = new Vector2(arena.size, 0) }, new Owner());

        [System, Stage(Stages.Input)]
        static void Steer(in Controls input, ref Mover mover, Entity entity)
        {
            mover.velocity = input.move * Scale(by: 2, x: input.gear);
        }

        [System, Stage(Stages.Physics, 10)]
        static void Move(ref Mover mover, in Time time, Query<WallRow> walls)
        {
            mover.position += mover.velocity * time.dt;
            foreach (var w in walls.Indexed())
            {
                if (Vector2.Distance(w.wall.position, mover.position) > 1) continue;
                mover.velocity = -mover.velocity;
            }
            if (Numbers.TryHalf(mover.trail.Count, out var half)) mover.trail.Add(half);
            mover.position.y = Noise(mover.position.x, 0, 0, 0, 0, 0);
        }

        [System, After(nameof(Move))]
        static void Wrap(ref Mover mover)
        {
            mover.position = new Vector2(Mathf.Clamp(mover.position.x, -10, 10), Numbers.Twice(mover.position.y));
        }

        [View]
        static void Trail(Mover mover)
        {
            Func<float, float> wobble = x => Mathf.Clamp(x, -10, 10);
            Local.Spawn(new Spark { position = new Vector2(wobble(mover.position.x), mover.position.y) });
            Twice(3, () =>
            {
                Draw.Circle(mover.position, 0.1f, Color.cyan);
            });
        }

        [View]
        static void DrawSparks([Local] ref Spark spark, LocalEntity entity)
        {
            Draw.Circle(spark.position, 0.1f, Color.yellow);
            spark.framesLeft -= 1;
            if (spark.framesLeft <= 0) entity.Destroy();
        }

        static int Scale(int x, int by = 1) => x * by;

        static void Twice(int times, Action content)
        {
            for (var i = 0; i < Mathf.Min(times, 2); i++) content();
        }
    }
}
