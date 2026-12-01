// Game C# in, Tide out. The C# has compiled already (its errors are C#'s); this walks its syntax with the semantic
// model and writes the same game in Tide, or says, at the C# line, what can't be lowered and what to write instead.

using System;
using System.Collections.Generic;
using System.Globalization;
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
        public LoweringResult(string tide, IReadOnlyList<LoweringDiagnostic> diagnostics)
        {
            Tide = tide;
            Diagnostics = diagnostics;
        }

        public string Tide { get; }
        public IReadOnlyList<LoweringDiagnostic> Diagnostics { get; }
    }

    public sealed class Lowerer
    {
        readonly Compilation compilation;
        readonly List<LoweringDiagnostic> diagnostics = new List<LoweringDiagnostic>();
        readonly StringBuilder output = new StringBuilder();
        readonly SortedDictionary<string, string> helpers = new SortedDictionary<string, string>(StringComparer.Ordinal);
        readonly Queue<IMethodSymbol> pendingFunctions = new Queue<IMethodSymbol>();
        readonly HashSet<IMethodSymbol> queuedFunctions = new HashSet<IMethodSymbol>(SymbolEqualityComparer.Default);

        readonly INamedTypeSymbol component, singleton, eventType, input, scene;
        readonly INamedTypeSymbol systemAttribute, onAttribute, viewAttribute, withAttribute, withoutAttribute;
        readonly INamedTypeSymbol defaultAttribute, positionAttribute, localAttribute, entity;

        SemanticModel model;
        IParameterSymbol entityParameter;
        HashSet<ISymbol> mutableLocals = new HashSet<ISymbol>(SymbolEqualityComparer.Default);

        Lowerer(Compilation compilation)
        {
            this.compilation = compilation;
            component = Type("Tide.IComponent");
            singleton = Type("Tide.ISingleton");
            eventType = Type("Tide.IEvent");
            input = Type("Tide.IInput");
            scene = Type("Tide.IScene");
            systemAttribute = Type("Tide.SystemAttribute");
            onAttribute = Type("Tide.OnAttribute");
            viewAttribute = Type("Tide.ViewAttribute");
            withAttribute = Type("Tide.WithAttribute");
            withoutAttribute = Type("Tide.WithoutAttribute");
            defaultAttribute = Type("Tide.DefaultAttribute");
            positionAttribute = Type("Tide.PositionAttribute");
            localAttribute = Type("Tide.LocalAttribute");
            entity = Type("Tide.Entity");
        }

        INamedTypeSymbol Type(string name) =>
            compilation.GetTypeByMetadataName(name) ?? throw new InvalidOperationException($"{name} isn't referenced: game C# compiles against Tide's API");

        public static LoweringResult Lower(Compilation compilation)
        {
            var lowerer = new Lowerer(compilation);
            lowerer.Run();
            return new LoweringResult(lowerer.output.ToString().Replace("\r\n", "\n"), lowerer.diagnostics);
        }

        // Plain structs (no marker interface) are Tide's only where lowered code uses them, as functions are.
        readonly Queue<INamedTypeSymbol> pendingStructs = new Queue<INamedTypeSymbol>();
        readonly HashSet<INamedTypeSymbol> queuedStructs = new HashSet<INamedTypeSymbol>(SymbolEqualityComparer.Default);

        void Run()
        {
            foreach (var tree in compilation.SyntaxTrees)
            {
                model = compilation.GetSemanticModel(tree);
                foreach (var type in tree.GetRoot().DescendantNodes().OfType<TypeDeclarationSyntax>())
                {
                    if (model.GetDeclaredSymbol(type) is not INamedTypeSymbol symbol)
                        continue;
                    if (type is StructDeclarationSyntax structure)
                    {
                        if (IsMarked(symbol))
                            Data(structure, symbol);
                    }
                    else if (type is ClassDeclarationSyntax)
                        Code(type, symbol);
                    else
                        Report(type.Identifier, "TCS0001", $"`{type.Identifier.Text}` is a {type.Keyword.Text}: game data is a struct, and game code is static methods in a class");
                }
            }
            while (pendingFunctions.Count > 0 || pendingStructs.Count > 0)
            {
                if (pendingFunctions.Count > 0)
                {
                    var function = pendingFunctions.Dequeue();
                    foreach (var reference in function.DeclaringSyntaxReferences)
                    {
                        model = compilation.GetSemanticModel(reference.SyntaxTree);
                        Function((MethodDeclarationSyntax)reference.GetSyntax());
                    }
                    continue;
                }
                var structure = pendingStructs.Dequeue();
                foreach (var reference in structure.DeclaringSyntaxReferences)
                {
                    model = compilation.GetSemanticModel(reference.SyntaxTree);
                    Data((StructDeclarationSyntax)reference.GetSyntax(), structure);
                }
            }
            foreach (var helper in helpers.Values)
            {
                output.AppendLine();
                output.Append(helper);
            }
        }

        // ---- Data: components, singletons, events, inputs, scenes, structs ----

        void Data(StructDeclarationSyntax syntax, INamedTypeSymbol symbol)
        {
            string kind =
                Implements(symbol, component) ? "component" :
                Implements(symbol, singleton) ? "singleton" :
                Implements(symbol, eventType) ? "event" :
                Implements(symbol, input) ? "input" :
                Implements(symbol, scene) ? "scene" : "struct";
            bool local = HasAttribute(symbol, localAttribute);
            if (local && kind != "component" && kind != "singleton")
                Report(syntax.Identifier, "TCS0002", $"[Local] on a {kind}: only components and singletons can be this machine's own");

            var fields = symbol.GetMembers().OfType<IFieldSymbol>().Where(f => !f.IsStatic && !f.IsConst && !f.IsImplicitlyDeclared).ToList();
            var methods = syntax.Members.OfType<MethodDeclarationSyntax>().ToList();
            foreach (var constructor in syntax.Members.OfType<ConstructorDeclarationSyntax>())
                Report(constructor.Identifier, "TCS0003", $"`{symbol.Name}` has a constructor. A Tide value is made from its fields: give a field its default with [Default(...)], and set the others where the value is made: `new {symbol.Name} {{ ... }}`");

            Separate();
            string header = (local ? "local " : "") + kind + " " + symbol.Name;
            if (fields.Count == 0 && methods.Count == 0)
            {
                output.AppendLine(header + " { }");
                return;
            }
            output.AppendLine(header);
            output.AppendLine("{");
            foreach (var field in fields)
                Field(field);
            foreach (var method in methods)
            {
                output.AppendLine();
                Method(method, kind);
            }
            output.AppendLine("}");
        }

        void Field(IFieldSymbol field)
        {
            var syntax = (VariableDeclaratorSyntax)field.DeclaringSyntaxReferences[0].GetSyntax();
            if (field.DeclaredAccessibility != Accessibility.Public)
                Report(syntax.Identifier, "TCS0004", $"`{field.Name}` isn't public. Make it `public`: views and Unity scripts read a component's fields, and Tide has no private fields");
            if (syntax.Initializer != null)
                Report(syntax.Initializer, "TCS0005", $"A field initializer needs a newer C# than Unity's 9. Write the default as an attribute: [Default({syntax.Initializer.Value})]");

            var text = new StringBuilder("    ");
            if (HasAttribute(field, positionAttribute))
                text.Append("[Position] ");
            if (HasAttribute(field, localAttribute))
                text.Append("local ");
            text.Append(TypeName(field.Type, syntax)).Append(' ').Append(field.Name);
            var def = field.GetAttributes().FirstOrDefault(a => Same(a.AttributeClass, defaultAttribute));
            if (def != null)
                text.Append(" = ").Append(DefaultValue(field, def, syntax));
            output.AppendLine(text.Append(';').ToString());
        }

        string DefaultValue(IFieldSymbol field, AttributeData attribute, SyntaxNode at)
        {
            var args = attribute.ConstructorArguments;
            var values = args.Length == 1 && args[0].Kind == TypedConstantKind.Array
                ? args[0].Values.Select(v => v.Value).ToList()
                : args.Select(v => v.Value).ToList();
            string type = TypeName(field.Type, at);
            int wanted = type switch { "float2" => 2, "float3" => 3, "float4" => 4, "Color" => 4, _ => 1 };
            if (values.Count != wanted && !(type == "Color" && values.Count == 3))
            {
                Report(at, "TCS0006", $"`{field.Name}` is a {type}, which takes {wanted} number{(wanted == 1 ? "" : "s")} in [Default(...)], and this gives {values.Count}");
                return "0";
            }
            if (wanted == 1)
            {
                var value = values[0];
                switch (field.Type.SpecialType)
                {
                    case SpecialType.System_Single when value is float || value is int:
                        return Number(Convert.ToSingle(value, CultureInfo.InvariantCulture));
                    case SpecialType.System_Int32 when value is int i:
                        return i.ToString(CultureInfo.InvariantCulture);
                    case SpecialType.System_Boolean when value is bool b:
                        return b ? "true" : "false";
                }
                Report(at, "TCS0007", $"`{field.Name}` is a {type}, and [Default({Show(value)})] isn't one. Give it a {type}: {Example(field.Type)}");
                return "0";
            }
            return type + "(" + string.Join(", ", values.Select(v => Number(Convert.ToSingle(v, CultureInfo.InvariantCulture)))) + ")";
        }

        static string Show(object value) => value is bool b ? (b ? "true" : "false") : value is float f ? Number(f) + "f" : Convert.ToString(value, CultureInfo.InvariantCulture);

        static string Example(ITypeSymbol type) => type.SpecialType switch
        {
            SpecialType.System_Single => "[Default(1f)]",
            SpecialType.System_Int32 => "[Default(1)]",
            SpecialType.System_Boolean => "[Default(true)]",
            _ => "[Default(...)]",
        };

        void Method(MethodDeclarationSyntax syntax, string kind)
        {
            var symbol = model.GetDeclaredSymbol(syntax);
            entityParameter = null;
            if (kind == "input" && symbol.Name == "Sample")
            {
                output.AppendLine("    Sample(" + Parameters(symbol.Parameters, syntax) + ")");
                Body(syntax, 1);
                return;
            }
            string mut = WritesOwnFields(syntax, symbol) ? "mut " : "";
            output.AppendLine("    " + mut + TypeName(symbol.ReturnType, syntax) + " " + symbol.Name + "(" + Parameters(symbol.Parameters, syntax) + ")");
            Body(syntax, 1);
        }

        bool WritesOwnFields(MethodDeclarationSyntax syntax, IMethodSymbol method) =>
            Writes(syntax).Any(target => model.GetSymbolInfo(Root(target)).Symbol is IFieldSymbol f && Same(f.ContainingType, method.ContainingType) && !f.IsStatic);

        // ---- Code: systems, handlers, views and the functions they reach ----

        void Code(TypeDeclarationSyntax syntax, INamedTypeSymbol symbol)
        {
            if (symbol.AllInterfaces.Any(i => Same(i, component) || Same(i, singleton) || Same(i, eventType) || Same(i, input) || Same(i, scene)))
            {
                Report(syntax.Identifier, "TCS0008", $"`{symbol.Name}` is a class. Tide's values are copied whole, which a class isn't: make it a struct");
                return;
            }
            foreach (var method in syntax.Members.OfType<MethodDeclarationSyntax>())
            {
                var m = model.GetDeclaredSymbol(method);
                bool system = HasAttribute(m, systemAttribute), on = HasAttribute(m, onAttribute), view = HasAttribute(m, viewAttribute);
                int kinds = (system ? 1 : 0) + (on ? 1 : 0) + (view ? 1 : 0);
                if (kinds == 0)
                {
                    if (HasAttribute(m, withAttribute) || HasAttribute(m, withoutAttribute))
                        Report(method.Identifier, "TCS0009", $"[With] and [Without] filter the entities a [System], [On] or [View] runs for, and `{m.Name}` is none of those");
                    continue;
                }
                if (kinds > 1)
                {
                    Report(method.Identifier, "TCS0010", $"`{m.Name}` is marked as more than one of [System], [On] and [View]. Each is its own kind of code: split it into one method each, calling a shared helper");
                    continue;
                }
                if (!m.IsStatic)
                {
                    Report(method.Identifier, "TCS0011", $"`{m.Name}` isn't static. Systems, handlers and views belong to no object: make it `static`");
                    continue;
                }
                if (!m.ReturnsVoid)
                {
                    Report(method.ReturnType, "TCS0012", $"`{m.Name}` returns a value, which nothing would read. Make it `void`");
                    continue;
                }
                Entry(method, m, system ? "system" : on ? "event" : "view");
            }
        }

        void Entry(MethodDeclarationSyntax syntax, IMethodSymbol method, string kind)
        {
            entityParameter = method.Parameters.FirstOrDefault(p => Same(p.Type, entity));
            var parameters = method.Parameters.Where(p => !Same(p.Type, entity)).ToList();
            string head = kind;
            if (kind == "event")
            {
                var handled = parameters.FirstOrDefault(p => Implements(p.Type, eventType));
                if (handled == null)
                {
                    Report(syntax.Identifier, "TCS0013", $"`{method.Name}` is an [On] handler with no event. Its event is its first parameter of an event type, as `{method.Name}(Hit hit, ...)`");
                    return;
                }
                parameters.Remove(handled);
                head = "event(" + handled.Type.Name + (Reads(syntax, handled) ? " " + handled.Name : "") + ")";
            }
            foreach (var p in parameters)
            {
                if (!IsMarked(p.Type) && !(p.Type is INamedTypeSymbol t && IsTideApi(t)))
                {
                    Report(p.DeclaringSyntaxReferences[0].GetSyntax(), "TCS0017", $"`{p.Name}` is a {p.Type.Name}, which Tide can't hand a {kind}: its parameters are components, singletons, the input and Tide's own (Time, Session, Devices). Keep the value in a component or a singleton and take that");
                    return;
                }
            }
            var list = new List<string>();
            if (parameters.Count > 0)
                list.Add(Parameters(parameters, syntax));
            list.AddRange(Filters(method, withAttribute, "with"));
            list.AddRange(Filters(method, withoutAttribute, "without"));

            Separate();
            output.AppendLine(head + " " + method.Name + "(" + string.Join(", ", list) + ")");
            Body(syntax, 0);
        }

        IEnumerable<string> Filters(IMethodSymbol method, INamedTypeSymbol attribute, string word)
        {
            foreach (var a in method.GetAttributes().Where(a => Same(a.AttributeClass, attribute)))
            {
                if (a.ConstructorArguments.Length == 1 && a.ConstructorArguments[0].Value is INamedTypeSymbol t)
                {
                    if (!Implements(t, component) && !Implements(t, scene))
                    {
                        Report(a.ApplicationSyntaxReference.GetSyntax(), "TCS0014", $"[{(word == "with" ? "With" : "Without")}(typeof({t.Name}))] filters by a component or a scene, and `{t.Name}` is neither (a component is a struct that implements IComponent)");
                        continue;
                    }
                    yield return word + " " + t.Name;
                }
            }
        }

        void Function(MethodDeclarationSyntax syntax)
        {
            var symbol = model.GetDeclaredSymbol(syntax);
            entityParameter = null;
            Separate();
            output.AppendLine(TypeName(symbol.ReturnType, syntax) + " " + symbol.Name + "(" + Parameters(symbol.Parameters, syntax) + ")");
            Body(syntax, 0);
        }

        string Parameters(IEnumerable<IParameterSymbol> parameters, SyntaxNode at)
        {
            var list = new List<string>();
            foreach (var p in parameters)
            {
                string modifier = p.RefKind switch
                {
                    RefKind.Ref => "mut ",
                    RefKind.Out => "out ",
                    _ => "",
                };
                list.Add(modifier + TypeName(p.Type, at) + " " + p.Name);
            }
            return string.Join(", ", list);
        }

        void Body(BaseMethodDeclarationSyntax syntax, int depth)
        {
            mutableLocals = new HashSet<ISymbol>(SymbolEqualityComparer.Default);
            foreach (var target in Writes(syntax))
            {
                var symbol = model.GetSymbolInfo(Root(target)).Symbol;
                if (symbol is ILocalSymbol)
                    mutableLocals.Add(symbol);
                else if (symbol is IParameterSymbol p && p.RefKind == RefKind.None && !Same(p.Type, entity))
                    Report(target, "TCS0015", $"`{p.Name}` is a parameter, and Tide's parameters don't change: copy it into a local first (`var {p.Name}Copy = {p.Name};`), or take it as `ref` to change the caller's");
                // Writing an `in` parameter is C#'s own error (CS8332), reported before lowering.
            }

            Line(depth, "{");
            if (syntax.ExpressionBody != null)
            {
                bool returns = model.GetDeclaredSymbol(syntax) is IMethodSymbol m && !m.ReturnsVoid;
                Line(depth + 1, (returns ? "return " : "") + Expression(syntax.ExpressionBody.Expression) + ";");
            }
            else if (syntax.Body != null)
                foreach (var statement in syntax.Body.Statements)
                    Statement(statement, depth + 1);
            Line(depth, "}");
        }

        // Every place the code writes: assigned, incremented, passed by ref or out.
        IEnumerable<ExpressionSyntax> Writes(SyntaxNode body)
        {
            foreach (var node in body.DescendantNodes())
            {
                switch (node)
                {
                    case AssignmentExpressionSyntax a when a.Parent is not InitializerExpressionSyntax:
                        yield return a.Left;
                        break;
                    case PrefixUnaryExpressionSyntax u when u.IsKind(SyntaxKind.PreIncrementExpression) || u.IsKind(SyntaxKind.PreDecrementExpression):
                        yield return u.Operand;
                        break;
                    case PostfixUnaryExpressionSyntax u when u.IsKind(SyntaxKind.PostIncrementExpression) || u.IsKind(SyntaxKind.PostDecrementExpression):
                        yield return u.Operand;
                        break;
                    case ArgumentSyntax arg when !arg.RefKindKeyword.IsKind(SyntaxKind.None) && arg.Expression is not DeclarationExpressionSyntax:
                        yield return arg.Expression;
                        break;
                }
            }
        }

        static ExpressionSyntax Root(ExpressionSyntax e)
        {
            while (true)
            {
                switch (e)
                {
                    case MemberAccessExpressionSyntax m: e = m.Expression; continue;
                    case ElementAccessExpressionSyntax el: e = el.Expression; continue;
                    case ParenthesizedExpressionSyntax p: e = p.Expression; continue;
                    default: return e;
                }
            }
        }

        bool Reads(SyntaxNode body, IParameterSymbol parameter) =>
            body.DescendantNodes().OfType<IdentifierNameSyntax>().Any(id => Same(model.GetSymbolInfo(id).Symbol, parameter));

        // ---- Statements ----

        void Statement(StatementSyntax s, int depth)
        {
            switch (s)
            {
                case BlockSyntax block:
                    Line(depth, "{");
                    foreach (var inner in block.Statements)
                        Statement(inner, depth + 1);
                    Line(depth, "}");
                    break;
                case IfStatementSyntax i:
                    Embedded("if (" + Expression(i.Condition) + ")", i.Statement, depth);
                    for (var e = i.Else; e != null;)
                    {
                        if (e.Statement is IfStatementSyntax elseIf)
                        {
                            Embedded("else if (" + Expression(elseIf.Condition) + ")", elseIf.Statement, depth);
                            e = elseIf.Else;
                        }
                        else
                        {
                            Embedded("else", e.Statement, depth);
                            e = null;
                        }
                    }
                    break;
                case WhileStatementSyntax w:
                    Embedded("while (" + Expression(w.Condition) + ")", w.Statement, depth);
                    break;
                case ForStatementSyntax f:
                    string init = f.Declaration != null ? Declaration(f.Declaration, allowMut: false) : string.Join(", ", f.Initializers.Select(Expression));
                    Embedded("for (" + init + "; " + (f.Condition != null ? Expression(f.Condition) : "") + "; " + string.Join(", ", f.Incrementors.Select(Expression)) + ")", f.Statement, depth);
                    break;
                case ForEachStatementSyntax fe:
                    Embedded("foreach (var " + fe.Identifier.Text + " in " + Expression(fe.Expression) + ")", fe.Statement, depth);
                    break;
                default:
                    var inline = Simple(s);
                    if (inline != null)
                        Line(depth, inline);
                    break;
            }
        }

        // A statement that fits on one line, or null after reporting why it can't be lowered.
        string Simple(StatementSyntax s)
        {
            switch (s)
            {
                case ExpressionStatementSyntax e:
                    return Expression(e.Expression) + ";";
                case LocalDeclarationStatementSyntax d:
                    return Declaration(d.Declaration, allowMut: true) + ";";
                case ReturnStatementSyntax r:
                    return r.Expression == null ? "return;" : "return " + Expression(r.Expression) + ";";
                case BreakStatementSyntax _:
                    return "break;";
                case ContinueStatementSyntax _:
                    return "continue;";
                default:
                    Report(s, "TCS0100", $"A `{s.Kind()}` can't be lowered to Tide by this prototype yet");
                    return null;
            }
        }

        void Embedded(string head, StatementSyntax body, int depth)
        {
            if (body is BlockSyntax block)
            {
                Line(depth, head);
                Statement(block, depth);
                return;
            }
            var inline = body is IfStatementSyntax || body is WhileStatementSyntax || body is ForStatementSyntax || body is ForEachStatementSyntax ? null : Simple(body);
            if (inline != null)
            {
                Line(depth, head + " " + inline);
                return;
            }
            Line(depth, head);
            Line(depth, "{");
            Statement(body, depth + 1);
            Line(depth, "}");
        }

        string Declaration(VariableDeclarationSyntax d, bool allowMut)
        {
            var parts = new List<string>();
            foreach (var v in d.Variables)
            {
                var local = model.GetDeclaredSymbol(v);
                bool mut = allowMut && mutableLocals.Contains(local);
                var localType = ((ILocalSymbol)local).Type;
                // Tide's `[]` takes its type from where it goes, so a `var` list says its type.
                bool listVar = d.Type.IsVar && v.Initializer?.Value is BaseObjectCreationExpressionSyntax && TypeName(localType, d.Type).StartsWith("List<", StringComparison.Ordinal);
                string type = d.Type.IsVar && !listVar ? "var" : TypeName(localType, d.Type);
                string text = (mut ? "mut " : "") + type + " " + v.Identifier.Text;
                if (v.Initializer != null)
                    text += " = " + Expression(v.Initializer.Value);
                parts.Add(text);
            }
            if (parts.Count > 1)
                Report(d, "TCS0101", "Declare one local per statement: Tide declares them one at a time");
            return parts[0];
        }

        // ---- Expressions ----

        string Expression(ExpressionSyntax e)
        {
            switch (e)
            {
                case LiteralExpressionSyntax literal:
                    return Literal(literal);
                case ParenthesizedExpressionSyntax p:
                    return "(" + Expression(p.Expression) + ")";
                case BinaryExpressionSyntax b:
                    return Expression(b.Left) + " " + b.OperatorToken.Text + " " + Expression(b.Right);
                case AssignmentExpressionSyntax a:
                    return Expression(a.Left) + " " + a.OperatorToken.Text + " " + Expression(a.Right);
                case PrefixUnaryExpressionSyntax u:
                    return u.OperatorToken.Text + Expression(u.Operand);
                case PostfixUnaryExpressionSyntax u:
                    return Expression(u.Operand) + u.OperatorToken.Text;
                case ConditionalExpressionSyntax c:
                    return Expression(c.Condition) + " ? " + Expression(c.WhenTrue) + " : " + Expression(c.WhenFalse);
                case IdentifierNameSyntax id:
                    return Identifier(id);
                case MemberAccessExpressionSyntax m:
                    return MemberAccess(m);
                case InvocationExpressionSyntax call:
                    return Invocation(call);
                case BaseObjectCreationExpressionSyntax creation:
                    return Creation(creation);
                case DefaultExpressionSyntax _:
                    return "default";
                case ElementAccessExpressionSyntax el:
                    return Expression(el.Expression) + "[" + string.Join(", ", el.ArgumentList.Arguments.Select(a => Expression(a.Expression))) + "]";
                case PredefinedTypeSyntax t:
                    return t.Keyword.Text;
                default:
                    Report(e, "TCS0102", $"A `{e.Kind()}` can't be lowered to Tide by this prototype yet");
                    return "0";
            }
        }

        string Literal(LiteralExpressionSyntax literal)
        {
            switch (literal.Kind())
            {
                case SyntaxKind.NumericLiteralExpression:
                    return literal.Token.Value switch
                    {
                        float f => Number(f),
                        double d => Number(d),
                        _ => literal.Token.Text.TrimEnd('u', 'U', 'l', 'L'),
                    };
                case SyntaxKind.TrueLiteralExpression:
                    return "true";
                case SyntaxKind.FalseLiteralExpression:
                    return "false";
                case SyntaxKind.DefaultLiteralExpression:
                    return "default";
                case SyntaxKind.StringLiteralExpression:
                    return literal.Token.Text;
                case SyntaxKind.CharacterLiteralExpression:
                    return literal.Token.Text;
                default:
                    Report(literal, "TCS0103", $"`{literal}` has no Tide value: Tide has no null. An entity that's none is `default`, and a value that may be missing is `T?`");
                    return "default";
            }
        }

        static string Number(float f)
        {
            var text = f.ToString("R", CultureInfo.InvariantCulture);
            return text.Contains("E") ? ((double)f).ToString("0.0###########", CultureInfo.InvariantCulture) : text;
        }

        static string Number(double d) => d.ToString("R", CultureInfo.InvariantCulture);

        string Identifier(IdentifierNameSyntax id)
        {
            var symbol = model.GetSymbolInfo(id).Symbol;
            if (symbol is IParameterSymbol p && Same(p, entityParameter))
                return "this";
            return id.Identifier.Text;
        }

        string MemberAccess(MemberAccessExpressionSyntax m)
        {
            var symbol = model.GetSymbolInfo(m).Symbol;
            if (symbol != null && IsUnity(symbol.ContainingType))
                return UnityMember(m, symbol);
            return Expression(m.Expression) + "." + m.Name.Identifier.Text;
        }

        string Invocation(InvocationExpressionSyntax call)
        {
            if (model.GetSymbolInfo(call).Symbol is not IMethodSymbol method)
            {
                Report(call, "TCS0104", $"`{call.Expression}` names no one method here");
                return "0";
            }
            var args = string.Join(", ", call.ArgumentList.Arguments.Select(Argument));
            var receiver = call.Expression as MemberAccessExpressionSyntax;
            if (IsUnity(method.ContainingType))
                return UnityCall(call, method, call.ArgumentList.Arguments.Select(a => Expression(a.Expression)).ToList());
            if (IsTideApi(method.ContainingType))
            {
                if (method.ContainingType.Name == "Match" || receiver == null)
                    return method.Name + "(" + args + ")";
                return Expression(receiver.Expression) + "." + method.Name + "(" + args + ")";
            }
            if (method.DeclaringSyntaxReferences.Length > 0)
            {
                if (method.IsStatic)
                {
                    if (queuedFunctions.Add(method.OriginalDefinition) && !IsEntry(method))
                        pendingFunctions.Enqueue(method.OriginalDefinition);
                    if (IsEntry(method))
                        Report(call, "TCS0105", $"`{method.Name}` is a system, handler or view: Tide runs it, and code doesn't call it. Move what both need into a helper method and call that");
                    return method.Name + "(" + args + ")";
                }
                return (receiver != null ? Expression(receiver.Expression) + "." : "") + method.Name + "(" + args + ")";
            }
            Report(call, "TCS0106", $"`{method.ContainingType.ToDisplayString()}.{method.Name}` isn't available in Tide code: it's .NET's, which match code can't reach (it runs in C, on every machine alike). Write it with Tide's or Unity's mapped APIs");
            return "0";
        }

        bool IsEntry(IMethodSymbol m) => HasAttribute(m, systemAttribute) || HasAttribute(m, onAttribute) || HasAttribute(m, viewAttribute);

        string Argument(ArgumentSyntax a)
        {
            string name = a.NameColon != null ? a.NameColon.Name.Identifier.Text + ": " : "";
            if (a.RefKindKeyword.IsKind(SyntaxKind.OutKeyword))
            {
                if (a.Expression is DeclarationExpressionSyntax decl && decl.Designation is SingleVariableDesignationSyntax single)
                    return name + "out " + (decl.Type.IsVar ? "var" : TypeName(model.GetTypeInfo(decl.Type).Type, decl)) + " " + single.Identifier.Text;
                return name + "out " + Expression(a.Expression);
            }
            return name + Expression(a.Expression);
        }

        string Creation(BaseObjectCreationExpressionSyntax creation)
        {
            var type = model.GetTypeInfo(creation).Type as INamedTypeSymbol;
            if (type == null)
            {
                Report(creation, "TCS0107", "The type made here isn't known");
                return "default";
            }
            var args = creation.ArgumentList?.Arguments ?? default;
            if (type.IsGenericType && type.ConstructedFrom.ToDisplayString() == "System.Collections.Generic.List<T>")
            {
                // A new list is empty, and one made from another is a copy of it: what assigning a list is in Tide.
                if (args.Count == 0 && creation.Initializer == null)
                    return "[]";
                if (args.Count == 1 && model.GetTypeInfo(args[0].Expression).Type is INamedTypeSymbol from && Same(from, type))
                    return Expression(args[0].Expression);
                Report(creation, "TCS0111", "A list is made empty, `new List<T>()`, or as a copy of another, `new List<T>(other)`; add elements after");
                return "[]";
            }
            if (IsUnity(type))
            {
                if (creation.Initializer != null)
                    Report(creation.Initializer, "TCS0108", $"Set a {type.Name}'s parts through its constructor: `new {type.Name}(...)`");
                return TypeName(type, creation) + "(" + string.Join(", ", args.Select(a => Expression(a.Expression))) + ")";
            }
            if (args.Count > 0)
            {
                Report(creation, "TCS0109", $"Tide values have no constructors: set `{type.Name}`'s fields by name instead, as `new {type.Name} {{ field = value }}`");
                return "default";
            }
            string name = TypeName(type, creation);
            var inits = creation.Initializer?.Expressions ?? default;
            if (inits.Count == 0)
                return creation.Parent is ArgumentSyntax arg && IsSpawnArgument(arg) ? name : name + " { }";
            var fields = new List<string>();
            foreach (var init in inits)
            {
                if (init is AssignmentExpressionSyntax a && a.Left is IdentifierNameSyntax field)
                    fields.Add(field.Identifier.Text + " = " + Expression(a.Right));
                else
                    Report(init, "TCS0110", "Set fields by name here: `field = value`");
            }
            return name + " { " + string.Join(", ", fields) + " }";
        }

        bool IsSpawnArgument(ArgumentSyntax arg) =>
            arg.Parent?.Parent is InvocationExpressionSyntax call && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && IsTideApi(m.ContainingType) && m.Name == "Spawn";

        // ---- Unity's API, mapped ----

        static readonly Dictionary<string, string> Colors = new Dictionary<string, string>
        {
            ["red"] = "Color(1, 0, 0, 1)",
            ["green"] = "Color(0, 1, 0, 1)",
            ["blue"] = "Color(0, 0, 1, 1)",
            ["white"] = "Color(1, 1, 1, 1)",
            ["black"] = "Color(0, 0, 0, 1)",
            ["yellow"] = "Color(1, 0.92156863, 0.015686275, 1)",
            ["cyan"] = "Color(0, 1, 1, 1)",
            ["magenta"] = "Color(1, 0, 1, 1)",
            ["gray"] = "Color(0.5, 0.5, 0.5, 1)",
            ["grey"] = "Color(0.5, 0.5, 0.5, 1)",
            ["clear"] = "Color(0, 0, 0, 0)",
        };

        static readonly Dictionary<string, string> Vector2Constants = new Dictionary<string, string>
        {
            ["zero"] = "float2(0, 0)",
            ["one"] = "float2(1, 1)",
            ["up"] = "float2(0, 1)",
            ["down"] = "float2(0, -1)",
            ["left"] = "float2(-1, 0)",
            ["right"] = "float2(1, 0)",
        };

        string UnityMember(MemberAccessExpressionSyntax m, ISymbol symbol)
        {
            string type = symbol.ContainingType.Name, name = symbol.Name;
            if (type == "Color" && symbol.IsStatic && Colors.TryGetValue(name, out var color))
                return color;
            if (type == "Vector2" && symbol.IsStatic && Vector2Constants.TryGetValue(name, out var constant))
                return constant;
            if (type == "Mathf" && name == "PI")
                return "3.1415927";
            if (!symbol.IsStatic)
            {
                if ((type == "Vector2" && (name == "x" || name == "y")) || (type == "Color" && (name == "r" || name == "g" || name == "b" || name == "a")))
                    return Expression(m.Expression) + "." + name;
                if (type == "Vector2" && name == "normalized")
                    return Helper("UnityVector2Normalized", Vector2Normalized) + "(" + Expression(m.Expression) + ")";
                if (type == "Vector2" && name == "magnitude")
                    return "Math.Length(" + Expression(m.Expression) + ")";
                if (type == "Vector2" && name == "sqrMagnitude")
                    return "Math.Dot(" + Expression(m.Expression) + ", " + Expression(m.Expression) + ")";
            }
            Report(m.Name, "TCS0200", $"`{type}.{name}` isn't mapped to Tide by this prototype yet");
            return "0";
        }

        string UnityCall(InvocationExpressionSyntax call, IMethodSymbol method, List<string> args)
        {
            string type = method.ContainingType.Name, name = method.Name;
            if (type == "Mathf")
            {
                switch (name)
                {
                    case "Abs": case "Min": case "Max": case "Sqrt": case "Sin": case "Cos":
                        return "Math." + name + "(" + string.Join(", ", args) + ")";
                    case "Sign":
                        return Helper("UnityMathfSign", MathfSign) + "(" + args[0] + ")";
                    case "Clamp":
                        return Helper("UnityMathfClamp", MathfClamp) + "(" + string.Join(", ", args) + ")";
                    case "Clamp01":
                        return Helper("UnityMathfClamp", MathfClamp) + "(" + args[0] + ", 0, 1)";
                    case "Lerp":
                        Helper("UnityMathfClamp", MathfClamp);
                        return Helper("UnityMathfLerp", MathfLerp) + "(" + string.Join(", ", args) + ")";
                }
            }
            if (type == "Vector2")
            {
                switch (name)
                {
                    case "Dot":
                        return "Math.Dot(" + string.Join(", ", args) + ")";
                    case "Distance":
                        return "Math.Length(" + args[0] + " - " + args[1] + ")";
                }
            }
            Report(call, "TCS0201", $"`{type}.{name}` isn't mapped to Tide by this prototype yet");
            return "0";
        }

        string Helper(string name, string code)
        {
            helpers[name] = code;
            return name;
        }

        const string Vector2Normalized =
            "// Unity's Vector2.normalized: the vector over its length, or zero when its length is 1e-5 or less.\n" +
            "float2 UnityVector2Normalized(float2 value)\n" +
            "{\n" +
            "    var length = Math.Length(value);\n" +
            "    if (length > 0.00001) return value / length;\n" +
            "    return float2(0, 0);\n" +
            "}\n";

        const string MathfSign =
            "// Unity's Mathf.Sign: 1 for zero too.\n" +
            "float UnityMathfSign(float value)\n" +
            "{\n" +
            "    return value >= 0 ? 1.0 : -1.0;\n" +
            "}\n";

        const string MathfClamp =
            "// Unity's Mathf.Clamp: min first, so a min above max gives min.\n" +
            "float UnityMathfClamp(float value, float min, float max)\n" +
            "{\n" +
            "    if (value < min) return min;\n" +
            "    if (value > max) return max;\n" +
            "    return value;\n" +
            "}\n";

        const string MathfLerp =
            "// Unity's Mathf.Lerp: t kept between 0 and 1.\n" +
            "float UnityMathfLerp(float a, float b, float t)\n" +
            "{\n" +
            "    return a + (b - a) * UnityMathfClamp(t, 0, 1);\n" +
            "}\n";

        // ---- Types ----

        string TypeName(ITypeSymbol type, SyntaxNode at)
        {
            switch (type.SpecialType)
            {
                case SpecialType.System_Void: return "void";
                case SpecialType.System_Single: return "float";
                case SpecialType.System_Double: return "double";
                case SpecialType.System_Int32: return "int";
                case SpecialType.System_Int64: return "long";
                case SpecialType.System_Byte: return "byte";
                case SpecialType.System_Boolean: return "bool";
                case SpecialType.System_Char: return "char";
                case SpecialType.System_String: return "string";
            }
            if (type is INamedTypeSymbol named)
            {
                if (IsUnity(named))
                {
                    switch (named.Name)
                    {
                        case "Vector2": return "float2";
                        case "Color": return "Color";
                    }
                }
                else if (named.IsGenericType && named.ConstructedFrom.ToDisplayString() == "System.Collections.Generic.List<T>")
                {
                    return "List<" + TypeName(named.TypeArguments[0], at) + ">";
                }
                else if (named.IsValueType && IsTideApi(named))
                {
                    return named.Name;
                }
                else if (named.TypeKind == TypeKind.Struct && named.DeclaringSyntaxReferences.Length > 0)
                {
                    if (!IsMarked(named) && queuedStructs.Add(named))
                        pendingStructs.Enqueue(named);
                    return named.Name;
                }
            }
            Report(at, "TCS0300", $"`{type.ToDisplayString()}` has no Tide type: Tide's values are numbers, bool, char, string, Unity's vectors and colors, List<T>, and the game's own structs");
            return "int";
        }

        // ---- Small things ----

        bool Implements(ITypeSymbol type, INamedTypeSymbol marker) => type.AllInterfaces.Any(i => Same(i, marker));

        bool IsMarked(ITypeSymbol type) =>
            Implements(type, component) || Implements(type, singleton) || Implements(type, eventType) || Implements(type, input) || Implements(type, scene);

        static bool HasAttribute(ISymbol symbol, INamedTypeSymbol attribute) => symbol.GetAttributes().Any(a => Same(a.AttributeClass, attribute));

        static bool Same(ISymbol a, ISymbol b) => SymbolEqualityComparer.Default.Equals(a, b);

        static bool IsUnity(INamedTypeSymbol type) => type != null && type.ContainingNamespace?.ToDisplayString() == "UnityEngine";

        static bool IsTideApi(INamedTypeSymbol type) => type != null && type.ContainingNamespace?.ToDisplayString() == "Tide" && type.DeclaringSyntaxReferences.Length == 0;

        void Report(SyntaxNode node, string id, string message) => diagnostics.Add(new LoweringDiagnostic(node.GetLocation(), id, message));

        void Report(SyntaxToken token, string id, string message) => diagnostics.Add(new LoweringDiagnostic(token.GetLocation(), id, message));

        void Separate()
        {
            if (output.Length > 0)
                output.AppendLine();
        }

        void Line(int depth, string text) => output.Append(' ', depth * 4).AppendLine(text);
    }
}
