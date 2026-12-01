// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring.Balls
{
    // Tide's component Balls.Thrower: its fields as authored outside Play, its entity's values in Play (TideComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Thrower")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Thrower : global::Tide.Unity.TideComponent
    {
        public global::UnityEngine.GameObject last;
        public int tossed = 0;
        [global::System.NonSerialized] public int glances;

        public override string TideName => "Balls.Thrower";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            last = runner.GameObjectOf(v.last);
            tossed = v.tossed;
            if (locals != null)
            {
                var l = *(global::Tide.Authoring.Balls.ThrowerLocal*)locals;
                glances = l.glances;
            }
        }

        // Tide's component Balls.Thrower, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Thrower")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId last;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int tossed;
        }
    }
}
