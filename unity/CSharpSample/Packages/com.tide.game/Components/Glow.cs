// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring
{
    // Tide's component Glow: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// A component declared in Tide, which the game's C# uses as Tide.Game.Glow: how high the crate Box3D drops is
    /// <para>Tide's component Glow, declared in Assets/Tide/Glow.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Glow")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Glow : global::Tide.Unity.TideComponent
    {
        public float level = 1f;

        public override string TideName => "Glow";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            level = v.level;
        }

        // Tide's component Glow, as the game's C lays it out
        [global::Tide.Unity.TideType("Glow")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float level;
        }
    }
}
