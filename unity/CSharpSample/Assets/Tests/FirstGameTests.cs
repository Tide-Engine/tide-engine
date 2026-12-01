using System.Collections;
using NUnit.Framework;
using Tide;
using UnityEngine;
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

    // A shown entity of the match: its ball, or this machine's player
    static TideEntity Find(bool player)
    {
        foreach (var entity in Object.FindObjectsByType<TideEntity>())
        {
            if (!entity.Showing || entity.Has<Ball>() == player || entity.name == "Authored Ball") continue;
            if (!player || entity.Mine) return entity;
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
