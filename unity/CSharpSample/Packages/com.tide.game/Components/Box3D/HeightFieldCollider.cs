// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.HeightFieldCollider: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// <para>Tide's component Box3D.HeightFieldCollider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/HeightFieldCollider")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TideTerrain("heights", "holes", "columns", "rows", "scale", "minimumHeight", "maximumHeight")]
    public sealed partial class HeightFieldCollider : global::Tide.Unity.TideComponent
    {
        /// <summary>Row major: x + z * columns</summary>
        public global::System.Collections.Generic.List<float> heights = new global::System.Collections.Generic.List<float>();
        /// <summary>Optional: one byte per cell; nonzero means a hole</summary>
        public global::System.Collections.Generic.List<byte> holes = new global::System.Collections.Generic.List<byte>();
        public int columns = 0;
        public int rows = 0;
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 scale = new global::UnityEngine.Vector3(1f, 1f, 1f);
        public float minimumHeight = 0f;
        public float maximumHeight = 1f;
        public float friction = 0.600000024f;
        public float bounce = 0f;

        public override string TideName => "Box3D.HeightFieldCollider";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            heights = global::Tide.Unity.TideRead.List<float, float>(packet, runner, v.heights.handle, (e0, p0, r0) => e0, heights);
            holes = global::Tide.Unity.TideRead.List<byte, byte>(packet, runner, v.holes.handle, (e0, p0, r0) => e0, holes);
            columns = v.columns;
            rows = v.rows;
            scale = v.scale;
            scale = global::Tide.Unity.TideScale.Unscale(scale, transform, global::Tide.Unity.TideScale.By.AbsScale);
            minimumHeight = v.minimumHeight;
            maximumHeight = v.maximumHeight;
            friction = v.friction;
            bounce = v.bounce;
        }

        // Tide's component Box3D.HeightFieldCollider, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.HeightFieldCollider")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideList heights;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList holes;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int columns;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public int rows;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public global::UnityEngine.Vector3 scale;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public float minimumHeight;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float maximumHeight;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public float friction;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public float bounce;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public int cache;
        }
    }
}
