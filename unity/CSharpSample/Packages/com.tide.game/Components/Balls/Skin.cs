// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring.Balls
{
    // Tide's local singleton Balls.Skin: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Skin")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Skin : global::Tide.Unity.TideSingletonComponent
    {
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture face;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_face;
        public global::UnityEngine.Vector2Int seen = new global::UnityEngine.Vector2Int(0, 0);
        public string title = "";
        public global::System.Collections.Generic.List<string> words = new global::System.Collections.Generic.List<string>();
        public global::System.Collections.Generic.List<global::Tide.Authoring.Balls.Tag> tags = new global::System.Collections.Generic.List<global::Tide.Authoring.Balls.Tag>();
        [global::System.NonSerialized] public global::System.Collections.Generic.Dictionary<string, int> scores;
        public global::Tide.Unity.TideSet<int> ids = new global::Tide.Unity.TideSet<int>();
        [global::UnityEngine.Tooltip("One of Unity's own, which Tide's code hands back to Unity to draw or play: this machine's, never the match's")]
        public global::UnityEngine.Mesh shape;
        [global::System.NonSerialized] global::UnityEngine.Object tideGiven_shape;
        public int counted = 0;

        public override string TideName => "Balls.Skin";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            seen = v.seen;
            title = v.title.Read(packet, title);
            words = global::Tide.Unity.TideRead.Texts(packet, v.words.handle, words);
            tags = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Balls.Tag.Value, global::Tide.Authoring.Balls.Tag>(packet, runner, v.tags.handle, (e0, p0, r0) => global::Tide.Authoring.Balls.Tag.From(e0, p0, r0), tags);
            scores = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideText, int, string, int>(packet, runner, v.scores.handle, (k0, p0, r0) => k0.Read(p0), (e0, p0, r0) => e0, scores);
            ids = global::Tide.Unity.TideRead.Set<int, int>(packet, runner, v.ids.handle, (e0, p0, r0) => e0, ids);
            counted = v.counted;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector2Int*)(into + 48) = seen;
            *(global::Tide.Unity.TideText*)(into + 56) = writer.Text(title);
            *(global::Tide.Unity.TideList*)(into + 64) = writer.Texts(words);
            *(global::Tide.Unity.TideList*)(into + 72) = writer.List<global::Tide.Authoring.Balls.Tag, global::Tide.Authoring.Balls.Tag.Value>(tags, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideMap*)(into + 112) = writer.Set<int, int>(ids, (e0, w0) => e0);
            *(int*)(into + 152) = counted;
        }

        protected override uint ValueSize => 160u;

        protected override void WriteAssets(global::Tide.Unity.TideAssets assets)
        {
            assets.Texture(0u, face, ref tideGiven_face);
            assets.Object(144u, shape, ref tideGiven_shape);
        }

        // Tide's struct Balls.Skin, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Skin")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 160)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public fixed byte face[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(48)] public global::UnityEngine.Vector2Int seen;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public global::Tide.Unity.TideText title;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::Tide.Unity.TideList words;
            [global::System.Runtime.InteropServices.FieldOffset(72)] public global::Tide.Unity.TideList tags;
            [global::System.Runtime.InteropServices.FieldOffset(80)] public global::Tide.Unity.TideMap scores;
            [global::System.Runtime.InteropServices.FieldOffset(112)] public global::Tide.Unity.TideMap ids;
            [global::System.Runtime.InteropServices.FieldOffset(144)] public fixed byte shape[8]; // UnityEngine.Mesh: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(152)] public int counted;
        }
    }
}
