// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring.Balls
{
    // Tide's local singleton Balls.Hearth: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Hearth")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Hearth : global::Tide.Unity.TideSingletonComponent
    {
        public global::UnityEngine.GameObject ember;
        public bool lit = false;

        public override string TideName => "Balls.Hearth";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            ember = runner.GameObjectOf(v.ember);
            lit = v.lit;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (ember != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 0) = writer.LocalEntity(ember);
            *(bool*)(into + 16) = lit;
        }

        protected override uint ValueSize => 24u;

        // Tide's struct Balls.Hearth, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Hearth")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideLocalEntityId ember;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public bool lit;
        }
    }
}
