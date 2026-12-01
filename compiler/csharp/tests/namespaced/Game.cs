// The recommended shape of a game file: `using Tide;` inside the game's namespace, read before the file's own
// usings, so the names Tide and UnityEngine share (Time, Debug, Random, Screen...) are Tide's with no alias.

using UnityEngine;

namespace Balls
{
    using Tide;
    using static Tide.Match;

    public struct Body : IComponent
    {
        [Position] public Vector2 position;
        public Vector2 velocity;
    }

    public struct Main : IScene { }

    public static class Game
    {
        [On, With(typeof(Main))]
        static void Setup(Spawned spawned) => Spawn(new Body { velocity = new Vector2(1, 2) });

        [System]
        static void Move(ref Body body, in Time time)
        {
            body.position += body.velocity * time.dt;
            Debug.Log($"{body.position}");
            if (Random.Range(0, 2) == 0) body.velocity.x = -body.velocity.x;
        }

        [View]
        static void DrawBody(in Body body) => Draw.Circle(body.position, Screen.width / 100f, Color.red);
    }
}
