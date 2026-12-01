// tide-cs: lowers a game's C# to Tide.
//   tide-cs <file.cs or folder>... [-o <out.tide>] [--expect <expected.tide>] [--tide <file.tide or folder> --tidec <tidec>]
// The C# compiles as Unity compiles it (C# 9) against Tide's API (and stand-ins for UnityEngine and Unity.Mathematics).
// C#'s own errors come first; then the lowering's. With --expect, the Tide written is compared with a file and the
// difference shown. With --tide, what Tide files declare (a package's folder, a .tide file) is C# the game's C# sees,
// as Unity's com.tide.game has it (`tidec --csharp-data`), and tidec compiles them with the lowered file.

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Tide.CSharp;

static class Program
{
    static int Main(string[] args)
    {
        // tide-cs --tests <folder> [--tidec <tidec>]: each folder in it is a test. One with a `<name>.tide.expected`
        // lowers to exactly that (and compiles with tidec, when given); any other expects the errors its
        // `// expect: <ID>` comments name.
        if (args.Length >= 2 && args[0] == "--fixes")
            return FixesTest.Run(args[1], References());
        if (args.Length >= 2 && args[0] == "--tests")
        {
            string compiler = args.Length >= 4 && args[2] == "--tidec" ? args[3] : null;
            int failed = 0, run = 0;
            // `examples` holds a test per docs example; `pending` holds C# waiting on gaps, which isn't run.
            var dirs = Directory.GetDirectories(args[1]).OrderBy(d => d, StringComparer.Ordinal)
                .Where(d => Path.GetFileName(d) != "pending")
                .SelectMany(d => Path.GetFileName(d) == "examples" ? Directory.GetDirectories(d).OrderBy(e => e, StringComparer.Ordinal).ToArray() : new[] { d });
            foreach (var dir in dirs)
            {
                // examples/ and pending/ hold tests of their own, run apart (pending/'s are known gaps).
                if (Path.GetFileName(dir) == "examples" || Path.GetFileName(dir) == "pending")
                    continue;
                if (Path.GetFileName(dir) == "fixes")
                {
                    run++;
                    var said = Console.Out;
                    Console.SetOut(TextWriter.Null);
                    int fixes = FixesTest.Run(dir, References());
                    Console.SetOut(said);
                    Console.WriteLine((fixes == 0 ? "ok     " : "FAILED ") + "fixes");
                    if (fixes != 0)
                        failed++;
                    continue;
                }
                var expected = Directory.GetFiles(dir, "*.tide.expected").FirstOrDefault();
                var testArgs = new List<string> { dir };
                if (expected != null)
                {
                    testArgs.AddRange(new[] { "--expect", expected });
                    if (compiler != null)
                        testArgs.AddRange(new[] { "--tidec", compiler });
                    // root.txt: where the test's assets are, as a path from its folder
                    var rootFile = Path.Combine(dir, "root.txt");
                    if (File.Exists(rootFile))
                        testArgs.AddRange(new[] { "--root", Path.Combine(dir, File.ReadAllText(rootFile).Trim()) });
                }
                // tide.txt: the Tide files its C# uses (a package's folder a line), as paths from its folder
                var tideFile = Path.Combine(dir, "tide.txt");
                if (File.Exists(tideFile))
                {
                    if (compiler == null)
                    {
                        Console.WriteLine("FAILED " + Path.GetFileName(dir) + " (its tide.txt needs --tidec)");
                        failed++;
                        run++;
                        continue;
                    }
                    foreach (var line in File.ReadAllLines(tideFile).Select(l => l.Trim()).Where(l => l.Length > 0))
                        testArgs.AddRange(new[] { "--tide", Path.Combine(dir, line) });
                    if (expected == null)
                        testArgs.AddRange(new[] { "--tidec", compiler });
                }
                else
                {
                    testArgs.Add("--expect-errors");
                }
                var saved = Console.Out;
                Console.SetOut(TextWriter.Null);
                int code = Main(testArgs.ToArray());
                Console.SetOut(saved);
                run++;
                Console.WriteLine((code == 0 ? "ok     " : "FAILED ") + Path.GetFileName(dir));
                if (code != 0)
                    failed++;
            }
            Console.WriteLine($"{run - failed} of {run} passed");
            return failed == 0 ? 0 : 1;
        }

        var sources = new List<string>();
        var tideSources = new List<string>();
        string output = null, expect = null, tidec = null, assetRoot = null;
        bool expectErrors = false, update = false;
        for (int i = 0; i < args.Length; i++)
        {
            if (args[i] == "-o" && i + 1 < args.Length)
                output = args[++i];
            else if (args[i] == "--expect" && i + 1 < args.Length)
                expect = args[++i];
            else if (args[i] == "--expect-errors")
                expectErrors = true;
            else if (args[i] == "--update")
                update = true;
            else if (args[i] == "--tidec" && i + 1 < args.Length)
                tidec = args[++i];
            else if (args[i] == "--root" && i + 1 < args.Length)
                assetRoot = args[++i];
            else if (args[i] == "--tide" && i + 1 < args.Length)
                tideSources.Add(args[++i]);
            else if (Directory.Exists(args[i]))
                sources.AddRange(Directory.GetFiles(args[i], "*.cs", SearchOption.AllDirectories).OrderBy(f => f, StringComparer.Ordinal));
            else if (File.Exists(args[i]))
                sources.Add(args[i]);
            else
            {
                Console.Error.WriteLine($"tide-cs: no file or folder `{args[i]}`");
                return 2;
            }
        }
        if (sources.Count == 0)
        {
            Console.Error.WriteLine("usage: tide-cs <file.cs or folder>... [-o <out.tide>] [--expect <expected.tide> [--update]] [--tidec <tidec>] [--expect-errors]");
            return 2;
        }

        var parse = new CSharpParseOptions(Version(sources));
        var trees = sources.Select(path => CSharpSyntaxTree.ParseText(File.ReadAllText(path), parse, path)).ToList();
        // What the Tide files declare, as C#: com.tide.game's data structs and enums, and their functions, compiled
        // into an assembly of their own, as Unity has com.tide.game (the lowering takes types with no source as Tide's)
        List<string> tideArgs = null;
        var references = References().ToList();
        if (tideSources.Count > 0)
        {
            if (tidec == null)
            {
                Console.Error.WriteLine("tide-cs: --tide needs --tidec, which writes what the Tide files declare as C#");
                return 2;
            }
            tideArgs = TideArguments(tideSources);
            if (tideArgs == null)
                return 2;
            var declared = Run(tidec, new[] { "--csharp-data" }.Concat(tideArgs), out var said);
            if (declared == null)
            {
                Console.Error.WriteLine("tide-cs: tidec couldn't read the Tide files:");
                Console.Error.WriteLine(said.TrimEnd());
                return 1;
            }
            var game = CSharpCompilation.Create("Tide.Game", new[] { CSharpSyntaxTree.ParseText(declared, parse, "TideGameData.g.cs") },
                references, new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, nullableContextOptions: NullableContextOptions.Disable));
            using var image = new MemoryStream();
            var emitted = game.Emit(image);
            if (!emitted.Success)
            {
                Console.Error.WriteLine("tide-cs: the C# of what the Tide files declare doesn't compile:");
                foreach (var error in emitted.Diagnostics.Where(d => d.Severity == DiagnosticSeverity.Error))
                    Console.Error.WriteLine(error.ToString());
                return 1;
            }
            references.Add(MetadataReference.CreateFromImage(image.ToArray()));
        }
        Compilation compilation = CSharpCompilation.Create("Game", trees, references,
            new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, nullableContextOptions: NullableContextOptions.Disable));

        // Commands' calls and shaders' handles, as Unity's compile writes them with the same generator.
        CSharpGeneratorDriver.Create(new Generator().AsSourceGenerator()).WithUpdatedParseOptions(parse)
            .RunGeneratorsAndUpdateCompilation(compilation, out compilation, out _);

        var errors = compilation.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error).ToList();
        if (errors.Count > 0)
        {
            foreach (var error in errors)
                Console.Error.WriteLine(error.ToString());
            return 1;
        }

        var result = Lowerer.Lower(compilation);
        if (expectErrors)
            return CheckErrors(trees, result.Diagnostics);
        foreach (var diagnostic in result.Diagnostics)
            Console.Error.WriteLine(diagnostic.ToString());
        if (result.Diagnostics.Count > 0)
            return 1;

        if (output != null)
            File.WriteAllText(output, result.Tide);
        else if (expect == null)
            Console.Out.Write(result.Tide);

        if (tidec != null && !Compile(tidec, result, assetRoot, tideArgs))
            return 1;

        if (expect != null && update)
            File.WriteAllText(expect, result.Tide);
        else if (expect != null)
        {
            var expected = File.ReadAllText(expect).Replace("\r\n", "\n");
            if (expected != result.Tide)
            {
                Console.Error.WriteLine($"tide-cs: the Tide written differs from {expect}:");
                var a = expected.Split('\n');
                var b = result.Tide.Split('\n');
                for (int line = 0; line < Math.Max(a.Length, b.Length); line++)
                {
                    var was = line < a.Length ? a[line] : "<end>";
                    var now = line < b.Length ? b[line] : "<end>";
                    if (was != now)
                    {
                        Console.Error.WriteLine($"  line {line + 1}: expected `{was}`");
                        Console.Error.WriteLine($"  line {line + 1}: wrote    `{now}`");
                        break;
                    }
                }
                return 1;
            }
        }
        return 0;
    }

    // C# 9, Unity's, unless a csc.rsp beside the sources says `-langversion:<v>`, as Unity reads one.
    static LanguageVersion Version(IEnumerable<string> sources)
    {
        foreach (var dir in sources.Select(Path.GetDirectoryName).Distinct())
        {
            var rsp = Path.Combine(dir, "csc.rsp");
            if (!File.Exists(rsp))
                continue;
            foreach (var word in File.ReadAllText(rsp).Split(new[] { ' ', '\n', '\r', '\t' }, StringSplitOptions.RemoveEmptyEntries))
                if (word.StartsWith("-langversion:", StringComparison.OrdinalIgnoreCase)
                    && LanguageVersionFacts.TryParse(word.Substring("-langversion:".Length), out var version))
                    return version;
        }
        return LanguageVersion.CSharp9;
    }

    // tidec's arguments for --tide's files: a game's .tide files, then each package's (a folder whose tide.packages
    // says `package <Name>`, or a file in one) after `--package <Name>`, as a game names them. A folder's own .tide
    // files, not its subfolders'. Null after saying what's wrong.
    static List<string> TideArguments(IEnumerable<string> paths)
    {
        var plain = new List<string>();
        var packages = new SortedDictionary<string, List<string>>(StringComparer.Ordinal);
        foreach (var path in paths)
        {
            string folder;
            IEnumerable<string> files;
            if (Directory.Exists(path))
            {
                folder = path;
                files = Directory.GetFiles(path, "*.tide").OrderBy(f => f, StringComparer.Ordinal);
            }
            else if (File.Exists(path))
            {
                folder = Path.GetDirectoryName(Path.GetFullPath(path));
                files = new[] { path };
            }
            else
            {
                Console.Error.WriteLine($"tide-cs: no Tide file or folder `{path}`");
                return null;
            }
            string package = null;
            var list = Path.Combine(folder, "tide.packages");
            if (File.Exists(list))
                foreach (var line in File.ReadAllLines(list))
                {
                    var words = line.Trim().Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                    if (words.Length == 2 && words[0] == "package")
                        package = words[1];
                }
            if (package == null)
                plain.AddRange(files);
            else
            {
                if (!packages.TryGetValue(package, out var of))
                    packages[package] = of = new List<string>();
                of.AddRange(files);
            }
        }
        var result = new List<string>(plain);
        foreach (var package in packages)
        {
            result.Add("--package");
            result.Add(package.Key);
            result.AddRange(package.Value);
        }
        return result;
    }

    // Runs a program and gives what it printed, or null where it failed (with what it said in `said`).
    static string Run(string program, IEnumerable<string> arguments, out string said)
    {
        var start = new System.Diagnostics.ProcessStartInfo(Path.GetFullPath(program))
        {
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
        };
        foreach (var a in arguments)
            start.ArgumentList.Add(a);
        using var process = System.Diagnostics.Process.Start(start);
        var error = process.StandardError.ReadToEndAsync();
        var output = process.StandardOutput.ReadToEnd();
        process.WaitForExit();
        said = error.Result;
        return process.ExitCode == 0 ? output : null;
    }

    // --tidec: the Tide written must compile, with no warning either (tide_add_game refuses unexpected ones).
    // With `--root <folder>`, the Tide is compiled from that folder, where its assets' paths start; `tide`, --tide's
    // files, are compiled with it.
    static bool Compile(string tidec, LoweringResult result, string assetRoot, List<string> tide)
    {
        var dir = Path.Combine(Path.GetTempPath(), "tide-cs-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        string placed = null;
        try
        {
            var source = Path.Combine(dir, "game.tide");
            if (assetRoot != null)
                source = placed = Path.Combine(Path.GetFullPath(assetRoot), ".tide-cs-" + Guid.NewGuid().ToString("N") + ".tide");
            File.WriteAllText(source, result.Tide);
            var start = new System.Diagnostics.ProcessStartInfo(Path.GetFullPath(tidec))
            {
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false,
            };
            foreach (var a in new[] { source }.Concat(tide ?? new List<string>()).Concat(new[] { "-o", dir, "--name", "game", "--no-line" }))
                start.ArgumentList.Add(Directory.Exists(a) || File.Exists(a) ? Path.GetFullPath(a) : a);
            using var process = System.Diagnostics.Process.Start(start);
            var said = process.StandardOutput.ReadToEnd() + process.StandardError.ReadToEnd();
            process.WaitForExit();
            if (process.ExitCode == 0 && said.Trim().Length == 0)
                return true;
            Console.Error.WriteLine("tide-cs: tidec didn't take the Tide written (" + source + "):");
            foreach (var line in said.TrimEnd().Split('\n'))
            {
                Console.Error.WriteLine(line.TrimEnd('\r'));
                // `<file>.tide:161:40: error: ...` is said again at the C# that wrote line 161.
                var at = line.IndexOf(".tide:", StringComparison.Ordinal);
                if (at < 0)
                    continue;
                var parts = line.Substring(at + 6).Split(':');
                if (parts.Length > 1 && int.TryParse(parts[0], out var tideLine) && result.SourceOf(tideLine) is Location from)
                {
                    var span = from.GetLineSpan();
                    Console.Error.WriteLine($"  from {span.Path}({span.StartLinePosition.Line + 1},{span.StartLinePosition.Character + 1})");
                }
            }
            return false;
        }
        finally
        {
            if (Environment.GetEnvironmentVariable("TIDE_CS_KEEP") == null)
            {
                Directory.Delete(dir, true);
                if (placed != null && File.Exists(placed))
                    File.Delete(placed);
            }
        }
    }

    // --expect-errors: every line ending in `// expect: <ID>` must get exactly that diagnostic, and no other line any.
    // The messages are printed, as they're what's being reviewed.
    static int CheckErrors(IEnumerable<SyntaxTree> trees, IReadOnlyList<LoweringDiagnostic> diagnostics)
    {
        var expected = new HashSet<string>();
        foreach (var tree in trees)
        {
            var lines = tree.GetText().Lines;
            foreach (var line in lines)
            {
                var text = line.ToString();
                int at = text.IndexOf("// expect: ", StringComparison.Ordinal);
                if (at >= 0)
                    expected.Add($"{tree.FilePath}:{line.LineNumber + 1}:{text.Substring(at + 11).Trim()}");
            }
        }
        var got = new HashSet<string>();
        foreach (var d in diagnostics)
        {
            var span = d.Location.GetLineSpan();
            got.Add($"{span.Path}:{span.StartLinePosition.Line + 1}:{d.Id}");
            Console.Out.WriteLine(d.ToString());
        }
        bool ok = true;
        foreach (var missing in expected.Except(got).OrderBy(s => s, StringComparer.Ordinal))
        {
            Console.Error.WriteLine($"tide-cs: expected and not reported: {missing}");
            ok = false;
        }
        foreach (var extra in got.Except(expected).OrderBy(s => s, StringComparer.Ordinal))
        {
            Console.Error.WriteLine($"tide-cs: reported and not expected: {extra}");
            ok = false;
        }
        return ok ? 0 : 1;
    }

    // The runtime's own assemblies, and Tide's API and the UnityEngine and Unity.Mathematics stand-ins beside this program.
    static IEnumerable<MetadataReference> References()
    {
        var platform = ((string)AppContext.GetData("TRUSTED_PLATFORM_ASSEMBLIES")).Split(Path.PathSeparator);
        foreach (var path in platform)
            yield return MetadataReference.CreateFromFile(path);
        var here = AppContext.BaseDirectory;
        yield return MetadataReference.CreateFromFile(Path.Combine(here, "Tide.Api.dll"));
        yield return MetadataReference.CreateFromFile(Path.Combine(here, "UnityEngine.CoreModule.dll"));
        yield return MetadataReference.CreateFromFile(Path.Combine(here, "Unity.Mathematics.dll"));
    }
}
