// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.Joint: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// ---------------------------------------------------------------------------
    /// Joints are entities with Joint and exactly one type's settings component.
    /// Anchors and rotations are local to the corresponding body's origin.
    /// <para>Tide's component Box3D.Joint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/Joint")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TideJoint("a", "b", "anchorA", "anchorB", "rotationA", "rotationB")]
    public sealed partial class Joint : global::Tide.Unity.TideComponent
    {
        /// <summary>The bodies it joins, which in a sharded world are kept on one shard with it</summary>
        public global::UnityEngine.GameObject a;
        public global::UnityEngine.GameObject b;
        public global::UnityEngine.Vector3 anchorA = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::UnityEngine.Vector3 anchorB = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public global::UnityEngine.Quaternion rotationA = new global::UnityEngine.Quaternion(0f, 0f, 0f, 1f);
        public global::UnityEngine.Quaternion rotationB = new global::UnityEngine.Quaternion(0f, 0f, 0f, 1f);
        public float constraintHertz = 60f;
        public float constraintDampingRatio = 2f;
        public bool enabled = true;
        public bool collideConnected = false;
        /// <summary>Read back after the step, in newtons</summary>
        [global::System.NonSerialized, global::Tide.Unity.TideReadBack] public global::UnityEngine.Vector3 force;
        /// <summary>Read back after the step, in newton meters</summary>
        [global::System.NonSerialized, global::Tide.Unity.TideReadBack] public global::UnityEngine.Vector3 torque;

        public override string TideName => "Box3D.Joint";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            a = runner.GameObjectOf(v.a);
            b = runner.GameObjectOf(v.b);
            anchorA = v.anchorA;
            anchorB = v.anchorB;
            rotationA = v.rotationA;
            rotationB = v.rotationB;
            constraintHertz = v.constraintHertz;
            constraintDampingRatio = v.constraintDampingRatio;
            enabled = v.enabled;
            collideConnected = v.collideConnected;
            force = v.force;
            torque = v.torque;
        }

        // Tide's component Box3D.Joint, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Joint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 136)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId a;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId b;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::UnityEngine.Vector3 anchorA;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public global::UnityEngine.Vector3 anchorB;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public global::UnityEngine.Quaternion rotationA;
            [global::System.Runtime.InteropServices.FieldOffset(72)] public global::UnityEngine.Quaternion rotationB;
            [global::System.Runtime.InteropServices.FieldOffset(88)] public float constraintHertz;
            [global::System.Runtime.InteropServices.FieldOffset(92)] public float constraintDampingRatio;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public bool enabled;
            [global::System.Runtime.InteropServices.FieldOffset(97)] public bool collideConnected;
            [global::System.Runtime.InteropServices.FieldOffset(104)] public long id;
            [global::System.Runtime.InteropServices.FieldOffset(112)] public global::UnityEngine.Vector3 force;
            [global::System.Runtime.InteropServices.FieldOffset(124)] public global::UnityEngine.Vector3 torque;
        }
    }
}
