// The quick fixes for the C# front end's diagnostics: each error says what to write, and where it can be written
// for the user, it is. Also two of C#'s own errors this spelling makes common: a name both Tide and UnityEngine
// have (`Time`, `Debug`, `Random`, `Math`, `Screen`, `Cursor`), and a struct field's initializer on C# 9.

using System.Collections.Generic;
using System.Collections.Immutable;
using System.Composition;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CodeActions;
using Microsoft.CodeAnalysis.CodeFixes;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp.CodeFixes
{
    [ExportCodeFixProvider(LanguageNames.CSharp, Name = "Tide"), Shared]
    public sealed class TideFixes : CodeFixProvider
    {
        public override ImmutableArray<string> FixableDiagnosticIds => ImmutableArray.Create(
            "TCS0004", // a field that isn't public
            "TCS0008", // data declared as a class
            "TCS0011", // a system, handler or view that isn't static
            "TCS0036", // a command without its sender
            "TCS0037", // [Local] on a component
            "TCS0402", // two places sharing one list
            "CS0104",  // a name both Tide and UnityEngine have
            "CS7036",  // a command called by its bare name in the class that declares it
            "CS8773"); // a struct field's initializer on C# 9

        public override FixAllProvider GetFixAllProvider() => WellKnownFixAllProviders.BatchFixer;

        public override async Task RegisterCodeFixesAsync(CodeFixContext context)
        {
            var root = await context.Document.GetSyntaxRootAsync(context.CancellationToken).ConfigureAwait(false);
            foreach (var diagnostic in context.Diagnostics)
            {
                var node = root.FindNode(diagnostic.Location.SourceSpan, false, true);
                switch (diagnostic.Id)
                {
                    case "TCS0004" when node.FirstAncestorOrSelf<FieldDeclarationSyntax>() is FieldDeclarationSyntax field:
                        Register(context, diagnostic, "Make it public", root, field, Public(field));
                        break;
                    case "TCS0008" when node.FirstAncestorOrSelf<ClassDeclarationSyntax>() is ClassDeclarationSyntax data:
                        Register(context, diagnostic, "Make it a struct", root, data, ToStruct(data));
                        break;
                    case "TCS0011" when node.FirstAncestorOrSelf<MethodDeclarationSyntax>() is MethodDeclarationSyntax method:
                        Register(context, diagnostic, "Make it static", root, method,
                            method.AddModifiers(SyntaxFactory.Token(SyntaxKind.StaticKeyword).WithTrailingTrivia(SyntaxFactory.Space)));
                        break;
                    case "TCS0036" when node.FirstAncestorOrSelf<MethodDeclarationSyntax>() is MethodDeclarationSyntax command:
                        Register(context, diagnostic, "Take the player who sent it", root, command, WithSender(command));
                        break;
                    case "TCS0037" when node.FirstAncestorOrSelf<StructDeclarationSyntax>() is StructDeclarationSyntax component:
                        Register(context, diagnostic, "Remove [Local]", root, component, WithoutLocal(component));
                        break;
                    case "TCS0402" when node.FirstAncestorOrSelf<AssignmentExpressionSyntax>() is AssignmentExpressionSyntax assignment:
                        var model = await context.Document.GetSemanticModelAsync(context.CancellationToken).ConfigureAwait(false);
                        var type = model.GetTypeInfo(assignment.Right).Type;
                        if (type != null)
                        {
                            var copy = SyntaxFactory.ParseExpression("new " + type.ToMinimalDisplayString(model, assignment.SpanStart) + "(" + assignment.Right + ")");
                            Register(context, diagnostic, "Copy it", root, assignment.Right, copy.WithTriviaFrom(assignment.Right));
                        }
                        break;
                    case "CS0104":
                        Ambiguous(context, diagnostic, root, node);
                        break;
                    case "CS7036" when node.FirstAncestorOrSelf<InvocationExpressionSyntax>() is InvocationExpressionSyntax call
                                       && call.Expression is IdentifierNameSyntax callee:
                        var semantic = await context.Document.GetSemanticModelAsync(context.CancellationToken).ConfigureAwait(false);
                        var target = semantic.GetSymbolInfo(call).CandidateSymbols.OfType<IMethodSymbol>().FirstOrDefault();
                        if (target != null && target.GetAttributes().Any(a => a.AttributeClass?.Name == "CommandAttribute"))
                        {
                            var qualified = SyntaxFactory.ParseExpression("TideCommands." + callee.Identifier.ValueText).WithTriviaFrom(callee);
                            Register(context, diagnostic, "Call the command", root, callee, qualified);
                        }
                        break;
                    case "CS8773" when node.FirstAncestorOrSelf<VariableDeclaratorSyntax>() is VariableDeclaratorSyntax variable
                                       && variable.Initializer != null && variable.Parent?.Parent is FieldDeclarationSyntax f && f.Parent is StructDeclarationSyntax:
                        Register(context, diagnostic, "Write the default as [Default(...)]", root, f, AsDefault(f, variable));
                        break;
                }
            }
        }

        static void Register(CodeFixContext context, Diagnostic diagnostic, string title, SyntaxNode root, SyntaxNode old, SyntaxNode replacement) =>
            context.RegisterCodeFix(CodeAction.Create(title,
                _ => Task.FromResult(context.Document.WithSyntaxRoot(root.ReplaceNode(old, replacement))), title), diagnostic);

        static FieldDeclarationSyntax Public(FieldDeclarationSyntax field)
        {
            var kept = field.Modifiers.Where(m => !m.IsKind(SyntaxKind.PrivateKeyword) && !m.IsKind(SyntaxKind.InternalKeyword) && !m.IsKind(SyntaxKind.ProtectedKeyword));
            var modifiers = SyntaxFactory.TokenList(new[] { SyntaxFactory.Token(SyntaxKind.PublicKeyword).WithTrailingTrivia(SyntaxFactory.Space) }.Concat(kept));
            if (field.Modifiers.Count == 0)
                return field.WithDeclaration(field.Declaration.WithoutLeadingTrivia()).WithModifiers(modifiers.Replace(modifiers[0], modifiers[0].WithLeadingTrivia(field.GetLeadingTrivia())));
            return field.WithModifiers(modifiers.Replace(modifiers[0], modifiers[0].WithLeadingTrivia(field.Modifiers[0].LeadingTrivia)));
        }

        static StructDeclarationSyntax ToStruct(ClassDeclarationSyntax type) =>
            SyntaxFactory.StructDeclaration(type.AttributeLists, type.Modifiers.Remove(type.Modifiers.FirstOrDefault(m => m.IsKind(SyntaxKind.SealedKeyword))),
                SyntaxFactory.Token(type.Keyword.LeadingTrivia, SyntaxKind.StructKeyword, type.Keyword.TrailingTrivia),
                type.Identifier, type.TypeParameterList, type.BaseList, type.ConstraintClauses, type.OpenBraceToken, type.Members, type.CloseBraceToken, type.SemicolonToken);

        static MethodDeclarationSyntax WithSender(MethodDeclarationSyntax command)
        {
            var sender = SyntaxFactory.ParseParameterList("([Sender] PlayerID sender)").Parameters[0];
            var parameters = command.ParameterList.Parameters;
            // Before any parameter with a default, which C# keeps last.
            int at = parameters.IndexOf(p => p.Default != null);
            return command.WithParameterList(command.ParameterList.WithParameters(at < 0 ? parameters.Add(sender) : parameters.Insert(at, sender)));
        }

        // `[Local] public struct Spark : IComponent` is `public struct Spark : IComponent`: a list left empty goes, its
        // line with it, and the struct keeps the list's leading trivia (its comment)
        static StructDeclarationSyntax WithoutLocal(StructDeclarationSyntax type)
        {
            var leading = type.GetLeadingTrivia();
            var lists = new List<AttributeListSyntax>();
            foreach (var list in type.AttributeLists)
            {
                var kept = list.Attributes.Where(a => a.Name.ToString() != "Local" && a.Name.ToString() != "LocalAttribute"
                                                      && a.Name.ToString() != "Tide.Local" && a.Name.ToString() != "Tide.LocalAttribute").ToList();
                if (kept.Count > 0)
                    lists.Add(list.WithAttributes(SyntaxFactory.SeparatedList(kept)));
            }
            var stripped = type.WithAttributeLists(SyntaxFactory.List(lists));
            return lists.Count == 0 ? stripped.WithLeadingTrivia(leading) : stripped;
        }

        // `public float radius = 20;` on C# 9 is `[Default(20f)] public float radius;`.
        static FieldDeclarationSyntax AsDefault(FieldDeclarationSyntax field, VariableDeclaratorSyntax variable)
        {
            var value = variable.Initializer.Value.ToString();
            var attribute = SyntaxFactory.ParseCompilationUnit("[Default(" + value + ")] class X { }").Members[0].AttributeLists[0];
            var withoutInitializer = field.ReplaceNode(variable, variable.WithInitializer(null).WithTrailingTrivia(variable.Initializer.GetTrailingTrivia()));
            var leading = field.GetLeadingTrivia();
            return withoutInitializer.WithoutLeadingTrivia()
                .WithAttributeLists(withoutInitializer.AttributeLists.Insert(0, attribute.WithLeadingTrivia(leading).WithTrailingTrivia(SyntaxFactory.Space)));
        }

        // `Time` meaning both Tide.Time and UnityEngine.Time: say which, once for the file, with a using alias.
        static void Ambiguous(CodeFixContext context, Diagnostic diagnostic, SyntaxNode root, SyntaxNode node)
        {
            if (!(node is IdentifierNameSyntax name) || !(root is CompilationUnitSyntax unit))
                return;
            // Inside a namespace, a using written in it is read before the file's: `using Tide;` there makes every
            // name Tide and UnityEngine share Tide's, with no alias for each
            var tide = unit.Usings.FirstOrDefault(u => u.Alias == null && u.StaticKeyword.IsKind(SyntaxKind.None) && u.Name.ToString() == "Tide");
            var space0 = node.FirstAncestorOrSelf<NamespaceDeclarationSyntax>();
            if (tide != null && space0 != null)
            {
                const string prefer = "Prefer Tide's names in this namespace";
                context.RegisterCodeFix(CodeAction.Create(prefer, _ =>
                {
                    var moved = unit.RemoveNode(tide, SyntaxRemoveOptions.KeepNoTrivia);
                    var target = moved.DescendantNodes().OfType<NamespaceDeclarationSyntax>().First(n => n.Name.ToString() == space0.Name.ToString());
                    // Indented as the namespace's members are, with a line between it and them
                    var indent = target.Members.FirstOrDefault()?.GetLeadingTrivia().LastOrDefault(t => t.IsKind(SyntaxKind.WhitespaceTrivia)) ?? SyntaxFactory.Whitespace("    ");
                    var newline = unit.DescendantTrivia().FirstOrDefault(t => t.IsKind(SyntaxKind.EndOfLineTrivia));
                    if (newline.IsKind(SyntaxKind.None)) newline = SyntaxFactory.EndOfLine("\n");
                    var inside = SyntaxFactory.UsingDirective(SyntaxFactory.ParseName("Tide")).NormalizeWhitespace()
                        .WithLeadingTrivia(indent).WithTrailingTrivia(newline, newline);
                    return Task.FromResult(context.Document.WithSyntaxRoot(moved.ReplaceNode(target, target.WithUsings(target.Usings.Insert(0, inside)))));
                }, prefer), diagnostic);
            }
            foreach (var space in new[] { "Tide", "UnityEngine" })
            {
                var title = $"Use {space}'s {name.Identifier.Text} in this file";
                var alias = SyntaxFactory.UsingDirective(SyntaxFactory.NameEquals(name.Identifier.Text), SyntaxFactory.ParseName(space + "." + name.Identifier.Text))
                    .NormalizeWhitespace().WithTrailingTrivia(SyntaxFactory.ElasticCarriageReturnLineFeed);
                context.RegisterCodeFix(CodeAction.Create(title,
                    _ => Task.FromResult(context.Document.WithSyntaxRoot(unit.AddUsings(alias))), title), diagnostic);
            }
        }
    }
}
