// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's component Ball: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// Each player's ball, which Tide rolls and Unity shows (Roller.prefab)
    /// <para>Tide's component Ball, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Ball")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Ball : global::Tide.Unity.TideComponent
    {
        /// <summary>Metres a second</summary>
        public global::UnityEngine.Vector3 velocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::UnityEngine.Color color = new global::UnityEngine.Color(0f, 0f, 0f, 0f);
        public int seat = 0;
        public int bounces = 0;
        public global::Tide.Authoring.Trail trail = new global::Tide.Authoring.Trail { length = 0f, tint = new global::UnityEngine.Color(0f, 0f, 0f, 0f) };
        /// <summary>This machine's, as its local handler counts its bounces (Heard)</summary>
        [global::System.NonSerialized] public int heard;
        /// <summary>
        /// One of Unity's own textures, set on the prefab in Unity's inspector (Roller.prefab: Mark.png, as Unity
        /// imported it), which Marks draws
        /// </summary>
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture mark;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_mark;
        /// <summary>
        /// Unity's own objects, set on the prefab the same way, which Tide's code hands back to Unity: Emblem draws the
        /// mesh with the material over the ball, and Heard plays the clip through Unity's audio
        /// </summary>
        [global::UnityEngine.Tooltip("One of Unity's own, which Tide's code hands back to Unity to draw or play: this machine's, never the match's")]
        public global::UnityEngine.Mesh badge;
        [global::System.NonSerialized] global::UnityEngine.Object tideGiven_badge;
        [global::UnityEngine.Tooltip("One of Unity's own, which Tide's code hands back to Unity to draw or play: this machine's, never the match's")]
        public global::UnityEngine.Material badgeLook;
        [global::System.NonSerialized] global::UnityEngine.Object tideGiven_badgeLook;
        [global::UnityEngine.Tooltip("One of Unity's own, which Tide's code hands back to Unity to draw or play: this machine's, never the match's")]
        public global::UnityEngine.AudioClip chime;
        [global::System.NonSerialized] global::UnityEngine.Object tideGiven_chime;
        /// <summary>What a script writes of it (WriteTests: TideEntity.Set), which Noted counts</summary>
        [global::System.NonSerialized] public string note;
        [global::System.NonSerialized] public global::System.Collections.Generic.List<int> steps;
        [global::System.NonSerialized] public int noted;

        public override string TideName => "Ball";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            velocity = v.velocity;
            color = v.color;
            seat = v.seat;
            bounces = v.bounces;
            trail = global::Tide.Authoring.Trail.From(v.trail, packet, runner, trail);
            if (locals != null)
            {
                var l = *(global::Tide.Authoring.BallLocal*)locals;
                heard = l.heard;
                note = l.note.Read(packet, note);
                steps = global::Tide.Unity.TideRead.List<int, int>(packet, runner, l.steps.handle, (e0, p0, r0) => e0, steps);
                noted = l.noted;
            }
        }

        protected override void WriteAssets(global::Tide.Unity.TideAssets assets)
        {
            assets.Texture(8u, mark, ref tideGiven_mark);
            assets.Object(56u, badge, ref tideGiven_badge);
            assets.Object(64u, badgeLook, ref tideGiven_badgeLook);
            assets.Object(72u, chime, ref tideGiven_chime);
        }

        // Tide's component Ball, as the game's C lays it out
        [global::Tide.Unity.TideType("Ball")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 velocity;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Color color;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public int seat;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public int bounces;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public global::Tide.Authoring.Trail.Value trail;
        }
    }
}
