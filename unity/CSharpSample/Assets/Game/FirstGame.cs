// docs/examples/first-game.tide, written in C# the way a Unity developer would, in the shape docs/tools/csharp.md
// recommends: `using Tide;` inside the game's namespace, so Time, Debug and the rest are Tide's. It's plain Assets, no
// assembly definition: Unity compiles it into Assembly-CSharp, which references Tide.Api by itself, and com.tide.unity's
// analyzer lowers it to Tide (Library/Tide/csharp/Assembly-CSharp.tide), which tide builds with Assets/Tide/Glow.tide.
// Beside the first game: commands scripts call (Toss and Push, through the generated TideCommands), the entity Toss
// made kept in a component of the thrower's, a singleton counting bounces and an event each bounce sends, which scripts
// read; and a crate of Box3D's (a package's components, Tide.Game.Box3D) whose height a system keeps in Glow, a
// component a .tide file declares (Tide.Game.Glow).

using System.Collections.Generic;
using Unity.Mathematics;
using UnityEngine;

// The scene a match starts with is Main, outside any namespace: Balls.Main would be another scene
public struct Main : Tide.IScene { }

namespace Balls
{
    using Tide;
    using Tide.Game;
    using static Tide.Match;
    using Box3D = Tide.Game.Box3D;

    public struct Body : IComponent
    {
        [Position] public Vector2 position;
        public Vector2 velocity;
        [Default(20f)] public float radius;
    }

    // A ball's: how this machine shades it, which a script sets (Painter: TideEntity.Set) and DrawBalls draws and copies
    public struct Ball : IComponent
    {
        [Local] public float shade;
        [Local] public float drawn;
    }

    // A player's: the last ball it tossed, its name, and how often this machine's script looked at it (Painter)
    public struct Thrower : IComponent
    {
        public Entity last;
        public int tossed;
        public string name;
        [Local] public int glances;
        [Local] public List<int> looks;
    }

    // A note a script pins to the skin: text in a struct in a list
    public struct Tag
    {
        public string name;
        public int at;
    }

    // This machine's: one of Unity's textures, which a script hands over (Painter: TideRunner.Set), and its size as
    // Tide's view reads it, drawing it; and text, lists, a map, a set and one of Unity's meshes, which a script writes
    // and reads through this struct, and Skinning counts
    [Local]
    public struct Skin : ISingleton
    {
        public Texture face;
        public int2 seen;
        public string title;
        public List<string> words;
        public List<Tag> tags;
        public Dictionary<string, int> scores;
        public HashSet<int> ids;
        public UnityEngine.Mesh shape;
        public int counted;
    }

    // On an entity of this machine's local world, which Lighting makes once: a view rule naming it shows it through a
    // GameObject, and a script writes it whole (Painter.Kindle: TideEntity.Set), which Embering doubles into glow
    public struct Ember : IComponent
    {
        public float heat;
        public float glow;
    }

    // This machine's: the ember Lighting made, which a script finds the GameObject of (Painter.FindEmber)
    [Local]
    public struct Hearth : ISingleton
    {
        public LocalEntity ember;
        public bool lit;
    }

    public struct Bounces : ISingleton
    {
        public int count;
    }

    public struct Bounced : IEvent
    {
        public float speed;
    }

    public struct Controls : IInput
    {
        public Vector2 move;

        void Sample(in Devices devices)
        {
            var keys = devices.keyboard;
            if (keys.d.pressed) move.x += 1;
            if (keys.a.pressed) move.x -= 1;
            if (keys.w.pressed) move.y += 1;
            if (keys.s.pressed) move.y -= 1;
        }
    }

    public static class Game
    {
        [On, With(typeof(Main))]
        static void Setup(Spawned spawned)
        {
            Spawn(new Body { velocity = new Vector2(160, 120) }, new Ball());
            // A crate Box3D drops from 10 up
            Spawn(new Box3D.Body { position = new float3(0, 10, 0) }, new Box3D.Sphere { radius = 0.5f }, new Glow { level = 10 });
        }

        // A package's component read, a .tide file's written: the crate's height, as Box3D's step left it
        [System]
        static void Measure(in Box3D.Body body, ref Glow glow) => glow.level = body.position.y;

        [On]
        static void AddPlayer(PlayerJoined joined) =>
            Spawn(new Body { radius = 16 }, new Owner { player = joined.player }, new Thrower { name = "player" });

        [System, With(typeof(Owner))]
        static void Steer(in Controls input, ref Body body) =>
            body.velocity = input.move.normalized * 250;

        [System]
        static void Move(ref Body body, in Time time) =>
            body.position += body.velocity * time.dt;

        [System, With(typeof(Ball))]
        static void Bounce(ref Body body, ref Bounces bounces)
        {
            var bounced = false;
            if (Mathf.Abs(body.position.x) > 160) { body.velocity.x = -body.velocity.x; bounced = true; }
            if (Mathf.Abs(body.position.y) > 160) { body.velocity.y = -body.velocity.y; bounced = true; }
            if (!bounced) return;
            bounces.count += 1;
            Send(new Bounced { speed = body.velocity.magnitude });
        }

        // Sent to a player's entity by its own player: a ball from where it is, at `velocity`, which it keeps as its last
        [Command]
        static void Toss(Vector2 velocity, in Body body, in Owner owner, ref Thrower thrower, [Sender] PlayerID sender)
        {
            if (sender != owner.player) return;
            thrower.last = Spawn(new Body { position = body.position, velocity = velocity, radius = 8 }, new Ball());
            thrower.tossed += 1;
        }

        // Sent to a player's entity by its own player (BallLook, on Space): a step y it, 10 units each
        [Command]
        static void Push(Vector2 by, ref Body body, in Owner owner, [Sender] PlayerID sender)
        {
            if (sender != owner.player) return;
            body.position += by * 10;
        }

        // Bigger as a script shades it, which it keeps as drawn
        [View]
        static void DrawBalls(in Body body, ref Ball ball)
        {
            ball.drawn = ball.shade;
            Draw.Circle(body.position, body.radius * (1 + ball.shade), Color.red);
        }

        [View]
        static void Skinning(ref Skin skin)
        {
            skin.seen = skin.face.size;
            if (skin.seen.x > 0) Draw.Sprite(skin.face, new float2(0, 0), new float2(32, 32));
            var marks = 0;
            foreach (var tag in skin.tags) marks += tag.at;
            skin.counted = skin.title.Length + skin.words.Count + marks + skin.scores.Count + skin.ids.Count;
        }

        [View]
        static void Lighting(ref Hearth hearth)
        {
            if (hearth.lit) return;
            hearth.ember = Local.Spawn(new Ember { heat = 2 });
            hearth.lit = true;
        }

        [View]
        static void Embering([Local] ref Ember ember) => ember.glow = ember.heat * 2;

        [View]
        static void DrawPlayers(in Body body, in Owner owner, in Session session)
        {
            var color = owner.player == session.player ? Color.yellow : Color.gray;
            Draw.Circle(body.position, body.radius, color);
        }
    }
}
