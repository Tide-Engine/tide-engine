using System.Collections;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using NUnit.Framework;
using Tide.Unity;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// A local singleton's component (notes/unity.md, top section): Bounce.unity's Tide.Authoring.Tuning, set with no code,
// is written into Bounce.tide's Tuning as the game starts (Tuned sees it; what Unity can't author keeps its declared
// default), shows the live values, writes again when edited in Play, and leaves the singleton as it is when disabled
// or taken away; a second one (Glade.unity's) is left out with a warning, and with none in the active scene the first
// come is written; writing it makes nothing new.
public sealed class SingletonTests
{
    const string Bounce = "Assets/Sample/Bounce.unity";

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

    static Tide.Authoring.Tuning Authored()
    {
        foreach (var root in SceneManager.GetSceneByPath(Bounce).GetRootGameObjects())
        {
            if (root.TryGetComponent<Tide.Authoring.Tuning>(out var tuning)) return tuning;
        }
        return null;
    }

    IEnumerator Start(System.Action<TideRunner> loaded)
    {
        SceneManager.LoadScene(Bounce);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        loaded(runner);
        yield return Until(() => runner.Running && runner.Get<Tide.Game.Tuning>().tuned == 33, 10f);
        Assert.AreEqual(33, runner.Get<Tide.Game.Tuning>().tuned, "Tuned saw Bounce.unity's Tuning: 3 by ten, and 3 steps");
    }

    [UnityTest]
    public IEnumerator ItsValuesAreTheSingletonsAsTheGameStarts()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var tuning = runner.Get<Tide.Game.Tuning>();
        var authored = Authored();
        Assert.AreEqual(3f, tuning.speed);
        Assert.AreEqual("hello", tuning.greeting);
        Assert.AreEqual(new List<int> { 1, 2, 3 }, tuning.steps);
        Assert.AreEqual(new Color(0.25f, 0.5f, 1f, 1f), tuning.tint);
        Assert.AreEqual("here", tuning.pin.label);
        Assert.AreEqual(7, tuning.pin.at);
        Assert.AreSame(authored.badge, (Texture)tuning.badge, "Unity's texture, handed over");
        Assert.AreEqual(13, tuning.keptSum, "what Unity can't author (an int4) keeps its declared default: 5 + 8");
        Assert.AreEqual(33, tuning.tuned, "Tuned saw it: 3 by ten, and 3 steps");
        yield return null;
        Assert.AreEqual(new int2(authored.badge.width, authored.badge.height), runner.Get<Tide.Game.Tuning>().badgeSize, "...and the texture");
        // Its fields are the singleton's values in Play
        Assert.AreEqual(33, authored.tuned, "the component shows what Tuned wrote");
        Assert.AreEqual(new Vector2Int(authored.badge.width, authored.badge.height), authored.badgeSize);
    }

#if UNITY_EDITOR
    [UnityTest]
    public IEnumerator AnEditInPlayWritesItAgain()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var authored = Authored();
        var edit = new UnityEditor.SerializedObject(authored);
        edit.FindProperty("speed").floatValue = 4f;
        edit.FindProperty("greeting").stringValue = "edited";
        edit.ApplyModifiedProperties(); // As the Inspector does, which tells the component (OnValidate)
        yield return Until(() => runner.Get<Tide.Game.Tuning>().tuned == 43, 2f);
        var tuning = runner.Get<Tide.Game.Tuning>();
        Assert.AreEqual(4f, tuning.speed, "written again");
        Assert.AreEqual("edited", tuning.greeting);
        Assert.AreEqual(43, tuning.tuned, "and Tuned saw it");
        Assert.AreEqual(new List<int> { 1, 2, 3 }, tuning.steps, "what wasn't edited is as it was");
        Assert.AreEqual(13, tuning.keptSum);
        yield return null;
        Assert.AreEqual(4f, authored.speed, "the component shows it");
        Assert.AreEqual(43, authored.tuned);
    }
