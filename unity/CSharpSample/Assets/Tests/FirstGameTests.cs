using System.Collections;
using Balls;
using NUnit.Framework;
using Tide;
using UnityEngine;
using Object = UnityEngine.Object;
using Time = UnityEngine.Time;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// The game written in C# (Assets/Game/FirstGame.cs) in play mode: Unity compiled it, the analyzer lowered it to Tide,
// tide built that, and Tide runs its match in Unity's frames. Its entities are read through the game's own C#
// structs (TideEntity.Get<Body>), as tide writes no C# of a type the game's C# declares.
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

    static IEnumerator Started()
    {
        SceneManager.LoadScene(Game);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        Assert.IsNotNull(runner, "the scene has its runner");
        yield return Until(() => runner.State == TideSessionState.Connected && runner.Packet.InMatch && Find(false) != null && Find(true) != null, 15f);
        Assert.AreEqual(TideSessionState.Connected, runner.State, "the match runs");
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

    // The scene's own ball, its Body and Ball (the game's C# types, which have no component of tide's) authored in its
    // TideEntity's list: the scene's entity has the values authored, shows through that GameObject, and moves
    [UnityTest]
    public IEnumerator AnEntityAuthoredWithTheGamesCSharpTypes()
    {
        yield return Started();
        var authored = GameObject.Find("Authored Ball")?.GetComponent<TideEntity>();
        Assert.IsNotNull(authored);
        yield return Until(() => authored.Showing, 5f);
        Assert.IsTrue(authored.Showing, "the scene's GameObject shows its entity");
        var body = authored.Get<Body>();
        Assert.AreEqual(30f, body.radius, "the radius authored");
        Assert.AreEqual(new Vector2(10, 0), body.velocity, "and the velocity");
        yield return Until(() => false, 0.5f);
        Assert.Greater(authored.Get<Body>().position.x, body.position.x + 2f, "Move moves it as any Body");
    }

    // A MonoBehaviour calls the game's command through the generated TideCommands (player.AsEntity().Toss(...)): it's
    // submitted to the match, to the player's entity, whose Toss spawns a ball at the velocity sent and keeps it in the
    // player's Thrower, an Entity field read back through the game's own struct as the ball's TideEntity shows it
    [UnityTest]
    public IEnumerator AScriptsCommandRunsInTheMatch()
    {
        yield return Started();
        var player = Find(true);
        Assert.AreEqual(0, player.Get<Thrower>().tossed);
        Assert.IsTrue(player.Get<Thrower>().last == default, "nothing tossed yet: no entity");
        var tosser = new GameObject("Tosser").AddComponent<BallTosser>();
        tosser.TossFrom(player, new Vector2(0, 100));
        yield return Until(() => Tossed() != null && Find(true).Get<Thrower>().tossed == 1, 5f);
        var ball = Tossed();
        Assert.IsNotNull(ball, "the command's code ran in the match and spawned a ball");
        Assert.AreEqual(new Vector2(0, 100), ball.Get<Body>().velocity, "at the velocity the call sent");
        var thrower = Find(true).Get<Thrower>();
        Assert.AreEqual(1, thrower.tossed);
        Assert.AreEqual(ball.Entity.Birth, thrower.last.birth, "the Entity field is the ball's entity");
        Assert.AreEqual(ball.Entity.Lineage, thrower.last.lineage);
        Assert.IsTrue(thrower.last == ball.AsEntity());
        Object.Destroy(tosser.gameObject);
    }

    // Scripts read the singleton and hear the events the game's C# declares, as their structs: Get<Bounces>() and
    // On<Bounced>/OnVerified<Bounced>, as tide writes no class of them
    [UnityTest]
    public IEnumerator ScriptsReadTheGamesSingletonAndHearItsEvents()
    {
        yield return Started();
        var runner = TideRunner.Current;
        var heard = 0;
        var verified = 0;
        var speed = 0f;
        System.Action<Bounced> hear = e =>
        {
            heard++;
            speed = e.speed;
        };
        System.Action<Bounced> confirmed = e => verified++;
        runner.On(hear);
        runner.OnVerified(confirmed);
        // Setup's ball, at 200 a second from the middle, reaches a wall in about a second
        yield return Until(() => heard > 0 && verified > 0, 5f);
        runner.Off(hear);
        runner.OffVerified(confirmed);
        Assert.Greater(heard, 0, "a bounce heard as it happened");
        Assert.Greater(verified, 0, "and once confirmed");
        Assert.AreEqual(200f, speed, 0.01f, "with the speed the event carries");
        Assert.GreaterOrEqual(runner.Get<Bounces>().count, 1, "the singleton counted it");
        Assert.IsTrue(runner.TryGetSingleton<Bounces>(out var bounces) && bounces.count >= 1, "TryGetSingleton reads it too");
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
