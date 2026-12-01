using System.Collections.Generic;
using System.IO;
using System.Linq;
using NUnit.Framework;
using Tide.Unity;
using UnityEditor;
using UnityEditor.Compilation;
using UnityEngine;
using Application = UnityEngine.Application;
using Directory = System.IO.Directory;
using File = System.IO.File;
using Path = System.IO.Path;

// The C# front end in Unity: the analyzer com.tide.unity ships lowers the game's assembly as Unity compiles it, says
// what can't be lowered as compile errors with their TCS ids, and tide builds the Tide it wrote, writing no C# of the
// types the game's C# declares. The play mode tests run the game.
public sealed class LoweringTests
{
    static string Project => Path.GetDirectoryName(Application.dataPath);
    static string Lowered => Path.Combine(Project, "Library", "Tide", "csharp");

    // Unity's compile of the game's C# (plain Assets, so Assembly-CSharp) wrote its Tide, as tide-cs writes it of the same C# (Tests~ keeps it: run
    // `tide-cs Assets/Game/FirstGame.cs -o Tests~/CSharpSample.Game.tide.expected` again where the game changes)
    [Test]
    public void UnitysCompileWritesTheGamesTide()
    {
        var tide = Path.Combine(Lowered, "Assembly-CSharp.tide");
        Assert.IsTrue(File.Exists(tide), "the analyzer wrote the game's assembly's Tide as Unity compiled it");
        var expected = Path.Combine(Project, "Tests~", "Assembly-CSharp.tide.expected");
        Assert.AreEqual(File.ReadAllText(expected).Replace("\r\n", "\n"), File.ReadAllText(tide),
            "what tide-cs writes of the same C#");
        Assert.IsTrue(File.Exists(tide + ".map"), "with its line map back to the C#");
    }

    // Only an assembly with Tide code in it has Tide. These tests reference Tide.Api, so the analyzer runs for them (as it
    // does for Assembly-CSharp, which references Tide.Api through the game's assembly), and having none they have a
    // .none, which says their compile ran. Tide.Api, which Unity runs it for too, is no game's code.
    [Test]
    public void AssembliesWithoutTideCodeHaveNone()
    {
        var files = Directory.GetFiles(Lowered).Select(Path.GetFileName).ToArray();
        CollectionAssert.AreEqual(new[] { "Assembly-CSharp.tide" }, files.Where(f => f.EndsWith(".tide")).ToArray());
        CollectionAssert.Contains(files, "CSharpSample.EditorTests.none");
        Assert.IsFalse(files.Any(f => f.StartsWith("Tide.")), "Tide's API and the package's and com.tide.game's assemblies are no game's");
        CollectionAssert.IsEmpty(Tide.Editor.TideCSharp.Unlowered(), "every assembly referencing Tide.Api was compiled with the analyzer");
    }

