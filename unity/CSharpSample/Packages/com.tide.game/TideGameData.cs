// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game.Box3D
{
    /// <summary>
    /// What a ray or a shape that's cast met first: the body's entity, the part
    /// its shape is on (the entity itself, for a shape of its own), where, the
    /// shape's surface there, and how far along the way from 0 to 1.
    /// <para>Tide's struct Box3D.QueryFilter, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct QueryFilter
    {
        public long category;
        public long mask;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.RayHit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct RayHit
    {
        public global::Tide.Entity entity;
        public global::Tide.Entity part;
        public global::Unity.Mathematics.float3 point;
        public global::Unity.Mathematics.float3 normal;
        public float fraction;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeRecord, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct ShapeRecord
    {
        public global::Tide.Entity owner;
        public long body;
        public long shape;
        public global::System.Collections.Generic.List<byte> source;
        public int kind;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeSlots, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct ShapeSlots
    {
        public int box;
        public int sphere;
        public int capsule;
        public int mesh;
        public int hull;
        public int heightField;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeChange, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct ShapeChange
    {
        public global::Tide.Entity owner;
        public long body;
        public long before;
        public long after;
        public int kind;
        public bool sensor;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// The package's own: what its systems and its questions pass to C and back
    /// <para>Tide's struct Box3D.Contact, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Contact
    {
        public long a;
        public long b;
        public long shapeA;
        public long shapeB;
        public bool began;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.Strike, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Strike
    {
        public long a;
        public long b;
        public global::Unity.Mathematics.float3 point;
        public global::Unity.Mathematics.float3 normal;
        public float speed;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.Found, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Found
    {
        public long body;
        public long shape;
        public global::Unity.Mathematics.float3 point;
        public global::Unity.Mathematics.float3 normal;
        public float fraction;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// An entity's sensors: Box3D's handle to each of its shapes that is one
    /// <para>Tide's struct Box3D.Sensors, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Sensors
    {
        public long box;
        public long sphere;
        public long capsule;
        public long hull;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// A copy of another shard's body near this one's border, and when it was last seen
    /// <para>Tide's struct Box3D.Copy, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Copy
    {
        public long body;
        public int tick;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// ...and a part whose shapes are on a copy, and when it was last seen
    /// <para>Tide's struct Box3D.CopyPart, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct CopyPart
    {
        public global::Tide.Entity of;
        public long body;
        public int tick;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// The box a body's shapes cover, by Box's handle
    /// <para>Tide's struct Box3D.Span, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Span
    {
        public global::Unity.Mathematics.float3 lo;
        public global::Unity.Mathematics.float3 hi;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Immutable geometry records: local shape points and the body's pose.
    /// <para>Tide's struct Box3D.Collider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Collider
    {
        public long body;
        public long shape;
        public global::Tide.Entity entity;
        public global::Tide.Entity part;
        public int snaps;
        public global::Unity.Mathematics.float3 position;
        public global::Unity.Mathematics.quaternion rotation;
        [global::Tide.Length(8)] public global::Unity.Mathematics.float3[] points;
        public int count;
        public float radius;
        public bool sensor;
        /// <summary>One-based index in the accompanying hull geometry list</summary>
        public int geometry;
        public long category;
        public long mask;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.HullGeometry, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct HullGeometry
    {
        [global::Tide.Length(128)] public global::Unity.Mathematics.float3[] points;
        [global::Tide.Length(128)] public global::Unity.Mathematics.float4[] planes;
        public int count;
        public int faces;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.HistoryFrame, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct HistoryFrame
    {
        public int tick;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.Collider> colliders;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.HullGeometry> hulls;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.SceneBounds, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SceneBounds
    {
        public global::Unity.Mathematics.float3 min;
        public global::Unity.Mathematics.float3 max;
        public bool valid;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.SceneNode, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SceneNode
    {
        public global::Unity.Mathematics.float3 min;
        public global::Unity.Mathematics.float3 max;
        public int collider;
        public int next;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// A detached read-only query scene. Preparing it never moves live bodies.
    /// <para>Tide's struct Box3D.Query, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Query
    {
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.Collider> colliders;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.SceneNode> nodes;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.HullGeometry> hulls;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Temporary query results retain the collider key while sorting. Adjacent
    /// candidates of a mesh share that key, so only its nearest triangle is kept.
    /// <para>Tide's struct Box3D.SceneHit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SceneHit
    {
        /// <summary>
        /// Temporary query results retain the collider key while sorting. Adjacent
        /// candidates of a mesh share that key, so only its nearest triangle is kept.
        /// </summary>
        public long shape;
        /// <summary>
        /// Temporary query results retain the collider key while sorting. Adjacent
        /// candidates of a mesh share that key, so only its nearest triangle is kept.
        /// </summary>
        public global::Tide.Game.Box3D.RayHit hit;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.SceneLeaf, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SceneLeaf
    {
        public global::Tide.Game.Box3D.SceneBounds bounds;
        public int collider;
        public float key;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's struct Box3D.SceneBranch, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SceneBranch
    {
        public int first;
        public int count;
    }
}
namespace Tide.Game.Box3D
{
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
    public partial struct Body : global::Tide.IComponent
    {
        /// <summary>Box3D's own handle: 0 until the body's first step, and on a shard it came to</summary>
        public long id;
        public global::Tide.Game.Box3D.BodyType type;
        /// <summary>Where it is: in a sharded world, which shard has it</summary>
        public global::Unity.Mathematics.float3 position;
        [global::Tide.Default(0f, 0f, 0f, 1f)] public global::Unity.Mathematics.quaternion rotation;
        public global::Unity.Mathematics.float3 velocity;
        /// <summary>Around each axis, in radians a second</summary>
        public global::Unity.Mathematics.float3 angularVelocity;
        /// <summary>Given to the body at the next step, once</summary>
        public global::Unity.Mathematics.float3 impulse;
        /// <summary>The same, around</summary>
        public global::Unity.Mathematics.float3 angularImpulse;
        [global::Tide.Default(1f)] public float gravityScale;
        public float linearDamping;
        public float angularDamping;
        /// <summary>
        /// The package's own: where the last step left the body, which is how
        /// what's written since is told, without asking Box3D
        /// </summary>
        public global::Unity.Mathematics.float3 stepPosition;
        [global::Tide.Default(0f, 0f, 0f, 1f)] public global::Unity.Mathematics.quaternion stepRotation;
        public global::Unity.Mathematics.float3 stepVelocity;
        public global::Unity.Mathematics.float3 stepAngularVelocity;
        public bool bullet;
        /// <summary>
        /// The package's own: what Box3D has of how the body is to be, which is how
        /// a type, a scale, a damping or a bullet that's written later is told
        /// </summary>
        public bool stepBullet;
        /// <summary>At rest, and not stepped until something wakes it: never so for a static body</summary>
        public bool asleep;
        /// <summary>
        /// The package's own: whether the last step left it asleep, which is how
        /// an `asleep` that code wrote since is told
        /// </summary>
        public bool stepAsleep;
        public global::Tide.Game.Box3D.BodyType stepType;
        [global::Tide.Default(1f)] public float stepGravityScale;
        public float stepLinearDamping;
        public float stepAngularDamping;
        /// <summary>Opt this body and all its shapes into bounded collider history</summary>
        public bool rewind;
        /// <summary>The package's own: restore defaults if BodySettings is removed</summary>
        public bool settingsApplied;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// A box on the entity's body, `size` wide, high and deep around `offset`.
    /// <para>Tide's component Box3D.Box, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Box : global::Tide.IComponent
    {
        [global::Tide.Default(1f, 1f, 1f)] public global::Unity.Mathematics.float3 size;
        public global::Unity.Mathematics.float3 offset;
        /// <summary>Water's, in kilograms a cubic meter</summary>
        [global::Tide.Default(1000f)] public float density;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        /// <summary>Bodies pass through it, and it sends Touched and Parted for the ones in it</summary>
        public bool sensor;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// A sphere on the entity's body.
    /// <para>Tide's component Box3D.Sphere, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Sphere : global::Tide.IComponent
    {
        [global::Tide.Default(0.5f)] public float radius;
        public global::Unity.Mathematics.float3 offset;
        [global::Tide.Default(1000f)] public float density;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        public bool sensor;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// A capsule on the entity's body, standing along its y: `height` from end to
    /// end, round ends included.
    /// <para>Tide's component Box3D.Capsule, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Capsule : global::Tide.IComponent
    {
        [global::Tide.Default(0.5f)] public float radius;
        [global::Tide.Default(2f)] public float height;
        public global::Unity.Mathematics.float3 offset;
        [global::Tide.Default(1000f)] public float density;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        public bool sensor;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Optional controls beyond Body's pose, speeds and impulses. Forces are world
    /// space, applied at the center of mass for one tick, and then cleared.
    /// <para>Tide's component Box3D.BodySettings, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct BodySettings : global::Tide.IComponent
    {
        public global::Unity.Mathematics.float3 force;
        public global::Unity.Mathematics.float3 torque;
        [global::Tide.Default(0.0500000007f)] public float sleepSpeed;
        [global::Tide.Default(0.5f)] public float safetyFactor;
        [global::Tide.Default(true)] public bool enabled;
        [global::Tide.Default(true)] public bool sleeping;
        public bool lockPositionX;
        public bool lockPositionY;
        public bool lockPositionZ;
        public bool lockRotationX;
        public bool lockRotationY;
        public bool lockRotationZ;
        public bool fastRotation;
        [global::Tide.Default(true)] public bool contactRecycling;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Shared by the shapes on this entity, including a Part's shapes. Categories
    /// and masks are bit sets. Equal nonzero groups override the masks: positive
    /// groups collide and negative groups do not. Sensors never see other sensors.
    /// <para>Tide's component Box3D.CollisionFilter, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct CollisionFilter : global::Tide.IComponent
    {
        public long category;
        public long mask;
        public int group;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// An indexed triangle surface on a static body. Indices are zero-based triples,
    /// counterclockwise from the front. Scale and then offset apply in body space.
    /// Geometry and material changes apply at the next physics step.
    /// <para>Tide's component Box3D.MeshCollider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct MeshCollider : global::Tide.IComponent
    {
        public global::System.Collections.Generic.List<global::Unity.Mathematics.float3> vertices;
        public global::System.Collections.Generic.List<int> indices;
        [global::Tide.Default(1f, 1f, 1f)] public global::Unity.Mathematics.float3 scale;
        public global::Unity.Mathematics.float3 offset;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.HullCollider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct HullCollider : global::Tide.IComponent
    {
        public global::System.Collections.Generic.List<global::Unity.Mathematics.float3> vertices;
        [global::Tide.Default(1f, 1f, 1f)] public global::Unity.Mathematics.float3 scale;
        public global::Unity.Mathematics.float3 offset;
        [global::Tide.Default(1000f)] public float density;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        public bool sensor;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.HeightFieldCollider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct HeightFieldCollider : global::Tide.IComponent
    {
        /// <summary>Row major: x + z * columns</summary>
        public global::System.Collections.Generic.List<float> heights;
        /// <summary>Optional: one byte per cell; nonzero means a hole</summary>
        public global::System.Collections.Generic.List<byte> holes;
        public int columns;
        public int rows;
        [global::Tide.Default(1f, 1f, 1f)] public global::Unity.Mathematics.float3 scale;
        public float minimumHeight;
        [global::Tide.Default(1f)] public float maximumHeight;
        [global::Tide.Default(0.600000024f)] public float friction;
        public float bounce;
        /// <summary>The package's own attachment record</summary>
        public int cache;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// The entity's shapes are on another entity's body: `of`'s. An entity has one
    /// shape of each kind at most, so a body of several boxes is a body and a part
    /// for each box past its first. A part is an entity of its own: destroying it
    /// takes its shapes off the body, and it's destroyed with the body. One whose
    /// `of` has no body when its shapes would be made is destroyed too.
    /// <para>Tide's component Box3D.Part, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Part : global::Tide.IComponent
    {
        /// <summary>The body it's part of</summary>
        public global::Tide.Entity of;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long box;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long sphere;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long capsule;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long mesh;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long hull;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long heightField;
        /// <summary>The package's own: Box3D's handles to the shapes made for this entity</summary>
        public long body;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// ---------------------------------------------------------------------------
    /// Joints are entities with Joint and exactly one type's settings component.
    /// Anchors and rotations are local to the corresponding body's origin.
    /// <para>Tide's component Box3D.Joint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Joint : global::Tide.IComponent
    {
        /// <summary>The bodies it joins, which in a sharded world are kept on one shard with it</summary>
        public global::Tide.Entity a;
        public global::Tide.Entity b;
        public global::Unity.Mathematics.float3 anchorA;
        public global::Unity.Mathematics.float3 anchorB;
        [global::Tide.Default(0f, 0f, 0f, 1f)] public global::Unity.Mathematics.quaternion rotationA;
        [global::Tide.Default(0f, 0f, 0f, 1f)] public global::Unity.Mathematics.quaternion rotationB;
        [global::Tide.Default(60f)] public float constraintHertz;
        [global::Tide.Default(2f)] public float constraintDampingRatio;
        [global::Tide.Default(true)] public bool enabled;
        public bool collideConnected;
        /// <summary>The package's own native handle, zero before attachment</summary>
        public long id;
        /// <summary>Read back after the step, in newtons</summary>
        public global::Unity.Mathematics.float3 force;
        /// <summary>Read back after the step, in newton meters</summary>
        public global::Unity.Mathematics.float3 torque;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.DistanceJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct DistanceJoint : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float length;
        [global::Tide.Default(-9.99999996e+11f)] public float lowerSpringForce;
        [global::Tide.Default(9.99999996e+11f)] public float upperSpringForce;
        public float hertz;
        public float dampingRatio;
        public float minLength;
        [global::Tide.Default(1000000f)] public float maxLength;
        public float maxMotorForce;
        public float motorSpeed;
        public bool enableSpring;
        public bool enableLimit;
        public bool enableMotor;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.MotorJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct MotorJoint : global::Tide.IComponent
    {
        public global::Unity.Mathematics.float3 linearVelocity;
        public global::Unity.Mathematics.float3 angularVelocity;
        public float maxVelocityForce;
        public float maxVelocityTorque;
        public float linearHertz;
        public float linearDampingRatio;
        public float maxSpringForce;
        public float angularHertz;
        public float angularDampingRatio;
        public float maxSpringTorque;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.FilterJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct FilterJoint : global::Tide.IComponent
    {
        [global::Tide.Default(true)] public bool enabled;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.ParallelJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct ParallelJoint : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float hertz;
        [global::Tide.Default(1f)] public float dampingRatio;
        [global::Tide.Default(9.99999996e+11f)] public float maxTorque;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.PrismaticJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct PrismaticJoint : global::Tide.IComponent
    {
        public float hertz;
        public float dampingRatio;
        public float targetTranslation;
        public float lowerTranslation;
        public float upperTranslation;
        public float maxMotorForce;
        public float motorSpeed;
        public bool enableSpring;
        public bool enableLimit;
        public bool enableMotor;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.RevoluteJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct RevoluteJoint : global::Tide.IComponent
    {
        public float targetAngle;
        public float hertz;
        public float dampingRatio;
        public float lowerAngle;
        public float upperAngle;
        public float maxMotorTorque;
        public float motorSpeed;
        public bool enableSpring;
        public bool enableLimit;
        public bool enableMotor;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.SphericalJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct SphericalJoint : global::Tide.IComponent
    {
        public float hertz;
        public float dampingRatio;
        [global::Tide.Default(0f, 0f, 0f, 1f)] public global::Unity.Mathematics.quaternion targetRotation;
        public float coneAngle;
        public float lowerTwistAngle;
        public float upperTwistAngle;
        public float maxMotorTorque;
        public global::Unity.Mathematics.float3 motorVelocity;
        public bool enableSpring;
        public bool enableConeLimit;
        public bool enableTwistLimit;
        public bool enableMotor;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.WeldJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct WeldJoint : global::Tide.IComponent
    {
        public float linearHertz;
        public float angularHertz;
        public float linearDampingRatio;
        public float angularDampingRatio;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's component Box3D.WheelJoint, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct WheelJoint : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float suspensionHertz;
        [global::Tide.Default(0.699999988f)] public float suspensionDampingRatio;
        public float lowerSuspensionLimit;
        public float upperSuspensionLimit;
        public float maxSpinTorque;
        public float spinSpeed;
        [global::Tide.Default(1f)] public float steeringHertz;
        [global::Tide.Default(0.699999988f)] public float steeringDampingRatio;
        public float targetSteeringAngle;
        public float maxSteeringTorque;
        public float lowerSteeringLimit;
        public float upperSteeringLimit;
        [global::Tide.Default(true)] public bool enableSuspensionSpring;
        public bool enableSuspensionLimit;
        public bool enableSpinMotor;
        public bool enableSteering;
        public bool enableSteeringLimit;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A component declared in Tide, which the game's C# uses as Tide.Game.Glow: how high the crate Box3D drops is
    /// <para>Tide's component Glow, declared in Assets/Tide/Glow.tide.</para>
    /// </summary>
    public partial struct Glow : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float level;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Box3D's world. In a sharded world each shard keeps its own ([Native]) of
    /// the bodies it owns, and a body that goes to another shard is made there anew
    /// from its Body; the settings are the world's, as a game sets them.
    /// <para>Tide's singleton Box3D.Physics, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Physics : global::Tide.ISingleton
    {
        public global::Unity.Mathematics.float3 gravity;
        public int substeps;
        /// <summary>
        /// How the world steps, as Box3D has it unless a game says: how stiff two
        /// bodies that touch are held apart, in cycles a second, how fast that
        /// springing dies down (1 just stops it), and how fast two that overlap are
        /// pushed apart at most, in meters a second
        /// </summary>
        public float contactStiffness;
        public float contactDamping;
        public float contactSpeed;
        /// <summary>Slower than this, in meters a second, nothing bounces</summary>
        public float bounceSpeed;
        /// <summary>Faster than this, two bodies that meet are sent Hit</summary>
        public float hitSpeed;
        /// <summary>Bodies at rest fall asleep</summary>
        public bool sleeping;
        /// <summary>Made so far</summary>
        public int bodies;
        public int shapes;
        /// <summary>Which state `state` is, by all that was ever done to the world: what C's world is told apart by</summary>
        public long stamp;
        /// <summary>Box3D's whole state after the last step, as pages of the world's (tide/resident.h): C's alone</summary>
        public global::Tide.Resident state;
        /// <summary>The last tick stepped the world: nothing awake and nothing done to it, and it doesn't</summary>
        public bool moved;
        /// <summary>Bodies whose entities were destroyed, until the next step</summary>
        public global::System.Collections.Generic.List<long> gone;
        /// <summary>Each body's entity</summary>
        public global::System.Collections.Generic.Dictionary<long, global::Tide.Entity> owners;
        /// <summary>Parts' shapes whose entities were destroyed, until the next step</summary>
        public global::System.Collections.Generic.List<long> goneShapes;
        /// <summary>Each part's shape's entity</summary>
        public global::System.Collections.Generic.Dictionary<long, global::Tide.Entity> parts;
        /// <summary>The sensors of each entity that has any</summary>
        public global::System.Collections.Generic.Dictionary<global::Tide.Entity, global::Tide.Game.Box3D.Sensors> sensors;
        /// <summary>Native joints and their owning entities</summary>
        public global::System.Collections.Generic.Dictionary<long, global::Tide.Entity> joints;
        public float historyDt;
        public float historyLimit;
        public int historyTick;
        public global::System.Collections.Generic.Dictionary<long, bool> selected;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.Collider> pending;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.HistoryFrame> history;
        /// <summary>Native attachment records; the package's own</summary>
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.ShapeRecord> colliders;
        public global::System.Collections.Generic.Dictionary<global::Tide.Entity, global::Tide.Game.Box3D.ShapeSlots> colliderIndex;
        public global::System.Collections.Generic.List<int> freeColliders;
        public global::System.Collections.Generic.List<global::Tide.Game.Box3D.HullGeometry> pendingHulls;
        public global::System.Collections.Generic.List<byte> topology;
        /// <summary>Entities changed, or came or went: what's Box3D's is looked over</summary>
        public bool topologyChanged;
        /// <summary>How many entities came to this shard or left it, as the last tick had it (tide_shard_moves_now)</summary>
        public long shardMoves;
        /// <summary>
        /// In a sharded world: Box3D's copies of other shards' bodies near this
        /// one's border, by entity, and whose each copy is (CopyBodies)
        /// </summary>
        public global::System.Collections.Generic.Dictionary<global::Tide.Entity, global::Tide.Game.Box3D.Copy> copies;
        /// <summary>
        /// In a sharded world: Box3D's copies of other shards' bodies near this
        /// one's border, by entity, and whose each copy is (CopyBodies)
        /// </summary>
        public global::System.Collections.Generic.Dictionary<long, global::Tide.Entity> copyOf;
        /// <summary>
        /// In a sharded world: Box3D's copies of other shards' bodies near this
        /// one's border, by entity, and whose each copy is (CopyBodies)
        /// </summary>
        public global::System.Collections.Generic.Dictionary<global::Tide.Entity, global::Tide.Game.Box3D.CopyPart> copiedParts;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Two bodies started touching, or stopped: sent to each, with the other, once
    /// for each pair of their shapes. `part` is whose shape of this entity's it
    /// was, and `otherPart` whose of the other's: the entity itself, for a shape of
    /// its own, or the part the shape is on.
    ///
    /// A shape that's a sensor stops nothing, and sends them for what comes into it
    /// and leaves it, to its own entity and to the other's; two sensors say nothing
    /// of each other. `other` is no entity when the other one was destroyed while
    /// they touched: its parting still comes, from `default`. A part that was
    /// destroyed, on a body that stays, still says its body: the part is `default`.
    /// <para>Tide's event Box3D.Touched, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Touched : global::Tide.IEvent
    {
        public global::Tide.Entity other;
        public global::Tide.Entity part;
        public global::Tide.Entity otherPart;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's event Box3D.Parted, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Parted : global::Tide.IEvent
    {
        public global::Tide.Entity other;
        public global::Tide.Entity part;
        public global::Tide.Entity otherPart;
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Two bodies met faster than Physics.hitSpeed: sent to each, with the other,
    /// once a step for each pair of their shapes, while they go on meeting that
    /// fast. `point` is where, `speed` how fast they closed on each other there,
    /// and `normal` the way this entity was pushed: from the other towards it.
    /// <para>Tide's event Box3D.Hit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public partial struct Hit : global::Tide.IEvent
    {
        public global::Tide.Entity other;
        public global::Unity.Mathematics.float3 point;
        public global::Unity.Mathematics.float3 normal;
        public float speed;
    }
}
namespace Tide.Authoring
{
    // What reads each data struct from the schema's bytes (TideTypes.Data)
    static unsafe class TideGameData
    {
        internal static global::Tide.Game.Box3D.QueryFilter Read6(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.QueryFilter had)
        {
            var v = (global::Tide.Authoring.Box3D.QueryFilter.Value*)bytes;
            var into = had;
            into.category = v->category;
            into.mask = v->mask;
            return into;
        }

        internal static void Put6(in global::Tide.Game.Box3D.QueryFilter value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.category;
            *(long*)(into + 8) = value.mask;
        }

        internal static bool Same6(in global::Tide.Game.Box3D.QueryFilter a, in global::Tide.Game.Box3D.QueryFilter b)
        {
            if (!(a.category.Equals(b.category))) return false;
            if (!(a.mask.Equals(b.mask))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.RayHit Read7(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.RayHit had)
        {
            var v = (global::Tide.Authoring.Box3D.RayHit.Value*)bytes;
            var into = had;
            into.entity = new global::Tide.Entity(v->entity.birth, v->entity.lineage);
            into.part = new global::Tide.Entity(v->part.birth, v->part.lineage);
            into.point = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->point);
            into.normal = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->normal);
            into.fraction = v->fraction;
            return into;
        }

        internal static void Put7(in global::Tide.Game.Box3D.RayHit value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideEntityId*)(into + 0) = new global::Tide.Unity.TideEntityId { birth = value.entity.birth, lineage = value.entity.lineage };
            *(global::Tide.Unity.TideEntityId*)(into + 16) = new global::Tide.Unity.TideEntityId { birth = value.part.birth, lineage = value.part.lineage };
            *(global::UnityEngine.Vector3*)(into + 32) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.point);
            *(global::UnityEngine.Vector3*)(into + 44) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.normal);
            *(float*)(into + 56) = value.fraction;
        }

        internal static bool Same7(in global::Tide.Game.Box3D.RayHit a, in global::Tide.Game.Box3D.RayHit b)
        {
            if (!(a.entity == b.entity)) return false;
            if (!(a.part == b.part)) return false;
            if (!(a.point.Equals(b.point))) return false;
            if (!(a.normal.Equals(b.normal))) return false;
            if (!(a.fraction.Equals(b.fraction))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.ShapeRecord Read8(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.ShapeRecord had)
        {
            var v = (global::Tide.Authoring.Box3D.ShapeRecord.Value*)bytes;
            var into = had;
            into.owner = new global::Tide.Entity(v->owner.birth, v->owner.lineage);
            into.body = v->body;
            into.shape = v->shape;
            into.source = global::Tide.Unity.TideRead.List<byte, byte>(packet, runner, v->source.handle, (e0, p0, r0) => e0, into.source);
            into.kind = v->kind;
            return into;
        }

        internal static void Put8(in global::Tide.Game.Box3D.ShapeRecord value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideEntityId*)(into + 0) = new global::Tide.Unity.TideEntityId { birth = value.owner.birth, lineage = value.owner.lineage };
            *(long*)(into + 16) = value.body;
            *(long*)(into + 24) = value.shape;
            *(global::Tide.Unity.TideList*)(into + 32) = writer.List<byte>(value.source);
            *(int*)(into + 40) = value.kind;
        }

        internal static bool Same8(in global::Tide.Game.Box3D.ShapeRecord a, in global::Tide.Game.Box3D.ShapeRecord b)
        {
            if (!(a.owner == b.owner)) return false;
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.shape.Equals(b.shape))) return false;
            if (!(global::Tide.Unity.TideSame.List(a.source, b.source, (x0, y0) => x0.Equals(y0)))) return false;
            if (!(a.kind.Equals(b.kind))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.ShapeSlots Read9(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.ShapeSlots had)
        {
            var v = (global::Tide.Authoring.Box3D.ShapeSlots.Value*)bytes;
            var into = had;
            into.box = v->box;
            into.sphere = v->sphere;
            into.capsule = v->capsule;
            into.mesh = v->mesh;
            into.hull = v->hull;
            into.heightField = v->heightField;
            return into;
        }

        internal static void Put9(in global::Tide.Game.Box3D.ShapeSlots value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = value.box;
            *(int*)(into + 4) = value.sphere;
            *(int*)(into + 8) = value.capsule;
            *(int*)(into + 12) = value.mesh;
            *(int*)(into + 16) = value.hull;
            *(int*)(into + 20) = value.heightField;
        }

        internal static bool Same9(in global::Tide.Game.Box3D.ShapeSlots a, in global::Tide.Game.Box3D.ShapeSlots b)
        {
            if (!(a.box.Equals(b.box))) return false;
            if (!(a.sphere.Equals(b.sphere))) return false;
            if (!(a.capsule.Equals(b.capsule))) return false;
            if (!(a.mesh.Equals(b.mesh))) return false;
            if (!(a.hull.Equals(b.hull))) return false;
            if (!(a.heightField.Equals(b.heightField))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.ShapeChange Read10(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.ShapeChange had)
        {
            var v = (global::Tide.Authoring.Box3D.ShapeChange.Value*)bytes;
            var into = had;
            into.owner = new global::Tide.Entity(v->owner.birth, v->owner.lineage);
            into.body = v->body;
            into.before = v->before;
            into.after = v->after;
            into.kind = v->kind;
            into.sensor = v->sensor;
            return into;
        }

        internal static void Put10(in global::Tide.Game.Box3D.ShapeChange value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideEntityId*)(into + 0) = new global::Tide.Unity.TideEntityId { birth = value.owner.birth, lineage = value.owner.lineage };
            *(long*)(into + 16) = value.body;
            *(long*)(into + 24) = value.before;
            *(long*)(into + 32) = value.after;
            *(int*)(into + 40) = value.kind;
            *(bool*)(into + 44) = value.sensor;
        }

        internal static bool Same10(in global::Tide.Game.Box3D.ShapeChange a, in global::Tide.Game.Box3D.ShapeChange b)
        {
            if (!(a.owner == b.owner)) return false;
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.before.Equals(b.before))) return false;
            if (!(a.after.Equals(b.after))) return false;
            if (!(a.kind.Equals(b.kind))) return false;
            if (!(a.sensor.Equals(b.sensor))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Contact Read11(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Contact had)
        {
            var v = (global::Tide.Authoring.Box3D.Contact.Value*)bytes;
            var into = had;
            into.a = v->a;
            into.b = v->b;
            into.shapeA = v->shapeA;
            into.shapeB = v->shapeB;
            into.began = v->began;
            return into;
        }

        internal static void Put11(in global::Tide.Game.Box3D.Contact value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.a;
            *(long*)(into + 8) = value.b;
            *(long*)(into + 16) = value.shapeA;
            *(long*)(into + 24) = value.shapeB;
            *(bool*)(into + 32) = value.began;
        }

        internal static bool Same11(in global::Tide.Game.Box3D.Contact a, in global::Tide.Game.Box3D.Contact b)
        {
            if (!(a.a.Equals(b.a))) return false;
            if (!(a.b.Equals(b.b))) return false;
            if (!(a.shapeA.Equals(b.shapeA))) return false;
            if (!(a.shapeB.Equals(b.shapeB))) return false;
            if (!(a.began.Equals(b.began))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Strike Read12(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Strike had)
        {
            var v = (global::Tide.Authoring.Box3D.Strike.Value*)bytes;
            var into = had;
            into.a = v->a;
            into.b = v->b;
            into.point = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->point);
            into.normal = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->normal);
            into.speed = v->speed;
            return into;
        }

        internal static void Put12(in global::Tide.Game.Box3D.Strike value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.a;
            *(long*)(into + 8) = value.b;
            *(global::UnityEngine.Vector3*)(into + 16) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.point);
            *(global::UnityEngine.Vector3*)(into + 28) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.normal);
            *(float*)(into + 40) = value.speed;
        }

        internal static bool Same12(in global::Tide.Game.Box3D.Strike a, in global::Tide.Game.Box3D.Strike b)
        {
            if (!(a.a.Equals(b.a))) return false;
            if (!(a.b.Equals(b.b))) return false;
            if (!(a.point.Equals(b.point))) return false;
            if (!(a.normal.Equals(b.normal))) return false;
            if (!(a.speed.Equals(b.speed))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Found Read13(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Found had)
        {
            var v = (global::Tide.Authoring.Box3D.Found.Value*)bytes;
            var into = had;
            into.body = v->body;
            into.shape = v->shape;
            into.point = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->point);
            into.normal = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->normal);
            into.fraction = v->fraction;
            return into;
        }

        internal static void Put13(in global::Tide.Game.Box3D.Found value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.body;
            *(long*)(into + 8) = value.shape;
            *(global::UnityEngine.Vector3*)(into + 16) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.point);
            *(global::UnityEngine.Vector3*)(into + 28) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.normal);
            *(float*)(into + 40) = value.fraction;
        }

        internal static bool Same13(in global::Tide.Game.Box3D.Found a, in global::Tide.Game.Box3D.Found b)
        {
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.shape.Equals(b.shape))) return false;
            if (!(a.point.Equals(b.point))) return false;
            if (!(a.normal.Equals(b.normal))) return false;
            if (!(a.fraction.Equals(b.fraction))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Sensors Read14(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Sensors had)
        {
            var v = (global::Tide.Authoring.Box3D.Sensors.Value*)bytes;
            var into = had;
            into.box = v->box;
            into.sphere = v->sphere;
            into.capsule = v->capsule;
            into.hull = v->hull;
            return into;
        }

        internal static void Put14(in global::Tide.Game.Box3D.Sensors value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.box;
            *(long*)(into + 8) = value.sphere;
            *(long*)(into + 16) = value.capsule;
            *(long*)(into + 24) = value.hull;
        }

        internal static bool Same14(in global::Tide.Game.Box3D.Sensors a, in global::Tide.Game.Box3D.Sensors b)
        {
            if (!(a.box.Equals(b.box))) return false;
            if (!(a.sphere.Equals(b.sphere))) return false;
            if (!(a.capsule.Equals(b.capsule))) return false;
            if (!(a.hull.Equals(b.hull))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Copy Read15(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Copy had)
        {
            var v = (global::Tide.Authoring.Box3D.Copy.Value*)bytes;
            var into = had;
            into.body = v->body;
            into.tick = v->tick;
            return into;
        }

        internal static void Put15(in global::Tide.Game.Box3D.Copy value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.body;
            *(int*)(into + 8) = value.tick;
        }

        internal static bool Same15(in global::Tide.Game.Box3D.Copy a, in global::Tide.Game.Box3D.Copy b)
        {
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.tick.Equals(b.tick))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.CopyPart Read16(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.CopyPart had)
        {
            var v = (global::Tide.Authoring.Box3D.CopyPart.Value*)bytes;
            var into = had;
            into.of = new global::Tide.Entity(v->of.birth, v->of.lineage);
            into.body = v->body;
            into.tick = v->tick;
            return into;
        }

        internal static void Put16(in global::Tide.Game.Box3D.CopyPart value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideEntityId*)(into + 0) = new global::Tide.Unity.TideEntityId { birth = value.of.birth, lineage = value.of.lineage };
            *(long*)(into + 16) = value.body;
            *(int*)(into + 24) = value.tick;
        }

        internal static bool Same16(in global::Tide.Game.Box3D.CopyPart a, in global::Tide.Game.Box3D.CopyPart b)
        {
            if (!(a.of == b.of)) return false;
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.tick.Equals(b.tick))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Span Read17(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Span had)
        {
            var v = (global::Tide.Authoring.Box3D.Span.Value*)bytes;
            var into = had;
            into.lo = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->lo);
            into.hi = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->hi);
            return into;
        }

        internal static void Put17(in global::Tide.Game.Box3D.Span value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.lo);
            *(global::UnityEngine.Vector3*)(into + 12) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.hi);
        }

        internal static bool Same17(in global::Tide.Game.Box3D.Span a, in global::Tide.Game.Box3D.Span b)
        {
            if (!(a.lo.Equals(b.lo))) return false;
            if (!(a.hi.Equals(b.hi))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Collider Read18(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Collider had)
        {
            var v = (global::Tide.Authoring.Box3D.Collider.Value*)bytes;
            var into = had;
            into.body = v->body;
            into.shape = v->shape;
            into.entity = new global::Tide.Entity(v->entity.birth, v->entity.lineage);
            into.part = new global::Tide.Entity(v->part.birth, v->part.lineage);
            into.snaps = v->snaps;
            into.position = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->position);
            into.rotation = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->rotation);
            into.points = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(packet, runner, v->points, 8, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(e0), into.points);
            into.count = v->count;
            into.radius = v->radius;
            into.sensor = v->sensor;
            into.geometry = v->geometry;
            into.category = v->category;
            into.mask = v->mask;
            return into;
        }

        internal static void Put18(in global::Tide.Game.Box3D.Collider value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.body;
            *(long*)(into + 8) = value.shape;
            *(global::Tide.Unity.TideEntityId*)(into + 16) = new global::Tide.Unity.TideEntityId { birth = value.entity.birth, lineage = value.entity.lineage };
            *(global::Tide.Unity.TideEntityId*)(into + 32) = new global::Tide.Unity.TideEntityId { birth = value.part.birth, lineage = value.part.lineage };
            *(int*)(into + 48) = value.snaps;
            *(global::UnityEngine.Vector3*)(into + 52) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.position);
            *(global::UnityEngine.Quaternion*)(into + 64) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.quaternion, global::UnityEngine.Quaternion>(value.rotation);
            writer.Array<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.points, (into + 80), 8, (e0, w0) => { var x0 = default(global::UnityEngine.Vector3); *(global::UnityEngine.Vector3*)(byte*)&x0 = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(e0); return x0; });
            *(int*)(into + 176) = value.count;
            *(float*)(into + 180) = value.radius;
            *(bool*)(into + 184) = value.sensor;
            *(int*)(into + 188) = value.geometry;
            *(long*)(into + 192) = value.category;
            *(long*)(into + 200) = value.mask;
        }

        internal static bool Same18(in global::Tide.Game.Box3D.Collider a, in global::Tide.Game.Box3D.Collider b)
        {
            if (!(a.body.Equals(b.body))) return false;
            if (!(a.shape.Equals(b.shape))) return false;
            if (!(a.entity == b.entity)) return false;
            if (!(a.part == b.part)) return false;
            if (!(a.snaps.Equals(b.snaps))) return false;
            if (!(a.position.Equals(b.position))) return false;
            if (!(a.rotation.Equals(b.rotation))) return false;
            if (!(global::Tide.Unity.TideSame.Array(a.points, b.points, (x0, y0) => x0.Equals(y0)))) return false;
            if (!(a.count.Equals(b.count))) return false;
            if (!(a.radius.Equals(b.radius))) return false;
            if (!(a.sensor.Equals(b.sensor))) return false;
            if (!(a.geometry.Equals(b.geometry))) return false;
            if (!(a.category.Equals(b.category))) return false;
            if (!(a.mask.Equals(b.mask))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.HullGeometry Read19(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.HullGeometry had)
        {
            var v = (global::Tide.Authoring.Box3D.HullGeometry.Value*)bytes;
            var into = had;
            into.points = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(packet, runner, v->points, 128, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(e0), into.points);
            into.planes = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector4, global::Unity.Mathematics.float4>(packet, runner, v->planes, 128, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector4, global::Unity.Mathematics.float4>(e0), into.planes);
            into.count = v->count;
            into.faces = v->faces;
            return into;
        }

        internal static void Put19(in global::Tide.Game.Box3D.HullGeometry value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            writer.Array<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.points, (into + 0), 128, (e0, w0) => { var x0 = default(global::UnityEngine.Vector3); *(global::UnityEngine.Vector3*)(byte*)&x0 = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(e0); return x0; });
            writer.Array<global::Unity.Mathematics.float4, global::UnityEngine.Vector4>(value.planes, (into + 1536), 128, (e0, w0) => { var x0 = default(global::UnityEngine.Vector4); *(global::UnityEngine.Vector4*)(byte*)&x0 = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float4, global::UnityEngine.Vector4>(e0); return x0; });
            *(int*)(into + 3584) = value.count;
            *(int*)(into + 3588) = value.faces;
        }

        internal static bool Same19(in global::Tide.Game.Box3D.HullGeometry a, in global::Tide.Game.Box3D.HullGeometry b)
        {
            if (!(global::Tide.Unity.TideSame.Array(a.points, b.points, (x0, y0) => x0.Equals(y0)))) return false;
            if (!(global::Tide.Unity.TideSame.Array(a.planes, b.planes, (x0, y0) => x0.Equals(y0)))) return false;
            if (!(a.count.Equals(b.count))) return false;
            if (!(a.faces.Equals(b.faces))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.HistoryFrame Read20(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.HistoryFrame had)
        {
            var v = (global::Tide.Authoring.Box3D.HistoryFrame.Value*)bytes;
            var into = had;
            into.tick = v->tick;
            into.colliders = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.Collider.Value, global::Tide.Game.Box3D.Collider>(packet, runner, v->colliders.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read18((byte*)&e0, p0, r0, h0), into.colliders);
            into.hulls = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HullGeometry.Value, global::Tide.Game.Box3D.HullGeometry>(packet, runner, v->hulls.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read19((byte*)&e0, p0, r0, h0), into.hulls);
            return into;
        }

        internal static void Put20(in global::Tide.Game.Box3D.HistoryFrame value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = value.tick;
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List<global::Tide.Game.Box3D.Collider, global::Tide.Authoring.Box3D.Collider.Value>(value.colliders, (e0, w0) => { var x0 = default(global::Tide.Authoring.Box3D.Collider.Value); global::Tide.Authoring.TideGameData.Put18(e0, (byte*)&x0, w0); return x0; });
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<global::Tide.Game.Box3D.HullGeometry, global::Tide.Authoring.Box3D.HullGeometry.Value>(value.hulls, (e0, w0) => { var x0 = default(global::Tide.Authoring.Box3D.HullGeometry.Value); global::Tide.Authoring.TideGameData.Put19(e0, (byte*)&x0, w0); return x0; });
        }

        internal static bool Same20(in global::Tide.Game.Box3D.HistoryFrame a, in global::Tide.Game.Box3D.HistoryFrame b)
        {
            if (!(a.tick.Equals(b.tick))) return false;
            if (!(global::Tide.Unity.TideSame.List(a.colliders, b.colliders, (x0, y0) => global::Tide.Authoring.TideGameData.Same18(x0, y0)))) return false;
            if (!(global::Tide.Unity.TideSame.List(a.hulls, b.hulls, (x0, y0) => global::Tide.Authoring.TideGameData.Same19(x0, y0)))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.SceneBounds Read21(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SceneBounds had)
        {
            var v = (global::Tide.Authoring.Box3D.SceneBounds.Value*)bytes;
            var into = had;
            into.min = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->min);
            into.max = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->max);
            into.valid = v->valid;
            return into;
        }

        internal static void Put21(in global::Tide.Game.Box3D.SceneBounds value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.min);
            *(global::UnityEngine.Vector3*)(into + 12) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.max);
            *(bool*)(into + 24) = value.valid;
        }

        internal static bool Same21(in global::Tide.Game.Box3D.SceneBounds a, in global::Tide.Game.Box3D.SceneBounds b)
        {
            if (!(a.min.Equals(b.min))) return false;
            if (!(a.max.Equals(b.max))) return false;
            if (!(a.valid.Equals(b.valid))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.SceneNode Read22(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SceneNode had)
        {
            var v = (global::Tide.Authoring.Box3D.SceneNode.Value*)bytes;
            var into = had;
            into.min = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->min);
            into.max = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->max);
            into.collider = v->collider;
            into.next = v->next;
            return into;
        }

        internal static void Put22(in global::Tide.Game.Box3D.SceneNode value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.min);
            *(global::UnityEngine.Vector3*)(into + 12) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.max);
            *(int*)(into + 24) = value.collider;
            *(int*)(into + 28) = value.next;
        }

        internal static bool Same22(in global::Tide.Game.Box3D.SceneNode a, in global::Tide.Game.Box3D.SceneNode b)
        {
            if (!(a.min.Equals(b.min))) return false;
            if (!(a.max.Equals(b.max))) return false;
            if (!(a.collider.Equals(b.collider))) return false;
            if (!(a.next.Equals(b.next))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Query Read23(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Query had)
        {
            var v = (global::Tide.Authoring.Box3D.Query.Value*)bytes;
            var into = had;
            into.colliders = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.Collider.Value, global::Tide.Game.Box3D.Collider>(packet, runner, v->colliders.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read18((byte*)&e0, p0, r0, h0), into.colliders);
            into.nodes = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.SceneNode.Value, global::Tide.Game.Box3D.SceneNode>(packet, runner, v->nodes.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read22((byte*)&e0, p0, r0, h0), into.nodes);
            into.hulls = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HullGeometry.Value, global::Tide.Game.Box3D.HullGeometry>(packet, runner, v->hulls.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read19((byte*)&e0, p0, r0, h0), into.hulls);
            return into;
        }

        internal static void Put23(in global::Tide.Game.Box3D.Query value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideList*)(into + 0) = writer.List<global::Tide.Game.Box3D.Collider, global::Tide.Authoring.Box3D.Collider.Value>(value.colliders, (e0, w0) => { var x0 = default(global::Tide.Authoring.Box3D.Collider.Value); global::Tide.Authoring.TideGameData.Put18(e0, (byte*)&x0, w0); return x0; });
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List<global::Tide.Game.Box3D.SceneNode, global::Tide.Authoring.Box3D.SceneNode.Value>(value.nodes, (e0, w0) => { var x0 = default(global::Tide.Authoring.Box3D.SceneNode.Value); global::Tide.Authoring.TideGameData.Put22(e0, (byte*)&x0, w0); return x0; });
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<global::Tide.Game.Box3D.HullGeometry, global::Tide.Authoring.Box3D.HullGeometry.Value>(value.hulls, (e0, w0) => { var x0 = default(global::Tide.Authoring.Box3D.HullGeometry.Value); global::Tide.Authoring.TideGameData.Put19(e0, (byte*)&x0, w0); return x0; });
        }

        internal static bool Same23(in global::Tide.Game.Box3D.Query a, in global::Tide.Game.Box3D.Query b)
        {
            if (!(global::Tide.Unity.TideSame.List(a.colliders, b.colliders, (x0, y0) => global::Tide.Authoring.TideGameData.Same18(x0, y0)))) return false;
            if (!(global::Tide.Unity.TideSame.List(a.nodes, b.nodes, (x0, y0) => global::Tide.Authoring.TideGameData.Same22(x0, y0)))) return false;
            if (!(global::Tide.Unity.TideSame.List(a.hulls, b.hulls, (x0, y0) => global::Tide.Authoring.TideGameData.Same19(x0, y0)))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.SceneHit Read24(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SceneHit had)
        {
            var v = (global::Tide.Authoring.Box3D.SceneHit.Value*)bytes;
            var into = had;
            into.shape = v->shape;
            into.hit = global::Tide.Authoring.TideGameData.Read7((byte*)&v->hit, packet, runner, into.hit);
            return into;
        }

        internal static void Put24(in global::Tide.Game.Box3D.SceneHit value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = value.shape;
            global::Tide.Authoring.TideGameData.Put7(value.hit, (into + 8), writer);
        }

        internal static bool Same24(in global::Tide.Game.Box3D.SceneHit a, in global::Tide.Game.Box3D.SceneHit b)
        {
            if (!(a.shape.Equals(b.shape))) return false;
            if (!(global::Tide.Authoring.TideGameData.Same7(a.hit, b.hit))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.SceneLeaf Read25(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SceneLeaf had)
        {
            var v = (global::Tide.Authoring.Box3D.SceneLeaf.Value*)bytes;
            var into = had;
            into.bounds = global::Tide.Authoring.TideGameData.Read21((byte*)&v->bounds, packet, runner, into.bounds);
            into.collider = v->collider;
            into.key = v->key;
            return into;
        }

        internal static void Put25(in global::Tide.Game.Box3D.SceneLeaf value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            global::Tide.Authoring.TideGameData.Put21(value.bounds, (into + 0), writer);
            *(int*)(into + 28) = value.collider;
            *(float*)(into + 32) = value.key;
        }

        internal static bool Same25(in global::Tide.Game.Box3D.SceneLeaf a, in global::Tide.Game.Box3D.SceneLeaf b)
        {
            if (!(global::Tide.Authoring.TideGameData.Same21(a.bounds, b.bounds))) return false;
            if (!(a.collider.Equals(b.collider))) return false;
            if (!(a.key.Equals(b.key))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.SceneBranch Read26(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SceneBranch had)
        {
            var v = (global::Tide.Authoring.Box3D.SceneBranch.Value*)bytes;
            var into = had;
            into.first = v->first;
            into.count = v->count;
            return into;
        }

        internal static void Put26(in global::Tide.Game.Box3D.SceneBranch value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = value.first;
            *(int*)(into + 4) = value.count;
        }

        internal static bool Same26(in global::Tide.Game.Box3D.SceneBranch a, in global::Tide.Game.Box3D.SceneBranch b)
        {
            if (!(a.first.Equals(b.first))) return false;
            if (!(a.count.Equals(b.count))) return false;
            return true;
        }

        internal static global::Tide.Game.Box3D.Body Read30(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Body had)
        {
            var v = (global::Tide.Authoring.Box3D.Body.Value*)bytes;
            var into = had;
            into.id = v->id;
            into.type = v->type;
            into.position = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->position);
            into.rotation = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->rotation);
            into.velocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->velocity);
            into.angularVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->angularVelocity);
            into.impulse = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->impulse);
            into.angularImpulse = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->angularImpulse);
            into.gravityScale = v->gravityScale;
            into.linearDamping = v->linearDamping;
            into.angularDamping = v->angularDamping;
            into.stepPosition = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->stepPosition);
            into.stepRotation = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->stepRotation);
            into.stepVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->stepVelocity);
            into.stepAngularVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->stepAngularVelocity);
            into.bullet = v->bullet;
            into.stepBullet = v->stepBullet;
            into.asleep = v->asleep;
            into.stepAsleep = v->stepAsleep;
            into.stepType = v->stepType;
            into.stepGravityScale = v->stepGravityScale;
            into.stepLinearDamping = v->stepLinearDamping;
            into.stepAngularDamping = v->stepAngularDamping;
            into.rewind = v->rewind;
            into.settingsApplied = v->settingsApplied;
            return into;
        }

        internal static global::Tide.Game.Box3D.Box Read31(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Box had)
        {
            var v = (global::Tide.Authoring.Box3D.Box.Value*)bytes;
            var into = had;
            into.size = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->size);
            into.offset = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->offset);
            into.density = v->density;
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.sensor = v->sensor;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.Sphere Read32(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Sphere had)
        {
            var v = (global::Tide.Authoring.Box3D.Sphere.Value*)bytes;
            var into = had;
            into.radius = v->radius;
            into.offset = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->offset);
            into.density = v->density;
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.sensor = v->sensor;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.Capsule Read33(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Capsule had)
        {
            var v = (global::Tide.Authoring.Box3D.Capsule.Value*)bytes;
            var into = had;
            into.radius = v->radius;
            into.height = v->height;
            into.offset = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->offset);
            into.density = v->density;
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.sensor = v->sensor;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.BodySettings Read34(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.BodySettings had)
        {
            var v = (global::Tide.Authoring.Box3D.BodySettings.Value*)bytes;
            var into = had;
            into.force = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->force);
            into.torque = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->torque);
            into.sleepSpeed = v->sleepSpeed;
            into.safetyFactor = v->safetyFactor;
            into.enabled = v->enabled;
            into.sleeping = v->sleeping;
            into.lockPositionX = v->lockPositionX;
            into.lockPositionY = v->lockPositionY;
            into.lockPositionZ = v->lockPositionZ;
            into.lockRotationX = v->lockRotationX;
            into.lockRotationY = v->lockRotationY;
            into.lockRotationZ = v->lockRotationZ;
            into.fastRotation = v->fastRotation;
            into.contactRecycling = v->contactRecycling;
            return into;
        }

        internal static global::Tide.Game.Box3D.CollisionFilter Read35(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.CollisionFilter had)
        {
            var v = (global::Tide.Authoring.Box3D.CollisionFilter.Value*)bytes;
            var into = had;
            into.category = v->category;
            into.mask = v->mask;
            into.group = v->group;
            return into;
        }

        internal static global::Tide.Game.Box3D.MeshCollider Read36(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.MeshCollider had)
        {
            var v = (global::Tide.Authoring.Box3D.MeshCollider.Value*)bytes;
            var into = had;
            into.vertices = global::Tide.Unity.TideRead.List<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(packet, runner, v->vertices.handle, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(e0), into.vertices);
            into.indices = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->indices.handle, (e0, p0, r0) => e0, into.indices);
            into.scale = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->scale);
            into.offset = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->offset);
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.HullCollider Read37(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.HullCollider had)
        {
            var v = (global::Tide.Authoring.Box3D.HullCollider.Value*)bytes;
            var into = had;
            into.vertices = global::Tide.Unity.TideRead.List<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(packet, runner, v->vertices.handle, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(e0), into.vertices);
            into.scale = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->scale);
            into.offset = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->offset);
            into.density = v->density;
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.sensor = v->sensor;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.HeightFieldCollider Read38(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.HeightFieldCollider had)
        {
            var v = (global::Tide.Authoring.Box3D.HeightFieldCollider.Value*)bytes;
            var into = had;
            into.heights = global::Tide.Unity.TideRead.List<float, float>(packet, runner, v->heights.handle, (e0, p0, r0) => e0, into.heights);
            into.holes = global::Tide.Unity.TideRead.List<byte, byte>(packet, runner, v->holes.handle, (e0, p0, r0) => e0, into.holes);
            into.columns = v->columns;
            into.rows = v->rows;
            into.scale = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->scale);
            into.minimumHeight = v->minimumHeight;
            into.maximumHeight = v->maximumHeight;
            into.friction = v->friction;
            into.bounce = v->bounce;
            into.cache = v->cache;
            return into;
        }

        internal static global::Tide.Game.Box3D.Part Read39(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Part had)
        {
            var v = (global::Tide.Authoring.Box3D.Part.Value*)bytes;
            var into = had;
            into.of = new global::Tide.Entity(v->of.birth, v->of.lineage);
            into.box = v->box;
            into.sphere = v->sphere;
            into.capsule = v->capsule;
            into.mesh = v->mesh;
            into.hull = v->hull;
            into.heightField = v->heightField;
            into.body = v->body;
            return into;
        }

        internal static global::Tide.Game.Box3D.Joint Read40(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Joint had)
        {
            var v = (global::Tide.Authoring.Box3D.Joint.Value*)bytes;
            var into = had;
            into.a = new global::Tide.Entity(v->a.birth, v->a.lineage);
            into.b = new global::Tide.Entity(v->b.birth, v->b.lineage);
            into.anchorA = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->anchorA);
            into.anchorB = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->anchorB);
            into.rotationA = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->rotationA);
            into.rotationB = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->rotationB);
            into.constraintHertz = v->constraintHertz;
            into.constraintDampingRatio = v->constraintDampingRatio;
            into.enabled = v->enabled;
            into.collideConnected = v->collideConnected;
            into.id = v->id;
            into.force = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->force);
            into.torque = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->torque);
            return into;
        }

        internal static global::Tide.Game.Box3D.DistanceJoint Read41(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.DistanceJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.DistanceJoint.Value*)bytes;
            var into = had;
            into.length = v->length;
            into.lowerSpringForce = v->lowerSpringForce;
            into.upperSpringForce = v->upperSpringForce;
            into.hertz = v->hertz;
            into.dampingRatio = v->dampingRatio;
            into.minLength = v->minLength;
            into.maxLength = v->maxLength;
            into.maxMotorForce = v->maxMotorForce;
            into.motorSpeed = v->motorSpeed;
            into.enableSpring = v->enableSpring;
            into.enableLimit = v->enableLimit;
            into.enableMotor = v->enableMotor;
            return into;
        }

        internal static global::Tide.Game.Box3D.MotorJoint Read42(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.MotorJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.MotorJoint.Value*)bytes;
            var into = had;
            into.linearVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->linearVelocity);
            into.angularVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->angularVelocity);
            into.maxVelocityForce = v->maxVelocityForce;
            into.maxVelocityTorque = v->maxVelocityTorque;
            into.linearHertz = v->linearHertz;
            into.linearDampingRatio = v->linearDampingRatio;
            into.maxSpringForce = v->maxSpringForce;
            into.angularHertz = v->angularHertz;
            into.angularDampingRatio = v->angularDampingRatio;
            into.maxSpringTorque = v->maxSpringTorque;
            return into;
        }

        internal static global::Tide.Game.Box3D.FilterJoint Read43(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.FilterJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.FilterJoint.Value*)bytes;
            var into = had;
            into.enabled = v->enabled;
            return into;
        }

        internal static global::Tide.Game.Box3D.ParallelJoint Read44(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.ParallelJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.ParallelJoint.Value*)bytes;
            var into = had;
            into.hertz = v->hertz;
            into.dampingRatio = v->dampingRatio;
            into.maxTorque = v->maxTorque;
            return into;
        }

        internal static global::Tide.Game.Box3D.PrismaticJoint Read45(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.PrismaticJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.PrismaticJoint.Value*)bytes;
            var into = had;
            into.hertz = v->hertz;
            into.dampingRatio = v->dampingRatio;
            into.targetTranslation = v->targetTranslation;
            into.lowerTranslation = v->lowerTranslation;
            into.upperTranslation = v->upperTranslation;
            into.maxMotorForce = v->maxMotorForce;
            into.motorSpeed = v->motorSpeed;
            into.enableSpring = v->enableSpring;
            into.enableLimit = v->enableLimit;
            into.enableMotor = v->enableMotor;
            return into;
        }

        internal static global::Tide.Game.Box3D.RevoluteJoint Read46(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.RevoluteJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.RevoluteJoint.Value*)bytes;
            var into = had;
            into.targetAngle = v->targetAngle;
            into.hertz = v->hertz;
            into.dampingRatio = v->dampingRatio;
            into.lowerAngle = v->lowerAngle;
            into.upperAngle = v->upperAngle;
            into.maxMotorTorque = v->maxMotorTorque;
            into.motorSpeed = v->motorSpeed;
            into.enableSpring = v->enableSpring;
            into.enableLimit = v->enableLimit;
            into.enableMotor = v->enableMotor;
            return into;
        }

        internal static global::Tide.Game.Box3D.SphericalJoint Read47(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.SphericalJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.SphericalJoint.Value*)bytes;
            var into = had;
            into.hertz = v->hertz;
            into.dampingRatio = v->dampingRatio;
            into.targetRotation = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Quaternion, global::Unity.Mathematics.quaternion>(v->targetRotation);
            into.coneAngle = v->coneAngle;
            into.lowerTwistAngle = v->lowerTwistAngle;
            into.upperTwistAngle = v->upperTwistAngle;
            into.maxMotorTorque = v->maxMotorTorque;
            into.motorVelocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->motorVelocity);
            into.enableSpring = v->enableSpring;
            into.enableConeLimit = v->enableConeLimit;
            into.enableTwistLimit = v->enableTwistLimit;
            into.enableMotor = v->enableMotor;
            return into;
        }

        internal static global::Tide.Game.Box3D.WeldJoint Read48(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.WeldJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.WeldJoint.Value*)bytes;
            var into = had;
            into.linearHertz = v->linearHertz;
            into.angularHertz = v->angularHertz;
            into.linearDampingRatio = v->linearDampingRatio;
            into.angularDampingRatio = v->angularDampingRatio;
            return into;
        }

        internal static global::Tide.Game.Box3D.WheelJoint Read49(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.WheelJoint had)
        {
            var v = (global::Tide.Authoring.Box3D.WheelJoint.Value*)bytes;
            var into = had;
            into.suspensionHertz = v->suspensionHertz;
            into.suspensionDampingRatio = v->suspensionDampingRatio;
            into.lowerSuspensionLimit = v->lowerSuspensionLimit;
            into.upperSuspensionLimit = v->upperSuspensionLimit;
            into.maxSpinTorque = v->maxSpinTorque;
            into.spinSpeed = v->spinSpeed;
            into.steeringHertz = v->steeringHertz;
            into.steeringDampingRatio = v->steeringDampingRatio;
            into.targetSteeringAngle = v->targetSteeringAngle;
            into.maxSteeringTorque = v->maxSteeringTorque;
            into.lowerSteeringLimit = v->lowerSteeringLimit;
            into.upperSteeringLimit = v->upperSteeringLimit;
            into.enableSuspensionSpring = v->enableSuspensionSpring;
            into.enableSuspensionLimit = v->enableSuspensionLimit;
            into.enableSpinMotor = v->enableSpinMotor;
            into.enableSteering = v->enableSteering;
            into.enableSteeringLimit = v->enableSteeringLimit;
            return into;
        }

        internal static global::Tide.Game.Glow Read50(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Glow had)
        {
            var v = (global::Tide.Authoring.Glow.Value*)bytes;
            var into = had;
            into.level = v->level;
            return into;
        }

        internal static global::Tide.Game.Box3D.Physics Read61(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Physics had)
        {
            var v = (global::Tide.Authoring.Box3D.Physics.Value*)bytes;
            var into = had;
            into.gravity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->gravity);
            into.substeps = v->substeps;
            into.contactStiffness = v->contactStiffness;
            into.contactDamping = v->contactDamping;
            into.contactSpeed = v->contactSpeed;
            into.bounceSpeed = v->bounceSpeed;
            into.hitSpeed = v->hitSpeed;
            into.sleeping = v->sleeping;
            into.bodies = v->bodies;
            into.shapes = v->shapes;
            into.stamp = v->stamp;
            into.moved = v->moved;
            into.gone = global::Tide.Unity.TideRead.List<long, long>(packet, runner, v->gone.handle, (e0, p0, r0) => e0, into.gone);
            into.owners = global::Tide.Unity.TideRead.Map<long, global::Tide.Unity.TideEntityId, long, global::Tide.Entity>(packet, runner, v->owners.handle, (k0, p0, r0) => k0, (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.owners);
            into.goneShapes = global::Tide.Unity.TideRead.List<long, long>(packet, runner, v->goneShapes.handle, (e0, p0, r0) => e0, into.goneShapes);
            into.parts = global::Tide.Unity.TideRead.Map<long, global::Tide.Unity.TideEntityId, long, global::Tide.Entity>(packet, runner, v->parts.handle, (k0, p0, r0) => k0, (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.parts);
            into.sensors = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideEntityId, global::Tide.Authoring.Box3D.Sensors.Value, global::Tide.Entity, global::Tide.Game.Box3D.Sensors>(packet, runner, v->sensors.handle, (k0, p0, r0, hk0) => new global::Tide.Entity(k0.birth, k0.lineage), (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read14((byte*)&e0, p0, r0, h0), into.sensors);
            into.joints = global::Tide.Unity.TideRead.Map<long, global::Tide.Unity.TideEntityId, long, global::Tide.Entity>(packet, runner, v->joints.handle, (k0, p0, r0) => k0, (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.joints);
            into.historyDt = v->historyDt;
            into.historyLimit = v->historyLimit;
            into.historyTick = v->historyTick;
            into.selected = global::Tide.Unity.TideRead.Map<long, bool, long, bool>(packet, runner, v->selected.handle, (k0, p0, r0) => k0, (e0, p0, r0) => e0, into.selected);
            into.pending = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.Collider.Value, global::Tide.Game.Box3D.Collider>(packet, runner, v->pending.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read18((byte*)&e0, p0, r0, h0), into.pending);
            into.history = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HistoryFrame.Value, global::Tide.Game.Box3D.HistoryFrame>(packet, runner, v->history.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read20((byte*)&e0, p0, r0, h0), into.history);
            into.colliders = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.ShapeRecord.Value, global::Tide.Game.Box3D.ShapeRecord>(packet, runner, v->colliders.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read8((byte*)&e0, p0, r0, h0), into.colliders);
            into.colliderIndex = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideEntityId, global::Tide.Authoring.Box3D.ShapeSlots.Value, global::Tide.Entity, global::Tide.Game.Box3D.ShapeSlots>(packet, runner, v->colliderIndex.handle, (k0, p0, r0, hk0) => new global::Tide.Entity(k0.birth, k0.lineage), (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read9((byte*)&e0, p0, r0, h0), into.colliderIndex);
            into.freeColliders = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->freeColliders.handle, (e0, p0, r0) => e0, into.freeColliders);
            into.pendingHulls = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HullGeometry.Value, global::Tide.Game.Box3D.HullGeometry>(packet, runner, v->pendingHulls.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read19((byte*)&e0, p0, r0, h0), into.pendingHulls);
            into.topology = global::Tide.Unity.TideRead.List<byte, byte>(packet, runner, v->topology.handle, (e0, p0, r0) => e0, into.topology);
            into.topologyChanged = v->topologyChanged;
            into.shardMoves = v->shardMoves;
            into.copies = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideEntityId, global::Tide.Authoring.Box3D.Copy.Value, global::Tide.Entity, global::Tide.Game.Box3D.Copy>(packet, runner, v->copies.handle, (k0, p0, r0, hk0) => new global::Tide.Entity(k0.birth, k0.lineage), (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read15((byte*)&e0, p0, r0, h0), into.copies);
            into.copyOf = global::Tide.Unity.TideRead.Map<long, global::Tide.Unity.TideEntityId, long, global::Tide.Entity>(packet, runner, v->copyOf.handle, (k0, p0, r0) => k0, (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.copyOf);
            into.copiedParts = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideEntityId, global::Tide.Authoring.Box3D.CopyPart.Value, global::Tide.Entity, global::Tide.Game.Box3D.CopyPart>(packet, runner, v->copiedParts.handle, (k0, p0, r0, hk0) => new global::Tide.Entity(k0.birth, k0.lineage), (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read16((byte*)&e0, p0, r0, h0), into.copiedParts);
            return into;
        }

        internal static global::Tide.Game.Box3D.Touched Read73(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Touched had)
        {
            var v = (global::Tide.Authoring.Box3D.Touched.Value*)bytes;
            var into = had;
            into.other = new global::Tide.Entity(v->other.birth, v->other.lineage);
            into.part = new global::Tide.Entity(v->part.birth, v->part.lineage);
            into.otherPart = new global::Tide.Entity(v->otherPart.birth, v->otherPart.lineage);
            return into;
        }

        internal static global::Tide.Game.Box3D.Parted Read74(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Parted had)
        {
            var v = (global::Tide.Authoring.Box3D.Parted.Value*)bytes;
            var into = had;
            into.other = new global::Tide.Entity(v->other.birth, v->other.lineage);
            into.part = new global::Tide.Entity(v->part.birth, v->part.lineage);
            into.otherPart = new global::Tide.Entity(v->otherPart.birth, v->otherPart.lineage);
            return into;
        }

        internal static global::Tide.Game.Box3D.Hit Read75(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Box3D.Hit had)
        {
            var v = (global::Tide.Authoring.Box3D.Hit.Value*)bytes;
            var into = had;
            into.other = new global::Tide.Entity(v->other.birth, v->other.lineage);
            into.point = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->point);
            into.normal = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->normal);
            into.speed = v->speed;
            return into;
        }

    }
}
