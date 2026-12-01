// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Authoring.Box3D
{
    // Tide's component Box3D.Body: its fields as authored outside Play, its entity's values in Play (TideComponent)
    /// <summary>
    /// A rigid body. Its place and speeds are Box3D's after each step, and a system
    /// that writes them moves the body: the next step starts from what they say.
    /// How it's to be (its type, how gravity pulls on it, how it slows and whether
    /// it's a bullet) is what code says, when it's spawned or later: the next step
    /// has it that way.
    ///
    /// Whether it's asleep is Box3D's after each step too: at rest, and stepped no
    /// more until something wakes it. A system that writes `asleep` puts the body
    /// to sleep or wakes it, at the next step, and one spawned with it starts
    /// asleep. Box3D sleeps and wakes bodies an island at a time, the bodies that
    /// touch each other, so a body that's put to sleep takes what it touches with
    /// it, and one that's woken wakes what it fell asleep with. What code puts to
    /// sleep in a tick is asleep as that tick's step starts, whatever else it wrote
    /// into it or into the others that tick.
    ///
    /// Where it is and how it's turned are said to be that, for views: when the
    /// server corrects where this machine had a body, they see it get there over a
    /// few frames, turning the short way. It changes nothing of the match.
    /// <para>Tide's component Box3D.Body, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::UnityEngine.AddComponentMenu("Tide/Box3D/Body")]
    [global::UnityEngine.DisallowMultipleComponent]
    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]
    public sealed partial class Body : global::Tide.Unity.TideComponent
    {
        public global::Tide.Game.Box3D.BodyType type = (global::Tide.Game.Box3D.BodyType)2;
        /// <summary>Where it is: in a sharded world, which shard has it</summary>
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Vector3 position = new global::UnityEngine.Vector3(0f, 0f, 0f);
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Quaternion rotation = new global::UnityEngine.Quaternion(0f, 0f, 0f, 1f);
        public global::UnityEngine.Vector3 velocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        /// <summary>Around each axis, in radians a second</summary>
        public global::UnityEngine.Vector3 angularVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        /// <summary>Given to the body at the next step, once</summary>
        public global::UnityEngine.Vector3 impulse = new global::UnityEngine.Vector3(0f, 0f, 0f);
        /// <summary>The same, around</summary>
        public global::UnityEngine.Vector3 angularImpulse = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public float gravityScale = 1f;
        public float linearDamping = 0f;
        public float angularDamping = 0f;
        /// <summary>
        /// The package's own: where the last step left the body, which is how
        /// what's written since is told, without asking Box3D
        /// </summary>
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Vector3 stepPosition = new global::UnityEngine.Vector3(0f, 0f, 0f);
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Quaternion stepRotation = new global::UnityEngine.Quaternion(0f, 0f, 0f, 1f);
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Vector3 stepVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::UnityEngine.Vector3 stepAngularVelocity = new global::UnityEngine.Vector3(0f, 0f, 0f);
        public bool bullet = false;
        /// <summary>
        /// The package's own: what Box3D has of how the body is to be, which is how
        /// a type, a scale, a damping or a bullet that's written later is told
        /// </summary>
        [global::UnityEngine.HideInInspector] // Its package's own
        public bool stepBullet = false;
        /// <summary>At rest, and not stepped until something wakes it: never so for a static body</summary>
        public bool asleep = false;
        /// <summary>
        /// The package's own: whether the last step left it asleep, which is how
        /// an `asleep` that code wrote since is told
        /// </summary>
        [global::UnityEngine.HideInInspector] // Its package's own
        public bool stepAsleep = false;
        [global::UnityEngine.HideInInspector] // Its package's own
        public global::Tide.Game.Box3D.BodyType stepType = (global::Tide.Game.Box3D.BodyType)2;
        [global::UnityEngine.HideInInspector] // Its package's own
        public float stepGravityScale = 1f;
        [global::UnityEngine.HideInInspector] // Its package's own
        public float stepLinearDamping = 0f;
        [global::UnityEngine.HideInInspector] // Its package's own
        public float stepAngularDamping = 0f;
        /// <summary>Opt this body and all its shapes into bounded collider history</summary>
        public bool rewind = false;

        public override string TideName => "Box3D.Body";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            type = v.type;
            position = v.position;
            rotation = v.rotation;
            velocity = v.velocity;
            angularVelocity = v.angularVelocity;
            impulse = v.impulse;
            angularImpulse = v.angularImpulse;
            gravityScale = v.gravityScale;
            linearDamping = v.linearDamping;
            angularDamping = v.angularDamping;
            stepPosition = v.stepPosition;
            stepRotation = v.stepRotation;
            stepVelocity = v.stepVelocity;
            stepAngularVelocity = v.stepAngularVelocity;
            bullet = v.bullet;
            stepBullet = v.stepBullet;
            asleep = v.asleep;
            stepAsleep = v.stepAsleep;
            stepType = v.stepType;
            stepGravityScale = v.stepGravityScale;
            stepLinearDamping = v.stepLinearDamping;
            stepAngularDamping = v.stepAngularDamping;
            rewind = v.rewind;
        }

        // Tide's component Box3D.Body, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Body")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 176)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long id;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Game.Box3D.BodyType type;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 position;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public global::UnityEngine.Quaternion rotation;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public global::UnityEngine.Vector3 velocity;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public global::UnityEngine.Vector3 angularVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::UnityEngine.Vector3 impulse;
            [global::System.Runtime.InteropServices.FieldOffset(76)] public global::UnityEngine.Vector3 angularImpulse;
            [global::System.Runtime.InteropServices.FieldOffset(88)] public float gravityScale;
            [global::System.Runtime.InteropServices.FieldOffset(92)] public float linearDamping;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public float angularDamping;
            [global::System.Runtime.InteropServices.FieldOffset(100)] public global::UnityEngine.Vector3 stepPosition;
            [global::System.Runtime.InteropServices.FieldOffset(112)] public global::UnityEngine.Quaternion stepRotation;
            [global::System.Runtime.InteropServices.FieldOffset(128)] public global::UnityEngine.Vector3 stepVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(140)] public global::UnityEngine.Vector3 stepAngularVelocity;
            [global::System.Runtime.InteropServices.FieldOffset(152)] public bool bullet;
            [global::System.Runtime.InteropServices.FieldOffset(153)] public bool stepBullet;
            [global::System.Runtime.InteropServices.FieldOffset(154)] public bool asleep;
            [global::System.Runtime.InteropServices.FieldOffset(155)] public bool stepAsleep;
            [global::System.Runtime.InteropServices.FieldOffset(156)] public global::Tide.Game.Box3D.BodyType stepType;
            [global::System.Runtime.InteropServices.FieldOffset(160)] public float stepGravityScale;
            [global::System.Runtime.InteropServices.FieldOffset(164)] public float stepLinearDamping;
            [global::System.Runtime.InteropServices.FieldOffset(168)] public float stepAngularDamping;
            [global::System.Runtime.InteropServices.FieldOffset(172)] public bool rewind;
            [global::System.Runtime.InteropServices.FieldOffset(173)] public bool settingsApplied;
        }
    }
}
