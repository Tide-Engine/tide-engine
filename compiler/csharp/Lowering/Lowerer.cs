// Game C# in, Tide out. The C# has compiled already (its errors are C#'s); this walks its syntax with the semantic
// model and writes the same game in Tide, or says, at the C# line, what can't be lowered and what to write instead.
// The spelling it reads is notes/csharp-front-end.md's Spelling reference. Split by what it lowers:
// Declarations (data), Code (systems, handlers, views, commands, shaders, functions), Statements, Expressions,
// Library (.NET's and Tide's own calls), Unity (UnityEngine and Unity.Mathematics) and Types.

using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp
{
    public sealed class LoweringDiagnostic
    {
        public LoweringDiagnostic(Location location, string id, string message)
        {
            Location = location;
            Id = id;
            Message = message;
        }

        public Location Location { get; }
        public string Id { get; }
        public string Message { get; }

        public override string ToString()
        {
            var span = Location.GetLineSpan();
            return $"{span.Path}({span.StartLinePosition.Line + 1},{span.StartLinePosition.Character + 1}): error {Id}: {Message}";
        }
    }

    public sealed class LoweringResult
    {
        public LoweringResult(string tide, IReadOnlyList<LoweringDiagnostic> diagnostics, IReadOnlyDictionary<int, Location> sources)
        {
            Tide = tide;
            Diagnostics = diagnostics;
            Sources = sources;
        }

        public string Tide { get; }
        public IReadOnlyList<LoweringDiagnostic> Diagnostics { get; }

        // The C# each line of the Tide came from, by the Tide's line number (1-based): so what tidec says of a line
        // is said of the C# that wrote it.
        public IReadOnlyDictionary<int, Location> Sources { get; }

        // The C# a Tide line came from: its own, or the nearest line before it that has one.
        public Location SourceOf(int tideLine)
        {
            for (int line = tideLine; line > 0; line--)
                if (Sources.TryGetValue(line, out var location))
                    return location;
            return null;
        }
    }

    public sealed partial class Lowerer
    {
        readonly Compilation compilation;
        readonly List<LoweringDiagnostic> diagnostics = new List<LoweringDiagnostic>();

        // What's written, by Tide namespace ("" is the global one), in the order namespaces were first written to.
        readonly Dictionary<string, StringBuilder> spaces = new Dictionary<string, StringBuilder>();
        readonly List<string> spaceOrder = new List<string>();
        StringBuilder output;
        string space = "";

        // Unity's behavior kept where it differs from Tide's built-ins: written once, after everything else.
        readonly SortedDictionary<string, string> helpers = new SortedDictionary<string, string>(StringComparer.Ordinal);

        // Declarations lowered because lowered code reaches them: functions, plain structs, enums and constants.
        readonly Queue<ISymbol> pending = new Queue<ISymbol>();
        readonly HashSet<ISymbol> queued = new HashSet<ISymbol>(SymbolEqualityComparer.Default);

        // Each lowered name, by namespace, so two C# classes' members that land on one Tide name are reported.
        readonly Dictionary<string, ISymbol> names = new Dictionary<string, ISymbol>();

        SemanticModel model;

        Lowerer(Compilation compilation)
        {
            this.compilation = compilation;
        }

        public static LoweringResult Lower(Compilation compilation)
        {
            var lowerer = new Lowerer(compilation);
            lowerer.Run();
            var text = lowerer.Text();
            return new LoweringResult(text, lowerer.diagnostics, lowerer.sources);
        }

        void Run()
        {
            Into("");
            Settings();
            foreach (var tree in compilation.SyntaxTrees)
            {
                model = compilation.GetSemanticModel(tree);
                foreach (var node in tree.GetRoot().DescendantNodes())
                {
                    switch (node)
                    {
                        case StructDeclarationSyntax structure:
                            if (model.GetDeclaredSymbol(structure) is INamedTypeSymbol data && IsMarked(data) && !IsRow(data) && queued.Add(data))
                                Data(structure, data);
                            break;
                        case ClassDeclarationSyntax type:
                            if (model.GetDeclaredSymbol(type) is INamedTypeSymbol code)
                                Code(type, code);
                            break;
                        case InterfaceDeclarationSyntax interfaceDeclaration:
                            if (model.GetDeclaredSymbol(interfaceDeclaration) is INamedTypeSymbol i && i.AllInterfaces.Any(IsMarker))
                                Report(interfaceDeclaration.Identifier, "TCS0001", $"`{i.Name}` is an interface. Game data is a struct, and game code is static methods in a class");
                            break;
                    }
                }
            }
            while (pending.Count > 0)
            {
                var symbol = pending.Dequeue();
                foreach (var reference in symbol.DeclaringSyntaxReferences)
                {
                    model = compilation.GetSemanticModel(reference.SyntaxTree);
                    var syntax = reference.GetSyntax();
                    switch (symbol)
                    {
                        case IMethodSymbol method when syntax is MethodDeclarationSyntax m:
                            Function(m, method);
                            break;
                        case INamedTypeSymbol type when type.TypeKind == TypeKind.Enum && syntax is EnumDeclarationSyntax e:
                            Enum(e, type);
                            break;
                        case INamedTypeSymbol type when syntax is StructDeclarationSyntax s:
                            Data(s, type);
                            break;
                        case IFieldSymbol field when syntax is VariableDeclaratorSyntax v:
                            Constant(v, field);
                            break;
                    }
                }
            }
        }

        string Text()
        {
            var text = new StringBuilder();
            foreach (var name in spaceOrder)
            {
                var body = spaces[name].ToString();
                if (body.Length == 0)
                    continue;
                if (text.Length > 0)
                    text.Append('\n');
                int first = LinesIn(text) + 1 + (name.Length == 0 ? 0 : 2);
                if (lineSources.TryGetValue(name, out var list))
                    foreach (var entry in list)
                        sources[first + entry.Key] = entry.Value;
                if (name.Length == 0)
                {
                    text.Append(body);
                    continue;
                }
                text.Append("namespace ").Append(name).Append("\n{\n");
                foreach (var line in body.TrimEnd('\n').Split('\n'))
                    text.Append(line.Length == 0 ? "" : "    " + line).Append('\n');
                text.Append("}\n");
            }
            foreach (var helper in helpers.Values)
                text.Append('\n').Append(helper);
            return text.ToString().Replace("\r\n", "\n");
        }

        // ---- Where things are written ----

        void Into(string name)
        {
            space = name;
            if (!spaces.TryGetValue(name, out output))
            {
                output = new StringBuilder();
                spaces[name] = output;
                spaceOrder.Add(name);
            }
        }

        // The namespace a declaration of the game's is lowered into: its C# namespace, classes left out.
        static string SpaceOf(ISymbol symbol)
        {
            // The scene a program starts in is the one named Main, which the engine and tide's own code (Unity's start)
            // name without a namespace: a game's C# declares it wherever its other types are
            if (symbol is INamedTypeSymbol scene && scene.Name == "Main" && Implements(scene, "IScene"))
                return "";
            var ns = symbol.ContainingNamespace;
            if (ns == null || ns.IsGlobalNamespace)
                return "";
            var name = ns.ToDisplayString();
            if (name == "Tide.Game")
                return "";
            if (name.StartsWith("Tide.Game.", StringComparison.Ordinal))
                return name.Substring("Tide.Game.".Length);
            return name;
        }

        // A declaration's name where code in `space` names it.
        string Reference(ISymbol symbol)
        {
            if (IsTideApi(symbol))
                return symbol.Name;
            var of = SpaceOf(symbol);
            return of.Length == 0 || of == space ? symbol.Name : of + "." + symbol.Name;
        }

        // Starts a declaration in its namespace, and says when its name is taken there already.
        void Declare(ISymbol symbol, SyntaxNode at, SyntaxToken name)
        {
            From(at);
            Into(SpaceOf(symbol));
            var key = space + "/" + symbol.Name;
            if (names.TryGetValue(key, out var other) && !Same(other, symbol) && !(symbol is IMethodSymbol && other is IMethodSymbol))
                Report(name, "TCS0019", $"`{symbol.Name}` is declared twice for Tide: {Where(other)} and here. A C# class is only a container, so its members share their namespace; rename one");
            else
                names[key] = symbol;
            if (output.Length > 0)
                output.Append('\n');
        }

        static string Where(ISymbol symbol)
        {
            var span = symbol.Locations.FirstOrDefault()?.GetLineSpan();
            return span == null ? symbol.ToDisplayString() : $"{System.IO.Path.GetFileName(span.Value.Path)} line {span.Value.StartLinePosition.Line + 1}";
        }

        // Asks for a declaration lowered code reaches.
        void Reach(ISymbol symbol)
        {
            symbol = symbol.OriginalDefinition;
            if (symbol.DeclaringSyntaxReferences.Length == 0 || IsGenerated(symbol))
                return;
            if (queued.Add(symbol))
                pending.Enqueue(symbol);
        }

        // Types `tide unity` generated from `.tide` files: Tide declares them already.
        static bool IsGenerated(ISymbol symbol) =>
            symbol.ContainingNamespace?.ToDisplayString() is string ns && (ns == "Tide.Game" || ns.StartsWith("Tide.Game.", StringComparison.Ordinal));

        // Where each line came from: the C# being lowered when it was written, by namespace and line in it.
        Location here;
        readonly Dictionary<string, List<KeyValuePair<int, Location>>> lineSources = new Dictionary<string, List<KeyValuePair<int, Location>>>();
        readonly Dictionary<int, Location> sources = new Dictionary<int, Location>();

        void From(SyntaxNode node) => here = node?.GetLocation() ?? here;

        static int LinesIn(StringBuilder builder)
        {
            int count = 0;
            for (int i = 0; i < builder.Length; i++)
                if (builder[i] == '\n')
                    count++;
            return count;
        }

        void Line(int depth, string text)
        {
            if (here != null)
            {
                if (!lineSources.TryGetValue(space, out var list))
                    lineSources[space] = list = new List<KeyValuePair<int, Location>>();
                list.Add(new KeyValuePair<int, Location>(LinesIn(output), here));
            }
            output.Append(' ', depth * 4).Append(text).Append('\n');
        }

        // ---- What things are ----

        static bool IsTideApi(ISymbol symbol)
        {
            var type = symbol as INamedTypeSymbol ?? symbol?.ContainingType;
            while (type?.ContainingType != null)
                type = type.ContainingType;
            return type != null && type.ContainingNamespace?.ToDisplayString() == "Tide" && type.DeclaringSyntaxReferences.Length == 0;
        }

        static bool InNamespace(ISymbol symbol, string name)
        {
            var type = symbol as INamedTypeSymbol ?? symbol?.ContainingType;
            return type != null && type.ContainingNamespace?.ToDisplayString() == name;
        }

        static bool IsMarker(INamedTypeSymbol i) =>
            i.ContainingNamespace?.ToDisplayString() == "Tide" &&
            (i.Name == "IComponent" || i.Name == "ISingleton" || i.Name == "IEvent" || i.Name == "IInput" || i.Name == "IScene" || i.Name == "IRow");

        static bool Implements(ITypeSymbol type, string marker) =>
            type != null && type.AllInterfaces.Any(i => i.Name == marker && i.ContainingNamespace?.ToDisplayString() == "Tide");

        static bool IsMarked(ITypeSymbol type) => type != null && type.AllInterfaces.Any(IsMarker);
        static bool IsRow(ITypeSymbol type) => Implements(type, "IRow");
        static bool IsComponent(ITypeSymbol type) => Implements(type, "IComponent");
        static bool IsEvent(ITypeSymbol type) => Implements(type, "IEvent");

        static string Kind(ITypeSymbol type) =>
            IsComponent(type) ? "component" :
            Implements(type, "ISingleton") ? "singleton" :
            IsEvent(type) ? "event" :
            Implements(type, "IInput") ? "input" :
            Implements(type, "IScene") ? "scene" : "struct";

        static bool IsTide(ITypeSymbol type, string name) =>
            type is INamedTypeSymbol n && n.Name == name && n.ContainingNamespace?.ToDisplayString() == "Tide";

        static AttributeData Attribute(ISymbol symbol, string name) =>
            symbol.GetAttributes().FirstOrDefault(a => a.AttributeClass?.Name == name + "Attribute" && a.AttributeClass.ContainingNamespace?.ToDisplayString() == "Tide");

        static IEnumerable<AttributeData> Attributes(ISymbol symbol, string name) =>
            symbol.GetAttributes().Where(a => a.AttributeClass?.Name == name + "Attribute" && a.AttributeClass.ContainingNamespace?.ToDisplayString() == "Tide");

        static bool Has(ISymbol symbol, string name) => Attribute(symbol, name) != null;

        static bool Same(ISymbol a, ISymbol b) => SymbolEqualityComparer.Default.Equals(a, b);

        void Report(SyntaxNode node, string id, string message) => diagnostics.Add(new LoweringDiagnostic(node.GetLocation(), id, message));

        void Report(SyntaxToken token, string id, string message) => diagnostics.Add(new LoweringDiagnostic(token.GetLocation(), id, message));

        void Report(Location location, string id, string message) => diagnostics.Add(new LoweringDiagnostic(location, id, message));
    }
}
