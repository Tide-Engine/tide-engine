using System.Collections;
using System.Collections.Generic;
using NUnit.Framework;
using Tide.Unity;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// The data structs (com.tide.game's Tide.Game.X, which game C# and scripts share) as scripts read them: a grid's
// cells, local fields, a wholly local singleton, Unity's own objects a local field holds, an event's tick, verified
// and target beside its value, and reads that make nothing new.
public sealed class DataTests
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

    static TideEntity APillar()
    {
        foreach (var view in Object.FindObjectsByType<TideEntity>())
        {
            if (view.Showing && view.GetComponent<Tide.Authoring.Spinner>() != null) return view;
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

    // A singleton's grid: its size and cells as the match has them, read into Tide.Api's Grid2, and its places in a
    // foreach; the same cells' arrays a frame later
    [UnityTest]
    public IEnumerator AGridIsReadThroughItsDataStruct()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        Assert.AreEqual(0, runner.Get<Tide.Game.Extras>().board.size.x, "nothing said: no grid yet");
        Assert.IsTrue(runner.Send(new Tide.Authoring.Say { text = "one" }));
        yield return Until(() => runner.Get<Tide.Game.Extras>().board.size.x == 8, 5f);
        var extras = runner.Get<Tide.Game.Extras>();
        Assert.AreEqual(new Unity.Mathematics.int2(8, 8), extras.board.size);
        Assert.AreEqual(1, extras.board[3, 4], "the cell Say counts");
        Assert.AreEqual(1, extras.board[new Unity.Mathematics.int2(3, 4)]);
        Assert.AreEqual(0, extras.board[0, 0], "one nothing set");
        Assert.AreEqual(0, extras.board[9, 4], "and one past its size");
        var places = new List<Unity.Mathematics.int2>();
        foreach (var at in extras.board) places.Add(at);
        Assert.AreEqual(64, places.Count, "every cell of a grid with a size, rows from the first");
        Assert.AreEqual(new Unity.Mathematics.int2(1, 0), places[1]);
        Assert.AreEqual(new Unity.Mathematics.int2(0, 1), places[8]);
        Assert.AreEqual("one", extras.said);
        Assert.IsTrue(runner.Send(new Tide.Authoring.Say { text = "two" }));
        yield return Until(() => runner.Get<Tide.Game.Extras>().board[3, 4] == 2, 5f);
        Assert.AreEqual(2, runner.Get<Tide.Game.Extras>().board[3, 4], "this frame's cells");
        // A grid a script makes holds its cells too, as Tide's: none past a sized axis
        var made = new Tide.Grid2<int>(4, 2);
        made[1, 1] = 7;
        made[5, 1] = 9;
        Assert.AreEqual(new Unity.Mathematics.int2(4, 2), made.size);
        Assert.AreEqual(7, made[1, 1]);
        Assert.AreEqual(0, made[5, 1]);
        made.Clear();
        Assert.AreEqual(0, made[1, 1]);
    }

    // A component's local fields read from its local part (as its Authoring component's are), Unity's own objects a
    // local field holds read back as themselves, and a wholly local singleton read as any singleton
    [UnityTest]
    public IEnumerator LocalFieldsAndLocalSingletonsAreRead()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var ball = MyBall();
        var authored = ball.GetComponent<Tide.Authoring.Ball>();
        yield return Until(() => authored.heard > 0, 10f);
        Assert.Greater(authored.heard, 0, "the ball bounced, which its local handler counted");
        var value = ball.Get<Tide.Game.Ball>();
        Assert.AreEqual(authored.heard, value.heard, "a local field, as the match's local part has it");
        Assert.AreEqual(authored.seat, value.seat, "beside the match's fields");
        Assert.IsNotNull(authored.badge, "the prefab's mesh");
        Assert.AreSame(authored.badge, value.badge, "Unity's own objects, read back as themselves");
        Assert.AreSame(authored.badgeLook, value.badgeLook);
        Assert.AreSame(authored.chime, value.chime);

        // Plates: this machine's alone, made by the Floor view's first frame
        var plates = runner.Get<Tide.Game.Plates>();
        Assert.AreEqual(8, plates.corners.Count, "two plates' corners");
        Assert.AreEqual(12, plates.faces.Count);
        Assert.AreEqual(1f, plates.corners[1].uv.y);
        Assert.IsTrue(runner.Get<Tide.Game.Badge>().made, "another local singleton, holding a render target");
        Assert.IsTrue(runner.Get<Tide.Game.Depths>().made);
    }

    // An event heard as its data struct gets what a TideEvent of the package has: its tick, whether it's verified, and
    // the entity it was sent to
    [UnityTest]
    public IEnumerator AStructsHandlerHearsTheEventsTickAndTarget()
    {
        TideRunner runner = null;
        var heard = new List<(Tide.Game.Bounced value, TideEventInfo heard)>();
        var verified = new List<TideEventInfo>();
        var classes = new List<Tide.Authoring.Bounced>();
        System.Action<Tide.Game.Bounced, TideEventInfo> hear = (b, h) => heard.Add((b, h));
        System.Action<Tide.Game.Bounced, TideEventInfo> confirm = (b, h) => verified.Add(h);
        System.Action<Tide.Authoring.Bounced> hearClass = e => classes.Add(e);
        yield return Start(r =>
        {
            runner = r;
            r.On(hear);
            r.OnVerified(confirm);
            r.On(hearClass);
        });
        yield return Until(() => heard.Count > 0 && verified.Count > 0, 10f);
        Assert.Greater(heard.Count, 0, "the ball bounced");
        var ball = MyBall();
        var first = heard[0];
        Assert.Greater(first.value.speed, 2f);
        Assert.Greater(first.heard.Tick, 0u);
        Assert.IsFalse(first.heard.Verified, "as predicted");
        Assert.AreSame(ball.gameObject, first.heard.Target, "sent to the ball");
        Assert.AreEqual(ball.Entity.Birth, first.heard.TargetEntity.birth);
        Assert.IsTrue(verified[0].Verified);
        Assert.AreSame(ball.gameObject, verified[0].Target);
        // The class's handler is told the same
        Assert.AreEqual(classes[0].Tick, first.heard.Tick);
        Assert.AreSame(classes[0].Target, first.heard.Target);

        runner.Off(hear);
        runner.OffVerified(confirm);
        runner.Off(hearClass);

        // An entity's handler hears those sent to it, with the same: a ball tossed in falls and bounces
        Assert.IsTrue(runner.Send(new Tide.Authoring.Toss { on = true }));
        GameObject tossed = null;
        yield return Until(() =>
        {
            var e = runner.Get<Tide.Game.Extras>().tossed;
            tossed = e != default ? runner.GameObjectOf(new TideEntityId { birth = e.birth, lineage = e.lineage }) : null;
            return tossed != null;
        }, 5f);
        Assert.IsNotNull(tossed, "the tossed ball shows");
        var view = tossed.GetComponent<TideEntity>();
        var its = new List<(Tide.Game.Bounced value, TideEventInfo heard)>();
        System.Action<Tide.Game.Bounced, TideEventInfo> itsHeard = (b, h) => its.Add((b, h));
        view.On(itsHeard);
        yield return Until(() => its.Count > 0, 10f);
        view.Off(itsHeard);
        Assert.Greater(its.Count, 0, "it bounced");
        Assert.AreSame(tossed, its[0].heard.Target);
        Assert.AreEqual(view.Entity.Birth, its[0].heard.TargetEntity.birth);
        Assert.Greater(its[0].value.speed, 2f);
    }

    // Reading a data struct holding a list, a set, a map, a grid or text every frame makes nothing new: an entity's
    // Get<T> and the runner's Get<T> fill what they read last (measured by Unity's GC.Alloc recorder)
    [UnityTest]
    public IEnumerator ReadingDataStructsMakesNothingNew()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        Assert.IsTrue(runner.Send(new Tide.Authoring.Say { text = "héllo" }));
        yield return Until(() => runner.Get<Tide.Game.Extras>().lines?.Count == 1, 5f);
        var pillar = APillar();
        Assert.IsNotNull(pillar);
        var ball = MyBall();
        // Read once, so what's kept is made
        var spinner = pillar.Get<Tide.Game.Spinner>();
        Assert.AreEqual(new List<float> { 0.5f, 1f, 2f }, spinner.steps, "a list each pillar holds");
        var extras = runner.Get<Tide.Game.Extras>();
        ball.Get<Tide.Game.Ball>();
        runner.Get<Tide.Game.Plates>();
        yield return null;

        var allocations = UnityEngine.Profiling.Recorder.Get("GC.Alloc");
        allocations.FilterToCurrentThread();
        var made = 0;
        for (var frame = 0; frame < 30; frame++)
        {
            allocations.enabled = true;
            for (var i = 0; i < 10; i++)
            {
                pillar.Get<Tide.Game.Spinner>();
                pillar.TryGet<Tide.Game.Spinner>(out _);
                pillar.Has<Tide.Game.Spinner>();
                runner.Get<Tide.Game.Extras>();
                runner.Get<Tide.Game.Plates>();
                ball.Get<Tide.Game.Ball>();
            }
            allocations.enabled = false;
            made += allocations.sampleBlockCount;
            yield return null;
        }
        allocations.CollectFromAllThreads();
        Assert.AreEqual(0, made, "objects made by 1,800 reads over 30 frames");
        Assert.AreSame(spinner.steps, pillar.Get<Tide.Game.Spinner>().steps, "the list the last read filled");
        var again = runner.Get<Tide.Game.Extras>();
        Assert.AreSame(extras.lines, again.lines);
        Assert.AreSame(extras.speakers, again.speakers);
        Assert.AreSame(extras.said, again.said, "text that didn't change is the string it was");
        Assert.AreEqual("héllo", again.lines[0]);
    }
}
