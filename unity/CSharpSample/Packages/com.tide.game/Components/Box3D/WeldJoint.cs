// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.WeldJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.WeldJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/WeldJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class WeldJoint : global::Tide.Unity.TideComponent
    {
        public float linearHertz = 0f;
        public float angularHertz = 0f;
        public float linearDampingRatio = 0f;
        public float angularDampingRatio = 0f;

        public override string TideName => "Box3D.WeldJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            linearHertz = v.linearHertz;
            angularHertz = v.angularHertz;
            linearDampingRatio = v.linearDampingRatio;
            angularDampingRatio = v.angularDampingRatio;
        }

        // Tide's component Box3D.WeldJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.WeldJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float linearHertz;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float angularHertz;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float linearDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public float angularDampingRatio;
        }
    }
}
