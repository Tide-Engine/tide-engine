// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring.Balls
{
    // Tide's component Balls.Ember: its fields as authored outside Play, its entity's values in Play (TideComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Ember")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Ember : global::Tide.Unity.TideComponent
    {
        public float heat = 0f;
        public float glow = 0f;

        public override string TideName => "Balls.Ember";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            heat = v.heat;
            glow = v.glow;
        }

        // Tide's component Balls.Ember, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Ember")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float heat;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float glow;
        }
    }
}
