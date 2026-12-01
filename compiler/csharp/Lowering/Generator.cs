// What game C# calls that Tide declares: a command's call (`Rename("Ada")`, `entity.Rename("Ada")`) and a shader's
// handle for a draw (`TideShaders.Stripes`). Written into the compilation as C#, per namespace, so the C# compiler
// checks the calls; the lowering turns them into Tide's own. In Unity, a command's call from plain C# submits it.

using System.Collections.Generic;
using System.Linq;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp
{
    [Generator(LanguageNames.CSharp)]
    public sealed class Generator : IIncrementalGenerator
    {
        public void Initialize(IncrementalGeneratorInitializationContext context)
        {
            var methods = context.SyntaxProvider.CreateSyntaxProvider(
                    static (node, _) => node is MethodDeclarationSyntax m && m.AttributeLists.Count > 0,
                    static (ctx, _) => ctx.SemanticModel.GetDeclaredSymbol((MethodDeclarationSyntax)ctx.Node) as IMethodSymbol)
                .Where(static m => m != null && m.IsStatic && Kind(m) != null);
            context.RegisterSourceOutput(methods.Collect().Combine(context.CompilationProvider), static (output, both) => Write(output, both.Left, both.Right));
        }

        static string Kind(IMethodSymbol m)
        {
            foreach (var a in m.GetAttributes())
            {
                if (a.AttributeClass?.ContainingNamespace?.ToDisplayString() != "Tide")
                    continue;
                switch (a.AttributeClass.Name)
                {
                    case "CommandAttribute": return "command";
                    case "VertAttribute": return "vert";
                    case "FragAttribute": return "frag";
                    case "ComputeAttribute": return "compute";
                    case "AudioAttribute": return "audio";
                }
            }
            return null;
        }

        static void Write(SourceProductionContext output, IEnumerable<IMethodSymbol> methods, Compilation compilation)
        {
            // Tide's own shaders (BakedSkin): a namespace's TideShaders hides Tide's, so it names them too
            var tides = compilation.GetTypeByMetadataName("Tide.TideShaders")?.GetMembers().OfType<IPropertySymbol>().Where(p => p.IsStatic).ToList()
                        ?? new List<IPropertySymbol>();
            foreach (var group in methods.GroupBy(m => m.ContainingNamespace.IsGlobalNamespace ? "" : m.ContainingNamespace.ToDisplayString()))
            {
                var text = new StringBuilder();
                text.Append("// Written by Tide from the game's [Command], [Vert], [Frag] and [Compute] methods. Don't edit.\n");
                text.Append("#pragma warning disable\n");
                if (group.Key.Length > 0)
                    text.Append("namespace ").Append(group.Key).Append("\n{\n");

                var commands = group.Where(m => Kind(m) == "command").ToList();
                if (commands.Count > 0)
                {
                    text.Append("public static partial class TideCommands\n{\n");
                    foreach (var command in commands)
                    {
                        // Tide's name for it: its namespace's (Tide.Game's own types are named without that) and its own
                        string tideName = (group.Key.Length == 0 || group.Key == "Tide.Game" ? "" : (group.Key.StartsWith("Tide.Game.") ? group.Key.Substring(10) : group.Key) + ".") + command.Name;
                        var payload = command.Parameters.Where(IsPayload).ToList();
                        string parameters = string.Join(", ", payload.Select(p => p.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat) + " " + Escape(p.Name) + Default(p)));
                        string values = payload.Count == 0 ? "new object[0]" : "new object[] { " + string.Join(", ", payload.Select(p => Escape(p.Name))) + " }";
                        text.Append("    /// <summary>Calls the command `").Append(command.Name).Append("`: from local code it's submitted, from match code queued for the tick's end.</summary>\n");
                        text.Append("    public static void ").Append(command.Name).Append('(').Append(parameters).Append(") => global::Tide.Commands.Submit(\"")
                            .Append(tideName).Append("\", null, ").Append(values).Append(");\n");
                        text.Append("    public static void ").Append(command.Name).Append("(this global::Tide.Entity entity").Append(parameters.Length > 0 ? ", " + parameters : "")
                            .Append(") => global::Tide.Commands.Submit(\"").Append(tideName).Append("\", entity, ").Append(values).Append(");\n");
                    }
                    text.Append("}\n");
                }

                var audio = group.Where(m => Kind(m) == "audio").ToList();
                if (audio.Count > 0)
                {
                    text.Append("public static partial class TideAudio\n{\n");
                    foreach (var a in audio)
                    {
                        var knobs = a.Parameters.Where(p => p.RefKind != RefKind.Ref).ToList();
                        string type = knobs.Count == 1 ? knobs[0].Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat) : "global::Tide.Samples";
                        text.Append("    /// <summary>An effect that runs `").Append(a.Name).Append("` on the audio thread, for a Sound's effect.</summary>\n");
                        text.Append("    public static global::Tide.AudioEffect<").Append(type).Append("> ").Append(a.Name).Append('(')
                            .Append(string.Join(", ", knobs.Select(p => p.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat) + " " + Escape(p.Name))))
                            .Append(") => default;\n");
                    }
                    text.Append("}\n");
                }

                var shaders = group.Where(m => Kind(m) != "command" && Kind(m) != "audio").ToList();
                if (shaders.Count > 0)
                {
                    text.Append("public static partial class TideShaders\n{\n");
                    foreach (var own in tides.Where(t => !shaders.Any(s => s.Name == t.Name)))
                            text.Append("    public static ").Append(own.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat)).Append(' ').Append(own.Name)
                                .Append(" => global::Tide.TideShaders.").Append(own.Name).Append(";\n");
                    foreach (var shader in shaders)
                    {
                        string kind = Kind(shader);
                        string handle = kind == "compute" ? "global::Tide.ComputeShader"
                            : (kind == "vert" ? "global::Tide.VertShader<" : "global::Tide.FragShader<")
                              + (shader.Parameters.FirstOrDefault()?.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat) ?? "object") + ">";
                        text.Append("    /// <summary>The ").Append(kind).Append(" `").Append(shader.Name).Append("`, to hand a draw.</summary>\n");
                        text.Append("    public static ").Append(handle).Append(' ').Append(shader.Name).Append(" => default;\n");
                    }
                    text.Append("}\n");
                    foreach (var shader in shaders)
                    {
                        var slots = shader.Parameters.Where(p => p.Type.TypeKind == TypeKind.Delegate).ToList();
                        if (slots.Count == 0)
                            continue;
                        text.Append("/// <summary>The ").Append(Kind(shader)).Append(" `").Append(shader.Name).Append("` with its functions chosen: `new ")
                            .Append(shader.Name).Append(" { ").Append(slots[0].Name).Append(" = ... }`.</summary>\n");
                        text.Append("[global::Tide.ConfiguredStage]\npublic partial struct ").Append(shader.Name).Append("\n{\n");
                        foreach (var slot in slots)
                            text.Append("    public ").Append(slot.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat)).Append(' ').Append(Escape(slot.Name)).Append(";\n");
                        // It's what a draw takes, as the shader's handle is
                        var vertex = shader.Parameters.FirstOrDefault()?.Type.ToDisplayString(SymbolDisplayFormat.FullyQualifiedFormat) ?? "object";
                        if (Kind(shader) != "compute")
                            text.Append("    public static implicit operator global::Tide.").Append(Kind(shader) == "vert" ? "VertShader<" : "FragShader<").Append(vertex)
                                .Append(">(").Append(shader.Name).Append(" stage) => default;\n");
                        text.Append("}\n");
                    }
                }

                if (group.Key.Length > 0)
                    text.Append("}\n");
                output.AddSource("Tide." + (group.Key.Length == 0 ? "Global" : group.Key) + ".g.cs", text.ToString());
            }
        }

        // What a call passes: everything but what the match hands the command's code.
        static bool IsPayload(IParameterSymbol p)
        {
            if (p.GetAttributes().Any(a => a.AttributeClass?.Name == "SenderAttribute"))
                return false;
            var type = p.Type as INamedTypeSymbol;
            if (type == null)
                return true;
            if (type.ContainingNamespace?.ToDisplayString() == "Tide" && (type.Name == "Entity" || type.Name == "World" || type.Name == "Query"))
                return false;
            if (type.AllInterfaces.Any(i => i.ContainingNamespace?.ToDisplayString() == "Tide" && (i.Name == "IComponent" || i.Name == "ISingleton" || i.Name == "IInput" || i.Name == "IScene")))
                return false;
            // Tide's own singletons and devices (Time, Session, Devices) aren't sent either.
            if (type.ContainingNamespace?.ToDisplayString() == "Tide" && type.DeclaringSyntaxReferences.Length == 0 && type.IsValueType && type.Name != "PlayerID")
                return false;
            return true;
        }

        static string Default(IParameterSymbol p)
        {
            if (!p.HasExplicitDefaultValue)
                return "";
            var syntax = p.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax() as ParameterSyntax;
            return syntax?.Default != null ? " " + syntax.Default : "";
        }

        static string Escape(string name) => SyntaxFacts.GetKeywordKind(name) != SyntaxKind.None ? "@" + name : name;
    }
}
