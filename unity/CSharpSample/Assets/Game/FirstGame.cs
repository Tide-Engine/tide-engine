// docs/examples/first-game.tide, written in C# the way a Unity developer would, in the shape docs/tools/csharp.md
// recommends: `using Tide;` inside the game's namespace, so Time, Debug and the rest are Tide's. It's plain Assets, no
// assembly definition: Unity compiles it into Assembly-CSharp, which references Tide.Api by itself, and com.tide.unity's
// analyzer lowers it to Tide (Library/Tide/csharp/Assembly-CSharp.tide), which tide builds with Assets/Tide/Glow.tide.
// Beside the first game: commands scripts call (Toss and Push, through the generated TideCommands), the entity Toss
// made kept in a component of the thrower's, a singleton counting bounces and an event each bounce sends, which scripts
// read; and a crate of Box3D's (a package's components, Tide.Game.Box3D) whose height a system keeps in Glow, a
// component a .tide file declares (Tide.Game.Glow).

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

    public struct Ball : IComponent { }

    // A player's: the last ball it tossed
    public struct Thrower : IComponent
    {
        public Entity last;
        public int tossed;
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
            Spawn(new Body { radius = 16 }, new Owner { player = joined.player }, new Thrower());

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

        [View, With(typeof(Ball))]
        static void DrawBalls(in Body body) =>
            Draw.Circle(body.position, body.radius, Color.red);

        [View]
        static void DrawPlayers(in Body body, in Owner owner, in Session session)
        {
            var color = owner.player == session.player ? Color.yellow : Color.gray;
            Draw.Circle(body.position, body.radius, color);
        }
    }
}
