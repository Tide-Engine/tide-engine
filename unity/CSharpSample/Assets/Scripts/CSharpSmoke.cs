using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;

namespace Balls
{
    using Tide.Unity;
    using Box3D = Tide.Game.Box3D;

    // A player's check of itself, for a build with no one at it: run it with -batchmode -nographics -tide-smoke and it
    // says in its log whether the match of the game written in C# runs (a ball moving with its default radius), this
    // machine's player joined it (its own entity, steered right by a held D), a command called from plain C#
    // (TideCommands.Toss) tossed a ball the player's Thrower keeps, and Box3D's crate fell, its height kept in the .tide
    // file's Glow by a system of the game's C#, all read through the game's structs, and the ember of this machine's
    // local world showed through a view rule's GameObject, found by its LocalEntity and written whole, and a local
    // singleton's component (Tide.Authoring.Balls.Skin) wrote its singleton; then quits (1 if not).
    public sealed class CSharpSmoke : MonoBehaviour
    {
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        static void Begin()
        {
            if (Array.IndexOf(Environment.GetCommandLineArgs(), "-tide-smoke") < 0) return;
            new GameObject("C# smoke").AddComponent<CSharpSmoke>();
        }

        bool steer;

        IEnumerator Start()
        {
            var deadline = UnityEngine.Time.realtimeSinceStartup + 30f;
            // Lighting's ember, this machine's local entity, through a rule of this script's
            var emberLook = GameObject.CreatePrimitive(PrimitiveType.Cube);
            TideRunner.Current?.views.Add(new TideViewRule { match = "Balls.Ember", prefab = emberLook });
            TideEntity ball = null, player = null;
            while (UnityEngine.Time.realtimeSinceStartup < deadline && ((ball = Find(false)) == null || (player = Find(true)) == null)) yield return null;
            var runner = TideRunner.Current;
            if (runner != null) runner.EditInput += Hold;
            // The game's C# event as its struct, with its tick and verified beside it
            var told = 0;
            Action<Bounced, TideEventInfo> heard = (bounced, info) => told += info.Verified && info.Tick > 0 && bounced.speed > 0 ? 1 : 0;
            runner?.OnVerified(heard);
            var first = ball != null ? ball.Get<Body>() : default;
            if (player != null) gameObject.AddComponent<BallTosser>().TossFrom(player);
            var until = UnityEngine.Time.realtimeSinceStartup + 1f;
            steer = true;
            while (UnityEngine.Time.realtimeSinceStartup < until) yield return null;
            // Setup's ball reaches a wall about a second in
            until = UnityEngine.Time.realtimeSinceStartup + 5f;
            while (told == 0 && UnityEngine.Time.realtimeSinceStartup < until) yield return null;
            runner?.OffVerified(heard);
            ball = Find(false);
            player = Find(true);
            var crate = Crate();
            var now = ball != null ? ball.Get<Body>() : default;
            var mine = player != null ? player.Get<Body>() : default;
            var thrower = player != null ? player.Get<Thrower>() : default;
            var fell = crate != null ? crate.Get<Box3D.Body>().position.y : 10f;
            var glow = crate != null ? crate.Get<Tide.Game.Glow>().level : 0f;
            var moved = ball != null && (now.position - first.position).magnitude > 10f;
            var tossed = thrower.tossed == 1 && thrower.last != default;
            var dropped = crate != null && fell < 9.5f && Mathf.Abs(glow - fell) < 0.5f;
            // Local state a script writes: the ball's shade, which DrawBalls keeps as drawn, and one of Unity's textures
            // for Skin, whose view reads its size, both the next frame; and Skin's text, lists, map and set, read back at
            // once and counted by Skinning ("smoke" 5, a word, a tag at 2, a score, an id)
            var look = ball != null ? ball.Get<Ball>() : default;
            look.shade = 0.25f;
            var face = new Texture2D(2, 2);
            var skin = new Skin
            {
                face = face,
                title = "smoke",
                words = new List<string> { "a" },
                tags = new List<Tag> { new Tag { name = "tag", at = 2 } },
                scores = new Dictionary<string, int> { { "k", 1 } },
                ids = new HashSet<int> { 3 },
            };
            var set = ball != null && ball.Set(look) && runner != null && runner.Set(skin);
            // The ember: its GameObject by the LocalEntity Hearth holds, and its component written whole
            var emberShown = runner != null ? runner.GameObjectOf(runner.Get<Hearth>().ember) : null;
            var ember = emberShown != null ? emberShown.GetComponent<TideEntity>() : null;
            var kindled = false;
            if (ember != null)
            {
                var value = ember.Get<Ember>();
                value.heat = 3;
                kindled = ember.Set(value);
            }
            var back = runner != null ? runner.Get<Skin>() : default;
            var held = back.title == "smoke" && back.tags != null && back.tags.Count == 1 && back.tags[0].name == "tag" && back.scores != null &&
                       back.scores.ContainsKey("k");
            yield return null;
            yield return null;
            ball = Find(false);
            var drawn = ball != null ? ball.Get<Ball>().drawn : 0f;
            var seen = runner != null ? runner.Get<Skin>().seen.x : 0;
            var counted = runner != null ? runner.Get<Skin>().counted : 0;
            var wrote = set && Mathf.Approximately(drawn, 0.25f) && seen == 2 && held && counted == 10;
            var glowed = ember != null && ember.Showing ? ember.Get<Ember>().glow : 0f;
            var local = ember != null && ember.Local && kindled && Mathf.Approximately(glowed, 6f);
            // Skin's component, as a designer adds one: written whole as it comes ("component" 9, two words, no tags or
            // ids, the score it keeps, as Unity can't author a map), Skinning's count shown back in it
            var authored = new GameObject("Skin settings").AddComponent<Tide.Authoring.Balls.Skin>();
            authored.title = "component";
            authored.words = new List<string> { "x", "y" };
            yield return null;
            yield return null;
            yield return null;
            var component = authored.counted == 12 && runner != null && runner.Get<Skin>().title == "component";
            var ok = runner != null && runner.Running && moved && Mathf.Approximately(now.radius, 20f) && player != null && player.Mine &&
                     Mathf.Approximately(mine.radius, 16f) && Mathf.Approximately(mine.velocity.x, 250f) && tossed && dropped && told > 0 && wrote &&
                     local && component;
            UnityEngine.Debug.Log($"Tide C# smoke: running {runner != null && runner.Running}, ball {now.position:F1} radius {now.radius} moved {moved}, " +
                                  $"player mine {player != null && player.Mine} radius {mine.radius} velocity {mine.velocity:F1}, tossed {thrower.tossed}, " +
                                  $"crate at {fell:F2} glow {glow:F2}, bounces heard verified {told}, written: shade drawn {drawn} texture seen {seen} " +
                                  $"text and containers read back {held} counted {counted}, local entity shown {ember != null} written {kindled} glow {glowed}, " +
                                  $"singleton component counted {authored.counted}: {(ok ? "PASS" : "FAIL")}");
            Application.Quit(ok ? 0 : 1);
        }

        // This machine's D held, which the game's Controls read as moving right
        void Hold(ref TideEmbedInput input)
        {
            if (steer) input.Hold("d");
        }

        // A shown entity of the match: Setup's ball (radius 20), or this machine's player
        static TideEntity Find(bool player)
        {
            foreach (var entity in FindObjectsByType<TideEntity>())
            {
                if (!entity.Showing || entity.name == "Authored Ball") continue;
                if (player ? entity.Mine && entity.Has<Thrower>() : entity.Has<Ball>() && entity.Get<Body>().radius == 20f) return entity;
            }
            return null;
        }

        static TideEntity Crate()
        {
            foreach (var entity in FindObjectsByType<TideEntity>())
            {
                if (entity.Showing && entity.Has<Tide.Game.Glow>()) return entity;
            }
            return null;
        }
    }
}
