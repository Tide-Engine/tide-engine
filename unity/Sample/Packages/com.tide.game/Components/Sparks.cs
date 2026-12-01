// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Sparks: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// <para>Tide's singleton Sparks, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Sparks")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Sparks : global::Tide.Unity.TideSingletonComponent
    {
        /// <summary>Which a script finds the GameObject of (runner.GameObjectOf)</summary>
        public global::UnityEngine.GameObject first;
        public int lit = 0;

        public override string TideName => "Sparks";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            first = runner.GameObjectOf(v.first);
            lit = v.lit;
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (first != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 0) = writer.LocalEntity(first);
            *(int*)(into + 16) = lit;
        }

        protected override uint ValueSize => 24u;

        // Tide's struct Sparks, as the game's C lays it out
        [global::Tide.Unity.TideType("Sparks")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideLocalEntityId first;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int lit;
        }
    }
}
