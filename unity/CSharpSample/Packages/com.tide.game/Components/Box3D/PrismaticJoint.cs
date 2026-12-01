// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.PrismaticJoint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.PrismaticJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/PrismaticJoint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class PrismaticJoint : global::Tide.Unity.TideComponent
    {
        public float hertz = 0f;
        public float dampingRatio = 0f;
        public float targetTranslation = 0f;
        public float lowerTranslation = 0f;
        public float upperTranslation = 0f;
        public float maxMotorForce = 0f;
        public float motorSpeed = 0f;
        public bool enableSpring = false;
        public bool enableLimit = false;
        public bool enableMotor = false;

        public override string TideName => "Box3D.PrismaticJoint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            hertz = v.hertz;
            dampingRatio = v.dampingRatio;
            targetTranslation = v.targetTranslation;
            lowerTranslation = v.lowerTranslation;
            upperTranslation = v.upperTranslation;
            maxMotorForce = v.maxMotorForce;
            motorSpeed = v.motorSpeed;
            enableSpring = v.enableSpring;
            enableLimit = v.enableLimit;
            enableMotor = v.enableMotor;
        }

        // Tide's component Box3D.PrismaticJoint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.PrismaticJoint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float hertz;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float dampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float targetTranslation;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public float lowerTranslation;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float upperTranslation;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float maxMotorForce;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float motorSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public bool enableSpring;
            [global::System.Runtime.InteropServices.FieldOffset(29)] public bool enableLimit;
            [global::System.Runtime.InteropServices.FieldOffset(30)] public bool enableMotor;
        }
    }
}
