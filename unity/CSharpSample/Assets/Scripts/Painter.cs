using System.Collections;
using System.Collections.Generic;
using UnityEngine;

namespace Balls
{
    using Tide;
    using Tide.Unity;

    // A script writing the game's local state through its own structs (TideEntity.Set, TideRunner.Set): a ball's shade,
    // which the DrawBalls view draws and keeps as drawn; a player's glances and looks, beside match fields it isn't the
    // script's to change; one of Unity's textures for the Skin singleton, which the Skinning view draws; and Skin's text,
    // lists, map, set and Unity mesh, which Skinning counts. What it read back is in its fields, for the tests.
    public sealed class Painter : MonoBehaviour
    {
        public bool shaded, overreached, renamed, looked, skinned, filled, churned;
        public float shade, drawn;
        public int glances, tossed, looks;
        public string playerName;
        public Vector2Int seen;
        public bool sameTexture;
        public string title, tagName;
        public int words, tagAt, scoreYy, ids, counted;
        public bool sameShape;
        public int made = -1;

        public void Shade(TideEntity ball)
        {
            var value = ball.Get<Ball>();
            value.shade = 0.5f;
            shaded = ball.Set(value);
        }

        // Changes a field of the match's with a local one: refused whole, said once
        public void Overreach(TideEntity player)
        {
            var value = player.Get<Thrower>();
            value.glances += 3;
            value.tossed += 99;
            overreached = player.Set(value);
        }

        // ...a text field of the match's: refused as well
        public void Rename(TideEntity player)
        {
            var value = player.Get<Thrower>();
            value.glances += 3;
            value.name = "someone else";
            renamed = player.Set(value);
        }

        // Its local fields alone, a list among them
        public void Look(TideEntity player)
        {
            var value = player.Get<Thrower>();
            value.glances += 3;
            value.looks = new List<int> { 1, 2, 3 };
            looked = player.Set(value);
        }

        public void Skin(Texture2D face)
        {
            skinned = TideRunner.Current.Set(new Skin { face = face });
        }

        // Skin's text, lists, map, set and one of Unity's meshes, then what Get reads of them at once
        public void Fill(Mesh shape)
        {
            var runner = TideRunner.Current;
            var skin = runner.Get<Skin>();
            skin.title = "skin";
            skin.words = new List<string> { "a", "bé" };
            skin.tags = new List<Tag> { new Tag { name = "first", at = 3 } };
            skin.scores = new Dictionary<string, int> { { "x", 1 }, { "yy", 2 } };
            skin.ids = new HashSet<int> { 4, 5 };
            skin.shape = shape;
            filled = runner.Set(skin);
            var read = runner.Get<Skin>();
            title = read.title;
            words = read.words != null ? read.words.Count : -1;
            tagName = read.tags != null && read.tags.Count > 0 ? read.tags[0].name : null;
            tagAt = read.tags != null && read.tags.Count > 0 ? read.tags[0].at : -1;
            scoreYy = read.scores != null && read.scores.TryGetValue("yy", out var yy) ? yy : -1;
            ids = read.ids != null ? read.ids.Count : -1;
            sameShape = read.shape == shape;
        }

        public void ReadCounted()
        {
            counted = TideRunner.Current.Get<Skin>().counted;
        }

        public bool kindled;
        public float heat, glow;
        public GameObject emberShown;

        // A local entity's component, written whole: this machine's, all of it, which Embering doubles into glow
        public void Kindle(TideEntity ember)
        {
            var value = ember.Get<Ember>();
            value.heat = 3;
            kindled = ember.Set(value);
        }

        public void ReadEmber(TideEntity ember)
        {
            var value = ember.Get<Ember>();
            heat = value.heat;
            glow = value.glow;
        }

        // The GameObject the ember shows through, found by the LocalEntity the Hearth singleton holds
        public void FindEmber()
        {
            var runner = TideRunner.Current;
            emberShown = runner.GameObjectOf(runner.Get<Hearth>().ember);
        }

        // What the match and Tide's views have of it now
        public void ReadBack(TideEntity entity)
        {
            if (entity.Has<Ball>())
            {
                var ball = entity.Get<Ball>();
                shade = ball.shade;
                drawn = ball.drawn;
            }
            if (entity.Has<Thrower>())
            {
                var thrower = entity.Get<Thrower>();
                glances = thrower.glances;
                tossed = thrower.tossed;
                playerName = thrower.name;
                looks = thrower.looks != null ? thrower.looks.Count : -1;
            }
        }

        public void ReadSkin(Texture2D face)
        {
            var skin = TideRunner.Current.Get<Skin>();
            seen = new Vector2Int(skin.seen.x, skin.seen.y);
            sameTexture = (UnityEngine.Texture)skin.face == face;
        }

        // Writing and reading the game's own structs holding text and containers, every frame, makes nothing new once
        // it has: Skin (text, lists of text and of structs, a map, a set, a mesh) and the player's Thrower (text, a
        // list), measured by Unity's GC.Alloc recorder as the Sample's WriteTests: `made` objects over 30 frames
        public void StartChurn(TideEntity player)
        {
            StartCoroutine(Churn(player));
        }

        IEnumerator Churn(TideEntity player)
        {
            var runner = TideRunner.Current;
            var skin = new Skin
            {
                title = "churn",
                words = new List<string> { "one", "two" },
                tags = new List<Tag> { new Tag { name = "tag", at = 1 } },
                scores = new Dictionary<string, int> { { "x", 1 } },
                ids = new HashSet<int> { 1 },
                shape = null,
            };
            var looks = new List<int> { 7, 8 };
            var allocations = UnityEngine.Profiling.Recorder.Get("GC.Alloc");
            allocations.FilterToCurrentThread();
            made = 0;
            for (var frame = -30; frame < 30; frame++)
            {
                allocations.enabled = frame >= 0;
                for (var i = 0; i < 10; i++)
                {
                    runner.Set(skin);
                    runner.Get<Skin>();
                    // As read this frame, so its match fields are the match's
                    var thrower = player.Get<Thrower>();
                    thrower.looks = looks;
                    player.Set(thrower);
                }
                allocations.enabled = false;
                if (frame >= 0) made += allocations.sampleBlockCount;
                yield return null;
            }
            churned = true;
        }
    }
}
