using System.Collections;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using NUnit.Framework;
using Tide.Unity;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// This machine's local entities through view rules, as the match's entities show (notes/unity.md, Local entities get
// GameObjects): Bounce.tide's Lighting lights a Spark as this machine starts, and a rule naming Spark shows it through
// a GameObject of its own, placed by its Transform, with the runner's Tide.Authoring.Spark on it; Get reads it, Set
// writes it whole (Sparking sees it the next frame, a Unity texture's size too), the Sparks singleton's LocalEntity finds
// its GameObject, a command to it is refused (its handle a TideLocalEntityId, which no lookup or command takes for a
// match entity's), putting it out lets its GameObject go, and writes and reads make nothing new.
public sealed class LocalTests
{
    const string Bounce = "Assets/Sample/Bounce.unity";
    GameObject template;

    [UnityTearDown]
    public IEnumerator EndTheMatch()
    {
        if (TideRunner.Current != null) Object.Destroy(TideRunner.Current.gameObject);
        if (template != null) Object.Destroy(template);
        yield return null;
    }

    static IEnumerator Until(System.Func<bool> done, float seconds)
    {
        var until = Time.realtimeSinceStartup + seconds;
        while (!done() && Time.realtimeSinceStartup < until) yield return null;
    }

    static TideEntity Spark()
    {
        foreach (var view in Object.FindObjectsByType<TideEntity>())
        {
            if (view.Showing && view.Local && view.Has<Tide.Game.Spark>()) return view;
        }
        return null;
    }

    // The Sample's scene, with a rule showing Spark through a sphere of the test's (any GameObject is a rule's prefab)
    IEnumerator Start(System.Action<TideRunner> loaded)
    {
        SceneManager.LoadScene(Bounce);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        template = GameObject.CreatePrimitive(PrimitiveType.Sphere);
        template.name = "Spark look";
        template.transform.position = new Vector3(0f, -100f, 0f);
        runner.views.Add(new TideViewRule { match = "Spark", prefab = template });
        loaded(runner);
        yield return Until(() => runner.State == TideSessionState.Connected && runner.Packet.InMatch && Spark() != null, 10f);
        Assert.IsNotNull(Spark(), "the spark shows through the rule's GameObject");
    }

