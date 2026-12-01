// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Depths: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// A multisampled target's depth, which Unity resolves to one sample a pixel for a frag to read: a cube drawn into it,
    /// its depth shown at the bottom left, darker where the cube is nearer than the far limit
    /// <para>Tide's singleton Depths, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Depths")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Depths : global::Tide.Unity.TideSingletonComponent
    {
        public bool made = false;

        public override string TideName => "Depths";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            made = v.made;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 48) = made;
        }

        protected override uint ValueSize => 56u;

        // Tide's struct Depths, as the game's C lays it out
        [global::Tide.Unity.TideType("Depths")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 56)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public fixed byte image[24]; // RenderTarget: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(24)] public fixed byte depth[24]; // DepthTexture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(48)] public bool made;
        }
    }
}
