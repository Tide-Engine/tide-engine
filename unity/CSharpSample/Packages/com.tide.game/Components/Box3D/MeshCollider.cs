// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.MeshCollider: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// An indexed triangle surface on a static body. Indices are zero-based triples,
    /// counterclockwise from the front. Scale and then offset apply in body space.
    /// Geometry and material changes apply at the next physics step.
    /// <para>Tide's component Box3D.MeshCollider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/MeshCollider")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TideMesh("vertices", "indices", "scale", "offset")]
    public sealed partial class MeshCollider : global::Tide.Unity.TideComponent
    {
        public global::System.Collections.Generic.List<global::UnityEngine.Vector3> vertices = new global::System.Collections.Generic.List<global::UnityEngine.Vector3>();
        public global::System.Collections.Generic.List<int> indices = new global::System.Collections.Generic.List<int>();
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 scale = new global::UnityEngine.Vector3(1f, 1f, 1f);
        [global::UnityEngine.Tooltip("By the GameObject's scale, as a collider's size is")]
        public global::UnityEngine.Vector3 offset = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public float friction = 0.600000024f;
        public float bounce = 0f;

        public override string TideName => "Box3D.MeshCollider";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            vertices = global::Tide.Unity.TideRead.List<global::UnityEngine.Vector3, global::UnityEngine.Vector3>(packet, runner, v.vertices.handle, (e0, p0, r0) => e0, vertices);
            indices = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v.indices.handle, (e0, p0, r0) => e0, indices);
            scale = v.scale;
            scale = global::Tide.Unity.TideScale.Unscale(scale, transform, global::Tide.Unity.TideScale.By.Scale);
            offset = v.offset;
            offset = global::Tide.Unity.TideParts.Placed(offset, this, global::Tide.Unity.TideScale.By.Scale);
            friction = v.friction;
            bounce = v.bounce;
        }

        // Tide's component Box3D.MeshCollider, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.MeshCollider")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideList vertices;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList indices;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Vector3 scale;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Vector3 offset;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float friction;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public float bounce;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public int cache;
        }
    }
}
