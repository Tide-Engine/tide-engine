// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's component Flame: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// This machine's local entities of Unity's scenes and prefabs, and of a prefab of Tide's (OutdoorTests): Outdoors'
    /// `glade` has local code load Glade.unity's contents (its Lantern and Wick show through the scene's own GameObjects, as a
    /// match scene's do), `lamp` Lamp.prefab (a Spark, authored with one of Unity's textures, which Sparking reads the size
    /// of), and `torch` spawns Torch.tprefab's, which a view rule naming Torch shows
    /// <para>Tide's component Flame, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Flame")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Flame : global::Tide.Unity.TideComponent
    {
        /// <summary>
        /// This machine's local entities of Unity's scenes and prefabs, and of a prefab of Tide's (OutdoorTests): Outdoors'
        /// `glade` has local code load Glade.unity's contents (its Lantern and Wick show through the scene's own GameObjects, as a
        /// match scene's do), `lamp` Lamp.prefab (a Spark, authored with one of Unity's textures, which Sparking reads the size
        /// of), and `torch` spawns Torch.tprefab's, which a view rule naming Torch shows
        /// </summary>
        public float size = 1f;

        public override string TideName => "Flame";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            size = v.size;
        }

        // Tide's component Flame, as the game's C lays it out
        [global::Tide.Unity.TideType("Flame")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float size;
        }
    }
}
