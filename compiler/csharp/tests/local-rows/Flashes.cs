// Local code writes a row's local fields through `foreach (ref var f in rows)`: Tide's `query (mut Fighter fighter)`.

using UnityEngine;

namespace Flashes
{
    using Tide;
    using static Tide.Match;

    public struct Fighter : IComponent
    {
        public float health;
        [Local] public float flash;
    }

    public struct FighterRow : IRow
    {
        public Entity entity;
        public Fighter fighter;
    }

    public struct Main : IScene { }

    public static class Game
    {
        [On, With(typeof(Main))]
        static void Setup(Spawned spawned) => Spawn(new Fighter { health = 3 });

        [View]
        static void Fade(Query<FighterRow> fighters)
        {
            foreach (ref var f in fighters)
                f.fighter.flash = Mathf.Max(0, f.fighter.flash - 0.1f);
        }
    }
}
