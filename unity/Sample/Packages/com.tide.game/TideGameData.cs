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
    /// <para>Tide's struct Pin, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Pin
    {
        public string label;
        public int at;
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
        [global::Tide.Local] public string note;
        [global::Tide.Local] public global::System.Collections.Generic.List<int> steps;
        [global::Tide.Local] public int? best;
        [global::Tide.Local] public int noted;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// This machine's local entities, which a view rule naming Spark shows through GameObjects as the match's entities are
    /// (LocalTests): Lighting lights one as this machine starts, and Sparking copies what a script writes of it (TideEntity.Set,
    /// all of it this machine's) and puts it out when a script says
    /// <para>Tide's component Spark, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Spark : global::Tide.IComponent
    {
        [global::Tide.Default(1f)] public float heat;
        public string label;
        public global::System.Collections.Generic.List<int> beats;
        /// <summary>One of Unity's, which a script hands over by Set: a component only local entities can have</summary>
        public global::Tide.Texture image;
        /// <summary>What Sparking reads of label and beats</summary>
        public int copied;
        public global::Unity.Mathematics.int2 imageSize;
        /// <summary>Set by a script: Sparking puts it out</summary>
        public bool done;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// This machine's local entities of Unity's scenes and prefabs, and of a prefab of Tide's (OutdoorTests): Outdoors'
    /// `glade` has local code load Glade.unity's contents (its Lantern and Wick show through the scene's own GameObjects, as a
    /// match scene's do), `lamp` Lamp.prefab (a Spark, authored with one of Unity's textures, which Sparking reads the size
    /// of), and `torch` spawns Torch.tprefab's, which a view rule naming Torch shows
    /// <para>Tide's component Flame, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    public partial struct Flame : global::Tide.IComponent
    {
        /// <summary>
        /// This machine's local entities of Unity's scenes and prefabs, and of a prefab of Tide's (OutdoorTests): Outdoors'
        /// `glade` has local code load Glade.unity's contents (its Lantern and Wick show through the scene's own GameObjects, as a
        /// match scene's do), `lamp` Lamp.prefab (a Spark, authored with one of Unity's textures, which Sparking reads the size
        /// of), and `torch` spawns Torch.tprefab's, which a view rule naming Torch shows
        /// </summary>
        [global::Tide.Default(1f)] public float size;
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
    /// <para>Tide's singleton Notes, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Notes : global::Tide.ISingleton
    {
        public int count;
        public string title;
        public global::System.Collections.Generic.List<string> lines;
        public global::System.Collections.Generic.List<global::Tide.Game.Pin> pins;
        public global::System.Collections.Generic.Dictionary<string, int> scores;
        public global::System.Collections.Generic.HashSet<int> ids;
        public global::Tide.Grid2<byte> cells;
        public global::Unity.Mathematics.float3 at;
        public global::Tide.Game.Mood mood;
        public global::Tide.Entity ball;
        public global::Tide.Game.Pin pinned;
        public int? best;
        public global::Tide.Texture face;
        public int copied;
        public global::Unity.Mathematics.int2 faceSize;
        public global::Tide.Game.Voxel block;
        public global::Tide.Grid2<global::Tide.Game.Voxel> blocks;
        /// <summary>What Noting reads of blocks[2, 3]</summary>
        public int stone;
        /// <summary>One of Tide's own, which Noting gives it once: Badge's image</summary>
        public global::Tide.Texture drawn;
        public bool lit;
        public global::Unity.Mathematics.int2 drawnSize;
        public int keptSum;
        /// <summary>Set by a script: Noting leaves the match</summary>
        public bool leave;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's singleton Sparks, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Sparks : global::Tide.ISingleton
    {
        /// <summary>Which a script finds the GameObject of (runner.GameObjectOf)</summary>
        public global::Tide.LocalEntity first;
        public int lit;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// <para>Tide's singleton Outdoors, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Outdoors : global::Tide.ISingleton
    {
        public bool glade;
        public global::Tide.LocalEntity gladeRoot;
        public bool lamp;
        public global::Tide.LocalEntity lampRoot;
        public bool torch;
        public global::Tide.LocalEntity torchRoot;
    }
}
namespace Tide.Game
{
    /// <summary>
    /// This machine's settings, which a designer sets in a scene with no code: Tide.Authoring.Tuning on a GameObject of
    /// Bounce.unity (and another in Glade.unity, which is left out with a warning), written as the game starts
    /// (SingletonTests); Tuned reads what it holds
    /// <para>Tide's singleton Tuning, declared in Assets/Tide/Bounce.tide.</para>
    /// </summary>
    [global::Tide.Local]
    public partial struct Tuning : global::Tide.ISingleton
    {
        [global::Tide.Default(2f)] public float speed;
        public string greeting;
        public global::System.Collections.Generic.List<int> steps;
        [global::Tide.Default(1f, 1f, 1f, 1f)] public global::UnityEngine.Color tint;
        public global::Tide.Game.Pin pin;
        /// <summary>One of Unity's, from the inspector</summary>
        public global::Tide.Texture badge;
        /// <summary>What Tuned reads: the speed by ten, and how many steps</summary>
        public int tuned;
        public global::Unity.Mathematics.int2 badgeSize;
        public int keptSum;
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

        internal static void Put5(in global::Tide.Game.Trail value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(float*)(into + 0) = value.length;
            *(global::UnityEngine.Color*)(into + 4) = value.tint;
        }

        internal static bool Same5(in global::Tide.Game.Trail a, in global::Tide.Game.Trail b)
        {
            if (!(a.length.Equals(b.length))) return false;
            if (!(a.tint.Equals(b.tint))) return false;
            return true;
        }

        internal static global::Tide.Game.Pin Read6(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Pin had)
        {
            var v = (global::Tide.Authoring.Pin.Value*)bytes;
            var into = had;
            into.label = v->label.Read(packet, into.label);
            into.at = v->at;
            return into;
        }

        internal static void Put6(in global::Tide.Game.Pin value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideText*)(into + 0) = writer.Text(value.label);
            *(int*)(into + 8) = value.at;
        }

        internal static bool Same6(in global::Tide.Game.Pin a, in global::Tide.Game.Pin b)
        {
            if (!(global::Tide.Unity.TideSame.Text(a.label, b.label))) return false;
            if (!(a.at.Equals(b.at))) return false;
            return true;
        }

        internal static global::Tide.Game.PlateCorner Read7(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.PlateCorner had)
        {
            var v = (global::Tide.Authoring.PlateCorner.Value*)bytes;
            var into = had;
            into.position = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->position);
            into.uv = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2, global::Unity.Mathematics.float2>(v->uv);
            return into;
        }

        internal static void Put7(in global::Tide.Game.PlateCorner value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::UnityEngine.Vector3*)(into + 0) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.position);
            *(global::UnityEngine.Vector2*)(into + 12) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float2, global::UnityEngine.Vector2>(value.uv);
        }

        internal static bool Same7(in global::Tide.Game.PlateCorner a, in global::Tide.Game.PlateCorner b)
        {
            if (!(a.position.Equals(b.position))) return false;
            if (!(a.uv.Equals(b.uv))) return false;
            return true;
        }

        internal static global::Tide.Game.Main Read11(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Main had)
        {
            var v = (global::Tide.Authoring.Main*)bytes;
            var into = had;
            return into;
        }

        internal static global::Tide.Game.Spinner Read12(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Spinner had)
        {
            var v = (global::Tide.Authoring.Spinner.Value*)bytes;
            var into = had;
            into.speed = v->speed;
            into.badge = (char)v->badge;
            into.steps = global::Tide.Unity.TideRead.List<float, float>(packet, runner, v->steps.handle, (e0, p0, r0) => e0, into.steps);
            return into;
        }

        internal static global::Tide.Game.Ball Read13(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Ball had)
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

        internal static global::Tide.Game.Ball ReadLocal13(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Ball had)
        {
            var v = (global::Tide.Authoring.BallLocal*)bytes;
            var into = had;
            into.heard = v->heard;
            into.mark = global::Tide.Unity.TideGameWrite.Texture(runner, v->mark);
            into.badge = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.Mesh>(runner, *(ulong*)v->badge);
            into.badgeLook = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.Material>(runner, *(ulong*)v->badgeLook);
            into.chime = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.AudioClip>(runner, *(ulong*)v->chime);
            into.note = v->note.Read(packet, into.note);
            into.steps = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->steps.handle, (e0, p0, r0) => e0, into.steps);
            into.best = (v->best[4] != 0 ? (int?)(*(int*)v->best) : null);
            into.noted = v->noted;
            return into;
        }

        internal static void PutLocal13(in global::Tide.Game.Ball value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = value.heard;
            global::Tide.Unity.TideGameWrite.PutTexture(writer, 8u, value.mark);
            *(ulong*)(into + 56) = writer.Object(56u, value.badge);
            *(ulong*)(into + 64) = writer.Object(64u, value.badgeLook);
            *(ulong*)(into + 72) = writer.Object(72u, value.chime);
            *(global::Tide.Unity.TideText*)(into + 80) = writer.Text(value.note);
            *(global::Tide.Unity.TideList*)(into + 88) = writer.List<int>(value.steps);
            if (value.best is int s0) { *(int*)(into + 96) = s0; (into + 96)[4] = 1; } else { for (var z0 = 0; z0 < 8; z0++) (into + 96)[z0] = 0; }
            *(int*)(into + 104) = value.noted;
        }

        internal static string Changed13(in global::Tide.Game.Ball value, in global::Tide.Game.Ball now)
        {
            if (!(value.velocity.Equals(now.velocity))) return "velocity";
            if (!(value.color.Equals(now.color))) return "color";
            if (!(value.seat.Equals(now.seat))) return "seat";
            if (!(value.bounces.Equals(now.bounces))) return "bounces";
            if (!(global::Tide.Authoring.TideGameData.Same5(value.trail, now.trail))) return "trail";
            return null;
        }

        internal static global::Tide.Game.Spark Read14(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Spark had)
        {
            var v = (global::Tide.Authoring.Spark.Value*)bytes;
            var into = had;
            into.heat = v->heat;
            into.label = v->label.Read(packet, into.label);
            into.beats = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->beats.handle, (e0, p0, r0) => e0, into.beats);
            into.image = global::Tide.Unity.TideGameWrite.Texture(runner, v->image);
            into.copied = v->copied;
            into.imageSize = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2Int, global::Unity.Mathematics.int2>(v->imageSize);
            into.done = v->done;
            return into;
        }

        internal static void Put14(in global::Tide.Game.Spark value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(float*)(into + 0) = value.heat;
            *(global::Tide.Unity.TideText*)(into + 8) = writer.Text(value.label);
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<int>(value.beats);
            global::Tide.Unity.TideGameWrite.PutTexture(writer, 24u, value.image);
            *(int*)(into + 72) = value.copied;
            *(global::UnityEngine.Vector2Int*)(into + 76) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.int2, global::UnityEngine.Vector2Int>(value.imageSize);
            *(bool*)(into + 84) = value.done;
        }

        internal static global::Tide.Game.Flame Read15(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Flame had)
        {
            var v = (global::Tide.Authoring.Flame.Value*)bytes;
            var into = had;
            into.size = v->size;
            return into;
        }

        internal static void Put15(in global::Tide.Game.Flame value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(float*)(into + 0) = value.size;
        }

        internal static global::Tide.Game.Extras Read28(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Extras had)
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

        internal static global::Tide.Game.Notes Read29(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Notes had)
        {
            var v = (global::Tide.Authoring.Notes.Value*)bytes;
            var into = had;
            into.count = v->count;
            into.title = v->title.Read(packet, into.title);
            into.lines = global::Tide.Unity.TideRead.Texts(packet, v->lines.handle, into.lines);
            into.pins = global::Tide.Unity.TideRead.List<global::Tide.Authoring.Pin.Value, global::Tide.Game.Pin>(packet, runner, v->pins.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read6((byte*)&e0, p0, r0, h0), into.pins);
            into.scores = global::Tide.Unity.TideRead.Map<global::Tide.Unity.TideText, int, string, int>(packet, runner, v->scores.handle, (k0, p0, r0, hk0) => k0.Read(p0, hk0), (e0, p0, r0, h0) => e0, into.scores);
            into.ids = global::Tide.Unity.TideRead.HashSet<int, int>(packet, runner, v->ids.handle, (e0, p0, r0) => e0, into.ids);
            into.cells = global::Tide.Unity.TideGameRead.Grid2<byte, byte>(packet, runner, v->cells.handle, (e0, p0, r0) => e0, into.cells);
            into.at = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->at);
            into.mood = v->mood;
            into.ball = new global::Tide.Entity(v->ball.birth, v->ball.lineage);
            into.pinned = global::Tide.Authoring.TideGameData.Read6((byte*)&v->pinned, packet, runner, into.pinned);
            into.best = (v->best[4] != 0 ? (int?)(*(int*)v->best) : null);
            into.face = global::Tide.Unity.TideGameWrite.Texture(runner, v->face);
            into.copied = v->copied;
            into.faceSize = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2Int, global::Unity.Mathematics.int2>(v->faceSize);
            into.block = v->block;
            into.blocks = global::Tide.Unity.TideGameRead.Grid2<global::Tide.Game.Voxel, global::Tide.Game.Voxel>(packet, runner, v->blocks.handle, (e0, p0, r0) => e0, into.blocks);
            into.stone = v->stone;
            into.drawn = global::Tide.Unity.TideGameWrite.Texture(runner, v->drawn);
            into.lit = v->lit;
            into.drawnSize = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2Int, global::Unity.Mathematics.int2>(v->drawnSize);
            into.keptSum = v->keptSum;
            into.leave = v->leave;
            return into;
        }

        internal static void Put29(in global::Tide.Game.Notes value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(int*)(into + 0) = value.count;
            *(global::Tide.Unity.TideText*)(into + 8) = writer.Text(value.title);
            *(global::Tide.Unity.TideList*)(into + 16) = writer.Texts(value.lines);
            *(global::Tide.Unity.TideList*)(into + 24) = writer.List<global::Tide.Game.Pin, global::Tide.Authoring.Pin.Value>(value.pins, (e0, w0) => { var x0 = default(global::Tide.Authoring.Pin.Value); global::Tide.Authoring.TideGameData.Put6(e0, (byte*)&x0, w0); return x0; });
            *(global::Tide.Unity.TideMap*)(into + 32) = writer.Map<string, int, global::Tide.Unity.TideText, int>(value.scores, (e0, w0) => { var x0 = default(global::Tide.Unity.TideText); *(global::Tide.Unity.TideText*)(byte*)&x0 = w0.Text(e0); return x0; }, (e0, w0) => { var x0 = default(int); *(int*)(byte*)&x0 = e0; return x0; });
            *(global::Tide.Unity.TideMap*)(into + 64) = writer.Set<int, int>(value.ids, (e0, w0) => { var x0 = default(int); *(int*)(byte*)&x0 = e0; return x0; });
            *(global::Tide.Unity.TideGrid*)(into + 96) = global::Tide.Unity.TideGameWrite.Grid2<byte, byte>(writer, value.cells, (e0, w0) => { var x0 = default(byte); *(byte*)(byte*)&x0 = e0; return x0; });
            *(global::UnityEngine.Vector3*)(into + 104) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.float3, global::UnityEngine.Vector3>(value.at);
            *(global::Tide.Game.Mood*)(into + 116) = (global::Tide.Game.Mood)value.mood;
            *(global::Tide.Unity.TideEntityId*)(into + 120) = new global::Tide.Unity.TideEntityId { birth = value.ball.birth, lineage = value.ball.lineage };
            global::Tide.Authoring.TideGameData.Put6(value.pinned, (into + 136), writer);
            if (value.best is int s0) { *(int*)(into + 152) = s0; (into + 152)[4] = 1; } else { for (var z0 = 0; z0 < 8; z0++) (into + 152)[z0] = 0; }
            global::Tide.Unity.TideGameWrite.PutTexture(writer, 160u, value.face);
            *(int*)(into + 208) = value.copied;
            *(global::UnityEngine.Vector2Int*)(into + 212) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.int2, global::UnityEngine.Vector2Int>(value.faceSize);
            *(global::Tide.Game.Voxel*)(into + 220) = (global::Tide.Game.Voxel)value.block;
            *(global::Tide.Unity.TideGrid*)(into + 224) = global::Tide.Unity.TideGameWrite.Grid2<global::Tide.Game.Voxel, global::Tide.Game.Voxel>(writer, value.blocks, (e0, w0) => { var x0 = default(global::Tide.Game.Voxel); *(global::Tide.Game.Voxel*)(byte*)&x0 = (global::Tide.Game.Voxel)e0; return x0; });
            *(int*)(into + 232) = value.stone;
            global::Tide.Unity.TideGameWrite.PutTexture(writer, 240u, value.drawn);
            *(bool*)(into + 288) = value.lit;
            *(global::UnityEngine.Vector2Int*)(into + 292) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.int2, global::UnityEngine.Vector2Int>(value.drawnSize);
            *(int*)(into + 316) = value.keptSum;
            *(bool*)(into + 320) = value.leave;
        }

        internal static global::Tide.Game.Sparks Read30(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Sparks had)
        {
            var v = (global::Tide.Authoring.Sparks.Value*)bytes;
            var into = had;
            into.first = new global::Tide.LocalEntity(v->first.birth, v->first.lineage);
            into.lit = v->lit;
            return into;
        }

        internal static void Put30(in global::Tide.Game.Sparks value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideLocalEntityId*)(into + 0) = new global::Tide.Unity.TideLocalEntityId { birth = value.first.birth, lineage = value.first.lineage };
            *(int*)(into + 16) = value.lit;
        }

        internal static global::Tide.Game.Outdoors Read31(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Outdoors had)
        {
            var v = (global::Tide.Authoring.Outdoors.Value*)bytes;
            var into = had;
            into.glade = v->glade;
            into.gladeRoot = new global::Tide.LocalEntity(v->gladeRoot.birth, v->gladeRoot.lineage);
            into.lamp = v->lamp;
            into.lampRoot = new global::Tide.LocalEntity(v->lampRoot.birth, v->lampRoot.lineage);
            into.torch = v->torch;
            into.torchRoot = new global::Tide.LocalEntity(v->torchRoot.birth, v->torchRoot.lineage);
            return into;
        }

        internal static void Put31(in global::Tide.Game.Outdoors value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 0) = value.glade;
            *(global::Tide.Unity.TideLocalEntityId*)(into + 8) = new global::Tide.Unity.TideLocalEntityId { birth = value.gladeRoot.birth, lineage = value.gladeRoot.lineage };
            *(bool*)(into + 24) = value.lamp;
            *(global::Tide.Unity.TideLocalEntityId*)(into + 32) = new global::Tide.Unity.TideLocalEntityId { birth = value.lampRoot.birth, lineage = value.lampRoot.lineage };
            *(bool*)(into + 48) = value.torch;
            *(global::Tide.Unity.TideLocalEntityId*)(into + 56) = new global::Tide.Unity.TideLocalEntityId { birth = value.torchRoot.birth, lineage = value.torchRoot.lineage };
        }

        internal static global::Tide.Game.Tuning Read32(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Tuning had)
        {
            var v = (global::Tide.Authoring.Tuning.Value*)bytes;
            var into = had;
            into.speed = v->speed;
            into.greeting = v->greeting.Read(packet, into.greeting);
            into.steps = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->steps.handle, (e0, p0, r0) => e0, into.steps);
            into.tint = v->tint;
            into.pin = global::Tide.Authoring.TideGameData.Read6((byte*)&v->pin, packet, runner, into.pin);
            into.badge = global::Tide.Unity.TideGameWrite.Texture(runner, v->badge);
            into.tuned = v->tuned;
            into.badgeSize = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2Int, global::Unity.Mathematics.int2>(v->badgeSize);
            into.keptSum = v->keptSum;
            return into;
        }

        internal static void Put32(in global::Tide.Game.Tuning value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(float*)(into + 0) = value.speed;
            *(global::Tide.Unity.TideText*)(into + 8) = writer.Text(value.greeting);
            *(global::Tide.Unity.TideList*)(into + 16) = writer.List<int>(value.steps);
            *(global::UnityEngine.Color*)(into + 24) = value.tint;
            global::Tide.Authoring.TideGameData.Put6(value.pin, (into + 40), writer);
            global::Tide.Unity.TideGameWrite.PutTexture(writer, 56u, value.badge);
            *(int*)(into + 120) = value.tuned;
            *(global::UnityEngine.Vector2Int*)(into + 124) = global::Tide.Unity.TideConvert.Bits<global::Unity.Mathematics.int2, global::UnityEngine.Vector2Int>(value.badgeSize);
            *(int*)(into + 132) = value.keptSum;
        }

        internal static global::Tide.Game.Room Read33(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Room had)
        {
            var v = (global::Tide.Authoring.Room.Value*)bytes;
            var into = had;
            into.arrivals = v->arrivals;
            into.balls = global::Tide.Unity.TideRead.Map<uint, global::Tide.Unity.TideEntityId, global::Tide.PlayerID, global::Tide.Entity>(packet, runner, v->balls.handle, (k0, p0, r0) => global::Tide.Unity.TideConvert.Bits<uint, global::Tide.PlayerID>(k0), (e0, p0, r0) => new global::Tide.Entity(e0.birth, e0.lineage), into.balls);
            return into;
        }

        internal static global::Tide.Game.Plates Read34(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Plates had)
        {
            var v = (global::Tide.Authoring.Plates.Value*)bytes;
            var into = had;
            into.corners = global::Tide.Unity.TideRead.List<global::Tide.Authoring.PlateCorner.Value, global::Tide.Game.PlateCorner>(packet, runner, v->corners.handle, (e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read7((byte*)&e0, p0, r0, h0), into.corners);
            into.faces = global::Tide.Unity.TideRead.List<int, int>(packet, runner, v->faces.handle, (e0, p0, r0) => e0, into.faces);
            return into;
        }

        internal static void Put34(in global::Tide.Game.Plates value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(global::Tide.Unity.TideList*)(into + 0) = writer.List<global::Tide.Game.PlateCorner, global::Tide.Authoring.PlateCorner.Value>(value.corners, (e0, w0) => { var x0 = default(global::Tide.Authoring.PlateCorner.Value); global::Tide.Authoring.TideGameData.Put7(e0, (byte*)&x0, w0); return x0; });
            *(global::Tide.Unity.TideList*)(into + 8) = writer.List<int>(value.faces);
        }

        internal static global::Tide.Game.Badge Read35(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Badge had)
        {
            var v = (global::Tide.Authoring.Badge.Value*)bytes;
            var into = had;
            into.made = v->made;
            return into;
        }

        internal static void Put35(in global::Tide.Game.Badge value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 24) = value.made;
        }

        internal static global::Tide.Game.Depths Read36(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Depths had)
        {
            var v = (global::Tide.Authoring.Depths.Value*)bytes;
            var into = had;
            into.made = v->made;
            return into;
        }

        internal static void Put36(in global::Tide.Game.Depths value, byte* into, global::Tide.Unity.TideLocalWriter writer)
        {
            *(bool*)(into + 48) = value.made;
        }

        internal static global::Tide.Game.Roll Read42(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Roll had)
        {
            var v = (global::Tide.Authoring.Roll.Value*)bytes;
            var into = had;
            into.move = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector2, global::Unity.Mathematics.float2>(v->move);
            into.jump = v->jump;
            return into;
        }

        internal static global::Tide.Game.Say Read43(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Say had)
        {
            var v = (global::Tide.Authoring.Say.Value*)bytes;
            var into = had;
            into.text = v->text.Read(packet, into.text);
            return into;
        }

        internal static global::Tide.Game.Crowd Read44(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Crowd had)
        {
            var v = (global::Tide.Authoring.Crowd.Value*)bytes;
            var into = had;
            into.count = v->count;
            return into;
        }

        internal static global::Tide.Game.Toss Read45(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Toss had)
        {
            var v = (global::Tide.Authoring.Toss.Value*)bytes;
            var into = had;
            into.on = v->on;
            return into;
        }

        internal static global::Tide.Game.ShowBonus Read46(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.ShowBonus had)
        {
            var v = (global::Tide.Authoring.ShowBonus.Value*)bytes;
            var into = had;
            into.on = v->on;
            into.twice = v->twice;
            return into;
        }

        internal static global::Tide.Game.Paint Read47(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Paint had)
        {
            var v = (global::Tide.Authoring.Paint.Value*)bytes;
            var into = had;
            into.color = v->color;
            return into;
        }

        internal static global::Tide.Game.Bounced Read49(byte* bytes, global::Tide.Unity.TidePacket packet, global::Tide.Unity.TideRunner runner, global::Tide.Game.Bounced had)
        {
            var v = (global::Tide.Authoring.Bounced.Value*)bytes;
            var into = had;
            into.speed = v->speed;
            return into;
        }

    }
}
