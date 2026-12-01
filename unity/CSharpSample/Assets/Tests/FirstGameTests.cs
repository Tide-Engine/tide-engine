using System.Collections;
using System.Text.RegularExpressions;
using NUnit.Framework;
using Tide.Unity;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;
using Body = Tide.Authoring.Balls.Body.Value;
using Ball = Tide.Authoring.Balls.Ball.Value;
using Thrower = Tide.Authoring.Balls.Thrower.Value;
using Ember = Tide.Authoring.Balls.Ember.Value;

// The game written in C# (Assets/Game/FirstGame.cs, plain Assets: Assembly-CSharp) in play mode: Unity compiled it, the
// analyzer lowered it to Tide, tide built that with Assets/Tide/Glow.tide and the Box3D package, and Tide runs its
// match in Unity's frames. A test's assembly can't reference Assembly-CSharp, so the game's own structs are read here
// through what com.tide.game has of them, their components' layouts (Tide.Authoring.Balls.Body.Value, which
// TideEntity.Get reads as it reads the game's struct, BallLook's), and the scripts of the game's are reached by
// SendMessage and their fields. Box3D's and Glow are com.tide.game's data structs, the same scripts and game C# use.
public sealed class FirstGameTests
{
    const string Game = "Assets/Game.unity";

    [UnityTearDown]
    public IEnumerator EndTheMatch()
    {
        if (TideRunner.Current != null) Object.Destroy(TideRunner.Current.gameObject);
        yield return null;
    }

    static IEnumerator Until(System.Func<bool> done, float seconds)
    {
        var until = Time.realtimeSinceStartup + seconds;
        while (!done() && Time.realtimeSinceStartup < until) yield return null;
    }

    // A shown entity of the match: Setup's ball (radius 20), or this machine's player
    static TideEntity Find(bool player)
    {
        foreach (var entity in Object.FindObjectsByType<TideEntity>())
        {
            if (!entity.Showing || entity.name == "Authored Ball") continue;
            if (player ? entity.Mine && entity.Has<Thrower>() : entity.Has<Ball>() && entity.Get<Body>().radius == 20f) return entity;
        }
        return null;
    }

    // A ball a Toss made (radius 8)
    static TideEntity Tossed()
    {
        foreach (var entity in Object.FindObjectsByType<TideEntity>())
        {
            if (entity.Showing && entity.Has<Ball>() && entity.Get<Body>().radius == 8f) return entity;
        }
        return null;
    }

    static TideEntity Crate()
    {
        foreach (var entity in Object.FindObjectsByType<TideEntity>())
        {
            if (entity.Showing && entity.Has<Tide.Game.Glow>()) return entity;
        }
        return null;
    }

    // A MonoBehaviour of the game's (Assembly-CSharp) by its name
    static System.Type Script(string name) => System.Type.GetType(name + ", Assembly-CSharp");

    static object Field(Component script, string name) => script.GetType().GetField(name).GetValue(script);

    static IEnumerator Started()
    {
        SceneManager.LoadScene(Game);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        Assert.IsNotNull(runner, "the scene has its runner");
        yield return Until(() => runner.State == TideSessionState.Connected && runner.Packet.InMatch && Find(false) != null && Find(true) != null, 15f);
        Assert.AreEqual(TideSessionState.Connected, runner.State, "the match runs");
    }

    // A local singleton the game's C# declares ([Local] on Skin) has a component of its own, which a designer adds to a
    // GameObject with no code: written whole as it comes, Skinning sees it the next frame, and it shows what Skinning
    // counted (its title's 3, two words, the tag at 4 and the id; no score, a map being nothing Unity authors) and the
    // size of the texture it hands over
    [UnityTest]
    public IEnumerator ALocalSingletonsComponentWritesIt()
    {
        yield return Started();
        var face = new Texture2D(4, 2);
        var holder = new GameObject("Skin settings");
        var skin = holder.AddComponent<Tide.Authoring.Balls.Skin>();
        skin.title = "set";
        skin.words = new System.Collections.Generic.List<string> { "a", "b" };
        skin.tags.Add(new Tide.Authoring.Balls.Tag { name = "tag", at = 4 });
        skin.ids.Add(9);
        skin.face = face;
        yield return Until(() => skin.counted == 10 + (skin.scores?.Count ?? 0), 2f);
        Assert.AreEqual(10 + (skin.scores?.Count ?? 0), skin.counted, "Skinning saw it, and the component shows its count");
        Assert.AreEqual(new Vector2Int(4, 2), skin.seen, "...and the texture's size");
        Assert.AreEqual("set", skin.title, "its own values, as the singleton has them");
        Assert.AreEqual(1, skin.tags.Count);
        Object.Destroy(holder);
        Object.Destroy(face);
    }

