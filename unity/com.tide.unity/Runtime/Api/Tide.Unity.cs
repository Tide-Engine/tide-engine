// What a script hands Tide's local state of Unity's own (notes/unity.md, Scripts write local state): a data struct's
// Texture field takes one of Unity's textures, `runner.Set(new Skin { face = myTexture2D })`, as a component's local
// Texture field takes one from the Inspector. Lowered code never runs this: a Texture there is Tide's (the lowering
// reads Tide.Builtins.g.cs's members), and a field that holds none of Unity's keeps what Tide's code gave it.

using System.Collections.Generic;

namespace Tide
{
    public partial struct Texture
    {
        // The Unity texture it holds: its number among those held (UnityTextures), 0 for none
        internal int unity;

        /// <summary>
        /// One of Unity's textures (a Texture2D or a RenderTexture), for a script to hand a data struct's local Texture
        /// field: <c>runner.Set(new Skin { face = myTexture2D })</c>. Tide's views draw it as any texture.
        /// </summary>
        public static implicit operator Texture(global::UnityEngine.Texture texture) => new Texture { unity = UnityTextures.Of(texture) };

        /// <summary>
        /// The Unity texture it holds, or null where it holds none (one of Tide's own, or none at all).
        /// </summary>
        public static explicit operator global::UnityEngine.Texture(Texture texture) => UnityTextures.At(texture.unity);
    }

    // Unity's textures a Texture has held, each by a number from 1, kept while the game runs as a field keeps its
    // number: what a Texture value is, as the struct can't hold a reference and stay a plain value
    internal static class UnityTextures
    {
        static readonly List<global::UnityEngine.Texture> held = new List<global::UnityEngine.Texture>();
        static readonly Dictionary<global::UnityEngine.Texture, int> numbers = new Dictionary<global::UnityEngine.Texture, int>();

        internal static int Of(global::UnityEngine.Texture texture)
        {
            if (ReferenceEquals(texture, null)) return 0;
            if (numbers.TryGetValue(texture, out var number)) return number;
            held.Add(texture);
            numbers[texture] = held.Count;
            return held.Count;
        }

        internal static global::UnityEngine.Texture At(int number)
        {
            return number >= 1 && number <= held.Count ? held[number - 1] : null;
        }
    }
}
