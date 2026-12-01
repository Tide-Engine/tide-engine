// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Authoring
{
    // Tide's local singleton Outdoors: its fields as authored, which the game's takes as it starts or this one's scene
    // loads, and its values in Play, which an edit there writes again (TideSingletonComponent)
    /// <summary>
    /// <para>Tide's singleton Outdoors, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Outdoors")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Outdoors : global::Tide.Unity.TideSingletonComponent
    {
        public bool glade = false;
        public global::UnityEngine.GameObject gladeRoot;
        public bool lamp = false;
        public global::UnityEngine.GameObject lampRoot;
        public bool torch = false;
        public global::UnityEngine.GameObject torchRoot;

        public override string TideName => "Outdoors";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            glade = v.glade;
            gladeRoot = runner.GameObjectOf(v.gladeRoot);
            lamp = v.lamp;
            lampRoot = runner.GameObjectOf(v.lampRoot);
            torch = v.torch;
            torchRoot = runner.GameObjectOf(v.torchRoot);
        }

        protected override unsafe void WriteValue(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 0) = glade;
            if (gladeRoot != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 8) = writer.LocalEntity(gladeRoot);
            *(bool*)(into + 24) = lamp;
            if (lampRoot != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 32) = writer.LocalEntity(lampRoot);
            *(bool*)(into + 48) = torch;
            if (torchRoot != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 56) = writer.LocalEntity(torchRoot);
        }

        protected override uint ValueSize => 72u;

        // Tide's struct Outdoors, as the game's C lays it out
        [global::Tide.Unity.TideType("Outdoors")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 72)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public bool glade;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideLocalEntityId gladeRoot;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public bool lamp;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideLocalEntityId lampRoot;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public bool torch;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public global::Tide.Unity.TideLocalEntityId torchRoot;
        }
    }
}
