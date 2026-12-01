// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Badge: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// A render target Tide draws into, shown at the top right (yellow over its top left, green elsewhere), and stencil:
    /// a circle storing 1 where it is, and a cyan square drawn only there
    /// <para>Tide's singleton Badge, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Badge")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Badge : global::Tide.Unity.TideSingletonComponent
    {
        public bool made = false;

        public override string TideName => "Badge";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            made = v.made;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 24) = made;
        }

        protected override uint ValueSize => 32u;

        // Tide's struct Badge, as the game's C lays it out
        [global::Tide.Unity.TideType("Badge")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public fixed byte image[24]; // RenderTarget: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(24)] public bool made;
        }
    }
}
