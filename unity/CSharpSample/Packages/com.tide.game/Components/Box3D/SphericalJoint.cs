// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.SphericalJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.SphericalJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/SphericalJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class SphericalJoint : global::Tide.Unity.TideComponent
    {
        public float hertz = 0f;
        public float dampingRatio = 0f;
        public global::UnityEngine.Quaternion targetRotation = new global::UnityEngine.Quaternion(0f, 0f, 0f, 1f);
        public float coneAngle = 0f;
        public float lowerTwistAngle = 0f;
        public float upperTwistAngle = 0f;
        public float maxMotorTorque = 0f;
        public global::UnityEngine.Vector3 motorVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public bool enableSpring = false;
        public bool enableConeLimit = false;
        public bool enableTwistLimit = false;
        public bool enableMotor = false;

        public override string TideName => "Box3D.SphericalJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            hertz = v.hertz;
            dampingRatio = v.dampingRatio;
            targetRotation = v.targetRotation;
            coneAngle = v.coneAngle;
            lowerTwistAngle = v.lowerTwistAngle;
            upperTwistAngle = v.upperTwistAngle;
            maxMotorTorque = v.maxMotorTorque;
            motorVelocity = v.motorVelocity;
            enableSpring = v.enableSpring;
            enableConeLimit = v.enableConeLimit;
            enableTwistLimit = v.enableTwistLimit;
            enableMotor = v.enableMotor;
        }

        // Tide's component Box3D.SphericalJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SphericalJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float hertz;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float dampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Quaternion targetRotation;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float coneAngle;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float lowerTwistAngle;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float upperTwistAngle;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public float maxMotorTorque;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public global::UnityEngine.Vector3 motorVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public bool enableSpring;
            [global::System.Runtime.InteropServices.FieldOffset(53)] public bool enableConeLimit;
            [global::System.Runtime.InteropServices.FieldOffset(54)] public bool enableTwistLimit;
            [global::System.Runtime.InteropServices.FieldOffset(55)] public bool enableMotor;
        }
    }
}
