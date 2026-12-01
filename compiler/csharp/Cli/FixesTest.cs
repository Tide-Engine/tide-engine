// tide-cs --fixes <folder>: each `<name>.cs` there, with every quick fix applied one at a time (the first one offered
// for each diagnostic, until none is left), must read exactly as its `<name>.fixed.cs`.

using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using System.IO;
using System.Linq;
using System.Threading;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CodeActions;
using Microsoft.CodeAnalysis.CodeFixes;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Text;
using Tide.CSharp;
using Tide.CSharp.CodeFixes;

static class FixesTest
{
    public static int Run(string folder, IEnumerable<MetadataReference> references)
    {
        var fixer = new TideFixes();
        int failed = 0, run = 0;
        foreach (var path in Directory.GetFiles(folder, "*.cs").Where(p => !p.EndsWith(".fixed.cs", StringComparison.Ordinal)).OrderBy(p => p, StringComparer.Ordinal))
        {
            run++;
            var expected = File.ReadAllText(Path.ChangeExtension(path, ".fixed.cs")).Replace("\r\n", "\n");
            var text = File.ReadAllText(path).Replace("\r\n", "\n");
            var refs = references.ToList();
            for (int round = 0; round < 32; round++)
            {
                var workspace = new AdhocWorkspace();
                var project = workspace.AddProject(ProjectInfo.Create(ProjectId.CreateNewId(), VersionStamp.Default, "Game", "Game", LanguageNames.CSharp,
                    compilationOptions: new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary),
                    parseOptions: new CSharpParseOptions(LanguageVersion.CSharp9), metadataReferences: refs));
                var document = workspace.AddDocument(project.Id, Path.GetFileName(path), SourceText.From(text));
                var compilation = document.Project.GetCompilationAsync().Result;
                var diagnostics = compilation.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error).ToList();
                if (diagnostics.Count == 0)
                    diagnostics = Lowerer.Lower(compilation).Diagnostics
                        .Select(d => Diagnostic.Create(new DiagnosticDescriptor(d.Id, d.Id, d.Message, "Tide", DiagnosticSeverity.Error, true), d.Location)).ToList();
                var fixable = diagnostics.FirstOrDefault(d => fixer.FixableDiagnosticIds.Contains(d.Id));
                if (fixable == null)
                    break;
                var actions = new List<CodeAction>();
                var context = new CodeFixContext(document, fixable, (action, _) => actions.Add(action), CancellationToken.None);
                fixer.RegisterCodeFixesAsync(context).Wait();
                if (actions.Count == 0)
                    break;
                var operation = actions[0].GetOperationsAsync(CancellationToken.None).Result.OfType<ApplyChangesOperation>().First();
                var changed = operation.ChangedSolution.GetDocument(document.Id).GetTextAsync().Result.ToString();
                if (changed == text)
                    break;
                text = changed;
            }
            text = text.Replace("\r\n", "\n");
            bool ok = text == expected;
            Console.WriteLine((ok ? "ok     " : "FAILED ") + Path.GetFileName(path));
            if (!ok)
            {
                failed++;
                var a = expected.Split('\n');
                var b = text.Split('\n');
                for (int line = 0; line < Math.Max(a.Length, b.Length); line++)
                {
                    var was = line < a.Length ? a[line] : "<end>";
                    var now = line < b.Length ? b[line] : "<end>";
                    if (was == now)
                        continue;
                    Console.WriteLine($"  line {line + 1}: expected `{was}`");
                    Console.WriteLine($"  line {line + 1}: fixed to `{now}`");
                    break;
                }
            }
        }
        return failed == 0 ? 0 : 1;
    }
}
