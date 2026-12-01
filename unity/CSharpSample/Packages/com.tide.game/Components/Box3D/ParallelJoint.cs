// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.ParallelJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.ParallelJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/ParallelJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class ParallelJoint : global::Tide.Unity.TideComponent
    {
        public float hertz = 1f;
        public float dampingRatio = 1f;
        public float maxTorque = 9.99999996e+11f;

        public override string TideName => "Box3D.ParallelJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            hertz = v.hertz;
            dampingRatio = v.dampingRatio;
            maxTorque = v.maxTorque;
        }

        // Tide's component Box3D.ParallelJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.ParallelJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 12)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float hertz;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float dampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float maxTorque;
        }
    }
}