    // Setup's ball, spawned as Main starts, moves at its velocity and keeps its declared default radius ([Default(20f)])
    [UnityTest]
    public IEnumerator TheBallMovesAsTheGamesCSharpSays()
    {
        yield return Started();
        var ball = Find(false);
        Assert.IsNotNull(ball, "the ball shows through its view rule's prefab");
        var first = ball.Get<Body>();
        Assert.AreEqual(20f, first.radius, "the radius [Default(20f)] gives");
        Assert.AreEqual(200f, first.velocity.magnitude, 0.01f, "the velocity Setup gives (160, 120), bounced or not");
        yield return Until(() => false, 0.5f);
        var later = Find(false).Get<Body>();
        Assert.Greater((later.position - first.position).magnitude, 10f, "Move moved it");
        Assert.LessOrEqual(Mathf.Abs(later.position.x), 165f, "Bounce keeps it in the box");
        Assert.LessOrEqual(Mathf.Abs(later.position.y), 165f);
    }

    // The scene's own ball, authored with the components tide writes of the game's C# types (Add Component >
    // Tide > Balls > Body), as any of the game's: the scene's entity has the values authored, shows through that
    // GameObject, and moves; in Play its component holds the live values, as a .tide type's does
    [UnityTest]
    public IEnumerator AnEntityAuthoredWithTheGamesCSharpTypes()
    {
        yield return Started();
        var authored = GameObject.Find("Authored Ball")?.GetComponent<TideEntity>();
        Assert.IsNotNull(authored);
        Assert.IsNotNull(authored.GetComponent<Tide.Authoring.Balls.Body>(), "authored with the generated component");
        yield return Until(() => authored.Showing, 5f);
        Assert.IsTrue(authored.Showing, "the scene's GameObject shows its entity");
        var body = authored.Get<Body>();
        Assert.AreEqual(30f, body.radius, "the radius authored");
        Assert.AreEqual(new Vector2(10, 0), body.velocity, "and the velocity");
        yield return Until(() => false, 0.5f);
        Assert.Greater(authored.Get<Body>().position.x, body.position.x + 2f, "Move moves it as any Body");
        Assert.Greater(authored.GetComponent<Tide.Authoring.Balls.Body>().position.x, body.position.x + 2f, "its component, live");
    }

    // A MonoBehaviour calls the game's command through the generated TideCommands (player.AsEntity().Toss(...)): it's
    // submitted to the match, to the player's entity, whose Toss spawns a ball at the velocity sent and keeps it in the
    // player's Thrower, an Entity field read back as the ball's TideEntity shows it
    [UnityTest]
    public IEnumerator AScriptsCommandRunsInTheMatch()
    {
        yield return Started();
        var player = Find(true);
        Assert.AreEqual(0, player.Get<Thrower>().tossed);
        var tosser = new GameObject("Tosser").AddComponent(Script("Balls.BallTosser"));
        tosser.SendMessage("TossFrom", player);
        yield return Until(() => Tossed() != null && Find(true).Get<Thrower>().tossed == 1, 5f);
        var ball = Tossed();
        Assert.IsNotNull(ball, "the command's code ran in the match and spawned a ball");
        Assert.AreEqual(new Vector2(0, 100), ball.Get<Body>().velocity, "at the velocity the call sent");
        var thrower = Find(true).Get<Thrower>();
        Assert.AreEqual(1, thrower.tossed);
        Assert.AreEqual(ball.Entity.Id, thrower.last, "the Entity field is the ball's entity");
        Object.Destroy(tosser.gameObject);
    }

