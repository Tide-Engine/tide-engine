using System;
using System.IO;
using NUnit.Framework;
using Tide.Editor;
using Tide.Sample.Defaults;
using Tide.Sample.Defaults.Modern;

// The defaults weaver (com.tide.unity's Unity.Tide.CodeGen) in the Mono editor: DefaultsCheck's cases, the C# 12 ones,
// and values made in an assembly that doesn't reference Tide.Api itself (this one); and Project Settings > Tide's
// newer C# writing and taking back its csc.rsp lines. notes/csharp-front-end.md, The defaults weaver.
public class DefaultsTests
{
    [Test]
    public void PlainCSharpGivesTidesDefaults()
    {
        var failed = DefaultsCheck.Run();
        Assert.IsEmpty(failed, string.Join("\n", failed));
    }

    [Test]
    public void CSharp12sConstructorsGiveTheSame()
    {
        var failed = ModernCheck.Run();
        Assert.IsEmpty(failed, string.Join("\n", failed));
    }

    static T Make<T>() where T : struct => new T();

    [Test]
    public void AnAssemblyThatReachesTideThroughAnotherIsWoven()
    {
        Assert.AreEqual(20f, new Body().radius);
        Assert.AreEqual(5f, default(Outer).body.inner.hp);
        Assert.AreEqual(9, default(Secretive).Secret);
        Assert.AreEqual(3, Make<Body>().lives);
        Assert.AreEqual(3, default(Ship).lives);
    }

    string folder;

    [SetUp]
    public void MakeFolders()
    {
        folder = Path.Combine(Path.GetTempPath(), "tide-newer-csharp-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(Path.Combine(folder, "Game"));
        Directory.CreateDirectory(Path.Combine(folder, "Tools"));
        Directory.CreateDirectory(Path.Combine(folder, "Pinned"));
    }

    [TearDown]
    public void Clean()
    {
        Directory.Delete(folder, true);
    }

    [Test]
    public void NewerCSharpGoesInAssetsAndBesideTheGamesAssemblies()
    {
        var project = TideSettings.ProjectFolder;
        var folders = TideNewerCSharp.Folders();
        string Folder(string path) => Path.GetFullPath(Path.Combine(project, path));
        Assert.AreEqual(Folder("Assets"), folders[0]);
        CollectionAssert.Contains(folders, Folder("Assets/Tests/Defaults"));
        CollectionAssert.Contains(folders, Folder("Assets/Tests/Defaults/Modern"));
        // The play mode tests reference Tide.Api (DataTests reads data structs' grids and vectors), so they're taken as
        // the game's as much as any assembly that does
        CollectionAssert.Contains(folders, Folder("Assets/Tests"));
        CollectionAssert.DoesNotContain(folders, Folder("Assets/Tests/Editor"), "an assembly that doesn't reference Tide.Api isn't the game's");
        Assert.AreEqual(4, folders.Count, string.Join("\n", folders));
    }

    [Test]
    public void NewerCSharpIsAddedBesideWhatsThereAndTakenBack()
    {
        var game = Path.Combine(folder, "Game");
        var tools = Path.Combine(folder, "Tools");
        var pinned = Path.Combine(folder, "Pinned");
        File.WriteAllText(Path.Combine(tools, "csc.rsp"), "-nowarn:0169");
        File.WriteAllText(Path.Combine(pinned, "csc.rsp"), "-langversion:latest\n");
        File.WriteAllText(Path.Combine(game, "csc.rsp.meta"), "fileFormatVersion: 2\n");

        var left = TideNewerCSharp.Add(new[] { game, tools, pinned });
        CollectionAssert.AreEqual(new[] { pinned }, left, "a csc.rsp saying its own version is left alone");
        CollectionAssert.AreEqual(new[] { TideNewerCSharp.Mark, TideNewerCSharp.Line }, File.ReadAllLines(Path.Combine(game, "csc.rsp")));
        CollectionAssert.AreEqual(new[] { "-nowarn:0169", TideNewerCSharp.Mark, TideNewerCSharp.Line }, File.ReadAllLines(Path.Combine(tools, "csc.rsp")));
        CollectionAssert.AreEqual(new[] { "-langversion:latest" }, File.ReadAllLines(Path.Combine(pinned, "csc.rsp")));
        Assert.IsTrue(TideNewerCSharp.Has(game) && TideNewerCSharp.Has(tools) && !TideNewerCSharp.Has(pinned));
        Assert.IsEmpty(TideNewerCSharp.Add(new[] { game, tools }), "added once");
        Assert.AreEqual(2, File.ReadAllLines(Path.Combine(game, "csc.rsp")).Length);

        TideNewerCSharp.Remove(folder);
        Assert.IsFalse(File.Exists(Path.Combine(game, "csc.rsp")), "a file of its lines alone goes");
        Assert.IsFalse(File.Exists(Path.Combine(game, "csc.rsp.meta")), "with its meta");
        CollectionAssert.AreEqual(new[] { "-nowarn:0169" }, File.ReadAllLines(Path.Combine(tools, "csc.rsp")));
        CollectionAssert.AreEqual(new[] { "-langversion:latest" }, File.ReadAllLines(Path.Combine(pinned, "csc.rsp")));
    }
}
