// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.DistanceJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.DistanceJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/DistanceJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class DistanceJoint : global::Tide.Unity.TideComponent
    {
        public float length = 1f;
        public float lowerSpringForce = -9.99999996e+11f;
        public float upperSpringForce = 9.99999996e+11f;
        public float hertz = 0f;
        public float dampingRatio = 0f;
        public float minLength = 0f;
        public float maxLength = 1000000f;
        public float maxMotorForce = 0f;
        public float motorSpeed = 0f;
        public bool enableSpring = false;
        public bool enableLimit = false;
        public bool enableMotor = false;

        public override string TideName => "Box3D.DistanceJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            length = v.length;
            lowerSpringForce = v.lowerSpringForce;
            upperSpringForce = v.upperSpringForce;
            hertz = v.hertz;
            dampingRatio = v.dampingRatio;
            minLength = v.minLength;
            maxLength = v.maxLength;
            maxMotorForce = v.maxMotorForce;
            motorSpeed = v.motorSpeed;
            enableSpring = v.enableSpring;
            enableLimit = v.enableLimit;
            enableMotor = v.enableMotor;
        }

        // Tide's component Box3D.DistanceJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.DistanceJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float length;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float lowerSpringForce;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float upperSpringForce;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public float hertz;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float dampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float minLength;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float maxLength;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float maxMotorForce;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float motorSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public bool enableSpring;
            [global::System.Runtime.InteropServices.FieldOffset(37)] public bool enableLimit;
            [global::System.Runtime.InteropServices.FieldOffset(38)] public bool enableMotor;
        }
    }
}