#endif

    [UnityTest]
    public IEnumerator DisablingOrTakingItAwayLeavesTheSingleton()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var authored = Authored();
        authored.enabled = false;
        for (var i = 0; i < 5; i++) yield return null;
        Assert.AreEqual(3f, runner.Get<Tide.Game.Tuning>().speed, "disabled: as it was");
        Object.Destroy(authored);
        for (var i = 0; i < 5; i++) yield return null;
        Assert.AreEqual(3f, runner.Get<Tide.Game.Tuning>().speed, "taken away: as it was");
        Assert.AreEqual("hello", runner.Get<Tide.Game.Tuning>().greeting);
    }

    [UnityTest]
    public IEnumerator ASecondOneInAnotherSceneIsLeftOutWithAWarning()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        LogAssert.Expect(LogType.Warning, new Regex(@"2 components set the local singleton Tuning, and one is written: Tuning in Bounce, the active scene's\. Left out: Tuning Again in Glade"));
        Assert.IsTrue(runner.Set(Changed(runner.Get<Tide.Game.Outdoors>(), true)));
        yield return Until(() => SceneManager.GetSceneByName("Glade").isLoaded, 10f);
        for (var i = 0; i < 5; i++) yield return null;
        Assert.AreEqual(3f, runner.Get<Tide.Game.Tuning>().speed, "Bounce's, the active scene's, not Glade's 9");
        var again = Object.FindObjectsByType<Tide.Authoring.Tuning>();
        Assert.AreEqual(2, again.Length);
        foreach (var each in again) Assert.AreEqual(3f, each.speed, "each shows the singleton's values");
        LogAssert.NoUnexpectedReceived();
    }

    static Tide.Game.Outdoors Changed(Tide.Game.Outdoors outdoors, bool glade)
    {
        outdoors.glade = glade;
        return outdoors;
    }

    [UnityTest]
    public IEnumerator WithNoneInTheActiveSceneTheFirstComeIsWritten()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        Authored().enabled = false;
        var extra = SceneManager.CreateScene("Extra");
        var first = new GameObject("First");
        SceneManager.MoveGameObjectToScene(first, extra);
        var a = first.AddComponent<Tide.Authoring.Tuning>();
        a.speed = 6f;
        var second = new GameObject("Second");
        SceneManager.MoveGameObjectToScene(second, extra);
        var b = second.AddComponent<Tide.Authoring.Tuning>();
        b.speed = 7f;
        LogAssert.Expect(LogType.Warning, new Regex(@"2 components set the local singleton Tuning, and one is written: First in Extra, the first loaded, as the active scene has none\. Left out: Second in Extra"));
        yield return Until(() => runner.Get<Tide.Game.Tuning>().speed == 6f, 2f);
        Assert.AreEqual(6f, runner.Get<Tide.Game.Tuning>().speed, "the first come");
        Assert.AreEqual(0, runner.Get<Tide.Game.Tuning>().steps.Count, "all of it: a new one's steps are none");
        yield return null;
        Assert.AreEqual(6f, b.speed, "the one left out shows the singleton's values");
    }

    // Writing it again (Write, as an edit does) makes nothing new once it has, its text, list, struct and texture
    // included, measured by Unity's GC.Alloc recorder
    [UnityTest]
    public IEnumerator WritingItMakesNothingNew()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var authored = Authored();
        Assert.IsTrue(authored.Write());
        yield return null;
        var allocations = UnityEngine.Profiling.Recorder.Get("GC.Alloc");
        allocations.FilterToCurrentThread();
        var made = 0;
        for (var frame = -10; frame < 30; frame++)
        {
            allocations.enabled = frame >= 0;
            for (var i = 0; i < 10; i++)
            {
                authored.speed = i;
                authored.Write();
            }
            allocations.enabled = false;
            if (frame >= 0) made += allocations.sampleBlockCount;
            yield return null;
        }
        allocations.CollectFromAllThreads();
        Assert.AreEqual(0, made, "objects made by 300 writes over 30 frames");
        Assert.AreEqual(9f, runner.Get<Tide.Game.Tuning>().speed);
    }
}