    // BallLook, the owner's example script on the player's GameObject, reads its Body and pushes it with a command
    [UnityTest]
    public IEnumerator BallLookPushesThePlayer()
    {
        yield return Started();
        var player = Find(true);
        var look = player.GetComponent(Script("Balls.BallLook"));
        Assert.IsNotNull(look, "the player shows through PlayerView, which has BallLook");
        yield return null;
        var before = player.Get<Body>().position;
        Assert.Less(Vector3.Distance(new Vector3(before.x / 40, before.y / 40, 0), look.transform.position), 0.01f, "BallLook places it by its Body");
        look.SendMessage("Push");
        yield return Until(() => Find(true).Get<Body>().position.y >= before.y + 9.99f, 5f);
        Assert.AreEqual(before.y + 10f, Find(true).Get<Body>().position.y, 0.01f, "Push moved it 10 up in the match");
    }

    // A script of the game's hears its C# event and reads its singleton, as their own structs (BounceCounter:
    // On<Bounced>, OnVerified<Bounced> with its tick, verified and target beside it, Get<Bounces>())
    [UnityTest]
    public IEnumerator ScriptsReadTheGamesSingletonAndHearItsEvents()
    {
        yield return Started();
        var counter = new GameObject("Counter").AddComponent(Script("Balls.BounceCounter"));
        // Setup's ball, at 200 a second from the middle, reaches a wall in about a second
        yield return Until(() => (int)Field(counter, "heard") > 0 && (int)Field(counter, "verified") > 0 && (int)Field(counter, "counted") > 0, 5f);
        Assert.Greater((int)Field(counter, "heard"), 0, "a bounce heard as it happened");
        Assert.Greater((int)Field(counter, "verified"), 0, "and once confirmed");
        Assert.AreEqual(200f, (float)Field(counter, "speed"), 0.01f, "with the speed the event carries");
        Assert.GreaterOrEqual((int)Field(counter, "counted"), 1, "the singleton counted it");
        Assert.Greater((uint)Field(counter, "tick"), 0u, "a handler taking what was heard has the event's tick");
        Assert.IsTrue((bool)Field(counter, "toldVerified"), "that it's verified");
        Assert.IsTrue((bool)Field(counter, "toTheWorld"), "and that it was sent to the match, no entity");
        Object.Destroy(counter.gameObject);
    }

    // Box3D's crate falls: the game's C# spawned a package's components (Tide.Game.Box3D.Body, Sphere) with a .tide
    // file's (Tide.Game.Glow), and its system keeps the body's height in Glow; scripts read both as com.tide.game's
    // data structs
    [UnityTest]
    public IEnumerator APackagesAndATideFilesComponentsInTheGamesCSharp()
    {
        yield return Started();
        yield return Until(() => Crate() != null, 5f);
        var crate = Crate();
        Assert.IsNotNull(crate, "the crate shows through its view rule (Glow)");
        var first = crate.Get<Tide.Game.Box3D.Body>().position.y;
        yield return Until(() => Crate().Get<Tide.Game.Box3D.Body>().position.y < first - 1f, 5f);
        var body = Crate().Get<Tide.Game.Box3D.Body>();
        Assert.Less(body.position.y, first - 1f, "Box3D's step dropped it");
        Assert.AreEqual(Tide.Game.Box3D.BodyType.Dynamic, body.type, "a dynamic body, Box3D's default");
        Assert.AreEqual(0.5f, Crate().Get<Tide.Game.Box3D.Sphere>().radius, "with the sphere spawned");
        Assert.AreEqual(body.position.y, Crate().Get<Tide.Game.Glow>().level, 0.5f, "Measure keeps its height in Glow");
    }