    [UnityTest]
    public IEnumerator ALocalEntityGetsAGameObjectThroughARule()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var spark = Spark();
        Assert.IsTrue(spark.Local, "a local entity");
        Assert.IsFalse(spark.Mine, "no player owns one");
        Assert.AreNotSame(template, spark.gameObject);
        StringAssert.StartsWith("Spark look (", spark.name, "made from the rule's prefab");
        var value = spark.Get<Tide.Game.Spark>();
        Assert.AreEqual(2f, value.heat);
        Assert.AreEqual("spark", value.label);
        Assert.AreEqual(new List<int> { 1, 2 }, value.beats);
        Assert.AreEqual(7, value.copied, "Sparking ran: the label's 5 characters and 2 beats");
        Assert.AreEqual(3f, spark.transform.position.y, 1e-4f, "placed by its Transform, as a match entity is");
        // Its component on the GameObject, as the runner gives every shown entity the components it reads
        var live = spark.GetComponent<Tide.Authoring.Spark>();
        Assert.IsNotNull(live, "the rule's component, on its GameObject");
        Assert.AreEqual(2f, live.heat);
        // The LocalEntity a local singleton holds finds it
        var sparks = runner.Get<Tide.Game.Sparks>();
        Assert.AreSame(spark.gameObject, runner.GameObjectOf(sparks.first), "runner.GameObjectOf(LocalEntity)");
        Assert.AreEqual(sparks.first, spark.AsLocalEntity());
        Assert.AreEqual(default(Tide.Entity), spark.AsEntity(), "no Entity of the match's");
        Assert.AreEqual(default(TideEntityId), runner.EntityOf(spark.gameObject), "nor a command's entity");
    }

    [UnityTest]
    public IEnumerator SetWritesItWholeAndTheViewsSeeItTheNextFrame()
    {
        yield return Start(_ => { });
        var spark = Spark();
        var face = new Texture2D(4, 2);
        var value = spark.Get<Tide.Game.Spark>();
        value.heat = 5f;
        value.label = "lit";
        value.beats = new List<int> { 7 };
        value.image = face;
        Assert.IsTrue(spark.Set(value), "all of a local entity's component is this machine's");
        var written = Time.frameCount;
        var read = spark.Get<Tide.Game.Spark>();
        Assert.AreEqual(5f, read.heat, "what Get reads from then on");
        Assert.AreEqual("lit", read.label);
        Assert.AreEqual(new List<int> { 7 }, read.beats);
        Assert.AreSame(face, (Texture)read.image, "the texture, as itself");
        Assert.AreEqual(7, read.copied, "this frame's views ran before the script wrote");
        yield return Until(() => Spark().Get<Tide.Game.Spark>().copied == 4, 2f);
        Assert.AreEqual(4, Spark().Get<Tide.Game.Spark>().copied, "Sparking saw the label and the beat");
        Assert.AreEqual(written + 1, Time.frameCount, "in the frame after the write");
        Assert.AreEqual(new int2(4, 2), Spark().Get<Tide.Game.Spark>().imageSize, "...and the texture's size");
        Assert.AreEqual(5f, Spark().GetComponent<Tide.Authoring.Spark>().heat, "its component on the GameObject");
        Object.Destroy(face);
    }

    [UnityTest]
    public IEnumerator ACommandToItIsRefused()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        LogAssert.Expect(LogType.Error, new Regex(@"shows a local entity, which is this machine's and not the match's, so the command ShowBonus wasn't sent"));
        Assert.IsFalse(runner.Send(new Tide.Authoring.ShowBonus { on = false }, Spark().gameObject));
        Assert.IsFalse(runner.Send(new Tide.Authoring.ShowBonus { on = false }, Spark().gameObject), "again, said once");
        LogAssert.NoUnexpectedReceived();
    }

    // Its handle says it's the local world's (TideLocalEntityId), so nothing takes it for a match entity's: a lookup by
    // the same two words as a match entity's finds none, a match entity's has no local handle, and a command sent to it by
    // name, or called on its AsEntity() (none) from C#, is refused and said once
    [UnityTest]
    public IEnumerator ItsHandleIsTheLocalWorldsAndNoCommandTakesIt()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        TideEntity ball = null;
        yield return Until(() => (ball = System.Array.Find(Object.FindObjectsByType<TideEntity>(), v => v.Showing && !v.Local && v.Has<Tide.Game.Ball>())) != null, 10f);
        Assert.IsNotNull(ball, "a ball of the match's");
        var spark = Spark();
        var local = spark.Entity.LocalId;
        Assert.IsFalse(local.IsNull);
        Assert.IsTrue(spark.Entity.Id.IsNull, "no match entity's handle");
        Assert.AreEqual(local, runner.LocalEntityOf(spark.gameObject));
        Assert.AreSame(spark.gameObject, runner.GameObjectOf(local));
        Assert.IsNull(runner.GameObjectOf(new TideEntityId { birth = local.birth, lineage = local.lineage }), "the same words as a match entity's: none");
        Assert.IsTrue(ball.Entity.LocalId.IsNull, "a match entity has no local handle");
        Assert.IsTrue(runner.LocalEntityOf(ball.gameObject).IsNull);
        Assert.IsNull(runner.GameObjectOf(new TideLocalEntityId { birth = ball.Entity.Birth, lineage = ball.Entity.Lineage }));
        Assert.AreSame(ball.gameObject, runner.GameObjectOf(ball.Entity.Id));
        LogAssert.Expect(LogType.Error, new Regex(@"`Paint` was sent to a local entity \(LocalEntity\(.*\)\), which is this machine's and not the match's, so it wasn't sent"));
        Assert.IsFalse(runner.SendCommand("Paint", local, new object[] { Color.red }));
        Assert.IsFalse(runner.SendCommand("Paint", local, new object[] { Color.red }), "again, said once");
        // Game C#'s way: its AsEntity() is none, and a command called on none is refused rather than sent to the match
        Assert.AreEqual(default(Tide.Entity), spark.AsEntity());
        LogAssert.Expect(LogType.Error, new Regex(@"`Paint` was called on no entity, so it wasn't sent"));
        Tide.Commands.Submit("Paint", spark.AsEntity(), new object[] { Color.red });
        Tide.Commands.Submit("Paint", spark.AsEntity(), new object[] { Color.red });
        LogAssert.NoUnexpectedReceived();
    }

    [UnityTest]
    public IEnumerator PuttingItOutLetsItsGameObjectGo()
    {
        yield return Start(_ => { });
        var spark = Spark();
        var shown = spark.gameObject;
        var value = spark.Get<Tide.Game.Spark>();
        value.done = true;
        Assert.IsTrue(spark.Set(value));
        yield return Until(() => shown == null, 2f);
        Assert.IsTrue(shown == null, "destroyed with its entity, as a match entity's GameObject is");
        Assert.IsNull(Spark());
        Assert.IsNull(TideRunner.Current.GameObjectOf(TideRunner.Current.Get<Tide.Game.Sparks>().first), "its LocalEntity finds none");
    }

    // A local entity's writes and reads make nothing new once they have, as a match entity's: its text and list, with
    // a read after each write (so the frame's packet is written again each time), measured by Unity's GC.Alloc recorder
    [UnityTest]
    public IEnumerator WritingItMakesNothingNew()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        var spark = Spark();
        var beats = new List<int> { 1, 2, 3 };
        var value = spark.Get<Tide.Game.Spark>();
        value.label = "label";
        value.beats = beats;
        Assert.IsTrue(spark.Set(value));
        spark.Get<Tide.Game.Spark>();
        runner.Get<Tide.Game.Sparks>();
        runner.GameObjectOf(runner.Get<Tide.Game.Sparks>().first);
        yield return null;
        var allocations = UnityEngine.Profiling.Recorder.Get("GC.Alloc");
        allocations.FilterToCurrentThread();
        var made = 0;
        for (var frame = -30; frame < 30; frame++)
        {
            allocations.enabled = frame >= 0;
            for (var i = 0; i < 10; i++)
            {
                value = spark.Get<Tide.Game.Spark>();
                value.heat = i;
                value.label = "label";
                value.beats = beats;
                spark.Set(value);
                spark.Get<Tide.Game.Spark>();
                runner.GameObjectOf(runner.Get<Tide.Game.Sparks>().first);
            }
            allocations.enabled = false;
            if (frame >= 0) made += allocations.sampleBlockCount;
            yield return null;
        }
        allocations.CollectFromAllThreads();
        Assert.AreEqual(0, made, "objects made by 300 writes and 600 reads over 30 frames");
        Assert.AreEqual(9f, spark.Get<Tide.Game.Spark>().heat);
    }
}
