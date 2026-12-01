// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game
{
    // What this game's C# was made from: a view packet of another build isn't read by it.
    public static class TideGameSchema
    {
        public const string Hash = "15BD2FB4740855E4";
        public const string Game = "Bounce";
        public const int TickRate = 30;
        public static readonly string[] Scenes = {  };
        public static readonly string[] Prefabs = { "UnityEngine.SceneContents.Sample.Bonus", "UnityEngine.SceneContents.Sample.Bounce", "UnityEngine.Prefabs.Sample.Roller" };
    }

    // The game's components, singletons and events as the package's classes, for the runner to read their values into
    static unsafe class TideGameTypes
    {
        [global::UnityEngine.RuntimeInitializeOnLoadMethod(global::UnityEngine.RuntimeInitializeLoadType.SubsystemRegistration)]
        static void Register()
        {
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Owner", typeof(global::Tide.Authoring.Owner));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Spinner", typeof(global::Tide.Authoring.Spinner));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Ball", typeof(global::Tide.Authoring.Ball));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Spark", typeof(global::Tide.Authoring.Spark));
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Time", typeof(global::Tide.Authoring.Time), () => new global::Tide.Authoring.Time());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Extras", typeof(global::Tide.Authoring.Extras), () => new global::Tide.Authoring.Extras());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Room", typeof(global::Tide.Authoring.Room), () => new global::Tide.Authoring.Room());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "UnityEngine.LoadedScenes", typeof(global::Tide.Authoring.UnityEngine.LoadedScenes), () => new global::Tide.Authoring.UnityEngine.LoadedScenes());
            global::Tide.Unity.TideTypes.Register(TideGameSchema.Hash, "Bounced", typeof(global::Tide.Authoring.Bounced), () => new global::Tide.Authoring.Bounced());
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Trail>("Trail", global::Tide.Authoring.TideGameData.Read5);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Pin>("Pin", global::Tide.Authoring.TideGameData.Read6);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.PlateCorner>("PlateCorner", global::Tide.Authoring.TideGameData.Read7);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Main>("Main", global::Tide.Authoring.TideGameData.Read11);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Spinner>("Spinner", global::Tide.Authoring.TideGameData.Read12);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Ball>("Ball", global::Tide.Authoring.TideGameData.Read13, global::Tide.Authoring.TideGameData.ReadLocal13);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Ball>(null, global::Tide.Authoring.TideGameData.PutLocal13, global::Tide.Authoring.TideGameData.Changed13);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Spark>("Spark", global::Tide.Authoring.TideGameData.Read14);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Spark>(global::Tide.Authoring.TideGameData.Put14, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Extras>("Extras", global::Tide.Authoring.TideGameData.Read23);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Notes>("Notes", global::Tide.Authoring.TideGameData.Read24);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Notes>(global::Tide.Authoring.TideGameData.Put24, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Sparks>("Sparks", global::Tide.Authoring.TideGameData.Read25);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Sparks>(global::Tide.Authoring.TideGameData.Put25, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Room>("Room", global::Tide.Authoring.TideGameData.Read26);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Plates>("Plates", global::Tide.Authoring.TideGameData.Read27);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Plates>(global::Tide.Authoring.TideGameData.Put27, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Badge>("Badge", global::Tide.Authoring.TideGameData.Read28);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Badge>(global::Tide.Authoring.TideGameData.Put28, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Depths>("Depths", global::Tide.Authoring.TideGameData.Read29);
            global::Tide.Unity.TideTypes.DataWrites<global::Tide.Game.Depths>(global::Tide.Authoring.TideGameData.Put29, null, null);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Roll>("Roll", global::Tide.Authoring.TideGameData.Read34);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Say>("Say", global::Tide.Authoring.TideGameData.Read35);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Crowd>("Crowd", global::Tide.Authoring.TideGameData.Read36);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Toss>("Toss", global::Tide.Authoring.TideGameData.Read37);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.ShowBonus>("ShowBonus", global::Tide.Authoring.TideGameData.Read38);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Paint>("Paint", global::Tide.Authoring.TideGameData.Read39);
            global::Tide.Unity.TideTypes.Data<global::Tide.Game.Bounced>("Bounced", global::Tide.Authoring.TideGameData.Read41);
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
    public enum StencilTest : int
    {
        Always = 0,
        Never = 1,
        Less = 2,
        Equal = 3,
        LessEqual = 4,
        Greater = 5,
        NotEqual = 6,
        GreaterEqual = 7,
    }
}
namespace Tide.Game
{
    public enum StencilOp : int
    {
        Keep = 0,
        Replace = 1,
        Increment = 2,
        Decrement = 3,
        Zero = 4,
        Invert = 5,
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
namespace Tide.Game
{
    /// <summary>
    /// This machine's alone, which a script writes whole (WriteTests: TideRunner.Set), every kind of value a field holds,
    /// and Noting copies what Tide's views read of it: the count doubled, the texture's size, a voxel of the byte grid
    /// <para>Tide's enum Mood, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public enum Mood : int
    {
        /// <summary>
        /// This machine's alone, which a script writes whole (WriteTests: TideRunner.Set), every kind of value a field holds,
        /// and Noting copies what Tide's views read of it: the count doubled, the texture's size, a voxel of the byte grid
        /// </summary>
        Calm = 0,
        /// <summary>
        /// This machine's alone, which a script writes whole (WriteTests: TideRunner.Set), every kind of value a field holds,
        /// and Noting copies what Tide's views read of it: the count doubled, the texture's size, a voxel of the byte grid
        /// </summary>
        Keen = 1,
    }
}
namespace Tide.Game
{
    /// <summary>
    /// Stored as a byte, as a grid of a lot of them is (WriteTests: a script's Grid2&lt;Voxel&gt;)
    /// <para>Tide's enum Voxel, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public enum Voxel : byte
    {
        /// <summary>Stored as a byte, as a grid of a lot of them is (WriteTests: a script's Grid2&lt;Voxel&gt;)</summary>
        Air = 0,
        /// <summary>Stored as a byte, as a grid of a lot of them is (WriteTests: a script's Grid2&lt;Voxel&gt;)</summary>
        Stone = 1,
        /// <summary>Stored as a byte, as a grid of a lot of them is (WriteTests: a script's Grid2&lt;Voxel&gt;)</summary>
        Water = 2,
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
namespace Tide.Authoring
{
    // Tide's struct Trail, as Unity code has it
    /// <summary>
    /// A ball's trail, which a prefab sets in Unity's inspector as any struct field
    /// <para>Tide's struct Trail, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Trail
    {
        public float length;
        public global::UnityEngine.Color tint;

        public static Trail From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Trail had = default)
        {
            var s = had;
            s.length = v.length;
            s.tint = v.tint;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.length = length;
            v.tint = tint;
            return v;
        }

        // Tide's struct Trail, as the game's C lays it out
        [global::Tide.Unity.TideType("Trail")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 20)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float length;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public global::UnityEngine.Color tint;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Pin, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Pin, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Pin
    {
        public string label;
        public int at;

        public static Pin From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Pin had = default)
        {
            var s = had;
            s.label = v.label.Read(packet, s.label);
            s.at = v.at;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.label = writer.Text(label);
            v.at = at;
            return v;
        }

        // Tide's struct Pin, as the game's C lays it out
        [global::Tide.Unity.TideType("Pin")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideText label;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public int at;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct PlateCorner, as Unity code has it
    /// <summary>
    /// <para>Tide's struct PlateCorner, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct PlateCorner
    {
        public global::UnityEngine.Vector3 position;
        public global::UnityEngine.Vector2 uv;

        public static PlateCorner From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, PlateCorner had = default)
        {
            var s = had;
            s.position = v.position;
            s.uv = v.uv;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.position = position;
            v.uv = uv;
            return v;
        }

        // Tide's struct PlateCorner, as the game's C lays it out
        [global::Tide.Unity.TideType("PlateCorner")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 20)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector3 position;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public global::UnityEngine.Vector2 uv;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct int?, as Unity code has it
    [global::System.Serializable]
    public unsafe partial struct intOptional
    {
        public int value;
        public bool ok;

        public static intOptional From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, intOptional had = default)
        {
            var s = had;
            s.value = v.value;
            s.ok = v.ok;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.value = value;
            v.ok = ok;
            return v;
        }

        // Tide's struct int?, as the game's C lays it out
        [global::Tide.Unity.TideType("int?")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int value;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public bool ok;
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
namespace Tide.Authoring
{
    // Tide's component Main
    [global::Tide.Unity.TideType("Main")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct Main
    {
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
namespace Tide.Authoring.UnityEngine.Scenes.Sample
{
    // Tide's component UnityEngine.Scenes.Sample.Bonus
    [global::Tide.Unity.TideType("UnityEngine.Scenes.Sample.Bonus")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct Bonus
    {
    }
}
namespace Tide.Authoring.UnityEngine.Scenes.Sample
{
    // Tide's component UnityEngine.Scenes.Sample.Bounce
    [global::Tide.Unity.TideType("UnityEngine.Scenes.Sample.Bounce")]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
    public unsafe partial struct Bounce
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
    // Tide's singleton Time, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    public sealed partial class Time : global::Tide.Unity.TideSingleton
    {
        public float dt;
        public int tick;
        public float t;
        public int tickRate;

        public override string TideName => "Time";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            dt = v.dt;
            tick = v.tick;
            t = v.t;
            tickRate = v.tickRate;
        }

        // Tide's singleton Time, as the game's C lays it out
        [global::Tide.Unity.TideType("Time")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float dt;
            [global::System.Runtime.InteropServices.FieldOffset(4)] public int tick;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public float t;
            [global::System.Runtime.InteropServices.FieldOffset(12)] public int tickRate;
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
namespace Tide.Authoring
{
    // Tide's singleton Extras, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    /// <summary>
    /// <para>Tide's singleton Extras, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Extras : global::Tide.Unity.TideSingleton
    {
        public global::UnityEngine.GameObject bonus;
        /// <summary>Bonus, twice</summary>
        public global::UnityEngine.GameObject again;
        public global::UnityEngine.GameObject tossed;
        public string said;
        /// <summary>Who's said something</summary>
        public global::Tide.Unity.TideSet<uint> speakers;
        /// <summary>A cell for each line said</summary>
        public global::Tide.Unity.TideGrid2<byte> board;
        /// <summary>Crowd's balls</summary>
        public global::System.Collections.Generic.List<global::UnityEngine.GameObject> crowd;
        /// <summary>Every line said, in order</summary>
        public global::System.Collections.Generic.List<string> lines;

        public override string TideName => "Extras";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            bonus = runner.GameObjectOf(v.bonus);
            again = runner.GameObjectOf(v.again);
            tossed = runner.GameObjectOf(v.tossed);
            said = v.said.Read(packet, said);
            speakers = global::Tide.Unity.TideRead.Set<uint, uint>(packet, runner, v.speakers.handle, (e0, p0, r0) => e0, speakers);
            board = global::Tide.Unity.TideRead.Grid2<byte, byte>(packet, runner, v.board.handle, (e0, p0, r0) => e0, board);
            crowd = global::Tide.Unity.TideRead.List<global::Tide.Unity.TideEntityId, global::UnityEngine.GameObject>(packet, runner, v.crowd.handle, (e0, p0, r0) => r0.GameObjectOf(e0), crowd);
            lines = global::Tide.Unity.TideRead.Texts(packet, v.lines.handle, lines);
        }

        // Tide's singleton Extras, as the game's C lays it out
        [global::Tide.Unity.TideType("Extras")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 112)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId bonus;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideEntityId again;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideEntityId tossed;
            [global::System.Runtime.InteropServices.FieldOffset(48)] public global::Tide.Unity.TideText said;
            [global::System.Runtime.InteropServices.FieldOffset(56)] public global::Tide.Unity.TideMap speakers;
            [global::System.Runtime.InteropServices.FieldOffset(88)] public global::Tide.Unity.TideGrid board;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public global::Tide.Unity.TideList crowd;
            [global::System.Runtime.InteropServices.FieldOffset(104)] public global::Tide.Unity.TideList lines;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Notes, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Notes, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Notes
    {
        public int count;
        public string title;
        public global::System.Collections.Generic.List<string> lines;
        public global::System.Collections.Generic.List<global::Tide.Authoring.Pin> pins;
        [global::System.NonSerialized] public global::System.Collections.Generic.Dictionary<string, int> scores;
        public global::Tide.Unity.TideSet<int> ids;
        [global::System.NonSerialized] public global::Tide.Unity.TideGrid2<byte> cells;
        public global::UnityEngine.Vector3 at;
        public global::Tide.Game.Mood mood;
        public global::UnityEngine.GameObject ball;
        public global::Tide.Authoring.Pin pinned;
        public int copied;
        public global::UnityEngine.Vector2Int faceSize;
        public global::Tide.Game.Voxel block;
        [global::System.NonSerialized] public global::Tide.Unity.TideGrid2<global::Tide.Game.Voxel> blocks;
        /// <summary>What Noting reads of blocks[2, 3]</summary>
        public int stone;
        public bool lit;
        public global::UnityEngine.Vector2Int drawnSize;
        public int keptSum;
        /// <summary>Set by a script: Noting leaves the match</summary>
        public bool leave;

        public static Notes From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Notes had = default)
        {
            var s = had;
            s.count = v.count;
            s.title = v.title.Read(packet, s.title);
            s.lines = global::Tide.Unity.TideRead.Texts(packet, v.lines.handle, s.lines);
            s.pins = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Pin.Value, global::Tide.Authoring.Pin>(packet, runner, v.pins.handle, (e0, p0, r0) => global::Tide.Authoring.Pin.From(e0, p0, r0), s.pins);
            s.scores = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideText, int, string, int>(packet, runner, v.scores.handle, (k0, p0, r0) => k0.Read(p0), (e0, p0, r0) => e0, s.scores);
            s.ids = global::Tide.Unity.TideRead.Set<int, int>(packet, runner, v.ids.handle, (e0, p0, r0) => e0, s.ids);
            s.cells = global::Tide.Unity.TideRead.Grid2<byte, byte>(packet, runner, v.cells.handle, (e0, p0, r0) => e0, s.cells);
            s.at = v.at;
            s.mood = v.mood;
            s.ball = runner.GameObjectOf(v.ball);
            s.pinned = global::Tide.Authoring.Pin.From(v.pinned, packet, runner, s.pinned);
            s.copied = v.copied;
            s.faceSize = v.faceSize;
            s.block = v.block;
            s.blocks = global::Tide.Unity.TideRead.Grid2<global::Tide.Game.Voxel, global::Tide.Game.Voxel>(packet, runner, v.blocks.handle, (e0, p0, r0) => e0, s.blocks);
            s.stone = v.stone;
            s.lit = v.lit;
            s.drawnSize = v.drawnSize;
            s.keptSum = v.keptSum;
            s.leave = v.leave;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.count = count;
            v.title = writer.Text(title);
            v.at = at;
            v.mood = mood;
            v.ball = writer.Entity(ball);
            v.pinned = pinned.Pack(writer);
            v.copied = copied;
            v.faceSize = faceSize;
            v.block = block;
            v.stone = stone;
            v.lit = lit;
            v.drawnSize = drawnSize;
            v.keptSum = keptSum;
            v.leave = leave;
            return v;
        }

        // Tide's struct Notes, as the game's C lays it out
        [global::Tide.Unity.TideType("Notes")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 328)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int count;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideText title;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public global::Tide.Unity.TideList lines;
            [global::System.Runtime.InteropServices.FieldOffset(24)] public global::Tide.Unity.TideList pins;
            [global::System.Runtime.InteropServices.FieldOffset(32)] public global::Tide.Unity.TideMap scores;
            [global::System.Runtime.InteropServices.FieldOffset(64)] public global::Tide.Unity.TideMap ids;
            [global::System.Runtime.InteropServices.FieldOffset(96)] public global::Tide.Unity.TideGrid cells;
            [global::System.Runtime.InteropServices.FieldOffset(104)] public global::UnityEngine.Vector3 at;
            [global::System.Runtime.InteropServices.FieldOffset(116)] public global::Tide.Game.Mood mood;
            [global::System.Runtime.InteropServices.FieldOffset(120)] public global::Tide.Unity.TideEntityId ball;
            [global::System.Runtime.InteropServices.FieldOffset(136)] public global::Tide.Authoring.Pin.Value pinned;
            [global::System.Runtime.InteropServices.FieldOffset(152)] public fixed byte best[8]; // int?: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(160)] public fixed byte face[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(208)] public int copied;
            [global::System.Runtime.InteropServices.FieldOffset(212)] public global::UnityEngine.Vector2Int faceSize;
            [global::System.Runtime.InteropServices.FieldOffset(220)] public global::Tide.Game.Voxel block;
            [global::System.Runtime.InteropServices.FieldOffset(224)] public global::Tide.Unity.TideGrid blocks;
            [global::System.Runtime.InteropServices.FieldOffset(232)] public int stone;
            [global::System.Runtime.InteropServices.FieldOffset(240)] public fixed byte drawn[48]; // Texture: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(288)] public bool lit;
            [global::System.Runtime.InteropServices.FieldOffset(292)] public global::UnityEngine.Vector2Int drawnSize;
            [global::System.Runtime.InteropServices.FieldOffset(300)] public fixed byte kept[16]; // int4: its bytes
            [global::System.Runtime.InteropServices.FieldOffset(316)] public int keptSum;
            [global::System.Runtime.InteropServices.FieldOffset(320)] public bool leave;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Sparks, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Sparks, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Sparks
    {
        /// <summary>Which a script finds the GameObject of (runner.GameObjectOf)</summary>
        public global::UnityEngine.GameObject first;
        public int lit;

        public static Sparks From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Sparks had = default)
        {
            var s = had;
            s.first = runner.GameObjectOf(v.first);
            s.lit = v.lit;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.first = writer.Entity(first);
            v.lit = lit;
            return v;
        }

        // Tide's struct Sparks, as the game's C lays it out
        [global::Tide.Unity.TideType("Sparks")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 24)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideEntityId first;
            [global::System.Runtime.InteropServices.FieldOffset(16)] public int lit;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's singleton Room, as Tide's views see it this frame: TideRunner.Get (TideSingleton)
    /// <summary>
    /// <para>Tide's singleton Room, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Room : global::Tide.Unity.TideSingleton
    {
        public int arrivals;
        public global::System.Collections.Generic.Dictionary<uint, global::UnityEngine.GameObject> balls;

        public override string TideName => "Room";

        protected override unsafe void ReadLive(byte* values, byte* locals, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            arrivals = v.arrivals;
            balls = global::Tide.Unity.TideRead.Map<uint, global::Tide.Unity.TideEntityId, uint, global::UnityEngine.GameObject>(packet, runner, v.balls.handle, (k0, p0, r0) => k0, (e0, p0, r0) => r0.GameObjectOf(e0), balls);
        }

        // Tide's singleton Room, as the game's C lays it out
        [global::Tide.Unity.TideType("Room")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 40)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int arrivals;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideMap balls;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Plates, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Plates, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Plates
    {
        public global::System.Collections.Generic.List<global::Tide.Authoring.PlateCorner> corners;
        public global::System.Collections.Generic.List<int> faces;

        public static Plates From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Plates had = default)
        {
            var s = had;
            s.corners = global::Tide.Unity.TideRead.List<global::Tide.Authoring.PlateCorner.Value, global::Tide.Authoring.PlateCorner>(packet, runner, v.corners.handle, (e0, p0, r0) => global::Tide.Authoring.PlateCorner.From(e0, p0, r0), s.corners);
            s.faces = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v.faces.handle, (e0, p0, r0) => e0, s.faces);
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.faces = writer.List(faces);
            return v;
        }

        // Tide's struct Plates, as the game's C lays it out
        [global::Tide.Unity.TideType("Plates")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideList corners;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public global::Tide.Unity.TideList faces;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's struct Badge, as Unity code has it
    /// <summary>
    /// A render target Tide draws into, shown at the top right (yellow over its top left, green elsewhere), and stencil:
    /// a circle storing 1 where it is, and a cyan square drawn only there
    /// <para>Tide's struct Badge, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Badge
    {
        public bool made;

        public static Badge From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Badge had = default)
        {
            var s = had;
            s.made = v.made;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.made = made;
            return v;
        }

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
namespace Tide.Authoring
{
    // Tide's struct Depths, as Unity code has it
    /// <summary>
    /// A multisampled target's depth, which Unity resolves to one sample a pixel for a frag to read: a cube drawn into it,
    /// its depth shown at the bottom left, darker where the cube is nearer than the far limit
    /// <para>Tide's struct Depths, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Depths
    {
        public bool made;

        public static Depths From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Depths had = default)
        {
            var s = had;
            s.made = v.made;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.made = made;
            return v;
        }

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
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 32)]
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
    }
}
namespace Tide.Authoring
{
    // Tide's local Ball's local fields
    [global::Tide.Unity.TideType("Ball", true)]
    [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 112)]
    public unsafe partial struct BallLocal
    {
        [global::System.Runtime.InteropServices.FieldOffset(0)] public int heard;
        [global::System.Runtime.InteropServices.FieldOffset(8)] public fixed byte mark[48]; // Texture: its bytes
        [global::System.Runtime.InteropServices.FieldOffset(56)] public fixed byte badge[8]; // UnityEngine.Mesh: its bytes
        [global::System.Runtime.InteropServices.FieldOffset(64)] public fixed byte badgeLook[8]; // UnityEngine.Material: its bytes
        [global::System.Runtime.InteropServices.FieldOffset(72)] public fixed byte chime[8]; // UnityEngine.AudioClip: its bytes
        [global::System.Runtime.InteropServices.FieldOffset(80)] public global::Tide.Unity.TideText note;
        [global::System.Runtime.InteropServices.FieldOffset(88)] public global::Tide.Unity.TideList steps;
        [global::System.Runtime.InteropServices.FieldOffset(96)] public fixed byte best[8]; // int?: its bytes
        [global::System.Runtime.InteropServices.FieldOffset(104)] public int noted;
    }
}
namespace Tide.Authoring
{
    // Tide's struct Roll, as Unity code has it
    /// <summary>
    /// <para>Tide's struct Roll, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::System.Serializable]
    public unsafe partial struct Roll
    {
        public global::UnityEngine.Vector2 move;
        public bool jump;

        public static Roll From(Value v, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, Roll had = default)
        {
            var s = had;
            s.move = v.move;
            s.jump = v.jump;
            return s;
        }

        public Value Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.move = move;
            v.jump = jump;
            return v;
        }

        // Tide's struct Roll, as the game's C lays it out
        [global::Tide.Unity.TideType("Roll")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 12)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Vector2 move;
            [global::System.Runtime.InteropServices.FieldOffset(8)] public bool jump;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's command Say: TideRunner.Send sends it, as local code's Send does (TideCommand)
    /// <summary>
    /// A line from Unity's UI, which the match keeps for everyone: TideRunner.Get&lt;Extras&gt;().said in C#
    /// <para>Tide's command Say, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Say : global::Tide.Unity.TideCommand
    {
        /// <summary>A line from Unity's UI, which the match keeps for everyone: TideRunner.Get&lt;Extras&gt;().said in C#</summary>
        public string text = "";

        public override string TideName => "Say";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.text = writer.Text(text);
            writer.Value(v);
        }

        // Tide's command Say, as the game's C lays it out
        [global::Tide.Unity.TideType("Say")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 8)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideText text;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's command Crowd: TideRunner.Send sends it, as local code's Send does (TideCommand)
    /// <summary>
    /// Balls nobody rolls, as many as asked for: what a busy match costs Unity each frame (ScaleTests)
    /// <para>Tide's command Crowd, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Crowd : global::Tide.Unity.TideCommand
    {
        /// <summary>Balls nobody rolls, as many as asked for: what a busy match costs Unity each frame (ScaleTests)</summary>
        public int count = 0;

        public override string TideName => "Crowd";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.count = count;
            writer.Value(v);
        }

        // Tide's command Crowd, as the game's C lays it out
        [global::Tide.Unity.TideType("Crowd")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public int count;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's command Toss: TideRunner.Send sends it, as local code's Send does (TideCommand)
    /// <summary>
    /// A ball nobody rolls, in and out of the box: a GameObject made and let go of as its entity comes and goes, which
    /// TideRunner's pool keeps for the next
    /// <para>Tide's command Toss, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Toss : global::Tide.Unity.TideCommand
    {
        /// <summary>
        /// A ball nobody rolls, in and out of the box: a GameObject made and let go of as its entity comes and goes, which
        /// TideRunner's pool keeps for the next
        /// </summary>
        public bool on = false;

        public override string TideName => "Toss";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.on = on;
            writer.Value(v);
        }

        // Tide's command Toss, as the game's C lays it out
        [global::Tide.Unity.TideType("Toss")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 1)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public bool on;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's command ShowBonus: TideRunner.Send sends it, as local code's Send does (TideCommand)
    /// <summary>
    /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
    /// the scene again beside it, which Unity loads another of
    /// <para>Tide's command ShowBonus, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class ShowBonus : global::Tide.Unity.TideCommand
    {
        /// <summary>
        /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
        /// the scene again beside it, which Unity loads another of
        /// </summary>
        public bool on = false;
        /// <summary>
        /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
        /// the scene again beside it, which Unity loads another of
        /// </summary>
        public bool twice = false;

        public override string TideName => "ShowBonus";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.on = on;
            v.twice = twice;
            writer.Value(v);
        }

        // Tide's command ShowBonus, as the game's C lays it out
        [global::Tide.Unity.TideType("ShowBonus")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 2)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public bool on;
            [global::System.Runtime.InteropServices.FieldOffset(1)] public bool twice;
        }
    }
}
namespace Tide.Authoring
{
    // Tide's command Paint: TideRunner.Send sends it, as local code's Send does (TideCommand)
    /// <summary>
    /// Sent to a ball: TideRunner.Send(new Paint { ... }, ballGameObject) in C#
    /// <para>Tide's command Paint, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Paint : global::Tide.Unity.TideCommand
    {
        /// <summary>Sent to a ball: TideRunner.Send(new Paint { ... }, ballGameObject) in C#</summary>
        public global::UnityEngine.Color color = new global::UnityEngine.Color(0f, 0f, 0f, 0f);

        public override string TideName => "Paint";

        protected override void Pack(global::Tide.Unity.TideCommandWriter writer)
        {
            var v = new Value();
            v.color = color;
            writer.Value(v);
        }

        // Tide's command Paint, as the game's C lays it out
        [global::Tide.Unity.TideType("Paint")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 16)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public global::UnityEngine.Color color;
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
namespace Tide.Authoring
{
    // Tide's event Bounced, as this machine's local handlers hear it: TideRunner.On, OnVerified (TideEvent)
    /// <summary>
    /// A ball hitting the floor: C# hears it as local handlers do (TideRunner.On, OnVerified, the ball's TideEntity.On)
    /// <para>Tide's event Bounced, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public sealed partial class Bounced : global::Tide.Unity.TideEvent
    {
        public float speed;

        public override string TideName => "Bounced";

        protected override unsafe void ReadLive(byte* values, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner)
        {
            var v = *(Value*)values;
            speed = v.speed;
        }

        // Tide's event Bounced, as the game's C lays it out
        [global::Tide.Unity.TideType("Bounced")]
        [global::System.Runtime.InteropServices.StructLayout(global::System.Runtime.InteropServices.LayoutKind.Explicit, Size = 4)]
        public unsafe partial struct Value
        {
            [global::System.Runtime.InteropServices.FieldOffset(0)] public float speed;
        }
    }
}
