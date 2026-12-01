// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.WheelJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.WheelJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/WheelJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class WheelJoint : global::Tide.Unity.TideComponent
    {
        public float suspensionHertz = 1f;
        public float suspensionDampingRatio = 0.699999988f;
        public float lowerSuspensionLimit = 0f;
        public float upperSuspensionLimit = 0f;
        public float maxSpinTorque = 0f;
        public float spinSpeed = 0f;
        public float steeringHertz = 1f;
        public float steeringDampingRatio = 0.699999988f;
        public float targetSteeringAngle = 0f;
        public float maxSteeringTorque = 0f;
        public float lowerSteeringLimit = 0f;
        public float upperSteeringLimit = 0f;
        public bool enableSuspensionSpring = true;
        public bool enableSuspensionLimit = false;
        public bool enableSpinMotor = false;
        public bool enableSteering = false;
        public bool enableSteeringLimit = false;

        public override string TideName => "Box3D.WheelJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            suspensionHertz = v.suspensionHertz;
            suspensionDampingRatio = v.suspensionDampingRatio;
            lowerSuspensionLimit = v.lowerSuspensionLimit;
            upperSuspensionLimit = v.upperSuspensionLimit;
            maxSpinTorque = v.maxSpinTorque;
            spinSpeed = v.spinSpeed;
            steeringHertz = v.steeringHertz;
            steeringDampingRatio = v.steeringDampingRatio;
            targetSteeringAngle = v.targetSteeringAngle;
            maxSteeringTorque = v.maxSteeringTorque;
            lowerSteeringLimit = v.lowerSteeringLimit;
            upperSteeringLimit = v.upperSteeringLimit;
            enableSuspensionSpring = v.enableSuspensionSpring;
            enableSuspensionLimit = v.enableSuspensionLimit;
            enableSpinMotor = v.enableSpinMotor;
            enableSteering = v.enableSteering;
            enableSteeringLimit = v.enableSteeringLimit;
        }

        // Tide's component Box3D.WheelJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.WheelJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float suspensionHertz;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float suspensionDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float lowerSuspensionLimit;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public float upperSuspensionLimit;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float maxSpinTorque;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float spinSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float steeringHertz;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float steeringDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float targetSteeringAngle;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public float maxSteeringTorque;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float lowerSteeringLimit;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public float upperSteeringLimit;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public bool enableSuspensionSpring;
            [global::System.Runtime.InteropServices.FieldOffset(49)] public bool enableSuspensionLimit;
            [global::System.Runtime.InteropServices.FieldOffset(50)] public bool enableSpinMotor;
            [global::System.Runtime.InteropServices.FieldOffset(51)] public bool enableSteering;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public bool enableSteeringLimit;
        }
    }
}
