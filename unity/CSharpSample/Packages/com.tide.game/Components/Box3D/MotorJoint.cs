// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.MotorJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.MotorJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/MotorJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class MotorJoint : global::Tide.Unity.TideComponent
    {
        public global::UnityEngine.Vector3 linearVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::UnityEngine.Vector3 angularVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public float maxVelocityForce = 0f;
        public float maxVelocityTorque = 0f;
        public float linearHertz = 0f;
        public float linearDampingRatio = 0f;
        public float maxSpringForce = 0f;
        public float angularHertz = 0f;
        public float angularDampingRatio = 0f;
        public float maxSpringTorque = 0f;

        public override string TideName => "Box3D.MotorJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            linearVelocity = v.linearVelocity;
            angularVelocity = v.angularVelocity;
            maxVelocityForce = v.maxVelocityForce;
            maxVelocityTorque = v.maxVelocityTorque;
            linearHertz = v.linearHertz;
            linearDampingRatio = v.linearDampingRatio;
            maxSpringForce = v.maxSpringForce;
            angularHertz = v.angularHertz;
            angularDampingRatio = v.angularDampingRatio;
            maxSpringTorque = v.maxSpringTorque;
        }

        // Tide's component Box3D.MotorJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.MotorJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 linearVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 angularVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float maxVelocityForce;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float maxVelocityTorque;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float linearHertz;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public float linearDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float maxSpringForce;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public float angularHertz;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public float angularDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public float maxSpringTorque;
        }
    }
}
