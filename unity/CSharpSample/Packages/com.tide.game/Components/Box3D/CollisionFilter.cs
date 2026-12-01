// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.CollisionFilter: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// Shared by the shapes on this entity, including a Part's shapes. Categories
    /// and masks are bit sets. Equal nonzero groups override the masks: positive
    /// groups collide and negative groups do not. Sensors never see other sensors.
    /// <para>Tide's component Box3D.CollisionFilter, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/CollisionFilter")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class CollisionFilter : global::Tide.Unity.TideComponent
    {
        public long category = 1L;
        public long mask = -1L;
        public int group = 0;

        public override string TideName => "Box3D.CollisionFilter";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            category = v.category;
            mask = v.mask;
            group = v.group;
        }

        // Tide's component Box3D.CollisionFilter, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.CollisionFilter")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long category;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long mask;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int group;
        }
    }
}
