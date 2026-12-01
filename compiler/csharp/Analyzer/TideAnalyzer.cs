// The lowering inside a C# compile: Unity's (com.tide.unity ships this DLL labelled RoslynAnalyzer beside Tide.Api's
// asmdef, so it runs for the assemblies that reference Tide.Api, directly or through others) and an IDE's (the same
// DLL, which Unity's generated projects list). Each of the lowering's diagnostics is an error at its C# place, with its TCS id, so Tide's rules
// stop a compile as C#'s own do. Inside Unity's compile alone it also writes the assembly's Tide to
// <project>/Library/Tide/csharp/<assembly>.tide, which `tide unity` builds with the project's .tide files: Unity's
// compile passes its own additional file, <assembly>.UnityAdditionalFile.txt, holding the project's folder; an IDE's
// analysis passes none and writes nothing.

using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using System.IO;
using System.Linq;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Diagnostics;

namespace Tide.CSharp
{
    [DiagnosticAnalyzer(LanguageNames.CSharp)]
    public sealed class TideAnalyzer : DiagnosticAnalyzer
    {
        // The lowering's ids, TCS0000 to TCS0999: Roslyn takes only diagnostics an analyzer said it reports, and the
        // lowering's list grows, so every id of the range is one, its message the lowering's own.
        const int Ids = 1000;
        // No help link yet: the pages for each id, which the design asks for, aren't written
        const string Category = "Tide";

        // An exception in the lowering itself: said, rather than the compile going on as if the code were fine
        internal const string Failed = "TCS0999";

        static readonly DiagnosticDescriptor[] byNumber = Enumerable.Range(0, Ids).Select(Describe).ToArray();
        static readonly ImmutableArray<DiagnosticDescriptor> supported = ImmutableArray.Create(byNumber);

        static DiagnosticDescriptor Describe(int number)
        {
            var id = "TCS" + number.ToString("D4");
            return new DiagnosticDescriptor(id, "Tide can't lower this C#", "{0}", Category, DiagnosticSeverity.Error,
                isEnabledByDefault: true);
        }

        public override ImmutableArray<DiagnosticDescriptor> SupportedDiagnostics => supported;

        public override void Initialize(AnalysisContext context)
        {
            context.ConfigureGeneratedCodeAnalysis(GeneratedCodeAnalysisFlags.None);
            context.EnableConcurrentExecution();
            context.RegisterCompilationAction(Analyze);
        }

        // com.tide.unity's assemblies and com.tide.game's, which hold no game code (TideCSharp.PackageAssemblies in the
        // package says the same)
        internal static readonly string[] PackageAssemblies =
        {
            "Tide.Api", "Tide.Game", "Tide.Runtime", "Tide.Runtime.CSharp", "Tide.Runtime.URP", "Tide.Editor", "Tide.Editor.Android",
            "Tide.Editor.iOS", "Unity.Tide.CodeGen",
        };

        static void Analyze(CompilationAnalysisContext context)
        {
            var compilation = context.Compilation;
            // Tide's API itself (Tide.Api, whose asmdef's folder holds this analyzer, so Unity runs it there too) is
            // what game code compiles against, not game code
            var marker = compilation.GetTypeByMetadataName("Tide.IComponent");
            if (marker == null || SymbolEqualityComparer.Default.Equals(marker.ContainingAssembly, compilation.Assembly)) return;
            // ...nor are the package's and tide's own assemblies, by name: com.tide.game's data structs (Tide.Game) are
            // the Tide types they're written from, and Tide.Runtime.CSharp is the runtime's. A game's own assembly may
            // be named Tide.Anything else.
            if (compilation.AssemblyName != null && Array.IndexOf(PackageAssemblies, compilation.AssemblyName) >= 0) return;
            // Unity's editor compile alone writes: a player build compiles the scripts again with the player's symbols,
            // and the game's Tide is the editor's, the same on every machine of a match
            var output = Editors(compilation) ? OutputPath(context.Options, compilation.AssemblyName) : null;
            // An assembly with no Tide in it is plain C#: nothing to say, and no Tide of it (a file an earlier compile
            // wrote, from Tide code since taken out, goes). Its <assembly>.none says the compile ran: com.tide.unity
            // compiles again an assembly referencing Tide.Api with neither file, whose DLL Unity's build cache gave
            // with no compiler run (TideCSharp.cs). Unity runs this for every assembly that references Tide.Api
            // through others too (Assembly-CSharp, referencing a game's assembly).
            var none = output != null ? Path.ChangeExtension(output, ".none") : null;
            if (!HasTideCode(compilation, context.CancellationToken))
            {
                if (output == null) return;
                Remove(output);
                Remove(output + ".map");
                Write(none, "");
                return;
            }
            if (none != null) Remove(none);
            // C#'s own errors come first, as they do in tide-cs: the lowering reads a compilation that binds
            if (compilation.GetDiagnostics(context.CancellationToken).Any(d => d.Severity == DiagnosticSeverity.Error)) return;

            LoweringResult result;
            try
            {
                result = Lowerer.Lower(compilation);
            }
            catch (Exception e) when (!(e is OperationCanceledException))
            {
                context.ReportDiagnostic(Diagnostic.Create(byNumber[999], Location.None,
                    $"Tide's lowering of {compilation.AssemblyName} failed: {e.GetType().Name}: {e.Message}. Report it, with the C# that does it"));
                return;
            }
            foreach (var d in result.Diagnostics)
                context.ReportDiagnostic(Diagnostic.Create(DescriptorOf(d.Id), Within(compilation, d.Location), d.Message));
            // A file only from code that lowers: until it does, tide builds the last that did, as the editor's game
            // keeps its last build
            if (output != null && result.Diagnostics.Count == 0)
            {
                Write(output, result.Tide);
                Write(output + ".map", Map(result));
            }
        }

