// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Balls
{
    // Tide's component Balls.Body: its fields as authored outside Play, its entity's values in Play (TideComponent)
    [global::UnityEngine.AddComponentMenu("Tide/Balls/Body")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Body : global::Tide.Unity.TideComponent
    {
        public global::UnityEngine.Vector2 position = new global::UnityEngine.Vector2(0f, 0f);
        public global::UnityEngine.Vector2 velocity = new global::UnityEngine.Vector2(0f, 0f);
        public float radius = 20f;

        public override string TideName => "Balls.Body";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            position = v.position;
            velocity = v.velocity;
            radius = v.radius;
        }

        // Tide's component Balls.Body, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Body")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 20)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 position;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Vector2 velocity;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float radius;
        }
    }
}
