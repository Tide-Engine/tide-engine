// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.Box: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// A box on the entity's body, `size` wide, high and deep around `offset`.
    /// <para>Tide's component Box3D.Box, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/Box")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TideShape("box", "size", "offset", "")]
    public sealed partial class Box : global::Tide.Unity.TideComponent
    {
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 size = new global::UnityEngine.Vector3(1f, 1f, 1f);
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 offset = new global::UnityEngine.Vector3(0f, 0f, 0f);
        /// <summary>Water's, in kilograms a cubic meter</summary>
        public float density = 1000f;
        public float friction = 0.600000024f;
        public float bounce = 0f;
        /// <summary>Bodies pass through it, and it sends Touched and Parted for the ones in it</summary>
        public bool sensor = false;

        public override string TideName => "Box3D.Box";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            size = v.size;
            size = global::Tide.Unity.TideScale.Unscale(size, transform, global::Tide.Unity.TideScale.By.AbsScale);
            offset = v.offset;
            offset = global::Tide.Unity.TideParts.Placed(offset, this, global::Tide.Unity.TideScale.By.Scale);
            density = v.density;
            friction = v.friction;
            bounce = v.bounce;
            sensor = v.sensor;
        }

        // Tide's component Box3D.Box, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Box")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 44)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 size;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 offset;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float density;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float friction;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float bounce;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public bool sensor;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public int cache;
        }
    }
}
