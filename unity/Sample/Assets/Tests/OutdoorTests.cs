using System.Collections;
using NUnit.Framework;
using Tide.Unity;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.TestTools;

// This machine's local entities of Unity's scenes and prefabs, and of a prefab of Tide's (notes/unity.md, top section):
// Bounce.tide's Outside loads Glade.unity's contents with local Scene.Load, whose Lantern and Wick show through the
// scene's own GameObjects as a match scene's entities do (placed, Get and Set working, going with the scene); loads
// Lamp.prefab, whose Spark's authored Unity texture reaches the local entity's Spark (Sparking reads its size); and
// spawns Torch.tprefab's root, which a view rule naming Torch shows.
public sealed class OutdoorTests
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

    static TideEntity Shown(string name)
    {
        foreach (var view in Object.FindObjectsByType<TideEntity>())
        {
            if (view.Showing && view.name == name) return view;
        }
        return null;
    }

    IEnumerator Start(System.Action<TideRunner> loaded)
    {
        SceneManager.LoadScene(Bounce);
        yield return null;
        var runner = Object.FindAnyObjectByType<TideRunner>();
        loaded(runner);
        yield return Until(() => runner.State == TideSessionState.Connected && runner.Packet.InMatch, 10f);
        Assert.IsTrue(runner.Packet.InMatch, "the match runs");
    }

    static void Outdoors(TideRunner runner, System.Func<Tide.Game.Outdoors, Tide.Game.Outdoors> change)
    {
        Assert.IsTrue(runner.Set(change(runner.Get<Tide.Game.Outdoors>())), "Outdoors written");
    }

    [UnityTest]
    public IEnumerator ALocalLoadOfAScenesContentsShowsThroughItsGameObjects()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        Outdoors(runner, o => { o.glade = true; return o; });
        TideEntity lantern = null;
        yield return Until(() => (lantern = Shown("Lantern")) != null, 10f);
        Assert.IsNotNull(lantern, "Glade.unity's own Lantern shows its local entity");
        Assert.AreEqual("Glade", lantern.gameObject.scene.name, "loaded beside Bounce, for this machine");
        Assert.IsTrue(lantern.Local, "a local entity");
        Assert.IsFalse(lantern.Mine);
        Assert.AreEqual(5f, lantern.Get<Tide.Game.Flame>().size, "as authored");
        Assert.AreEqual(5f, lantern.GetComponent<Tide.Authoring.Flame>().size, "its component, live");
        Assert.AreEqual(new Vector3(2f, 1.5f, -2f), lantern.transform.position, "placed by its Transform");
        var wick = Shown("Wick");
        Assert.IsNotNull(wick, "and its child");
        Assert.IsTrue(wick.Local);
        Assert.AreSame(lantern.transform, wick.transform.parent, "where Unity's scene has it");
        Assert.IsFalse(wick.Has<Tide.Game.Flame>());
        Assert.AreSame(lantern.gameObject, runner.GameObjectOf(lantern.Entity.LocalId));
        // Set writes it, Get reads it at once
        var flame = lantern.Get<Tide.Game.Flame>();
        flame.size = 8f;
        Assert.IsTrue(lantern.Set(flame));
        Assert.AreEqual(8f, lantern.Get<Tide.Game.Flame>().size);
        yield return null;
        Assert.AreEqual(8f, Shown("Lantern").GetComponent<Tide.Authoring.Flame>().size, "its component the next frame");
        // Unloaded: the scene goes with its entities
        var shown = lantern.gameObject;
        Outdoors(runner, o => { o.glade = false; return o; });
        yield return Until(() => shown == null, 5f);
        Assert.IsTrue(shown == null, "the scene's GameObjects went with it");
        Assert.IsFalse(SceneManager.GetSceneByName("Glade").isLoaded, "Glade unloaded");
    }

    [UnityTest]
    public IEnumerator ALocalPrefabsAuthoredTextureReachesItsEntity()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        Outdoors(runner, o => { o.lamp = true; return o; });
        TideEntity lamp = null;
        yield return Until(() => (lamp = System.Array.Find(Object.FindObjectsByType<TideEntity>(), v => v.Showing && v.Local && v.name.StartsWith("Lamp"))) != null, 10f);
        Assert.IsNotNull(lamp, "an instance of Lamp.prefab shows the loaded root");
        var authored = lamp.GetComponent<Tide.Authoring.Spark>();
        Assert.IsNotNull(authored.image, "its Spark's texture, authored in the prefab");
        var size = new int2(authored.image.width, authored.image.height);
        yield return Until(() => lamp.Get<Tide.Game.Spark>().imageSize.Equals(size), 3f);
        Assert.AreEqual(size, lamp.Get<Tide.Game.Spark>().imageSize, "Sparking read the texture's size: it reached the local entity's Spark");
        Assert.AreSame(authored.image, (Texture)lamp.Get<Tide.Game.Spark>().image, "the texture, as itself");
        Assert.AreEqual(6f, lamp.Get<Tide.Game.Spark>().heat, "as authored");
        var shown = lamp.gameObject;
        Outdoors(runner, o => { o.lamp = false; return o; });
        yield return Until(() => shown == null, 5f);
        Assert.IsTrue(shown == null, "let go of with its entity");
    }

    [UnityTest]
    public IEnumerator AViewRuleNamingAPrefabShowsItsLocalEntities()
    {
        TideRunner runner = null;
        yield return Start(r => runner = r);
        template = GameObject.CreatePrimitive(PrimitiveType.Capsule);
        template.name = "Torch look";
        template.transform.position = new Vector3(0f, -100f, 0f);
        runner.views.Add(new TideViewRule { match = "Torch", prefab = template });
        Outdoors(runner, o => { o.torch = true; return o; });
        TideEntity torch = null;
        yield return Until(() => (torch = System.Array.Find(Object.FindObjectsByType<TideEntity>(), v => v.Showing && v.Local && v.Has<Tide.Game.Flame>())) != null, 10f);
        Assert.IsNotNull(torch, "Torch's root shows through the rule's GameObject");
        StringAssert.StartsWith("Torch look (LocalEntity(", torch.name, "made from the rule's prefab");
        Assert.AreEqual(runner.Schema.PrefabIndex("Torch"), (int)torch.Entity.Prefab, "its packet row says its prefab");
        Assert.AreEqual(2f, torch.Get<Tide.Game.Flame>().size);
        Assert.AreEqual(new Vector3(-2f, 3f, 0f), torch.transform.position, "placed by its Transform");
        var shown = torch.gameObject;
        Outdoors(runner, o => { o.torch = false; return o; });
        yield return Until(() => shown == null, 5f);
        Assert.IsTrue(shown == null, "let go of with its entity");
    }
}
