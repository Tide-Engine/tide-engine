using System;
using System.Collections;
using Balls;
using Tide;
using UnityEngine;
using Application = UnityEngine.Application;
using UnityTime = UnityEngine.Time;

// A player's check of itself, for a build with no one at it: run it with -batchmode -nographics -tide-smoke and it
// says in its log whether the match of the game written in C# runs (a ball moving with its default radius) and this
// machine's player joined it (its own entity, steered right by a held D), reading the game's own C# structs, and
// whether a command called from plain C# (TideCommands.Toss) tossed a ball the player's Thrower keeps, then quits
// (1 if not).
public sealed class CSharpSmoke : MonoBehaviour
{
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Begin()
    {
        if (Array.IndexOf(Environment.GetCommandLineArgs(), "-tide-smoke") < 0) return;
        new GameObject("C# smoke").AddComponent<CSharpSmoke>();
    }

    bool steer;

    IEnumerator Start()
    {
        var deadline = UnityTime.realtimeSinceStartup + 30f;
        TideEntity ball = null, player = null;
        while (UnityTime.realtimeSinceStartup < deadline && ((ball = Find(false)) == null || (player = Find(true)) == null)) yield return null;
        var runner = TideRunner.Current;
        if (runner != null) runner.EditInput += Hold;
        var first = ball != null ? ball.Get<Body>() : default;
        if (player != null) gameObject.AddComponent<BallTosser>().TossFrom(player, new Vector2(0, 100));
        var until = UnityTime.realtimeSinceStartup + 1f;
        steer = true;
        while (UnityTime.realtimeSinceStartup < until) yield return null;
        ball = Find(false);
        player = Find(true);
        var now = ball != null ? ball.Get<Body>() : default;
        var mine = player != null ? player.Get<Body>() : default;
        var thrower = player != null ? player.Get<Thrower>() : default;
        var moved = ball != null && (now.position - first.position).magnitude > 10f;
        var tossed = thrower.tossed == 1 && thrower.last != default;
        var ok = runner != null && runner.Running && moved && Mathf.Approximately(now.radius, 20f) &&
                 player != null && player.Mine && Mathf.Approximately(mine.radius, 16f) && Mathf.Approximately(mine.velocity.x, 250f) && tossed;
        UnityEngine.Debug.Log($"Tide C# smoke: running {runner != null && runner.Running}, ball {now.position:F1} radius {now.radius} moved {moved}, " +
                              $"player mine {player != null && player.Mine} radius {mine.radius} velocity {mine.velocity:F1}, tossed {thrower.tossed}: {(ok ? "PASS" : "FAIL")}");
        Application.Quit(ok ? 0 : 1);
    }

    // This machine's D held, which the game's Controls read as moving right
    void Hold(ref TideEmbedInput input)
    {
        if (steer) input.Hold("d");
    }

    // A shown entity of the match: Setup's ball (radius 20), or this machine's player
    static TideEntity Find(bool player)
    {
        foreach (var entity in FindObjectsByType<TideEntity>())
        {
            if (!entity.Showing || entity.name == "Authored Ball") continue;
            if (player ? entity.Mine && entity.Has<Thrower>() : entity.Has<Ball>() && entity.Get<Body>().radius == 20f) return entity;
        }
        return null;
    }
}
