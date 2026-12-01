// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.Part: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// The entity's shapes are on another entity's body: `of`'s. An entity has one
    /// shape of each kind at most, so a body of several boxes is a body and a part
    /// for each box past its first. A part is an entity of its own: destroying it
    /// takes its shapes off the body, and it's destroyed with the body. One whose
    /// `of` has no body when its shapes would be made is destroyed too.
    /// <para>Tide's component Box3D.Part, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/Part")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    [global::Tide.Unity.TidePart("of")]
    public sealed partial class Part : global::Tide.Unity.TideComponent, global::Tide.Unity.ITidePart
    {
        /// <summary>The body it's part of</summary>
        public global::UnityEngine.GameObject of;

        public override string TideName => "Box3D.Part";

        // The GameObject of the body its entity is a part of, for the shapes beside it (TideParts)
        global::UnityEngine.GameObject global::Tide.Unity.ITidePart.TidePartOf => of;

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            of = runner.GameObjectOf(v.of);
        }

        // Tide's component Box3D.Part, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Part")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 72)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId of;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long box;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public long sphere;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public long capsule;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public long mesh;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public long hull;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public long heightField;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public long body;
        }
    }
}
