// Most of the spelling reference in one small game: namespaces, enums, constants, events and handlers (local and
// verified), queries as row structs, the World and Edit, ordering, lists, maps and sets with their borrows, results,
// T?, struct methods, properties and operators, generics, casts, switch, interpolation, parallel loops and Unity's math.

using System;
using System.Collections.Generic;
using Tide;
using UnityEngine;
using static Tide.Match;
using static Tide.Results;
using Time = Tide.Time;
using Debug = UnityEngine.Debug;

[assembly: Settings(title = "Arena", tickRate = 30)]

namespace Arena
{
    public enum Phase
    {
        Warmup,
        Playing = 5,
        Over,
    }

    public enum ParseError
    {
        Empty,
        NotANumber,
    }

    public static class Rules
    {
        public const int MaxHealth = 100;
        public const float Regen = MaxHealth / 20.0f;
    }

    public struct Money
    {
        public int cents;

        public static Money operator +(Money a, Money b) => new Money { cents = a.cents + b.cents };
        public static bool operator ==(Money a, Money b) => a.cents == b.cents;
        public static bool operator !=(Money a, Money b) => !(a == b);

        public override bool Equals(object other) => false;
        public override int GetHashCode() => cents;
    }

    public struct Health : IComponent
    {
        [Default(100f)] public float value;
        public int hits;

        public bool IsDead() => value <= 0;

        public void Hurt(float amount)
        {
            value -= amount;
            if (IsDead()) value = 0;
        }

        public float Half
        {
            get => value / 2;
        }
    }

    public struct Body : IComponent
    {
        [Position] public Vector2 position;
        public Vector2 velocity;
        [Local] public float flash;
        [Local] public Mesh badge; // Unity's own, which a script or the Inspector gives
    }

    public struct Fighter : IComponent
    {
        public Entity target;
        public List<int> picks;
    }

    public struct Board : ISingleton
    {
        public Phase phase;
        public int points;
        public int mistakes;
        public string typed;
        public Dictionary<int, int> scores;
        public HashSet<int> seen;
        public Money purse;
        public int? last;
    }

    public struct Hit : IEvent
    {
        public Entity attacker;
        public int damage;
    }

    public struct Died : IEvent { }

    public struct Main : IScene { }

    public struct FighterRow : IRow
    {
        public Entity entity;
        public Body body;
        [Previous] public Health health;
    }

    [With(typeof(Fighter))]
    public struct BodyRow : IRow
    {
        public Entity entity;
        public Body body;
    }

    public static class Game
    {
        [On, With(typeof(Main))]
        static void Setup(Spawned spawned)
        {
            for (var i = 0; i < 3; i++)
                Spawn(new Body { position = new Vector2(i, 0) }, new Health(), new Fighter());
        }

        [System]
        static void Advance(ref Board board)
        {
            switch (board.phase)
            {
                case Phase.Warmup:
                    board.phase = Phase.Playing;
                    break;
                case Phase.Playing:
                case Phase.Over:
                    break;
            }
            var label = board.phase switch
            {
                Phase.Warmup => "warmup",
                _ => "on",
            };
            board.typed = $"{label} {board.points:D3} {(int)board.phase}";
        }

        [System, After(nameof(Advance))]
        static void Score(ref Board board)
        {
            board.points = ParseScore(board.typed).Or(0);
            if (Doubled(board.typed).Is(ParseError.NotANumber)) board.mistakes += 1;
            if (ParseScore(board.typed).TryGet(out var score)) board.last = score;
            var scores = board.scores;
            scores[board.points] = board.mistakes;
            if (scores.ContainsKey(3)) board.seen.Add(3);
            board.purse = board.purse + new Money { cents = 5 };
            board.last = Find(board.seen.Count, 2) ?? 0;
        }

        [System]
        static void Regenerate(ref Health health, in Time time) =>
            health.value = Mathf.Min(health.value + Rules.Regen * time.dt, Rules.MaxHealth);

        [System]
        static void Aim(ref Fighter fighter, in Body body, Query<FighterRow> others, Entity entity)
        {
            var best = 1e9f;
            foreach (var o in others)
            {
                if (o.entity == entity) continue;
                var d = Vector2.Distance(o.body.position, body.position);
                if (d < best && !o.health.IsDead())
                {
                    best = d;
                    fighter.target = o.entity;
                }
            }
            fighter.picks.Add((int)best);
            fighter.picks.Sort((a, b) => b.CompareTo(a));
        }

        [System]
        static void Strike(in Fighter fighter, ref World world, Entity entity)
        {
            if (!world.Has<Health>(fighter.target)) return;
            world.Edit(fighter.target, (ref Health health) =>
            {
                health.hits += 1;
            });
            fighter.target.Send(new Hit { attacker = entity, damage = 10 });
        }

        [On]
        static void TakeHit(Hit hit, ref Health health, Entity entity)
        {
            health.Hurt(hit.damage);
            if (health.IsDead())
            {
                entity.Send(new Died());
                entity.Destroy();
            }
        }

        [On, Local]
        static void ShowHit(Hit hit, ref Body body) => body.flash = 0.25f;

        [On, Local]
        static void ShowDeath([Verified] Died died, in Body body) => Debug.Log($"died at {body.position}");

        [System]
        static void Count(ref Board board, Query<BodyRow> bodies)
        {
            var total = 0;
            Parallel.ForEach(bodies, b =>
            {
                if (b.body.velocity.x > 0) b.entity.Send(new Died());
            });
            foreach (var b in bodies) total += 1;
            board.points = Biggest(total, board.points);
        }

        [View]
        static void DrawBodies(ref Body body)
        {
            body.flash = Mathf.Max(0, body.flash - UnityEngine.Time.deltaTime);
            Draw.Circle(body.position, 0.5f, body.flash > 0 ? Color.white : Color.yellow);
        }

        static Result<int, ParseError> ParseScore(string text)
        {
            if (text.Length == 0) return Fail(ParseError.Empty);
            var score = 0;
            for (var i = 0; i < text.Length; i++)
            {
                var digit = "0123456789".IndexOf(text.Substring(i, 1));
                if (digit < 0) return Fail(ParseError.NotANumber);
                score = score * 10 + digit;
            }
            return score;
        }

        static Result<int, ParseError> Doubled(string text)
        {
            var score = ParseScore(text).Try();
            return score * 2;
        }

        static int? Find(int count, int wanted)
        {
            if (count == wanted) return count;
            return null;
        }

        static T Biggest<T>(T a, T b) where T : IComparable<T> => a.CompareTo(b) > 0 ? a : b;
    }
}
