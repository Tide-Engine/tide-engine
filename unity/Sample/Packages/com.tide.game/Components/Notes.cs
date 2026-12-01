// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Notes: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// <para>Tide's singleton Notes, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Notes")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Notes : global::Tide.Unity.TideSingletonComponent
    {
        public int count = 0;
        public string title = "notes";
        public global::System.Collections.Generic.List<string> lines = new global::System.Collections.Generic.List<string>();
        public global::System.Collections.Generic.List<global::Tide.Authoring.Pin> pins = new global::System.Collections.Generic.List<global::Tide.Authoring.Pin>();
        [global::System.NonSerialized] public global::System.Collections.Generic.Dictionary<string, int> scores;
        public global::Tide.Unity.TideSet<int> ids = new global::Tide.Unity.TideSet<int>();
        [global::System.NonSerialized] public global::Tide.Unity.TideGrid2<byte> cells;
        public global::UnityEngine.Vector3 at = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::Tide.Game.Mood mood = (global::Tide.Game.Mood)0;
        public global::UnityEngine.GameObject ball;
        public global::Tide.Authoring.Pin pinned = new global::Tide.Authoring.Pin { at = 0 };
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture face;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_face;
        public int copied = 0;
        public global::UnityEngine.Vector2Int faceSize = new global::UnityEngine.Vector2Int(0, 0);
        public global::Tide.Game.Voxel block = (global::Tide.Game.Voxel)0;
        [global::System.NonSerialized] public global::Tide.Unity.TideGrid2<global::Tide.Game.Voxel> blocks;
        /// <summary>What Noting reads of blocks[2, 3]</summary>
        public int stone = 0;
        /// <summary>One of Tide's own, which Noting gives it once: Badge's image</summary>
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture drawn;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_drawn;
        public bool lit = false;
        public global::UnityEngine.Vector2Int drawnSize = new global::UnityEngine.Vector2Int(0, 0);
        public int keptSum = 0;
        /// <summary>Set by a script: Noting leaves the match</summary>
        public bool leave = false;

        public override string TideName => "Notes";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            count = v.count;
            title = v.title.Read(packet, title);
            lines = global::Tide.Unity.TideRead.Texts(packet, v.lines.handle, lines);
            pins = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Pin.Value, global::Tide.Authoring.Pin>(packet, runner, v.pins.handle, (e0, p0, r0) => global::Tide.Authoring.Pin.From(e0, p0, r0), pins);
            scores = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideText, int, string, int>(packet, runner, v.scores.handle, (k0, p0, r0) => k0.Read(p0), (e0, p0, r0) => e0, scores);
            ids = global::Tide.Unity.TideRead.Set<int, int>(packet, runner, v.ids.handle, (e0, p0, r0) => e0, ids);
            cells = global::Tide.Unity.TideRead.Grid2<byte, byte>(packet, runner, v.cells.handle, (e0, p0, r0) => e0, cells);
            at = v.at;
            mood = v.mood;
            ball = runner.GameObjectOf(v.ball);
            pinned = global::Tide.Authoring.Pin.From(v.pinned, packet, runner, pinned);
            copied = v.copied;
            faceSize = v.faceSize;
            block = v.block;
            blocks = global::Tide.Unity.TideRead.Grid2<global::Tide.Game.Voxel, global::Tide.Game.Voxel>(packet, runner, v.blocks.handle, (e0, p0, r0) => e0, blocks);
            stone = v.stone;
            lit = v.lit;
            drawnSize = v.drawnSize;
            keptSum = v.keptSum;
            leave = v.leave;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = count;
            *(global::Tide.Unity.TideText*)(into + 8) = writer.Text(title);
            *(global::Tide.Unity.TideList*)(into + 16) = writer.Texts(lines);
            *(global::Tide.Unity.TideList*)(into + 24) = writer.List<global::Tide.Authoring.Pin, global::Tide.Authoring.Pin.Value>(pins, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideMap*)(into + 64) = writer.Set<int, int>(ids, (e0, w0) => e0);
            *(global::UnityEngine.Vector3*)(into + 104) = at;
            *(global::Tide.Game.Mood*)(into + 116) = mood;
            if (ball != null) *(global::Tide.Unity.TideEntityId*)(into + 120) = writer.Entity(ball);
            pinned.PutLocal((into + 136), writer);
            *(int*)(into + 208) = copied;
            *(global::UnityEngine.Vector2Int*)(into + 212) = faceSize;
            *(global::Tide.Game.Voxel*)(into + 220) = block;
            *(int*)(into + 232) = stone;
            *(bool*)(into + 288) = lit;
            *(global::UnityEngine.Vector2Int*)(into + 292) = drawnSize;
            *(int*)(into + 316) = keptSum;
            *(bool*)(into + 320) = leave;
        }

        protected override uint ValueSize => 328u;

        protected override void WriteAssets(global::Tide.Unity.TideAssets assets)
        {
            assets.Texture(160u, face, ref tideGiven_face);
            assets.Texture(240u, drawn, ref tideGiven_drawn);
        }

        // Tide's struct Notes, as the game's C lays it out
        [global::Tide.Unity.TideType("Notes")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 328)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int count;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideText title;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList lines;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public global::Tide.Unity.TideList pins;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideMap scores;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::Tide.Unity.TideMap ids;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public global::Tide.Unity.TideGrid cells;
            [global::System.Runtime.InteropServices.FieldOffset(104)] public global::UnityEngine.Vector3 at;
            [global::System.Runtime.InteropServices.FieldOffset(116)] public global::Tide.Game.Mood mood;
            [global::System.Runtime.InteropServices.FieldOffset(120)] public global::Tide.Unity.TideEntityId ball;
            [global::System.Runtime.InteropServices.FieldOffset(136)] public global::Tide.Authoring.Pin.Value pinned;
            [global::System.Runtime.InteropServices.FieldOffset(152)] public fixed byte best[8]; // int?: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(160)] public fixed byte face[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(208)] public int copied;
            [global::System.Runtime.InteropServices.FieldOffset(212)] public global::UnityEngine.Vector2Int faceSize;
            [global::System.Runtime.InteropServices.FieldOffset(220)] public global::Tide.Game.Voxel block;
            [global::System.Runtime.InteropServices.FieldOffset(224)] public global::Tide.Unity.TideGrid blocks;
            [global::System.Runtime.InteropServices.FieldOffset(232)] public int stone;
            [global::System.Runtime.InteropServices.FieldOffset(240)] public fixed byte drawn[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(288)] public bool lit;
            [global::System.Runtime.InteropServices.FieldOffset(292)] public global::UnityEngine.Vector2Int drawnSize;
            [global::System.Runtime.InteropServices.FieldOffset(300)] public fixed byte kept[16]; // int4: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(316)] public int keptSum;
            [global::System.Runtime.InteropServices.FieldOffset(320)] public bool leave;
        }
    }
}
