// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's component Spinner: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Spinner, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Spinner")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Spinner : global::Tide.Unity.TideComponent
    {
        public float speed = 1f;
        public int badge = 83;
        /// <summary>A list each pillar holds, which a script reads through its data struct (DataTests)</summary>
        public global::System.Collections.Generic.List<float> steps = new global::System.Collections.Generic.List<float>();

        public override string TideName => "Spinner";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            speed = v.speed;
            badge = v.badge;
            steps = global::Tide.Unity.TideRead.List<float, float>(packet, runner, v.steps.handle, (e0, p0, r0) => e0, steps);
        }

        // Tide's component Spinner, as the game's C lays it out
        [global::Tide.Unity.TideType("Spinner")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float speed;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public int badge;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList steps;
        }
    }
}
