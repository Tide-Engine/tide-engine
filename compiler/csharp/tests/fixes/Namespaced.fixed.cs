using UnityEngine;

namespace Balls
{
    using Tide;

    public struct Body : IComponent
    {
        public Vector2 position;
    }

    public static class Game
    {
        [System]
        static void Move(ref Body body, in Time time) => body.position.x += time.dt;
    }
}
