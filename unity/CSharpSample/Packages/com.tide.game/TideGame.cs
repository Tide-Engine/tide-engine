// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game
{
    // What this game's C# was made from: a view packet of another build isn't read by it.
    public static class TideGameSchema
    {
        public const string Hash = "A252C75DC2D73D18";
        public const string Game = "";
        public const int TickRate = 0;
        public static readonly string[] Scenes = {  };
        public static readonly string[] Prefabs = { "UnityEngine.SceneContents.Game" };
    }

    // The game's components, singletons and events as the package's classes, for the runner to read their values into
    static unsafe class TideGameTypes
    {
        [global::UnityEngine.RuntimeInitializeOnLoadMethod(global::UnityEngine.RuntimeInitializeLoadType.SubsystemRegistration)]
        static void Register()
        {
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Owner", typeof(global::Tide.Authoring.Owner));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Body", typeof(global::Tide.Authoring.Box3D.Body));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Box", typeof(global::Tide.Authoring.Box3D.Box));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Sphere", typeof(global::Tide.Authoring.Box3D.Sphere));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Capsule", typeof(global::Tide.Authoring.Box3D.Capsule));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.BodySettings", typeof(global::Tide.Authoring.Box3D.BodySettings));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.CollisionFilter", typeof(global::Tide.Authoring.Box3D.CollisionFilter));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.MeshCollider", typeof(global::Tide.Authoring.Box3D.MeshCollider));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.HullCollider", typeof(global::Tide.Authoring.Box3D.HullCollider));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.HeightFieldCollider", typeof(global::Tide.Authoring.Box3D.HeightFieldCollider));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Part", typeof(global::Tide.Authoring.Box3D.Part));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Joint", typeof(global::Tide.Authoring.Box3D.Joint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.DistanceJoint", typeof(global::Tide.Authoring.Box3D.DistanceJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.MotorJoint", typeof(global::Tide.Authoring.Box3D.MotorJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.FilterJoint", typeof(global::Tide.Authoring.Box3D.FilterJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.ParallelJoint", typeof(global::Tide.Authoring.Box3D.ParallelJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.PrismaticJoint", typeof(global::Tide.Authoring.Box3D.PrismaticJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.RevoluteJoint", typeof(global::Tide.Authoring.Box3D.RevoluteJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.SphericalJoint", typeof(global::Tide.Authoring.Box3D.SphericalJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.WeldJoint", typeof(global::Tide.Authoring.Box3D.WeldJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.WheelJoint", typeof(global::Tide.Authoring.Box3D.WheelJoint));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Glow", typeof(global::Tide.Authoring.Glow));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Body", typeof(global::Tide.Authoring.Balls.Body));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Ball", typeof(global::Tide.Authoring.Balls.Ball));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Thrower", typeof(global::Tide.Authoring.Balls.Thrower));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Ember", typeof(global::Tide.Authoring.Balls.Ember));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Time", typeof(global::Tide.Authoring.Time), () => new global::Tide.Authoring.Time());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Physics", typeof(global::Tide.Authoring.Box3D.Physics), () => new global::Tide.Authoring.Box3D.Physics());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "UnityEngine.LoadedScenes", typeof(global::Tide.Authoring.UnityEngine.LoadedScenes), () => new global::Tide.Authoring.UnityEngine.LoadedScenes());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Bounces", typeof(global::Tide.Authoring.Balls.Bounces), () => new global::Tide.Authoring.Balls.Bounces());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Touched", typeof(global::Tide.Authoring.Box3D.Touched), () => new global::Tide.Authoring.Box3D.Touched());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Parted", typeof(global::Tide.Authoring.Box3D.Parted), () => new global::Tide.Authoring.Box3D.Parted());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Box3D.Hit", typeof(global::Tide.Authoring.Box3D.Hit), () => new global::Tide.Authoring.Box3D.Hit());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Balls.Bounced", typeof(global::Tide.Authoring.Balls.Bounced), () => new global::Tide.Authoring.Balls.Bounced());
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.QueryFilter>("Box3D.QueryFilter", global::Tide.Authoring.TideGameData.Read6);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.RayHit>("Box3D.RayHit", global::Tide.Authoring.TideGameData.Read7);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.ShapeRecord>("Box3D.ShapeRecord", global::Tide.Authoring.TideGameData.Read8);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.ShapeSlots>("Box3D.ShapeSlots", global::Tide.Authoring.TideGameData.Read9);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.ShapeChange>("Box3D.ShapeChange", global::Tide.Authoring.TideGameData.Read10);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Contact>("Box3D.Contact", global::Tide.Authoring.TideGameData.Read11);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Strike>("Box3D.Strike", global::Tide.Authoring.TideGameData.Read12);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Found>("Box3D.Found", global::Tide.Authoring.TideGameData.Read13);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Sensors>("Box3D.Sensors", global::Tide.Authoring.TideGameData.Read14);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Copy>("Box3D.Copy", global::Tide.Authoring.TideGameData.Read15);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.CopyPart>("Box3D.CopyPart", global::Tide.Authoring.TideGameData.Read16);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Span>("Box3D.Span", global::Tide.Authoring.TideGameData.Read17);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Collider>("Box3D.Collider", global::Tide.Authoring.TideGameData.Read18);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.HullGeometry>("Box3D.HullGeometry", global::Tide.Authoring.TideGameData.Read19);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.HistoryFrame>("Box3D.HistoryFrame", global::Tide.Authoring.TideGameData.Read20);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SceneBounds>("Box3D.SceneBounds", global::Tide.Authoring.TideGameData.Read21);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SceneNode>("Box3D.SceneNode", global::Tide.Authoring.TideGameData.Read22);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Query>("Box3D.Query", global::Tide.Authoring.TideGameData.Read23);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SceneHit>("Box3D.SceneHit", global::Tide.Authoring.TideGameData.Read24);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SceneLeaf>("Box3D.SceneLeaf", global::Tide.Authoring.TideGameData.Read25);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SceneBranch>("Box3D.SceneBranch", global::Tide.Authoring.TideGameData.Read26);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Body>("Box3D.Body", global::Tide.Authoring.TideGameData.Read30);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Box>("Box3D.Box", global::Tide.Authoring.TideGameData.Read31);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Sphere>("Box3D.Sphere", global::Tide.Authoring.TideGameData.Read32);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Capsule>("Box3D.Capsule", global::Tide.Authoring.TideGameData.Read33);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.BodySettings>("Box3D.BodySettings", global::Tide.Authoring.TideGameData.Read34);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.CollisionFilter>("Box3D.CollisionFilter", global::Tide.Authoring.TideGameData.Read35);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.MeshCollider>("Box3D.MeshCollider", global::Tide.Authoring.TideGameData.Read36);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.HullCollider>("Box3D.HullCollider", global::Tide.Authoring.TideGameData.Read37);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.HeightFieldCollider>("Box3D.HeightFieldCollider", global::Tide.Authoring.TideGameData.Read38);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Part>("Box3D.Part", global::Tide.Authoring.TideGameData.Read39);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Joint>("Box3D.Joint", global::Tide.Authoring.TideGameData.Read40);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.DistanceJoint>("Box3D.DistanceJoint", global::Tide.Authoring.TideGameData.Read41);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.MotorJoint>("Box3D.MotorJoint", global::Tide.Authoring.TideGameData.Read42);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.FilterJoint>("Box3D.FilterJoint", global::Tide.Authoring.TideGameData.Read43);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.ParallelJoint>("Box3D.ParallelJoint", global::Tide.Authoring.TideGameData.Read44);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.PrismaticJoint>("Box3D.PrismaticJoint", global::Tide.Authoring.TideGameData.Read45);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.RevoluteJoint>("Box3D.RevoluteJoint", global::Tide.Authoring.TideGameData.Read46);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.SphericalJoint>("Box3D.SphericalJoint", global::Tide.Authoring.TideGameData.Read47);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.WeldJoint>("Box3D.WeldJoint", global::Tide.Authoring.TideGameData.Read48);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.WheelJoint>("Box3D.WheelJoint", global::Tide.Authoring.TideGameData.Read49);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Glow>("Glow", global::Tide.Authoring.TideGameData.Read50);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Physics>("Box3D.Physics", global::Tide.Authoring.TideGameData.Read63);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Touched>("Box3D.Touched", global::Tide.Authoring.TideGameData.Read76);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Parted>("Box3D.Parted", global::Tide.Authoring.TideGameData.Read77);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Box3D.Hit>("Box3D.Hit", global::Tide.Authoring.TideGameData.Read78);
        }
    }
}
namespace Tide.Game
{
    public enum Prediction : int
    {
        Rollback = 0,
        Delay = 1,
        Owned = 2,
    }
}
namespace Tide.Game
{
    public enum IOError : int
    {
        None = 0,
        NotFound = 1,
        AlreadyExists = 2,
        AccessDenied = 3,
        InvalidPath = 4,
        NotDirectory = 5,
        DirectoryNotEmpty = 6,
        OutOfSpace = 7,
        StorageUnavailable = 8,
        InvalidData = 9,
        Failed = 10,
    }
}
namespace Tide.Game
{
    public enum Anchor : int
    {
        UpperLeft = 0,
        UpperCenter = 1,
        UpperRight = 2,
        MiddleLeft = 3,
        MiddleCenter = 4,
        MiddleRight = 5,
        LowerLeft = 6,
        LowerCenter = 7,
        LowerRight = 8,
    }
}
namespace Tide.Game
{
    public enum Filter : int
    {
        Point = 0,
        Bilinear = 1,
    }
}
namespace Tide.Game
{
    public enum Blend : int
    {
        Alpha = 0,
        Add = 1,
        Multiply = 2,
        Replace = 3,
    }
}
namespace Tide.Game
{
    public enum SessionState : int
    {
        Offline = 0,
        Connecting = 1,
        Connected = 2,
    }
}
namespace Tide.Game
{
    public enum DisconnectReason : int
    {
        Left = 0,
        TimedOut = 1,
        Refused = 2,
        ServerLeft = 3,
        Failed = 4,
        Ended = 5,
        Kicked = 6,
        Banned = 7,
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// Where the package's systems are in a tick: all of them are one stage, in
    /// the order of their explicit stage offsets. A system of a game's that has to write
    /// into this tick's step says so with [Before(PhysicsStages.Step)]: it then
    /// runs before any of these, so what it writes into a body is what this tick
    /// steps from. Any other runs after them, as a package's files compile before
    /// the game's, and what it writes is the next tick's: but for the ones written
    /// above a system that's before the stage, which the default order then has
    /// before it too. [After(PhysicsStages.Step)] holds a system after.
    /// <para>Tide's enum Box3D.PhysicsStages, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public enum PhysicsStages : int
    {
        Step = 0,
    }
}
namespace Tide.Game.Box3D
{
    /// <summary>
    /// <para>Tide's enum Box3D.BodyType, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public enum BodyType : int
    {
        Static = 0,
        Kinematic = 1,
        Dynamic = 2,
    }
}
namespace Tide.Authoring
{
    // Tide's struct ViewTime, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct ViewTime
    {
        public int tick;
        public float alpha;
        public bool valid;

        public static ViewTime From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, ViewTime had = default)
        {
            var s = had;
            s.tick = v.tick;
            s.alpha = v.alpha;
            s.valid = v.valid;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.tick = tick;
            v.alpha = alpha;
            v.valid = valid;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = tick;
            *(float*)(into + 4) = alpha;
            *(bool*)(into + 8) = valid;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct ViewTime, as the game's C lays it out
        [global::Tide.Unity.TideType("ViewTime")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 12)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int tick;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public float alpha;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public bool valid;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Vertex, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Vertex
    {
        public global::UnityEngine.Vector2 position;
        public global::UnityEngine.Vector2 uv;
        public global::UnityEngine.Color color;

        public static Vertex From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Vertex had = default)
        {
            var s = had;
            s.position = v.position;
            s.uv = v.uv;
            s.color = v.color;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.position = position;
            v.uv = uv;
            v.color = color;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector2*)(into + 0) = position;
            *(global::UnityEngine.Vector2*)(into + 8) = uv;
            *(global::UnityEngine.Color*)(into + 16) = color;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Vertex, as the game's C lays it out
        [global::Tide.Unity.TideType("Vertex")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 position;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Vector2 uv;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Color color;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Vertex3, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Vertex3
    {
        public global::UnityEngine.Vector3 position;
        public global::UnityEngine.Vector2 uv;
        public global::UnityEngine.Color color;

        public static Vertex3 From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Vertex3 had = default)
        {
            var s = had;
            s.position = v.position;
            s.uv = v.uv;
            s.color = v.color;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.position = position;
            v.uv = uv;
            v.color = color;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = position;
            *(global::UnityEngine.Vector2*)(into + 12) = uv;
            *(global::UnityEngine.Color*)(into + 20) = color;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Vertex3, as the game's C lays it out
        [global::Tide.Unity.TideType("Vertex3")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 36)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 position;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector2 uv;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public global::UnityEngine.Color color;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Shape, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Shape
    {
        public global::UnityEngine.Vector2 center;
        public global::UnityEngine.Vector2 size;
        public float rotation;
        public float radius;
        public bool ellipse;
        public global::UnityEngine.Color color;
        public global::UnityEngine.Color color2;
        public float outline;
        public global::UnityEngine.Color outlineColor;
        public float soft;

        public static Shape From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Shape had = default)
        {
            var s = had;
            s.center = v.center;
            s.size = v.size;
            s.rotation = v.rotation;
            s.radius = v.radius;
            s.ellipse = v.ellipse;
            s.color = v.color;
            s.color2 = v.color2;
            s.outline = v.outline;
            s.outlineColor = v.outlineColor;
            s.soft = v.soft;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.center = center;
            v.size = size;
            v.rotation = rotation;
            v.radius = radius;
            v.ellipse = ellipse;
            v.color = color;
            v.color2 = color2;
            v.outline = outline;
            v.outlineColor = outlineColor;
            v.soft = soft;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector2*)(into + 0) = center;
            *(global::UnityEngine.Vector2*)(into + 8) = size;
            *(float*)(into + 16) = rotation;
            *(float*)(into + 20) = radius;
            *(bool*)(into + 24) = ellipse;
            *(global::UnityEngine.Color*)(into + 28) = color;
            *(global::UnityEngine.Color*)(into + 44) = color2;
            *(float*)(into + 60) = outline;
            *(global::UnityEngine.Color*)(into + 64) = outlineColor;
            *(float*)(into + 80) = soft;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Shape, as the game's C lays it out
        [global::Tide.Unity.TideType("Shape")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 84)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 center;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Vector2 size;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float rotation;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float radius;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public bool ellipse;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Color color;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public global::UnityEngine.Color color2;
            [global::System.Runtime.InteropServices.FieldOffset(60)] public float outline;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::UnityEngine.Color outlineColor;
            [global::System.Runtime.InteropServices.FieldOffset(80)] public float soft;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct GUITheme, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct GUITheme
    {
        public global::UnityEngine.Color text;
        public global::UnityEngine.Color panel;
        public global::UnityEngine.Color control;
        public global::UnityEngine.Color hot;
        public global::UnityEngine.Color pressed;
        public global::UnityEngine.Color field;
        public global::UnityEngine.Color fieldHot;
        public global::UnityEngine.Color accent;
        public float radius;
        public global::UnityEngine.Color border;
        public float borderWidth;
        public float shading;
        public global::UnityEngine.Color shadow;
        public float shadowSize;
        public float transition;
        public float textSize;
        public float padding;
        public float spacing;

        public static GUITheme From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, GUITheme had = default)
        {
            var s = had;
            s.text = v.text;
            s.panel = v.panel;
            s.control = v.control;
            s.hot = v.hot;
            s.pressed = v.pressed;
            s.field = v.field;
            s.fieldHot = v.fieldHot;
            s.accent = v.accent;
            s.radius = v.radius;
            s.border = v.border;
            s.borderWidth = v.borderWidth;
            s.shading = v.shading;
            s.shadow = v.shadow;
            s.shadowSize = v.shadowSize;
            s.transition = v.transition;
            s.textSize = v.textSize;
            s.padding = v.padding;
            s.spacing = v.spacing;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.text = text;
            v.panel = panel;
            v.control = control;
            v.hot = hot;
            v.pressed = pressed;
            v.field = field;
            v.fieldHot = fieldHot;
            v.accent = accent;
            v.radius = radius;
            v.border = border;
            v.borderWidth = borderWidth;
            v.shading = shading;
            v.shadow = shadow;
            v.shadowSize = shadowSize;
            v.transition = transition;
            v.textSize = textSize;
            v.padding = padding;
            v.spacing = spacing;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Color*)(into + 0) = text;
            *(global::UnityEngine.Color*)(into + 16) = panel;
            *(global::UnityEngine.Color*)(into + 32) = control;
            *(global::UnityEngine.Color*)(into + 48) = hot;
            *(global::UnityEngine.Color*)(into + 64) = pressed;
            *(global::UnityEngine.Color*)(into + 80) = field;
            *(global::UnityEngine.Color*)(into + 96) = fieldHot;
            *(global::UnityEngine.Color*)(into + 112) = accent;
            *(float*)(into + 128) = radius;
            *(global::UnityEngine.Color*)(into + 132) = border;
            *(float*)(into + 148) = borderWidth;
            *(float*)(into + 152) = shading;
            *(global::UnityEngine.Color*)(into + 156) = shadow;
            *(float*)(into + 172) = shadowSize;
            *(float*)(into + 176) = transition;
            *(float*)(into + 180) = textSize;
            *(float*)(into + 184) = padding;
            *(float*)(into + 188) = spacing;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct GUITheme, as the game's C lays it out
        [global::Tide.Unity.TideType("GUITheme")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 200)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Color text;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Color panel;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::UnityEngine.Color control;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public global::UnityEngine.Color hot;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::UnityEngine.Color pressed;
            [global::System.Runtime.InteropServices.FieldOffset(80)] public global::UnityEngine.Color field;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public global::UnityEngine.Color fieldHot;
            [global::System.Runtime.InteropServices.FieldOffset(112)] public global::UnityEngine.Color accent;
            [global::System.Runtime.InteropServices.FieldOffset(128)] public float radius;
            [global::System.Runtime.InteropServices.FieldOffset(132)] public global::UnityEngine.Color border;
            [global::System.Runtime.InteropServices.FieldOffset(148)] public float borderWidth;
            [global::System.Runtime.InteropServices.FieldOffset(152)] public float shading;
            [global::System.Runtime.InteropServices.FieldOffset(156)] public global::UnityEngine.Color shadow;
            [global::System.Runtime.InteropServices.FieldOffset(172)] public float shadowSize;
            [global::System.Runtime.InteropServices.FieldOffset(176)] public float transition;
            [global::System.Runtime.InteropServices.FieldOffset(180)] public float textSize;
            [global::System.Runtime.InteropServices.FieldOffset(184)] public float padding;
            [global::System.Runtime.InteropServices.FieldOffset(188)] public float spacing;
            [global::System.Runtime.InteropServices.FieldOffset(192)] public fixed byte font[8]; // Font: its bytes
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct GUIControl, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct GUIControl
    {
        public bool hovered;
        public bool pressed;
        public bool focused;
        public bool clicked;
        public bool down;
        public bool up;
        public bool cancelled;
        public global::UnityEngine.Vector2 position;
        public float hover;
        public float press;
        public float focus;

        public static GUIControl From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, GUIControl had = default)
        {
            var s = had;
            s.hovered = v.hovered;
            s.pressed = v.pressed;
            s.focused = v.focused;
            s.clicked = v.clicked;
            s.down = v.down;
            s.up = v.up;
            s.cancelled = v.cancelled;
            s.position = v.position;
            s.hover = v.hover;
            s.press = v.press;
            s.focus = v.focus;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.hovered = hovered;
            v.pressed = pressed;
            v.focused = focused;
            v.clicked = clicked;
            v.down = down;
            v.up = up;
            v.cancelled = cancelled;
            v.position = position;
            v.hover = hover;
            v.press = press;
            v.focus = focus;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 0) = hovered;
            *(bool*)(into + 1) = pressed;
            *(bool*)(into + 2) = focused;
            *(bool*)(into + 3) = clicked;
            *(bool*)(into + 4) = down;
            *(bool*)(into + 5) = up;
            *(bool*)(into + 6) = cancelled;
            *(global::UnityEngine.Vector2*)(into + 8) = position;
            *(float*)(into + 16) = hover;
            *(float*)(into + 20) = press;
            *(float*)(into + 24) = focus;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct GUIControl, as the game's C lays it out
        [global::Tide.Unity.TideType("GUIControl")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 28)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public bool hovered;
            [global::System.Runtime.InteropServices.FieldOffset(1)] public bool pressed;
            [global::System.Runtime.InteropServices.FieldOffset(2)] public bool focused;
            [global::System.Runtime.InteropServices.FieldOffset(3)] public bool clicked;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public bool down;
            [global::System.Runtime.InteropServices.FieldOffset(5)] public bool up;
            [global::System.Runtime.InteropServices.FieldOffset(6)] public bool cancelled;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::UnityEngine.Vector2 position;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float hover;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float press;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float focus;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.QueryFilter, as Unity code has it
    /// <summary>
    /// What a ray or a shape that's cast met first: the body's entity, the part
    /// its shape is on (the entity itself, for a shape of its own), where, the
    /// shape's surface there, and how far along the way from 0 to 1.
    /// <para>Tide's struct Box3D.QueryFilter, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct QueryFilter
    {
        public long category;
        public long mask;

        public static QueryFilter From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, QueryFilter had = default)
        {
            var s = had;
            s.category = v.category;
            s.mask = v.mask;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.category = category;
            v.mask = mask;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = category;
            *(long*)(into + 8) = mask;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.QueryFilter, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.QueryFilter")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long category;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long mask;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.RayHit, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.RayHit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct RayHit
    {
        public global::UnityEngine.GameObject entity;
        public global::UnityEngine.GameObject part;
        public global::UnityEngine.Vector3 point;
        public global::UnityEngine.Vector3 normal;
        public float fraction;

        public static RayHit From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, RayHit had = default)
        {
            var s = had;
            s.entity = runner.GameObjectOf(v.entity);
            s.part = runner.GameObjectOf(v.part);
            s.point = v.point;
            s.normal = v.normal;
            s.fraction = v.fraction;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.entity = writer.Entity(entity);
            v.part = writer.Entity(part);
            v.point = point;
            v.normal = normal;
            v.fraction = fraction;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (entity != null) *(global::Tide.Unity.TideEntityId*)(into + 0) = writer.Entity(entity);
            if (part != null) *(global::Tide.Unity.TideEntityId*)(into + 16) = writer.Entity(part);
            *(global::UnityEngine.Vector3*)(into + 32) = point;
            *(global::UnityEngine.Vector3*)(into + 44) = normal;
            *(float*)(into + 56) = fraction;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.RayHit, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.RayHit")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 64)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId entity;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId part;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::UnityEngine.Vector3 point;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public global::UnityEngine.Vector3 normal;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public float fraction;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.ShapeRecord, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeRecord, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct ShapeRecord
    {
        public global::UnityEngine.GameObject owner;
        public long body;
        public long shape;
        public global::System.Collections.Generic.List<byte> source;
        public int kind;

        public static ShapeRecord From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, ShapeRecord had = default)
        {
            var s = had;
            s.owner = runner.GameObjectOf(v.owner);
            s.body = v.body;
            s.shape = v.shape;
            s.source = global::Tide.Unity.TideRead.List<byte, byte>(packet, runner, v.source.handle, (e0, p0, r0) => e0, s.source);
            s.kind = v.kind;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.owner = writer.Entity(owner);
            v.body = body;
            v.shape = shape;
            v.source = writer.List(source);
            v.kind = kind;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (owner != null) *(global::Tide.Unity.TideEntityId*)(into + 0) = writer.Entity(owner);
            *(long*)(into + 16) = body;
            *(long*)(into + 24) = shape;
            *(global::Tide.Unity.TideList*)(into + 32) = writer.List(source);
            *(int*)(into + 40) = kind;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.ShapeRecord, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.ShapeRecord")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId owner;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public long shape;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideList source;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public int kind;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.ShapeSlots, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeSlots, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct ShapeSlots
    {
        public int box;
        public int sphere;
        public int capsule;
        public int mesh;
        public int hull;
        public int heightField;

        public static ShapeSlots From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, ShapeSlots had = default)
        {
            var s = had;
            s.box = v.box;
            s.sphere = v.sphere;
            s.capsule = v.capsule;
            s.mesh = v.mesh;
            s.hull = v.hull;
            s.heightField = v.heightField;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.box = box;
            v.sphere = sphere;
            v.capsule = capsule;
            v.mesh = mesh;
            v.hull = hull;
            v.heightField = heightField;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = box;
            *(int*)(into + 4) = sphere;
            *(int*)(into + 8) = capsule;
            *(int*)(into + 12) = mesh;
            *(int*)(into + 16) = hull;
            *(int*)(into + 20) = heightField;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.ShapeSlots, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.ShapeSlots")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int box;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public int sphere;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public int capsule;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public int mesh;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int hull;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public int heightField;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.ShapeChange, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.ShapeChange, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct ShapeChange
    {
        public global::UnityEngine.GameObject owner;
        public long body;
        public long before;
        public long after;
        public int kind;
        public bool sensor;

        public static ShapeChange From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, ShapeChange had = default)
        {
            var s = had;
            s.owner = runner.GameObjectOf(v.owner);
            s.body = v.body;
            s.before = v.before;
            s.after = v.after;
            s.kind = v.kind;
            s.sensor = v.sensor;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.owner = writer.Entity(owner);
            v.body = body;
            v.before = before;
            v.after = after;
            v.kind = kind;
            v.sensor = sensor;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (owner != null) *(global::Tide.Unity.TideEntityId*)(into + 0) = writer.Entity(owner);
            *(long*)(into + 16) = body;
            *(long*)(into + 24) = before;
            *(long*)(into + 32) = after;
            *(int*)(into + 40) = kind;
            *(bool*)(into + 44) = sensor;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.ShapeChange, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.ShapeChange")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId owner;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public long before;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public long after;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public int kind;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public bool sensor;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Contact, as Unity code has it
    /// <summary>
    /// The package's own: what its systems and its questions pass to C and back
    /// <para>Tide's struct Box3D.Contact, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Contact
    {
        public long a;
        public long b;
        public long shapeA;
        public long shapeB;
        public bool began;

        public static Contact From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Contact had = default)
        {
            var s = had;
            s.a = v.a;
            s.b = v.b;
            s.shapeA = v.shapeA;
            s.shapeB = v.shapeB;
            s.began = v.began;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.a = a;
            v.b = b;
            v.shapeA = shapeA;
            v.shapeB = shapeB;
            v.began = began;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = a;
            *(long*)(into + 8) = b;
            *(long*)(into + 16) = shapeA;
            *(long*)(into + 24) = shapeB;
            *(bool*)(into + 32) = began;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Contact, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Contact")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long a;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long b;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long shapeA;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public long shapeB;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public bool began;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Strike, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.Strike, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Strike
    {
        public long a;
        public long b;
        public global::UnityEngine.Vector3 point;
        public global::UnityEngine.Vector3 normal;
        public float speed;

        public static Strike From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Strike had = default)
        {
            var s = had;
            s.a = v.a;
            s.b = v.b;
            s.point = v.point;
            s.normal = v.normal;
            s.speed = v.speed;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.a = a;
            v.b = b;
            v.point = point;
            v.normal = normal;
            v.speed = speed;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = a;
            *(long*)(into + 8) = b;
            *(global::UnityEngine.Vector3*)(into + 16) = point;
            *(global::UnityEngine.Vector3*)(into + 28) = normal;
            *(float*)(into + 40) = speed;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Strike, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Strike")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long a;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long b;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Vector3 point;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Vector3 normal;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float speed;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Found, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.Found, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Found
    {
        public long body;
        public long shape;
        public global::UnityEngine.Vector3 point;
        public global::UnityEngine.Vector3 normal;
        public float fraction;

        public static Found From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Found had = default)
        {
            var s = had;
            s.body = v.body;
            s.shape = v.shape;
            s.point = v.point;
            s.normal = v.normal;
            s.fraction = v.fraction;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.body = body;
            v.shape = shape;
            v.point = point;
            v.normal = normal;
            v.fraction = fraction;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = body;
            *(long*)(into + 8) = shape;
            *(global::UnityEngine.Vector3*)(into + 16) = point;
            *(global::UnityEngine.Vector3*)(into + 28) = normal;
            *(float*)(into + 40) = fraction;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Found, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Found")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long shape;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Vector3 point;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Vector3 normal;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float fraction;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Sensors, as Unity code has it
    /// <summary>
    /// An entity's sensors: Box3D's handle to each of its shapes that is one
    /// <para>Tide's struct Box3D.Sensors, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Sensors
    {
        public long box;
        public long sphere;
        public long capsule;
        public long hull;

        public static Sensors From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Sensors had = default)
        {
            var s = had;
            s.box = v.box;
            s.sphere = v.sphere;
            s.capsule = v.capsule;
            s.hull = v.hull;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.box = box;
            v.sphere = sphere;
            v.capsule = capsule;
            v.hull = hull;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = box;
            *(long*)(into + 8) = sphere;
            *(long*)(into + 16) = capsule;
            *(long*)(into + 24) = hull;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Sensors, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Sensors")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long box;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long sphere;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long capsule;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public long hull;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Copy, as Unity code has it
    /// <summary>
    /// A copy of another shard's body near this one's border, and when it was last seen
    /// <para>Tide's struct Box3D.Copy, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Copy
    {
        public long body;
        public int tick;

        public static Copy From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Copy had = default)
        {
            var s = had;
            s.body = v.body;
            s.tick = v.tick;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.body = body;
            v.tick = tick;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = body;
            *(int*)(into + 8) = tick;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Copy, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Copy")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public int tick;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.CopyPart, as Unity code has it
    /// <summary>
    /// ...and a part whose shapes are on a copy, and when it was last seen
    /// <para>Tide's struct Box3D.CopyPart, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct CopyPart
    {
        public global::UnityEngine.GameObject of;
        public long body;
        public int tick;

        public static CopyPart From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, CopyPart had = default)
        {
            var s = had;
            s.of = runner.GameObjectOf(v.of);
            s.body = v.body;
            s.tick = v.tick;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.of = writer.Entity(of);
            v.body = body;
            v.tick = tick;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            if (of != null) *(global::Tide.Unity.TideEntityId*)(into + 0) = writer.Entity(of);
            *(long*)(into + 16) = body;
            *(int*)(into + 24) = tick;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.CopyPart, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.CopyPart")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId of;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public int tick;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Span, as Unity code has it
    /// <summary>
    /// The box a body's shapes cover, by Box's handle
    /// <para>Tide's struct Box3D.Span, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Span
    {
        public global::UnityEngine.Vector3 lo;
        public global::UnityEngine.Vector3 hi;

        public static Span From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Span had = default)
        {
            var s = had;
            s.lo = v.lo;
            s.hi = v.hi;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.lo = lo;
            v.hi = hi;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = lo;
            *(global::UnityEngine.Vector3*)(into + 12) = hi;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Span, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Span")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 lo;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 hi;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Collider, as Unity code has it
    /// <summary>
    /// Immutable geometry records: local shape points and the body's pose.
    /// <para>Tide's struct Box3D.Collider, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Collider
    {
        public long body;
        public long shape;
        public global::UnityEngine.GameObject entity;
        public global::UnityEngine.GameObject part;
        public int snaps;
        public global::UnityEngine.Vector3 position;
        public global::UnityEngine.Quaternion rotation;
        public global::UnityEngine.Vector3[] points;
        public int count;
        public float radius;
        public bool sensor;
        /// <summary>One-based index in the accompanying hull geometry list</summary>
        public int geometry;
        public long category;
        public long mask;

        public static Collider From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Collider had = default)
        {
            var s = had;
            s.body = v.body;
            s.shape = v.shape;
            s.entity = runner.GameObjectOf(v.entity);
            s.part = runner.GameObjectOf(v.part);
            s.snaps = v.snaps;
            s.position = v.position;
            s.rotation = v.rotation;
            s.points = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector3, global::UnityEngine.Vector3>(packet, runner, v.points, 8, (e0, p0, r0) => e0, s.points);
            s.count = v.count;
            s.radius = v.radius;
            s.sensor = v.sensor;
            s.geometry = v.geometry;
            s.category = v.category;
            s.mask = v.mask;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.body = body;
            v.shape = shape;
            v.entity = writer.Entity(entity);
            v.part = writer.Entity(part);
            v.snaps = snaps;
            v.position = position;
            v.rotation = rotation;
            v.count = count;
            v.radius = radius;
            v.sensor = sensor;
            v.geometry = geometry;
            v.category = category;
            v.mask = mask;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = body;
            *(long*)(into + 8) = shape;
            if (entity != null) *(global::Tide.Unity.TideEntityId*)(into + 16) = writer.Entity(entity);
            if (part != null) *(global::Tide.Unity.TideEntityId*)(into + 32) = writer.Entity(part);
            *(int*)(into + 48) = snaps;
            *(global::UnityEngine.Vector3*)(into + 52) = position;
            *(global::UnityEngine.Quaternion*)(into + 64) = rotation;
            writer.Array<global::UnityEngine.Vector3, global::UnityEngine.Vector3>(points, (into + 80), 8, (e0, w0) => e0);
            *(int*)(into + 176) = count;
            *(float*)(into + 180) = radius;
            *(bool*)(into + 184) = sensor;
            *(int*)(into + 188) = geometry;
            *(long*)(into + 192) = category;
            *(long*)(into + 200) = mask;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Collider, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Collider")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 208)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long body;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public long shape;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId entity;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideEntityId part;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public int snaps;
            [global::System.Runtime.InteropServices.FieldOffset(52)] public global::UnityEngine.Vector3 position;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::UnityEngine.Quaternion rotation;
            [global::System.Runtime.InteropServices.FieldOffset(80)] public fixed byte points[96]; // float3[8]: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(176)] public int count;
            [global::System.Runtime.InteropServices.FieldOffset(180)] public float radius;
            [global::System.Runtime.InteropServices.FieldOffset(184)] public bool sensor;
            [global::System.Runtime.InteropServices.FieldOffset(188)] public int geometry;
            [global::System.Runtime.InteropServices.FieldOffset(192)] public long category;
            [global::System.Runtime.InteropServices.FieldOffset(200)] public long mask;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.HullGeometry, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.HullGeometry, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct HullGeometry
    {
        public global::UnityEngine.Vector3[] points;
        public global::UnityEngine.Vector4[] planes;
        public int count;
        public int faces;

        public static HullGeometry From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, HullGeometry had = default)
        {
            var s = had;
            s.points = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector3, global::UnityEngine.Vector3>(packet, runner, v.points, 128, (e0, p0, r0) => e0, s.points);
            s.planes = global::Tide.Unity.TideRead.Array<global::UnityEngine.Vector4, global::UnityEngine.Vector4>(packet, runner, v.planes, 128, (e0, p0, r0) => e0, s.planes);
            s.count = v.count;
            s.faces = v.faces;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.count = count;
            v.faces = faces;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            writer.Array<global::UnityEngine.Vector3, global::UnityEngine.Vector3>(points, (into + 0), 128, (e0, w0) => e0);
            writer.Array<global::UnityEngine.Vector4, global::UnityEngine.Vector4>(planes, (into + 1536), 128, (e0, w0) => e0);
            *(int*)(into + 3584) = count;
            *(int*)(into + 3588) = faces;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.HullGeometry, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.HullGeometry")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 3592)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public fixed byte points[1536]; // float3[128]: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(1536)] public fixed byte planes[2048]; // float4[128]: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(3584)] public int count;
            [global::System.Runtime.InteropServices.FieldOffset(3588)] public int faces;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.HistoryFrame, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.HistoryFrame, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct HistoryFrame
    {
        public int tick;
        public global::System.Collections.Generic.List<global::Tide.Authoring.Box3D.Collider> colliders;
        public global::System.Collections.Generic.List<global::Tide.Authoring.Box3D.HullGeometry> hulls;

        public static HistoryFrame From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, HistoryFrame had = default)
        {
            var s = had;
            s.tick = v.tick;
            s.colliders = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.Collider.Value, global::Tide.Authoring.Box3D.Collider>(packet, runner, v.colliders.handle, (e0, p0, r0) => global::Tide.Authoring.Box3D.Collider.From(e0, p0, r0), s.colliders);
            s.hulls = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HullGeometry.Value, global::Tide.Authoring.Box3D.HullGeometry>(packet, runner, v.hulls.handle, (e0, p0, r0) => global::Tide.Authoring.Box3D.HullGeometry.From(e0, p0, r0), s.hulls);
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.tick = tick;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = tick;
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List<global::Tide.Authoring.Box3D.Collider, global::Tide.Authoring.Box3D.Collider.Value>(colliders, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<global::Tide.Authoring.Box3D.HullGeometry, global::Tide.Authoring.Box3D.HullGeometry.Value>(hulls, (e0, w0) => e0.PutLocal(w0));
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.HistoryFrame, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.HistoryFrame")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int tick;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList colliders;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList hulls;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.SceneBounds, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.SceneBounds, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct SceneBounds
    {
        public global::UnityEngine.Vector3 min;
        public global::UnityEngine.Vector3 max;
        public bool valid;

        public static SceneBounds From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, SceneBounds had = default)
        {
            var s = had;
            s.min = v.min;
            s.max = v.max;
            s.valid = v.valid;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.min = min;
            v.max = max;
            v.valid = valid;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = min;
            *(global::UnityEngine.Vector3*)(into + 12) = max;
            *(bool*)(into + 24) = valid;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.SceneBounds, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SceneBounds")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 28)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 min;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 max;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public bool valid;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.SceneNode, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.SceneNode, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct SceneNode
    {
        public global::UnityEngine.Vector3 min;
        public global::UnityEngine.Vector3 max;
        public int collider;
        public int next;

        public static SceneNode From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, SceneNode had = default)
        {
            var s = had;
            s.min = v.min;
            s.max = v.max;
            s.collider = v.collider;
            s.next = v.next;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.min = min;
            v.max = max;
            v.collider = collider;
            v.next = next;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = min;
            *(global::UnityEngine.Vector3*)(into + 12) = max;
            *(int*)(into + 24) = collider;
            *(int*)(into + 28) = next;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.SceneNode, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SceneNode")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 min;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector3 max;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public int collider;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public int next;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.Query, as Unity code has it
    /// <summary>
    /// A detached read-only query scene. Preparing it never moves live bodies.
    /// <para>Tide's struct Box3D.Query, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Query
    {
        public global::System.Collections.Generic.List<global::Tide.Authoring.Box3D.Collider> colliders;
        public global::System.Collections.Generic.List<global::Tide.Authoring.Box3D.SceneNode> nodes;
        public global::System.Collections.Generic.List<global::Tide.Authoring.Box3D.HullGeometry> hulls;

        public static Query From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Query had = default)
        {
            var s = had;
            s.colliders = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.Collider.Value, global::Tide.Authoring.Box3D.Collider>(packet, runner, v.colliders.handle, (e0, p0, r0) => global::Tide.Authoring.Box3D.Collider.From(e0, p0, r0), s.colliders);
            s.nodes = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.SceneNode.Value, global::Tide.Authoring.Box3D.SceneNode>(packet, runner, v.nodes.handle, (e0, p0, r0) => global::Tide.Authoring.Box3D.SceneNode.From(e0, p0, r0), s.nodes);
            s.hulls = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Box3D.HullGeometry.Value, global::Tide.Authoring.Box3D.HullGeometry>(packet, runner, v.hulls.handle, (e0, p0, r0) => global::Tide.Authoring.Box3D.HullGeometry.From(e0, p0, r0), s.hulls);
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideList*)(into + 0) = writer.List<global::Tide.Authoring.Box3D.Collider, global::Tide.Authoring.Box3D.Collider.Value>(colliders, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List<global::Tide.Authoring.Box3D.SceneNode, global::Tide.Authoring.Box3D.SceneNode.Value>(nodes, (e0, w0) => e0.PutLocal(w0));
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<global::Tide.Authoring.Box3D.HullGeometry, global::Tide.Authoring.Box3D.HullGeometry.Value>(hulls, (e0, w0) => e0.PutLocal(w0));
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.Query, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Query")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideList colliders;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList nodes;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList hulls;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.SceneHit, as Unity code has it
    /// <summary>
    /// Temporary query results retain the collider key while sorting. Adjacent
    /// candidates of a mesh share that key, so only its nearest triangle is kept.
    /// <para>Tide's struct Box3D.SceneHit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct SceneHit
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
        public global::Tide.Authoring.Box3D.RayHit hit;

        public static SceneHit From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, SceneHit had = default)
        {
            var s = had;
            s.shape = v.shape;
            s.hit = global::Tide.Authoring.Box3D.RayHit.From(v.hit, packet, runner, s.hit);
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.shape = shape;
            v.hit = hit.Pack(writer);
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(long*)(into + 0) = shape;
            hit.PutLocal((into + 8), writer);
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.SceneHit, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SceneHit")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 72)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public long shape;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Authoring.Box3D.RayHit.Value hit;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.SceneLeaf, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.SceneLeaf, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct SceneLeaf
    {
        public global::Tide.Authoring.Box3D.SceneBounds bounds;
        public int collider;
        public float key;

        public static SceneLeaf From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, SceneLeaf had = default)
        {
            var s = had;
            s.bounds = global::Tide.Authoring.Box3D.SceneBounds.From(v.bounds, packet, runner, s.bounds);
            s.collider = v.collider;
            s.key = v.key;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.bounds = bounds.Pack(writer);
            v.collider = collider;
            v.key = key;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            bounds.PutLocal((into + 0), writer);
            *(int*)(into + 28) = collider;
            *(float*)(into + 32) = key;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.SceneLeaf, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SceneLeaf")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 36)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Authoring.Box3D.SceneBounds.Value bounds;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public int collider;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float key;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's struct Box3D.SceneBranch, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Box3D.SceneBranch, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct SceneBranch
    {
        public int first;
        public int count;

        public static SceneBranch From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, SceneBranch had = default)
        {
            var s = had;
            s.first = v.first;
            s.count = v.count;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.first = first;
            v.count = count;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = first;
            *(int*)(into + 4) = count;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Box3D.SceneBranch, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.SceneBranch")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int first;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public int count;
        }
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's struct Balls.Tag, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Tag
    {
        public string name;
        public int at;

        public static Tag From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Tag had = default)
        {
            var s = had;
            s.name = v.name.Read(packet, s.name);
            s.at = v.at;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.name = writer.Text(name);
            v.at = at;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideText*)(into + 0) = writer.Text(name);
            *(int*)(into + 8) = at;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Balls.Tag, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Tag")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideText name;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public int at;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct tide_hierarchy_node
    [global::Tide.Unity.TideType("tide_hierarchy_node")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 64)]
    public unsafe partial struct tide_hierarchy_node
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId parent;
        [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId first;
        [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideEntityId next;
        [global::System.Runtime.InteropServices.FieldOffset(48)] public global::Tide.Unity.TideEntityId previous;
    }
}
namespace Tide.Authoring.UnityEngine
{
    // Tide's component UnityEngine.Source
    [global::Tide.Unity.TideType("UnityEngine.Source")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
    public unsafe partial struct Source
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public int asset;
        [global::System.Runtime.InteropServices.FieldOffset(4)] public int node;
    }
}
namespace Tide.Authoring.UnityEngine.Scenes
{
    // Tide's component UnityEngine.Scenes.Game
    [global::Tide.Unity.TideType("UnityEngine.Scenes.Game")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct Game
    {
    }
}
namespace Tide.Authoring
{
    // Tide's component Main
    [global::Tide.Unity.TideType("Main")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct Main
    {
    }
}
namespace Tide.Authoring
{
    // Tide's component Transform
    [global::Tide.Unity.TideType("Transform")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
    public unsafe partial struct Transform
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 localPosition;
        [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Quaternion localRotation;
        [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Vector3 localScale;
    }
}
namespace Tide.Authoring
{
    // Tide's struct tide_far
    [global::Tide.Unity.TideType("tide_far")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct tide_far
    {
    }
}
namespace Tide.Authoring
{
    // Tide's singleton Time, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    public sealed partial class Time : global::Tide.Unity.TideSingleton
    {
        public float dt;
        public int tick;
        public float t;
        public int tickRate;
        public float maxRewind;

        public override string TideName => "Time";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            dt = v.dt;
            tick = v.tick;
            t = v.t;
            tickRate = v.tickRate;
            maxRewind = v.maxRewind;
        }

        // Tide's singleton Time, as the game's C lays it out
        [global::Tide.Unity.TideType("Time")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 20)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float dt;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public int tick;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float t;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public int tickRate;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float maxRewind;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Session, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Session
    {
        public global::Tide.Game.SessionState state;
        public uint player;
        public int ping;
        public bool server;
        public bool open;

        public static Session From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Session had = default)
        {
            var s = had;
            s.state = v.state;
            s.player = v.player;
            s.ping = v.ping;
            s.server = v.server;
            s.open = v.open;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.state = state;
            v.player = player;
            v.ping = ping;
            v.server = server;
            v.open = open;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Game.SessionState*)(into + 0) = state;
            *(uint*)(into + 4) = player;
            *(int*)(into + 8) = ping;
            *(bool*)(into + 12) = server;
            *(bool*)(into + 13) = open;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Session, as the game's C lays it out
        [global::Tide.Unity.TideType("Session")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Game.SessionState state;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public uint player;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public int ping;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public bool server;
            [global::System.Runtime.InteropServices.FieldOffset(13)] public bool open;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's singleton Box3D.Physics, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    /// <summary>
    /// Box3D's world. In a sharded world each shard keeps its own ([Native]) of
    /// the bodies it owns, and a body that goes to another shard is made there anew
    /// from its Body; the settings are the world's, as a game sets them.
    /// <para>Tide's singleton Box3D.Physics, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public sealed partial class Physics : global::Tide.Unity.TideSingleton
    {
        public global::UnityEngine.Vector3 gravity;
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

        public override string TideName => "Box3D.Physics";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            gravity = v.gravity;
            substeps = v.substeps;
            contactStiffness = v.contactStiffness;
            contactDamping = v.contactDamping;
            contactSpeed = v.contactSpeed;
            bounceSpeed = v.bounceSpeed;
            hitSpeed = v.hitSpeed;
            sleeping = v.sleeping;
        }

        // Tide's singleton Box3D.Physics, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Physics")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 480)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 gravity;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public int substeps;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public float contactStiffness;
            [global::System.Runtime.InteropServices.FieldOffset(20)] public float contactDamping;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public float contactSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public float bounceSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public float hitSpeed;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public bool sleeping;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public int bodies;
            [global::System.Runtime.InteropServices.FieldOffset(44)] public int shapes;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public long stamp;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public fixed byte state[32]; // Resident: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(88)] public bool moved;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public global::Tide.Unity.TideList gone;
            [global::System.Runtime.InteropServices.FieldOffset(104)] public global::Tide.Unity.TideMap owners;
            [global::System.Runtime.InteropServices.FieldOffset(136)] public global::Tide.Unity.TideList goneShapes;
            [global::System.Runtime.InteropServices.FieldOffset(144)] public global::Tide.Unity.TideMap parts;
            [global::System.Runtime.InteropServices.FieldOffset(176)] public global::Tide.Unity.TideMap sensors;
            [global::System.Runtime.InteropServices.FieldOffset(208)] public global::Tide.Unity.TideMap joints;
            [global::System.Runtime.InteropServices.FieldOffset(240)] public float historyDt;
            [global::System.Runtime.InteropServices.FieldOffset(244)] public float historyLimit;
            [global::System.Runtime.InteropServices.FieldOffset(248)] public int historyTick;
            [global::System.Runtime.InteropServices.FieldOffset(256)] public global::Tide.Unity.TideMap selected;
            [global::System.Runtime.InteropServices.FieldOffset(288)] public global::Tide.Unity.TideList pending;
            [global::System.Runtime.InteropServices.FieldOffset(296)] public global::Tide.Unity.TideList history;
            [global::System.Runtime.InteropServices.FieldOffset(304)] public global::Tide.Unity.TideList colliders;
            [global::System.Runtime.InteropServices.FieldOffset(312)] public global::Tide.Unity.TideMap colliderIndex;
            [global::System.Runtime.InteropServices.FieldOffset(344)] public global::Tide.Unity.TideList freeColliders;
            [global::System.Runtime.InteropServices.FieldOffset(352)] public global::Tide.Unity.TideList pendingHulls;
            [global::System.Runtime.InteropServices.FieldOffset(360)] public global::Tide.Unity.TideList topology;
            [global::System.Runtime.InteropServices.FieldOffset(368)] public bool topologyChanged;
            [global::System.Runtime.InteropServices.FieldOffset(376)] public long shardMoves;
            [global::System.Runtime.InteropServices.FieldOffset(384)] public global::Tide.Unity.TideMap copies;
            [global::System.Runtime.InteropServices.FieldOffset(416)] public global::Tide.Unity.TideMap copyOf;
            [global::System.Runtime.InteropServices.FieldOffset(448)] public global::Tide.Unity.TideMap copiedParts;
        }
    }
}
namespace Tide.Authoring.UnityEngine
{
    // Tide's singleton UnityEngine.LoadedScenes, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    public sealed partial class LoadedScenes : global::Tide.Unity.TideSingleton
    {
        public global::System.Collections.Generic.Dictionary<int, global::UnityEngine.GameObject> loaded;
        public uint opener;
        public bool heard;
        public bool opened;

        public override string TideName => "UnityEngine.LoadedScenes";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            loaded = global::Tide.Unity.TideRead.Map<int, global::Tide.Unity.TideEntityId, int, global::UnityEngine.GameObject>(packet, runner, v.loaded.handle, (k0, p0, r0) => k0, (e0, p0, r0) => r0.GameObjectOf(e0), loaded);
            opener = v.opener;
            heard = v.heard;
            opened = v.opened;
        }

        // Tide's singleton UnityEngine.LoadedScenes, as the game's C lays it out
        [global::Tide.Unity.TideType("UnityEngine.LoadedScenes")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideMap loaded;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public uint opener;
            [global::System.Runtime.InteropServices.FieldOffset(36)] public bool heard;
            [global::System.Runtime.InteropServices.FieldOffset(37)] public bool opened;
        }
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's singleton Balls.Bounces, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    public sealed partial class Bounces : global::Tide.Unity.TideSingleton
    {
        public int count;

        public override string TideName => "Balls.Bounces";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            count = v.count;
        }

        // Tide's singleton Balls.Bounces, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Bounces")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int count;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's singleton tide_hierarchy
    [global::Tide.Unity.TideType("tide_hierarchy")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
    public unsafe partial struct tide_hierarchy
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideMap nodes;
    }
}
namespace Tide.Authoring
{
    // Tide's singleton tide_command_state
    [global::Tide.Unity.TideType("tide_command_state")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 64)]
    public unsafe partial struct tide_command_state
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public int seq0;
        [global::System.Runtime.InteropServices.FieldOffset(4)] public int seq1;
        [global::System.Runtime.InteropServices.FieldOffset(8)] public int seq2;
        [global::System.Runtime.InteropServices.FieldOffset(12)] public int seq3;
        [global::System.Runtime.InteropServices.FieldOffset(16)] public int seq4;
        [global::System.Runtime.InteropServices.FieldOffset(20)] public int seq5;
        [global::System.Runtime.InteropServices.FieldOffset(24)] public int seq6;
        [global::System.Runtime.InteropServices.FieldOffset(28)] public int seq7;
        [global::System.Runtime.InteropServices.FieldOffset(32)] public int seq8;
        [global::System.Runtime.InteropServices.FieldOffset(36)] public int seq9;
        [global::System.Runtime.InteropServices.FieldOffset(40)] public int seq10;
        [global::System.Runtime.InteropServices.FieldOffset(44)] public int seq11;
        [global::System.Runtime.InteropServices.FieldOffset(48)] public int seq12;
        [global::System.Runtime.InteropServices.FieldOffset(52)] public int seq13;
        [global::System.Runtime.InteropServices.FieldOffset(56)] public int seq14;
        [global::System.Runtime.InteropServices.FieldOffset(60)] public int seq15;
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's local Balls.Ball's local fields
    [global::Tide.Unity.TideType("Balls.Ball", true)]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
    public unsafe partial struct BallLocal
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public float shade;
        [global::System.Runtime.InteropServices.FieldOffset(4)] public float drawn;
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's local Balls.Thrower's local fields
    [global::Tide.Unity.TideType("Balls.Thrower", true)]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
    public unsafe partial struct ThrowerLocal
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public int glances;
        [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList looks;
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's struct Balls.Controls, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct Controls
    {
        public global::UnityEngine.Vector2 move;

        public static Controls From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Controls had = default)
        {
            var s = had;
            s.move = v.move;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.move = move;
            return v;
        }

        public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector2*)(into + 0) = move;
        }

        public unsafe Value PutLocal(global::Tide.Unity.TideLocalWriter writer)
        {
            var v = new Value();
            PutLocal((byte*)&v, writer);
            return v;
        }

        // Tide's struct Balls.Controls, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Controls")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 move;
        }
    }
}
namespace Tide.Authoring.UnityEngine
{
    // Tide's command UnityEngine.OpenScene: TideRunner.Send sends it, as local code's Send does (TideCommand)
    public sealed partial class OpenScene : global::Tide.Unity.TideCommand
    {
        public int asset = 0;
        public bool only = false;

        public override string TideName => "UnityEngine.OpenScene";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.asset = asset;
            v.only = only;
            writer.Value(v);
        }

        // Tide's command UnityEngine.OpenScene, as the game's C lays it out
        [global::Tide.Unity.TideType("UnityEngine.OpenScene")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int asset;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public bool only;
        }
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's command Balls.Toss: TideRunner.Send sends it, as local code's Send does (TideCommand)
    public sealed partial class Toss : global::Tide.Unity.TideCommand
    {
        public global::UnityEngine.Vector2 velocity = new global::UnityEngine.Vector2(0f, 0f);

        public override string TideName => "Balls.Toss";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.velocity = velocity;
            writer.Value(v);
        }

        // Tide's command Balls.Toss, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Toss")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 velocity;
        }
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's command Balls.Push: TideRunner.Send sends it, as local code's Send does (TideCommand)
    public sealed partial class Push : global::Tide.Unity.TideCommand
    {
        public global::UnityEngine.Vector2 by = new global::UnityEngine.Vector2(0f, 0f);

        public override string TideName => "Balls.Push";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.by = by;
            writer.Value(v);
        }

        // Tide's command Balls.Push, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Push")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 by;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's event Box3D.Touched, as this machine's local handlers hear it: TideRunner.On, OnVerified (TideEvent)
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
    public sealed partial class Touched : global::Tide.Unity.TideEvent
    {
        public global::UnityEngine.GameObject other;
        public global::UnityEngine.GameObject part;
        public global::UnityEngine.GameObject otherPart;

        public override string TideName => "Box3D.Touched";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            other = runner.GameObjectOf(v.other);
            part = runner.GameObjectOf(v.part);
            otherPart = runner.GameObjectOf(v.otherPart);
        }

        // Tide's event Box3D.Touched, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Touched")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId other;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId part;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideEntityId otherPart;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's event Box3D.Parted, as this machine's local handlers hear it: TideRunner.On, OnVerified (TideEvent)
    /// <summary>
    /// <para>Tide's event Box3D.Parted, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public sealed partial class Parted : global::Tide.Unity.TideEvent
    {
        public global::UnityEngine.GameObject other;
        public global::UnityEngine.GameObject part;
        public global::UnityEngine.GameObject otherPart;

        public override string TideName => "Box3D.Parted";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            other = runner.GameObjectOf(v.other);
            part = runner.GameObjectOf(v.part);
            otherPart = runner.GameObjectOf(v.otherPart);
        }

        // Tide's event Box3D.Parted, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Parted")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId other;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId part;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideEntityId otherPart;
        }
    }
}
namespace Tide.Authoring.Box3D
{
    // Tide's event Box3D.Hit, as this machine's local handlers hear it: TideRunner.On, OnVerified (TideEvent)
    /// <summary>
    /// Two bodies met faster than Physics.hitSpeed: sent to each, with the other,
    /// once a step for each pair of their shapes, while they go on meeting that
    /// fast. `point` is where, `speed` how fast they closed on each other there,
    /// and `normal` the way this entity was pushed: from the other towards it.
    /// <para>Tide's event Box3D.Hit, declared in the Box3D package's box3d.tide.</para>
    /// </summary>
    public sealed partial class Hit : global::Tide.Unity.TideEvent
    {
        public global::UnityEngine.GameObject other;
        public global::UnityEngine.Vector3 point;
        public global::UnityEngine.Vector3 normal;
        public float speed;

        public override string TideName => "Box3D.Hit";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            other = runner.GameObjectOf(v.other);
            point = v.point;
            normal = v.normal;
            speed = v.speed;
        }

        // Tide's event Box3D.Hit, as the game's C lays it out
        [global::Tide.Unity.TideType("Box3D.Hit")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 48)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId other;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::UnityEngine.Vector3 point;
            [global::System.Runtime.InteropServices.FieldOffset(28)] public global::UnityEngine.Vector3 normal;
            [global::System.Runtime.InteropServices.FieldOffset(40)] public float speed;
        }
    }
}
namespace Tide.Authoring.Balls
{
    // Tide's event Balls.Bounced, as this machine's local handlers hear it: TideRunner.On, OnVerified (TideEvent)
    public sealed partial class Bounced : global::Tide.Unity.TideEvent
    {
        public float speed;

        public override string TideName => "Balls.Bounced";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            speed = v.speed;
        }

        // Tide's event Balls.Bounced, as the game's C lays it out
        [global::Tide.Unity.TideType("Balls.Bounced")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float speed;
        }
    }
}