    // A script writes the game's local state through the game's own structs (Painter, TideEntity.Set and
    // TideRunner.Set): a ball's [Local] shade, which Get reads at once and the lowered DrawBalls view draws and keeps as
    // drawn in the next frame; a player's local field beside a match field it changed, which is left as the match has
    // it and said; and one of Unity's textures for the local singleton Skin, whose view reads its size
    [UnityTest]
    public IEnumerator AScriptWritesLocalStateThroughTheGamesStructs()
    {
        yield return Started();
        var painter = new GameObject("Painter").AddComponent(Script("Balls.Painter"));
        painter.SendMessage("Shade", Find(false));
        Assert.IsTrue((bool)Field(painter, "shaded"), "the ball's local field written");
        var written = Time.frameCount;
        painter.SendMessage("ReadBack", Find(false));
        Assert.AreEqual(0.5f, (float)Field(painter, "shade"), "what Get reads from then on");
        Assert.AreEqual(0f, (float)Field(painter, "drawn"), "this frame's views ran before the script wrote");
        yield return Until(() =>
        {
            painter.SendMessage("ReadBack", Find(false));
            return (float)Field(painter, "drawn") == 0.5f;
        }, 2f);
        Assert.AreEqual(0.5f, (float)Field(painter, "drawn"), "DrawBalls drew it and kept it");
        Assert.AreEqual(written + 1, Time.frameCount, "in the frame after the write");

        var player = Find(true);
        LogAssert.Expect(LogType.Error, new Regex(@"Thrower\.tossed is the match's, which a script changes through a command, so Set<Thrower> wrote none of the value, its local fields included"));
        painter.SendMessage("Overreach", player);
        Assert.IsFalse((bool)Field(painter, "overreached"), "refused");
        painter.SendMessage("ReadBack", player);
        Assert.AreEqual(0, (int)Field(painter, "glances"), "the local field not written either");
        Assert.AreEqual(0, (int)Field(painter, "tossed"), "the match's left as it was");
        // Said once a field this Play: again, nothing more in the Console, and refused all the same
        painter.SendMessage("Overreach", player);
        Assert.IsFalse((bool)Field(painter, "overreached"));
        LogAssert.NoUnexpectedReceived();
        // A text field of the match's, compared by what it holds
        LogAssert.Expect(LogType.Error, new Regex(@"Thrower\.name is the match's"));
        painter.SendMessage("Rename", player);
        Assert.IsFalse((bool)Field(painter, "renamed"));
        painter.SendMessage("ReadBack", player);
        Assert.AreEqual("player", (string)Field(painter, "playerName"), "text of the match's read into the game's own struct");
        Assert.AreEqual(0, (int)Field(painter, "glances"));
        painter.SendMessage("Look", player);
        Assert.IsTrue((bool)Field(painter, "looked"), "the local fields alone, a list among them");
        painter.SendMessage("ReadBack", player);
        Assert.AreEqual(3, (int)Field(painter, "glances"));
        Assert.AreEqual(3, (int)Field(painter, "looks"), "the list written and read back");

        var face = new Texture2D(4, 2);
        painter.SendMessage("Skin", face);
        Assert.IsTrue((bool)Field(painter, "skinned"), "the local singleton written");
        yield return Until(() =>
        {
            painter.SendMessage("ReadSkin", face);
            return (Vector2Int)Field(painter, "seen") == new Vector2Int(4, 2);
        }, 2f);
        Assert.AreEqual(new Vector2Int(4, 2), (Vector2Int)Field(painter, "seen"), "Skinning read Unity's texture as a Texture");
        Assert.IsTrue((bool)Field(painter, "sameTexture"), "and the field reads back as that texture");
        Object.Destroy(painter.gameObject);
        Object.Destroy(face);
    }

    // An entity of this machine's local world (Lighting's ember), which a view rule naming its component shows through a
    // GameObject as it shows the match's: Get reads the game's own struct, a script writes it whole (Painter.Kindle),
    // which Embering sees the next frame, and the LocalEntity the Hearth singleton holds finds its GameObject
    [UnityTest]
    public IEnumerator ALocalEntityShowsThroughARuleAndIsWrittenWhole()
    {
        SceneManager.LoadScene(Game);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        var look = GameObject.CreatePrimitive(PrimitiveType.Cube);
        look.name = "Ember look";
        runner.views.Add(new TideViewRule { match = "Balls.Ember", prefab = look });
        TideEntity ember = null;
        yield return Until(() =>
        {
            foreach (var entity in Object.FindObjectsByType<TideEntity>())
            {
                if (entity.Showing && entity.Local && entity.Has<Ember>()) ember = entity;
            }
            return runner.Packet.InMatch && ember != null;
        }, 15f);
        Assert.IsNotNull(ember, "the ember shows through the rule's GameObject");
        Assert.IsFalse(ember.Mine);
        Assert.AreEqual(2f, ember.Get<Ember>().heat);
        Assert.AreEqual(4f, ember.Get<Ember>().glow, "Embering ran");
        var painter = new GameObject("Painter").AddComponent(Script("Balls.Painter"));
        painter.SendMessage("Kindle", ember);
        Assert.IsTrue((bool)Field(painter, "kindled"), "written whole");
        painter.SendMessage("ReadEmber", ember);
        Assert.AreEqual(3f, (float)Field(painter, "heat"), "what Get reads from then on");
        Assert.AreEqual(4f, (float)Field(painter, "glow"), "this frame's views ran before the script wrote");
        yield return Until(() =>
        {
            painter.SendMessage("ReadEmber", ember);
            return (float)Field(painter, "glow") == 6f;
        }, 2f);
        Assert.AreEqual(6f, (float)Field(painter, "glow"), "Embering saw it");
        painter.SendMessage("FindEmber");
        Assert.AreSame(ember.gameObject, (GameObject)Field(painter, "emberShown"), "runner.GameObjectOf(LocalEntity)");
        Object.Destroy(painter.gameObject);
        Object.Destroy(look);
    }

