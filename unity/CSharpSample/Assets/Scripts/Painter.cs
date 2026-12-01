using UnityEngine;

namespace Balls
{
    using Tide;
    using Tide.Unity;

    // A script writing the game's local state through its own structs (TideEntity.Set, TideRunner.Set): a ball's shade,
    // which the DrawBalls view draws and keeps as drawn; a player's glances, beside a match field it isn't the script's
    // to change; and one of Unity's textures for the Skin singleton, which the Skinning view draws. What it read back
    // is in its fields, for the tests.
    public sealed class Painter : MonoBehaviour
    {
        public bool shaded, overreached, skinned;
        public float shade, drawn;
        public int glances, tossed;
        public Vector2Int seen;
        public bool sameTexture;

        public void Shade(TideEntity ball)
        {
            var value = ball.Get<Ball>();
            value.shade = 0.5f;
            shaded = ball.Set(value);
        }

        // Changes a field of the match's with a local one: the local one is written, the match's left and said
        public void Overreach(TideEntity player)
        {
            var value = player.Get<Thrower>();
            value.glances += 3;
            value.tossed += 99;
            overreached = player.Set(value);
        }

        public void Skin(Texture2D face)
        {
            skinned = TideRunner.Current.Set(new Skin { face = face });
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
            }
        }

        public void ReadSkin(Texture2D face)
        {
            var skin = TideRunner.Current.Get<Skin>();
            seen = new Vector2Int(skin.seen.x, skin.seen.y);
            sameTexture = (UnityEngine.Texture)skin.face == face;
        }
    }
}
