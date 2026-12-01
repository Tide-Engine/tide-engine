// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring.Balls
{
    // Tide's component Balls.Ball: its fields as authored outside Play, its entity's values in Play (TideComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Ball")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Ball : global::Tide.Unity.TideComponent
    {
        [global::System.NonSerialized] public float shade;
        [global::System.NonSerialized] public float drawn;

        public override string TideName => "Balls.Ball";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            if (locals != null)
            {
                var l = *(global::Tide.Authoring.Balls.BallLocal*)locals;
                shade = l.shade;
                drawn = l.drawn;
            }
        }

        // Tide's component Balls.Ball, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Ball")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
        public unsafe partial struct Value
        {
        }
    }
}
