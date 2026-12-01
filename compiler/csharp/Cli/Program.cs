// tide-cs: lowers a game's C# to Tide.
//   tide-cs <file.cs or folder>... [-o <out.tide>] [--expect <expected.tide>]
// The C# compiles as Unity compiles it (C# 9) against Tide's API (and stand-ins for UnityEngine and Unity.Mathematics).
// C#'s own errors come first; then the lowering's. With --expect, the Tide written is compared with a file and the
// difference shown.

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
        var sources = new List<string>();
        string output = null, expect = null;
        bool expectErrors = false;
        for (int i = 0; i < args.Length; i++)
        {
            if (args[i] == "-o" && i + 1 < args.Length)
                output = args[++i];
            else if (args[i] == "--expect" && i + 1 < args.Length)
                expect = args[++i];
            else if (args[i] == "--expect-errors")
                expectErrors = true;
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
            Console.Error.WriteLine("usage: tide-cs <file.cs or folder>... [-o <out.tide>] [--expect <expected.tide>]");
            return 2;
        }

        var parse = new CSharpParseOptions(LanguageVersion.CSharp9);
        var trees = sources.Select(path => CSharpSyntaxTree.ParseText(File.ReadAllText(path), parse, path)).ToList();
        var compilation = CSharpCompilation.Create("Game", trees, References(),
            new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, nullableContextOptions: NullableContextOptions.Disable));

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

        if (expect != null)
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
