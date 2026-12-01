// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Tuning: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// This machine's settings, which a designer sets in a scene with no code: Tide.Authoring.Tuning on a GameObject of
    /// Bounce.unity (and another in Glade.unity, which is left out with a warning), written as the game starts
    /// (SingletonTests); Tuned reads what it holds
    /// <para>Tide's singleton Tuning, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Tuning")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Tuning : global::Tide.Unity.TideSingletonComponent
    {
        public float speed = 2f;
        public string greeting = "hi";
        public global::System.Collections.Generic.List<int> steps = new global::System.Collections.Generic.List<int>();
        public global::UnityEngine.Color tint = new global::UnityEngine.Color(1f, 1f, 1f, 1f);
        public global::Tide.Authoring.Pin pin = new global::Tide.Authoring.Pin { at = 0 };
        /// <summary>One of Unity's, from the inspector</summary>
        [global::UnityEngine.Tooltip("One of Unity's textures, which Tide's views draw: this machine's, never the match's")]
        public global::UnityEngine.Texture badge;
        [global::System.NonSerialized] global::UnityEngine.Texture tideGiven_badge;
        /// <summary>What Tuned reads: the speed by ten, and how many steps</summary>
        public int tuned = 0;
        public global::UnityEngine.Vector2Int badgeSize = new global::UnityEngine.Vector2Int(0, 0);
        public int keptSum = 0;

        public override string TideName => "Tuning";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            speed = v.speed;
            greeting = v.greeting.Read(packet, greeting);
            steps = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v.steps.handle, (e0, p0, r0) => e0, steps);
            tint = v.tint;
            pin = global::Tide.Authoring.Pin.From(v.pin, packet, runner, pin);
            tuned = v.tuned;
            badgeSize = v.badgeSize;
            keptSum = v.keptSum;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(float*)(into + 0) = speed;
            *(global::Tide.Unity.TideText*)(into + 8) = writer.Text(greeting);
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List(steps);
            *(global::UnityEngine.Color*)(into + 24) = tint;
            pin.PutLocal((into + 40), writer);
            *(int*)(into + 120) = tuned;
            *(global::UnityEngine.Vector2Int*)(into + 124) = badgeSize;
            *(int*)(into + 132) = keptSum;
        }

        protected override uint ValueSize => 136u;

        protected override void WriteAssets(global::Tide.Unity.TideAssets assets)
        {
            assets.Texture(56u, badge, ref tideGiven_badge);
        }

        // Tide's struct Tuning, as the game's C lays it out
        [global::Tide.Unity.TideType("Tuning")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 136)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float speed;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideText greeting;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList steps;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public global::UnityEngine.Color tint;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public global::Tide.Authoring.Pin.Value pin;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public fixed byte badge[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(104)] public fixed byte kept[16]; // int4: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(120)] public int tuned;
            [global::System.Runtime.InteropServices.FieldOffset(124)] public global::UnityEngine.Vector2Int badgeSize;
            [global::System.Runtime.InteropServices.FieldOffset(132)] public int keptSum;
        }
    }
}
