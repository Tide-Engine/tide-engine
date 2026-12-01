// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's component Spark: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// This machine's local entities, which a view rule naming Spark shows through GameObjects as the match's entities are
    /// (LocalTests): Lighting lights one as this machine starts, and Sparking copies what a script writes of it (TideEntity.Set,
    /// all of it this machine's) and puts it out when a script says
    /// <para>Tide's component Spark, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Spark")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Spark : global::Tide.Unity.TideComponent
    {
        public float heat = 1f;
        public string label = "spark";
        public global::System.Collections.Generic.List<int> beats = new global::System.Collections.Generic.List<int>();
        /// <summary>One of Unity's, which a script hands over by Set: a component only local entities can have</summary>
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture image;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_image;
        /// <summary>What Sparking reads of label and beats</summary>
        public int copied = 0;
        public global::UnityEngine.Vector2Int imageSize = new global::UnityEngine.Vector2Int(0, 0);
        /// <summary>Set by a script: Sparking puts it out</summary>
        public bool done = false;

        public override string TideName => "Spark";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            heat = v.heat;
            label = v.label.Read(packet, label);
            beats = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v.beats.handle, (e0, p0, r0) => e0, beats);
            copied = v.copied;
            imageSize = v.imageSize;
            done = v.done;
        }

        protected override void WriteAssets(global::Tide.Unity.TideAssets assets)
        {
            assets.Texture(24u, image, ref tideGiven_image);
        }

        // Tide's component Spark, as the game's C lays it out
        [global::Tide.Unity.TideType("Spark")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 88)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float heat;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideText label;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList beats;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public fixed byte image[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(72)] public int copied;
            [global::System.Runtime.InteropServices.FieldOffset(76)] public global::UnityEngine.Vector2Int imageSize;
            [global::System.Runtime.InteropServices.FieldOffset(84)] public bool done;
        }
    }
}
