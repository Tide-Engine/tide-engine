// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.FilterJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.FilterJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/FilterJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class FilterJoint : global::Tide.Unity.TideComponent
    {
        public bool enabled = true;

        public override string TideName => "Box3D.FilterJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            enabled = v.enabled;
        }

        // Tide's component Box3D.FilterJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.FilterJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public bool enabled;
        }
    }
}
