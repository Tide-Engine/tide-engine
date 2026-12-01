// Written by tide unity from the game's schema. Do not edit: it changes with the game.
#pragma warning disable
namespace Tide.Game
{
    /// <summary>
    /// A ball's trail, which a prefab sets in Unity's inspector as any struct field
    /// <para>Tide's struct Trail, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Trail
    {
        public float length;
        public global::UnityEngine.Color tint;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's struct PlateCorner, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct PlateCorner
    {
        public global::Unity.Mathematics.float3 position;
        public global::Unity.Mathematics.float2 uv;
    }
}
namespace Tide.Game
{
    public partial struct Main : global::Tide.IScene
    {
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's component Spinner, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Spinner : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float speed;
        public char badge;
        /// <summary>A list each pillar holds, which a script reads through its data struct (DataTests)</summary>
        public global::System.Collections.Generic.List<float> steps;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// Each player's ball, which Tide rolls and Unity shows (Roller.prefab)
    /// <para>Tide's component Ball, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Ball : global::Tide.IComponent
    {
        /// <summary>Metres a second</summary>
        public global::Unity.Mathematics.float3 velocity;
        public global::UnityEngine.Color color;
        public int seat;
        public int bounces;
        public global::Tide.Game.Trail trail;
        [global::Tide.Local] public int heard;
        [global::Tide.Local] public global::Tide.Texture mark;
        [global::Tide.Local] public global::UnityEngine.Mesh badge;
        [global::Tide.Local] public global::UnityEngine.Material badgeLook;
        [global::Tide.Local] public global::UnityEngine.AudioClip chime;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's singleton Extras, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Extras : global::Tide.ISingleton
    {
        public global::Tide.Entity bonus;
        /// <summary>Bonus, twice</summary>
        public global::Tide.Entity again;
        public global::Tide.Entity tossed;
        public string said;
        /// <summary>Who's said something</summary>
        public global::System.Collections.Generic.HashSet<global::Tide.PlayerID> speakers;
        /// <summary>A cell for each line said</summary>
        public global::Tide.Grid2<byte> board;
        /// <summary>Crowd's balls</summary>
        public global::System.Collections.Generic.List<global::Tide.Entity> crowd;
        /// <summary>Every line said, in order</summary>
        public global::System.Collections.Generic.List<string> lines;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's singleton Room, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Room : global::Tide.ISingleton
    {
        public int arrivals;
        public global::System.Collections.Generic.Dictionary<global::Tide.PlayerID, global::Tide.Entity> balls;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's singleton Plates, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Plates : global::Tide.ISingleton
    {
        public global::System.Collections.Generic.List<global::Tide.Game.PlateCorner> corners;
        public global::System.Collections.Generic.List<int> faces;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A render target Tide draws into, shown at the top right (yellow over its top left, green elsewhere), and stencil:
    /// a circle storing 1 where it is, and a cyan square drawn only there
    /// <para>Tide's singleton Badge, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Badge : global::Tide.ISingleton
    {
        public global::Tide.RenderTarget image;
        public bool made;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A multisampled target's depth, which Unity resolves to one sample a pixel for a frag to read: a cube drawn into it,
    /// its depth shown at the bottom left, darker where the cube is nearer than the far limit
    /// <para>Tide's singleton Depths, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Depths : global::Tide.ISingleton
    {
        public global::Tide.RenderTarget image;
        public global::Tide.DepthTexture depth;
        public bool made;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's input Roll, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Roll : global::Tide.IInput
    {
        public global::Unity.Mathematics.float2 move;
        public bool jump;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A line from Unity's UI, which the match keeps for everyone: TideRunner.Get&lt;Extras&gt;().said in C#
    /// <para>Tide's command Say, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Say
    {
        /// <summary>A line from Unity's UI, which the match keeps for everyone: TideRunner.Get&lt;Extras&gt;().said in C#</summary>
        public string text;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// Balls nobody rolls, as many as asked for: what a busy match costs Unity each frame (ScaleTests)
    /// <para>Tide's command Crowd, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Crowd
    {
        /// <summary>Balls nobody rolls, as many as asked for: what a busy match costs Unity each frame (ScaleTests)</summary>
        public int count;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A ball nobody rolls, in and out of the box: a GameObject made and let go of as its entity comes and goes, which
    /// TideRunner's pool keeps for the next
    /// <para>Tide's command Toss, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Toss
    {
        /// <summary>
        /// A ball nobody rolls, in and out of the box: a GameObject made and let go of as its entity comes and goes, which
        /// TideRunner's pool keeps for the next
        /// </summary>
        public bool on;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
    /// the scene again beside it, which Unity loads another of
    /// <para>Tide's command ShowBonus, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct ShowBonus
    {
        /// <summary>
        /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
        /// the scene again beside it, which Unity loads another of
        /// </summary>
        public bool on;
        /// <summary>
        /// Bonus.unity's entities, while a player has them: the match loads the scene, and Unity loads it with them. Twice:
        /// the scene again beside it, which Unity loads another of
        /// </summary>
        public bool twice;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// Sent to a ball: TideRunner.Send(new Paint { ... }, ballGameObject) in C#
    /// <para>Tide's command Paint, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Paint
    {
        /// <summary>Sent to a ball: TideRunner.Send(new Paint { ... }, ballGameObject) in C#</summary>
        public global::UnityEngine.Color color;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// A ball hitting the floor: C# hears it as local handlers do (TideRunner.On, OnVerified, the ball's TideEntity.On)
    /// <para>Tide's event Bounced, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Bounced : global::Tide.IEvent
    {
        public float speed;
    }
}
namespace Tide.Authoring
{
    // What reads each data struct from the schema's bytes (TideTypes.Data)
    static unsafe class TideGameData
    {
        internal static global::Tide.Game.Trail Read5(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Trail had)
        {
            var v = (global::Tide.Authoring.Trail.Value*)bytes;
            var into = had;
            into.length = v->length;
            into.tint = v->tint;
            return into;
        }

        internal static global::Tide.Game.PlateCorner Read6(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.PlateCorner had)
        {
            var v = (global::Tide.Authoring.PlateCorner.Value*)bytes;
            var into = had;
            into.position = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->position);
            into.uv = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2, global::Unity.Mathematics.float2>(v->uv);
            return into;
        }

        internal static global::Tide.Game.Main Read9(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Main had)
        {
            var v = (global::Tide.Authoring.Main*)bytes;
            var into = had;
            return into;
        }

        internal static global::Tide.Game.Spinner Read10(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Spinner had)
        {
            var v = (global::Tide.Authoring.Spinner.Value*)bytes;
            var into = had;
            into.speed = v->speed;
            into.badge = (char)v->badge;
            into.steps = global::Tide.Unity.TideRead.List<float, float>(packet, runner, v->steps.handle, (e0, p0, r0) => e0, into.steps);
            return into;
        }

        internal static global::Tide.Game.Ball Read11(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Ball had)
        {
            var v = (global::Tide.Authoring.Ball.Value*)bytes;
            var into = had;
            into.velocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->velocity);
            into.color = v->color;
            into.seat = v->seat;
            into.bounces = v->bounces;
            into.trail = global::Tide.Authoring.TideGameData.Read5((byte*)&v->trail, packet, runner, into.trail);
            return into;
        }

        internal static global::Tide.Game.Ball ReadLocal11(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Ball had)
        {
            var v = (global::Tide.Authoring.BallLocal*)bytes;
            var into = had;
            into.heard = v->heard;
            into.badge = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.Mesh>(runner, *(ulong*)v->badge);
            into.badgeLook = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.Material>(runner, *(ulong*)v->badgeLook);
            into.chime = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.AudioClip>(runner, *(ulong*)v->chime);
            return into;
        }

        internal static global::Tide.Game.Extras Read18(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Extras had)
        {
            var v = (global::Tide.Authoring.Extras.Value*)bytes;
            var into = had;
            into.bonus = new global::Tide.Entity(v->bonus.birth, v->bonus.lineage);
            into.again = new global::Tide.Entity(v->again.birth, v->again.lineage);
            into.tossed = new global::Tide.Entity(v->tossed.birth, v->tossed.lineage);
            into.said = v->said.Read(packet, into.said);
            into.speakers = global::Tide.Unity.TideRead.HashSet<uint, global::Tide.PlayerID>(packet, runner, v->speakers.handle, (e0, p0, r0) => global::Tide.Unity.TideConvert.Bits<uint, global::Tide.PlayerID>(e0), into.speakers);
            into.board = global::Tide.Unity.TideGameRead.Grid2<byte, byte>(packet, runner, v->board.handle, (e0, p0, r0) => e0, into.board);
            into.crowd = global::Tide.Unity.TideRead.List<global::Tide.Unity.TideEntityId, global::Tide.Entity>(packet, runner, v->crowd.handle, (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.crowd);
            into.lines = global::Tide.Unity.TideRead.Texts(packet, v->lines.handle, into.lines);
            return into;
        }

        internal static global::Tide.Game.Room Read19(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Room had)
        {
            var v = (global::Tide.Authoring.Room.Value*)bytes;
            var into = had;
            into.arrivals = v->arrivals;
            into.balls = global::Tide.Unity.TideRead.Map<uint, global::Tide.Unity.TideEntityId, global::Tide.PlayerID, global::Tide.Entity>(packet, runner, v->balls.handle, (k0, p0, r0) => global::Tide.Unity.TideConvert.Bits<uint, global::Tide.PlayerID>(k0), (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.balls);
            return into;
        }

        internal static global::Tide.Game.Plates Read20(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Plates had)
        {
            var v = (global::Tide.Authoring.Plates.Value*)bytes;
            var into = had;
            into.corners = global::Tide.Unity.TideRead.List<global::Tide.Authoring.PlateCorner.Value, global::Tide.Game.PlateCorner>(packet, runner, v->corners.handle, (e0, p0, r0) => global::Tide.Authoring.TideGameData.Read6((byte*)&e0, p0, r0, default), into.corners);
            into.faces = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->faces.handle, (e0, p0, r0) => e0, into.faces);
            return into;
        }

        internal static global::Tide.Game.Badge Read21(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Badge had)
        {
            var v = (global::Tide.Authoring.Badge.Value*)bytes;
            var into = had;
            into.made = v->made;
            return into;
        }

        internal static global::Tide.Game.Depths Read22(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Depths had)
        {
            var v = (global::Tide.Authoring.Depths.Value*)bytes;
            var into = had;
            into.made = v->made;
            return into;
        }

        internal static global::Tide.Game.Roll Read27(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Roll had)
        {
            var v = (global::Tide.Authoring.Roll.Value*)bytes;
            var into = had;
            into.move = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2, global::Unity.Mathematics.float2>(v->move);
            into.jump = v->jump;
            return into;
        }

        internal static global::Tide.Game.Say Read28(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Say had)
        {
            var v = (global::Tide.Authoring.Say.Value*)bytes;
            var into = had;
            into.text = v->text.Read(packet, into.text);
            return into;
        }

        internal static global::Tide.Game.Crowd Read29(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Crowd had)
        {
            var v = (global::Tide.Authoring.Crowd.Value*)bytes;
            var into = had;
            into.count = v->count;
            return into;
        }

        internal static global::Tide.Game.Toss Read30(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Toss had)
        {
            var v = (global::Tide.Authoring.Toss.Value*)bytes;
            var into = had;
            into.on = v->on;
            return into;
        }

        internal static global::Tide.Game.ShowBonus Read31(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.ShowBonus had)
        {
            var v = (global::Tide.Authoring.ShowBonus.Value*)bytes;
            var into = had;
            into.on = v->on;
            into.twice = v->twice;
            return into;
        }

        internal static global::Tide.Game.Paint Read32(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Paint had)
        {
            var v = (global::Tide.Authoring.Paint.Value*)bytes;
            var into = had;
            into.color = v->color;
            return into;
        }

        internal static global::Tide.Game.Bounced Read34(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Bounced had)
        {
            var v = (global::Tide.Authoring.Bounced.Value*)bytes;
            var into = had;
            into.speed = v->speed;
            return into;
        }

    }
}
