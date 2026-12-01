// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Plates: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// <para>Tide's singleton Plates, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Plates")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Plates : global::Tide.Unity.TideSingletonComponent
    {
        public global::System.Collections.Generic.List<global::Tide.Authoring.PlateCorner> corners = new global::System.Collections.Generic.List<global::Tide.Authoring.PlateCorner>();
        public global::System.Collections.Generic.List<int> faces = new global::System.Collections.Generic.List<int>();

        public override string TideName => "Plates";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            corners = global::Tide.Unity.TideRead.List<global::Tide.Authoring.PlateCorner.Value, global::Tide.Authoring.PlateCorner>(packet, runner, v.corners.handle, (e0, p0, r0) => global::Tide.Authoring.PlateCorner.From(e0, p0, r0), corners);
            faces = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v.faces.handle, (e0, p0, r0) => e0, faces);
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideList*)(into + 0) = writer.List<global::Tide.Authoring.PlateCorner, global::Tide.Authoring.PlateCorner.Value>(corners, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List(faces);
        }

        protected override uint ValueSize => 16u;

        // Tide's struct Plates, as the game's C lays it out
        [global::Tide.Unity.TideType("Plates")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideList corners;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList faces;
        }
    }
}
