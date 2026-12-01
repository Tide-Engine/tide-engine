using System.Collections;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using NUnit.Framework;
using Tide.Unity;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// Scripts writing local state through the data structs Bounce.tide's types have (com.tide.game's Tide.Game.X): a
// ball's local fields (TideEntity.Set), which the Noted view counts the next frame, a match field left as the match has
// it and said, a local singleton written whole with every kind of value it holds and one of Unity's textures, which the
// Noting view reads; and writes that make nothing new.
public sealed class WriteTests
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

    static TideEntity MyBall()
    {
        foreach (var view in Object.FindObjectsByType<TideEntity>())
        {
            if (view.Showing && view.Mine && view.GetComponent<Tide.Authoring.Ball>() != null) return view;
        }
        return null;
    }

    static IEnumerator Start(System.Action<TideRunner> loaded)
    {
        SceneManager.LoadScene(Bounce);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        loaded(runner);
        yield return Until(() => runner.State == TideSessionState.Connected && runner.Packet.InMatch && MyBall() != null, 10f);
        Assert.IsNotNull(MyBall(), "this machine's ball shows");
    }

    // A ball's local fields from a script: what Get reads at once, and what Tide's views see from the next frame (Noted
    // counts the note's characters and the steps)
    [UnityTest]
    public IEnumerator ALocalFieldWrittenIsSeenByTheViewsTheNextFrame()
    {
        yield return Start(_ => { });
        var ball = MyBall();
        var value = ball.Get<Tide.Game.Ball>();
        Assert.AreEqual(0, value.noted, "nothing noted yet");
        value.note = "hello";
        value.steps = new List<int> { 4, 5, 6 };
        value.best = 7;
        Assert.IsTrue(ball.Set(value), "a ball's local fields, written");
        var written = Time.frameCount;
        var read = ball.Get<Tide.Game.Ball>();
        Assert.AreEqual("hello", read.note, "what Get reads from then on");
        Assert.AreEqual(new List<int> { 4, 5, 6 }, read.steps);
        Assert.AreEqual(7, read.best);
        Assert.AreEqual(0, read.noted, "this frame's views ran before the script wrote");
        yield return Until(() => MyBall().Get<Tide.Game.Ball>().noted == 8, 2f);
        Assert.AreEqual(8, MyBall().Get<Tide.Game.Ball>().noted, "Noted saw the note and the steps");
        Assert.AreEqual(written + 1, Time.frameCount, "in the frame after the write");

        // T? back to none, a list to empty
        value = MyBall().Get<Tide.Game.Ball>();
        value.best = null;
        value.steps.Clear();
        Assert.IsTrue(MyBall().Set(value));
        Assert.IsNull(MyBall().Get<Tide.Game.Ball>().best);
        Assert.AreEqual(0, MyBall().Get<Tide.Game.Ball>().steps.Count);
    }

    // A match field given another value is the match's to change, through a command: Set writes the local fields,
    // leaves that one as the match has it, says so, and returns false
    [UnityTest]
    public IEnumerator AMatchFieldGivenAnotherValueIsLeftAndSaid()
    {
        yield return Start(_ => { });
        var ball = MyBall();
        var value = ball.Get<Tide.Game.Ball>();
        var seat = value.seat;
        value.seat = seat + 40;
        value.note = "kept";
        LogAssert.Expect(LogType.Error, new Regex(@"Ball\.seat is the match's, which a script changes through a command: Set wrote Ball's local fields and left seat as the match has it\. Write a \[Command\]"));
        Assert.IsFalse(ball.Set(value));
        var read = ball.Get<Tide.Game.Ball>();
        Assert.AreEqual(seat, read.seat, "the match's, as it was");
        Assert.AreEqual("kept", read.note, "the local field written");
        // The same value as the match's is no change: no error
        read.note = "again";
        Assert.IsTrue(ball.Set(read));
        // A type with no local fields has nothing to write
        LogAssert.Expect(LogType.Error, new Regex(@"Spinner has no local fields"));
        foreach (var view in Object.FindObjectsByType<TideEntity>())
        {
            if (!view.Showing || !view.Has<Tide.Game.Spinner>()) continue;
            Assert.IsFalse(view.Set(view.Get<Tide.Game.Spinner>()));
            break;
        }
    }

    // A local singleton written whole: every kind of value its fields hold, and one of Unity's textures, which the
    // Noting view reads the size of and draws with as any texture
    [UnityTest]
    public IEnumerator ALocalSingletonIsWrittenWholeWithAUnityTexture()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var ball = MyBall();
        var face = new Texture2D(4, 2);
        var cells = new Tide.Grid2<byte>(10, 10);
        cells[3, 4] = 7;
        cells[9, 9] = 2;
        var notes = new Tide.Game.Notes
        {
            count = 21,
            title = "titled",
            lines = new List<string> { "a", "bé" },
            pins = new List<Tide.Game.Pin> { new Tide.Game.Pin { label = "first", at = 3 } },
            scores = new Dictionary<string, int> { { "x", 1 }, { "yy", 2 } },
            ids = new HashSet<int> { 4, 5 },
            cells = cells,
            at = new float3(1, 2, 3),
            mood = Tide.Game.Mood.Keen,
            ball = new Tide.Entity(ball.Entity.Birth, ball.Entity.Lineage),
            pinned = new Tide.Game.Pin { label = "pinned", at = 8 },
            best = 9,
            face = face,
        };
        Assert.IsTrue(runner.Set(notes));
        var read = runner.Get<Tide.Game.Notes>();
        Assert.AreEqual(21, read.count);
        Assert.AreEqual("titled", read.title);
        Assert.AreEqual(new List<string> { "a", "bé" }, read.lines);
        Assert.AreEqual(1, read.pins.Count);
        Assert.AreEqual("first", read.pins[0].label);
        Assert.AreEqual(3, read.pins[0].at);
        Assert.AreEqual(2, read.scores["yy"]);
        Assert.AreEqual(2, read.scores.Count);
        Assert.IsTrue(read.ids.SetEquals(new[] { 4, 5 }));
        Assert.AreEqual(new int2(10, 10), read.cells.size);
        Assert.AreEqual(7, read.cells[3, 4], "a grid a script made, in chunks of its own");
        Assert.AreEqual(2, read.cells[9, 9]);
        Assert.AreEqual(0, read.cells[1, 1]);
        Assert.AreEqual(new float3(1, 2, 3), read.at);
        Assert.AreEqual(Tide.Game.Mood.Keen, read.mood);
        Assert.AreEqual(ball.Entity.Birth, read.ball.birth);
        Assert.AreEqual("pinned", read.pinned.label);
        Assert.AreEqual(9, read.best);
        Assert.AreSame(face, (Texture)read.face, "the field holds Unity's texture, read back as itself");
        yield return Until(() => runner.Get<Tide.Game.Notes>().copied == 42, 2f);
        read = runner.Get<Tide.Game.Notes>();
        Assert.AreEqual(42, read.copied, "Noting saw the count");
        Assert.AreEqual(new int2(4, 2), read.faceSize, "and Unity's texture, as a Texture of its own");

        // Written again as read: the same, its grid in the game's own chunks now
        read.count = 3;
        Assert.IsTrue(runner.Set(read));
        Assert.AreEqual(7, runner.Get<Tide.Game.Notes>().cells[3, 4]);
        Assert.AreEqual(3, runner.Get<Tide.Game.Notes>().count);
        Assert.AreSame(face, (Texture)runner.Get<Tide.Game.Notes>().face);
        Object.Destroy(face);
    }

    // Writing local state every frame makes nothing new once it has: a ball's local fields with text and a list, and a
    // local singleton with text, lists of text and of structs, a map, a set and a grid, each write followed by reads (so
    // the frame's packet is written again each time), measured by Unity's GC.Alloc recorder as DataTests. Notes isn't
    // read back in the loop: a map's text keys and the text of a list's structs are made anew by each read (a gap of
    // reads, not of writes)
    [UnityTest]
    public IEnumerator WritingMakesNothingNew()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var ball = MyBall();
        var value = ball.Get<Tide.Game.Ball>();
        value.note = "note";
        value.steps = new List<int> { 1, 2 };
        var cells = new Tide.Grid2<byte>(8, 8);
        cells[1, 1] = 1;
        var notes = new Tide.Game.Notes
        {
            title = "title",
            lines = new List<string> { "one" },
            pins = new List<Tide.Game.Pin> { new Tide.Game.Pin { label = "pin" } },
            scores = new Dictionary<string, int> { { "x", 1 } },
            ids = new HashSet<int> { 1 },
            cells = cells,
        };
        // Once, so what's kept is made
        Assert.IsTrue(ball.Set(value));
        Assert.IsTrue(runner.Set(notes));
        ball.Get<Tide.Game.Ball>();
        runner.Get<Tide.Game.Plates>();
        yield return null;

        var allocations = UnityEngine.Profiling.Recorder.Get("GC.Alloc");
        allocations.FilterToCurrentThread();
        var made = 0;
        // The first 30 frames as the rest, unmeasured: what reading the frame's packet again keeps (its events' records,
        // the rows of entities still arriving) has grown to the match's by then
        for (var frame = -30; frame < 30; frame++)
        {
            allocations.enabled = frame >= 0;
            for (var i = 0; i < 10; i++)
            {
                ball.Set(value);
                notes.count = i;
                runner.Set(notes);
                ball.Get<Tide.Game.Ball>();
                runner.Get<Tide.Game.Plates>();
            }
            allocations.enabled = false;
            if (frame >= 0) made += allocations.sampleBlockCount;
            yield return null;
        }
        allocations.CollectFromAllThreads();
        Assert.AreEqual(0, made, "objects made by 600 writes and 600 reads over 30 frames");
        Assert.AreEqual("note", ball.Get<Tide.Game.Ball>().note);
        Assert.AreEqual(9, runner.Get<Tide.Game.Notes>().count);
    }
}