        // `<assembly>.tide.map`: for each line of the Tide that came from C#, `tide line<TAB>C# path<TAB>line<TAB>column`
        // (1-based), so what tide says of the lowered file com.tide.unity says at the C# (TideBuildService).
        static string Map(LoweringResult result)
        {
            var text = new StringBuilder();
            foreach (var entry in result.Sources.OrderBy(e => e.Key))
            {
                var span = entry.Value.GetLineSpan();
                text.Append(entry.Key).Append('\t').Append(span.Path.Replace('\\', '/')).Append('\t')
                    .Append(span.StartLinePosition.Line + 1).Append('\t').Append(span.StartLinePosition.Character + 1).Append('\n');
            }
            return text.ToString();
        }

        static DiagnosticDescriptor DescriptorOf(string id)
        {
            if (id != null && id.Length == 7 && id.StartsWith("TCS", StringComparison.Ordinal) && int.TryParse(id.Substring(3), out var n) && n >= 0 && n < Ids)
                return byNumber[n];
            return byNumber[999];
        }

        // A diagnostic's place must be in a tree of the compilation; one elsewhere is said with no place
        static Location Within(Compilation compilation, Location location) =>
            location != null && location.IsInSource && compilation.ContainsSyntaxTree(location.SourceTree) ? location : Location.None;

        // Whether the assembly has code Tide lowers: a type of its own implementing one of Tide's marker interfaces, or
        // a method with one of Tide's attributes. Without Tide's API referenced, none. Read from the assembly's
        // declared symbols, which binds no method body.
        static bool HasTideCode(Compilation compilation, System.Threading.CancellationToken cancel)
        {
            var markers = new[] { "IComponent", "ISingleton", "IEvent", "IInput", "IScene" }
                .Select(n => compilation.GetTypeByMetadataName("Tide." + n)).Where(t => t != null).ToList();
            if (markers.Count == 0) return false;
            var pending = new Stack<INamespaceOrTypeSymbol>();
            pending.Push(compilation.Assembly.GlobalNamespace);
            while (pending.Count > 0)
            {
                cancel.ThrowIfCancellationRequested();
                var at = pending.Pop();
                foreach (var member in at.GetMembers())
                {
                    if (member is INamespaceSymbol ns)
                    {
                        pending.Push(ns);
                        continue;
                    }
                    if (!(member is INamedTypeSymbol type) || type.DeclaringSyntaxReferences.Length == 0) continue;
                    if (type.AllInterfaces.Any(i => markers.Any(m => SymbolEqualityComparer.Default.Equals(i, m)))) return true;
                    foreach (var method in type.GetMembers().OfType<IMethodSymbol>())
                    {
                        if (method.GetAttributes().Any(a => IsTides(a.AttributeClass))) return true;
                    }
                    pending.Push(type);
                }
            }
            return false;
        }

        // Whether it's the editor's compile (UNITY_EDITOR defined), or a compile outside Unity, which defines no UNITY_
        static bool Editors(Compilation compilation)
        {
            var tree = compilation.SyntaxTrees.FirstOrDefault();
            if (tree == null) return false;
            var symbols = tree.Options.PreprocessorSymbolNames.ToList();
            return symbols.Contains("UNITY_EDITOR") || !symbols.Any(s => s.StartsWith("UNITY_", StringComparison.Ordinal));
        }

        static bool IsTides(INamedTypeSymbol attribute) =>
            attribute != null && attribute.ContainingNamespace?.ToDisplayString() == "Tide" && attribute.DeclaringSyntaxReferences.Length == 0;

        // Where Unity's compile has this assembly's Tide go: its additional file holds the project's folder. Null in
        // any other compile (an IDE's), which writes nothing.
        internal static string OutputPath(AnalyzerOptions options, string assembly)
        {
            if (options == null || string.IsNullOrEmpty(assembly)) return null;
            foreach (var file in options.AdditionalFiles)
            {
                if (!file.Path.EndsWith(".UnityAdditionalFile.txt", StringComparison.OrdinalIgnoreCase)) continue;
                var text = file.GetText()?.ToString();
                var project = text?.Split('\n').Select(l => l.Trim()).FirstOrDefault(l => l.Length > 0);
                if (string.IsNullOrEmpty(project) || !Directory.Exists(project)) return null;
                return Path.Combine(project, "Library", "Tide", "csharp", assembly + ".tide");
            }
            return null;
        }

        // Written only where its bytes change: tide builds the game again for a changed file, and Unity compiles this
        // assembly again for each build of tide's that changes the C# it writes, which must not start another
        static void Write(string path, string tide)
        {
            var bytes = new UTF8Encoding(false).GetBytes(tide);
            try
            {
                if (File.Exists(path) && File.ReadAllBytes(path).SequenceEqual(bytes)) return;
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                var next = path + ".writing";
                File.WriteAllBytes(next, bytes);
                if (File.Exists(path)) File.Delete(path);
                File.Move(next, path);
            }
            catch (IOException)
            {
                // tide reading it: the next compile writes it
            }
            catch (UnauthorizedAccessException)
            {
            }
        }

        static void Remove(string path)
        {
            try
            {
                if (File.Exists(path)) File.Delete(path);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }
}
