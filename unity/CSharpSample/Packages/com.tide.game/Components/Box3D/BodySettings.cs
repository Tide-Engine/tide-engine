// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.BodySettings: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// Optional controls beyond Body's pose, speeds and impulses. Forces are world
    /// space, applied at the center of mass for one tick, and then cleared.
    /// <para>Tide's component Box3D.BodySettings, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/BodySettings")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class BodySettings : global::Tide.Unity.TideComponent
    {
        public global::UnityEngine.Vector3 force = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::UnityEngine.Vector3 torque = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public float sleepSpeed = 0.0500000007f;
        public float safetyFactor = 0.5f;
        public bool enabled = true;
        public bool sleeping = true;
        public bool lockPositionX = false;
        public bool lockPositionY = false;
        public bool lockPositionZ = false;
        public bool lockRotationX = false;
        public bool lockRotationY = false;
        public bool lockRotationZ = false;
        public bool fastRotation = false;
        public bool contactRecycling = true;

        public override string TideName => "Box3D.BodySettings";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            force = v.force;
            torque = v.torque;
            sleepSpeed = v.sleepSpeed;
            safetyFactor = v.safetyFactor;
            enabled = v.enabled;
            sleeping = v.sleeping;
            lockPositionX = v.lockPositionX;
            lockPositionY = v.lockPositionY;
            lockPositionZ = v.lockPositionZ;
            lockRotationX = v.lockRotationX;
            lockRotationY = v.lockRotationY;
            lockRotationZ = v.lockRotationZ;
            fastRotation = v.fastRotation;
            contactRecycling = v.contactRecycling;
        }

        // Tide's component Box3D.BodySettings, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.BodySettings")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 44)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 force;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 torque;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float sleepSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float safetyFactor;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public bool enabled;
            [global::System.Runtime.InteropServices.FieldOffset(33)] public bool sleeping;
            [global::System.Runtime.InteropServices.FieldOffset(34)] public bool lockPositionX;
            [global::System.Runtime.InteropServices.FieldOffset(35)] public bool lockPositionY;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public bool lockPositionZ;
            [global::System.Runtime.InteropServices.FieldOffset(37)] public bool lockRotationX;
            [global::System.Runtime.InteropServices.FieldOffset(38)] public bool lockRotationY;
            [global::System.Runtime.InteropServices.FieldOffset(39)] public bool lockRotationZ;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public bool fastRotation;
            [global::System.Runtime.InteropServices.FieldOffset(41)] public bool contactRecycling;
        }
    }
}