    // A game's Tide gone while its DLL is as it was (Library/Tide deleted, or a compile Unity's build cache answered,
    // which runs no compiler) is one the package compiles again for (TideCSharp)
    [Test]
    public void AnAssemblyWhoseTideIsGoneIsSaid()
    {
        // A copy of the folder without the game's file: the editor's own tide may be watching the real one
        const string folder = "Temp/TideLoweredProbe";
        Directory.CreateDirectory(folder);
        try
        {
            foreach (var file in Directory.GetFiles(Lowered, "*.none"))
                File.Copy(file, Path.Combine(folder, Path.GetFileName(file)), true);
            CollectionAssert.AreEqual(new[] { "Assembly-CSharp" }, Tide.Editor.TideCSharp.Unlowered(folder));
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    // tide built the lowered C# with the project's .tide file (Glow) and the Box3D package: the game's schema has its
    // types. com.tide.game has one data struct of each type the game's C# doesn't declare (Tide.Game.Glow,
    // Tide.Game.Box3D.Body), its fields in Tide.Api's types, and none of the C#'s own (Balls.Body is the project's
    // struct); and Unity's side of every component (Tide.Authoring.Balls.Body as much as Glow's), so both kinds
    // are authored and shown alike
    [Test]
    public void TideBuildsTheLoweredCSharpWithOneStructAType()
    {
        var schemaPath = Path.Combine(Project, "Library", "Tide", "schema.json");
        Assume.That(File.Exists(schemaPath), "tide unity has built the game (unity/CSharpSample's notes say how)");
        var schema = TideSchema.Parse(File.ReadAllText(schemaPath));
        var body = schema.Type(schema.TypeIndex("Balls.Body"));
        Assert.IsNotNull(body, "Body, declared in C#, is the game's component");
        Assert.AreEqual("component", body.kind);
        CollectionAssert.AreEqual(new[] { "position", "velocity", "radius" }, body.fields.Select(f => f.name).ToArray());
        var radius = body.Field("radius");
        var defaults = body.DefaultBytes();
        Assert.IsNotNull(defaults);
        Assert.AreEqual(20f, System.BitConverter.ToSingle(defaults, (int)radius.offset), "[Default(20f)] is Tide's default");
        Assert.GreaterOrEqual(schema.TypeIndex("Balls.Ball"), 0);
        Assert.GreaterOrEqual(schema.TypeIndex("Balls.Controls"), 0);
        Assert.GreaterOrEqual(schema.TypeIndex("Glow"), 0, "the .tide file's");
        Assert.GreaterOrEqual(schema.TypeIndex("Box3D.Body"), 0, "the package's");

        var package = Path.Combine(Project, "Packages", "com.tide.game");
        var data = File.ReadAllText(Path.Combine(package, "TideGameData.cs"));
        StringAssert.Contains("namespace Tide.Game\n{", data);
        StringAssert.Contains("public partial struct Glow : global::Tide.IComponent\n    {\n        [global::Tide.Default(1f)] public float level;\n", data);
        StringAssert.Contains("namespace Tide.Game.Box3D\n{", data);
        StringAssert.Contains("public partial struct Body : global::Tide.IComponent", data);
        StringAssert.Contains("public global::Unity.Mathematics.float3 position;", data);
        StringAssert.DoesNotContain("namespace Tide.Game.Balls", data, "no struct of the game's C#'s types");
        var components = Directory.GetFiles(Path.Combine(package, "Components"), "*.cs", SearchOption.AllDirectories)
            .Select(f => Path.GetRelativePath(Path.Combine(package, "Components"), f).Replace('\\', '/')).ToArray();
        CollectionAssert.IsSubsetOf(new[] { "Balls/Body.cs", "Balls/Ball.cs", "Glow.cs", "Box3D/Body.cs", "Owner.cs" }, components,
            "Unity's components of the C#'s types and of Tide's alike");
        StringAssert.Contains("public sealed partial class Body : global::Tide.Unity.TideComponent",
            File.ReadAllText(Path.Combine(package, "Components", "Balls", "Body.cs")));
        StringAssert.Contains("\"Balls.Body\"", File.ReadAllText(Path.Combine(package, "components.json")), "authored as components");
    }
    // What Unity's compiler says of C# the lowering refuses: an error at its line with its TCS id, as a C# error is,
    // which stops the compile. Run by the Roslyn compiler Unity has, with the analyzer as Unity passes it.
    [Test]
    public void ALoweringErrorIsACompileErrorWithItsId()
    {
        const string folder = "Temp/TideLoweringProbe";
        Directory.CreateDirectory(folder);
        try
        {
            var probe = Path.Combine(folder, "Probe.cs");
            File.WriteAllText(probe, "using Tide;\n\npublic struct Hit : IEvent { }\n\npublic static class Probe\n{\n" +
                                     "    [On]\n    static void Heard(int times) { }\n}\n");
            var said = Compile(probe, folder + "/Probe.dll", null);
            var errors = said.Where(m => m.type == CompilerMessageType.Error).ToArray();
            Assert.AreEqual(1, errors.Length, string.Join("\n", said.Select(m => m.message)));
            StringAssert.Contains("error TCS0013:", errors[0].message, "the lowering's id");
            StringAssert.Contains("`Heard` is an [On] handler with no event", errors[0].message);
            Assert.AreEqual(8, errors[0].line, "at the method, as Unity's Console opens it");
            Assert.IsFalse(File.Exists(folder + "/Probe.dll"), "and nothing is built");
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    // Only Unity's compile, which passes its <assembly>.UnityAdditionalFile.txt naming the project, writes the Tide:
    // an IDE's analysis of the same C# writes nothing
    [Test]
    public void OnlyUnitysCompileWritesTide()
    {
        const string folder = "Temp/TideLoweringProbe";
        var project = Path.GetFullPath(Path.Combine(folder, "Project"));
        Directory.CreateDirectory(project);
        try
        {
            var probe = Path.Combine(folder, "Probe.cs");
            File.WriteAllText(probe, "using Tide;\n\npublic struct Score : IComponent { public int points; }\n\npublic static class Probe\n{\n" +
                                     "    [System]\n    static void Count(ref Score score) => score.points += 1;\n}\n");
            var written = Path.Combine(project, "Library", "Tide", "csharp", "Probe.tide");
            var said = Compile(probe, folder + "/Probe.dll", null);
            Assert.IsFalse(said.Any(m => m.type == CompilerMessageType.Error), string.Join("\n", said.Select(m => m.message)));
            Assert.IsFalse(File.Exists(written), "an IDE's compile, with no file of Unity's, writes nothing");

            var unity = Path.Combine(folder, "Probe.UnityAdditionalFile.txt");
            File.WriteAllText(unity, project);
            said = Compile(probe, folder + "/Probe.dll", unity);
            Assert.IsFalse(said.Any(m => m.type == CompilerMessageType.Error), string.Join("\n", said.Select(m => m.message)));
            Assert.AreEqual("component Score\n{\n    int points;\n}\n\nsystem Count(mut Score score)\n{\n    score.points += 1;\n}\n",
                File.ReadAllText(written), "Unity's compile writes the assembly's Tide where tide unity reads it");
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    // The package's and com.tide.game's assemblies are skipped by their names alone: a game's own assembly may be named
    // Tide.Anything, and is lowered as any
    [Test]
    public void AGamesAssemblyNamedTideIsLowered()
    {
        const string folder = "Temp/TideLoweringProbe";
        var project = Path.GetFullPath(Path.Combine(folder, "Project"));
        Directory.CreateDirectory(project);
        try
        {
            var probe = Path.Combine(folder, "Probe.cs");
            File.WriteAllText(probe, "using Tide;\n\npublic struct Score : IComponent { public int points; }\n");
            foreach (var name in new[] { "Tide.Shooter", "Tide.Game" })
            {
                var unity = Path.Combine(folder, name + ".UnityAdditionalFile.txt");
                File.WriteAllText(unity, project);
                var said = Compile(probe, $"{folder}/{name}.dll", unity);
                Assert.IsFalse(said.Any(m => m.type == CompilerMessageType.Error), string.Join("\n", said.Select(m => m.message)));
            }
            var lowered = Path.Combine(project, "Library", "Tide", "csharp");
            Assert.AreEqual("component Score\n{\n    int points;\n}\n", File.ReadAllText(Path.Combine(lowered, "Tide.Shooter.tide")),
                "a game's assembly named Tide.Shooter has its Tide");
            Assert.IsFalse(File.Exists(Path.Combine(lowered, "Tide.Game.tide")) || File.Exists(Path.Combine(lowered, "Tide.Game.none")),
                "com.tide.game's, by its name, is no game's");
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    // `source` compiled apart from the project, by the Roslyn compiler Unity has, against Tide.Api and UnityEngine,
    // with the analyzer com.tide.unity ships, as Unity's compile of an assembly referencing Tide.Api has it
    static CompilerMessage[] Compile(string source, string assembly, string unityFile)
    {
        var contents = EditorApplication.applicationContentsPath;
        var sdk = Path.Combine(contents, "DotNetSdk");
        var dotnet = Path.Combine(sdk, Application.platform == RuntimePlatform.WindowsEditor ? "dotnet.exe" : "dotnet");
        var csc = Directory.GetFiles(Path.Combine(sdk, "sdk"), "csc.dll", SearchOption.AllDirectories)
            .First(p => p.Replace('\\', '/').Contains("/Roslyn/bincore/"));
        var package = UnityEditor.PackageManager.PackageInfo.FindForAssembly(typeof(TideRunner).Assembly).resolvedPath;
        var analyzer = Path.Combine(package, "Runtime", "Api", "Analyzer", "Tide.CSharp.Analyzer.dll");
        Assert.IsTrue(File.Exists(analyzer), "the package ships its analyzer");
        var references = new[]
        {
            Path.Combine(contents, "NetStandard", "ref", "2.1.0", "netstandard.dll"),
            typeof(MonoBehaviour).Assembly.GetLoadedAssemblyPath(),
            typeof(Tide.IComponent).Assembly.GetLoadedAssemblyPath(),
        };
        var response = assembly + ".rsp";
        var lines = new List<string> { $"/nologo /noconfig /nostdlib /target:library /langversion:9.0 /out:\"{assembly}\" /analyzer:\"{analyzer}\"" };
        lines.AddRange(references.Select(r => $"/reference:\"{r}\""));
        if (unityFile != null) lines.Add($"/additionalfile:\"{unityFile}\"");
        lines.Add($"\"{source}\"");
        File.WriteAllLines(response, lines);
        if (File.Exists(assembly)) File.Delete(assembly);
        var start = new System.Diagnostics.ProcessStartInfo(dotnet, $"exec \"{csc}\" \"@{response}\"")
        {
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true,
        };
        string output;
        using (var process = System.Diagnostics.Process.Start(start))
        {
            output = process.StandardOutput.ReadToEnd() + process.StandardError.ReadToEnd();
            process.WaitForExit();
        }
        var located = new System.Text.RegularExpressions.Regex(@"^(?<file>.+?)\((?<line>\d+),(?<column>\d+)\): (?<kind>error|warning) ");
        var messages = new List<CompilerMessage>();
        foreach (var text in output.Split('\n'))
        {
            var match = located.Match(text.Trim());
            if (!match.Success) continue;
            messages.Add(new CompilerMessage
            {
                message = text.Trim(),
                file = match.Groups["file"].Value,
                line = int.Parse(match.Groups["line"].Value),
                column = int.Parse(match.Groups["column"].Value),
                type = match.Groups["kind"].Value == "error" ? CompilerMessageType.Error : CompilerMessageType.Warning,
            });
        }
        return messages.ToArray();
    }
}
