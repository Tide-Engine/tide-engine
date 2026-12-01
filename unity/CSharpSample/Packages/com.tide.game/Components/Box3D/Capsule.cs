// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.Capsule: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// A capsule on the entity's body, standing along its y: `height` from end to
    /// end, round ends included.
    /// <para>Tide's component Box3D.Capsule, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/Capsule")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TideShape("capsule", "radius", "offset", "height")]
    public sealed partial class Capsule : global::Tide.Unity.TideComponent
    {
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public float radius = 0.5f;
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public float height = 2f;
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 offset = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public float density = 1000f;
        public float friction = 0.600000024f;
        public float bounce = 0f;
        public bool sensor = false;

        public override string TideName => "Box3D.Capsule";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            radius = v.radius;
            radius = global::Tide.Unity.TideScale.Unscale(radius, transform, global::Tide.Unity.TideScale.By.LargestScaleXZ);
            height = v.height;
            height = global::Tide.Unity.TideScale.Unscale(height, transform, global::Tide.Unity.TideScale.By.ScaleY);
            offset = v.offset;
            offset = global::Tide.Unity.TideParts.Placed(offset, this, global::Tide.Unity.TideScale.By.Scale);
            density = v.density;
            friction = v.friction;
            bounce = v.bounce;
            sensor = v.sensor;
        }

        // Tide's component Box3D.Capsule, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Capsule")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float radius;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float height;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Vector3 offset;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float density;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float friction;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float bounce;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public bool sensor;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public int cache;
        }
    }
}