    // The game's own struct holding text, lists (of text, of a struct holding text), a map, a set and one of Unity's
    // meshes: written by a script (Painter.Fill), read back at once as given, and seen by the lowered Skinning view the
    // next frame; then written and read every frame without making anything new once it has (Painter.Churn)
    [UnityTest]
    public IEnumerator TheGamesOwnStructsCarryTextAndContainers()
    {
        yield return Started();
        var painter = new GameObject("Painter").AddComponent(Script("Balls.Painter"));
        var shape = new Mesh();
        painter.SendMessage("Fill", shape);
        Assert.IsTrue((bool)Field(painter, "filled"), "written");
        Assert.AreEqual("skin", (string)Field(painter, "title"), "text, read back at once");
        Assert.AreEqual(2, (int)Field(painter, "words"), "a list of text");
        Assert.AreEqual("first", (string)Field(painter, "tagName"), "a list of the game's struct, its text");
        Assert.AreEqual(3, (int)Field(painter, "tagAt"));
        Assert.AreEqual(2, (int)Field(painter, "scoreYy"), "a map of text keys");
        Assert.AreEqual(2, (int)Field(painter, "ids"), "a set");
        Assert.IsTrue((bool)Field(painter, "sameShape"), "Unity's mesh, read back as itself");
        // "skin" 4, two words, the tag at 3, two scores, two ids
        yield return Until(() =>
        {
            painter.SendMessage("ReadCounted");
            return (int)Field(painter, "counted") == 13;
        }, 2f);
        Assert.AreEqual(13, (int)Field(painter, "counted"), "Skinning read all of it");

        painter.SendMessage("StartChurn", Find(true));
        yield return Until(() => (bool)Field(painter, "churned"), 10f);
        Assert.IsTrue((bool)Field(painter, "churned"));
        Assert.AreEqual(0, (int)Field(painter, "made"), "objects made by 600 writes and 600 reads over 30 frames");
        Object.Destroy(painter.gameObject);
        Object.Destroy(shape);
    }

    // This machine's player joins the match (AddPlayer, on PlayerJoined) with its own entity, which Steer moves by the
    // game's input as Controls.Sample reads the keyboard: D held is right at 250 a second
    [UnityTest]
    public IEnumerator APlayerJoinsAndSteers()
    {
        yield return Started();
        var player = Find(true);
        Assert.IsNotNull(player, "this machine's player has its entity");
        Assert.IsTrue(player.Mine);
        var joined = player.Get<Body>();
        Assert.AreEqual(16f, joined.radius, "AddPlayer's radius");
        Assert.AreEqual(Vector2.zero, joined.velocity, "standing, with nothing held");

        var runner = TideRunner.Current;
        TideRunner.InputEdit hold = (ref TideEmbedInput input) => input.Hold("d");
        runner.EditInput += hold;
        // Views see values blended between ticks, so the first frames after the press are on their way to 250
        yield return Until(() => Find(true) != null && Find(true).Get<Body>().velocity.x >= 249.99f, 5f);
        var steered = Find(true).Get<Body>();
        runner.EditInput -= hold;
        Assert.AreEqual(250f, steered.velocity.x, 0.01f, "D held: normalized right, times 250");
        Assert.AreEqual(0f, steered.velocity.y, 0.01f);
        yield return Until(() => false, 0.3f);
        Assert.Greater(Find(true).Get<Body>().position.x, steered.position.x, "and it moves right");
    }
}
