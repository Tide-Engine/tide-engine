// Code: systems, handlers, views, commands and shaders (the attributed static methods), the functions they reach,
// their parameters and signatures, and what a body writes.

using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp
{
    public sealed partial class Lowerer
    {
        // What the body being lowered is: "system", "view", "event", "command", "shader", "method", "function", "constant".
        string context = "";
        bool localCode;
        IParameterSymbol entityParameter;
        HashSet<ISymbol> mutableLocals = new HashSet<ISymbol>(SymbolEqualityComparer.Default);

        // Locals that are another place's list (`var items = bag.items;`): C# shares it, so Tide names the place.
        Dictionary<ISymbol, string> borrows = new Dictionary<ISymbol, string>(SymbolEqualityComparer.Default);

        static readonly string[] Entries = { "System", "On", "View", "Command", "Vert", "Frag", "Compute", "Audio" };

        // An async handler's bindings its body writes (C# can't say `ref` there): Tide's `mut`
        HashSet<ISymbol> asyncWritten = new HashSet<ISymbol>(SymbolEqualityComparer.Default);

        void Begin(SyntaxNode node, string kind)
        {
            asyncWritten = new HashSet<ISymbol>(SymbolEqualityComparer.Default);
            context = kind;
            localCode = false;
            entityParameter = null;
            mutableLocals = new HashSet<ISymbol>(SymbolEqualityComparer.Default);
            borrows = new Dictionary<ISymbol, string>(SymbolEqualityComparer.Default);
        }

        void Code(ClassDeclarationSyntax syntax, INamedTypeSymbol symbol)
        {
            if (symbol.AllInterfaces.Any(IsMarker))
            {
                Report(syntax.Identifier, "TCS0008", $"`{symbol.Name}` is a class. Tide's values are copied whole, which a class isn't: make it a struct");
                return;
            }
            foreach (var member in syntax.Members)
            {
                if (member is FieldDeclarationSyntax field)
                {
                    foreach (var variable in field.Declaration.Variables)
                        if (model.GetDeclaredSymbol(variable) is IFieldSymbol f && Has(f, "Asset"))
                            Reach(f);
                    continue;
                }
                if (!(member is MethodDeclarationSyntax method))
                    continue;
                var m = model.GetDeclaredSymbol(method);
                var kinds = Entries.Where(k => Has(m, k)).ToList();
                if (kinds.Count == 0)
                {
                    if (Has(m, "With") || Has(m, "Without"))
                        Report(method.Identifier, "TCS0009", $"[With] and [Without] filter the entities a [System], [On] or [View] runs for, and `{m.Name}` is none of those");
                    continue;
                }
                if (kinds.Count > 1)
                {
                    Report(method.Identifier, "TCS0010", $"`{m.Name}` is marked as more than one of [{string.Join("], [", kinds)}]. Each is its own kind of code: split it into one method each, calling a shared helper");
                    continue;
                }
                if (!m.IsStatic)
                {
                    Report(method.Identifier, "TCS0011", $"`{m.Name}` isn't static. Systems, handlers, views, commands and shaders belong to no object: make it `static`");
                    continue;
                }
                if (!m.ReturnsVoid && !(kinds[0] == "On" && IsTask(m.ReturnType, out var value) && value == null))
                {
                    Report(method.ReturnType, "TCS0012", kinds[0] == "On"
                        ? $"`{m.Name}` returns a value, which nothing would read. Make it `void`, or `async TideTask` to wait inside it"
                        : $"`{m.Name}` returns a value, which nothing would read. Make it `void`");
                    continue;
                }
                switch (kinds[0])
                {
                    case "Command":
                        Command(method, m);
                        break;
                    case "Vert":
                    case "Frag":
                    case "Compute":
                    case "Audio":
                        Shader(method, m, kinds[0].ToLowerInvariant());
                        break;
                    default:
                        Entry(method, m, kinds[0] == "System" ? "system" : kinds[0] == "On" ? "event" : "view");
                        break;
                }
            }
        }

        void Entry(MethodDeclarationSyntax syntax, IMethodSymbol method, string kind)
        {
            Begin(syntax, kind);
            localCode = kind == "view" || (kind == "event" && Has(method, "Local"));
            entityParameter = method.Parameters.FirstOrDefault(p => IsTide(p.Type, "Entity") || IsTide(p.Type, "LocalEntity"));
            var parameters = method.Parameters.Where(p => !Same(p, entityParameter)).ToList();
            string head = kind;
            if (kind == "event")
            {
                var handled = parameters.FirstOrDefault(p => IsEvent(p.Type));
                if (handled == null)
                {
                    Report(syntax.Identifier, "TCS0013", $"`{method.Name}` is an [On] handler with no event. Its event is its first parameter of an event type, as `{method.Name}(Hit hit, ...)`");
                    return;
                }
                parameters.Remove(handled);
                head = (Has(method, "Local") ? "local " : "") + (method.IsAsync ? "async " : "") + "event("
                    + (Has(handled, "Verified") ? "verified " : "") + Reference(handled.Type)
                    + (Reads(syntax, handled) ? " " + handled.Name : "") + ")";
                Reach(handled.Type);
            }
            else if (Has(method, "Local"))
            {
                Report(syntax.Identifier, "TCS0026", $"[Local] marks a handler as this machine's (a view is already): `{method.Name}` is a {kind}");
            }

            if (method.IsAsync)
                asyncWritten = new HashSet<ISymbol>(Writes(syntax).Select(w => model.GetSymbolInfo(Root(w)).Symbol).OfType<IParameterSymbol>(), SymbolEqualityComparer.Default);
            var list = new List<string>();
            foreach (var p in parameters)
            {
                var lowered = BindingParameter(p, kind);
                if (lowered == null)
                    return;
                list.Add(lowered);
            }
            list.AddRange(Filters(method));

            Declare(method, syntax, syntax.Identifier);
            Order(method);
            Line(0, head + " " + method.Name + "(" + string.Join(", ", list) + ")");
            Body(syntax, 0);
        }

        // What Tide hands code: components, singletons, the input, Time/Session/Devices, rows, the World.
        string BindingParameter(IParameterSymbol p, string kind)
        {
            var at = p.DeclaringSyntaxReferences[0].GetSyntax();
            if (IsTide(p.Type, "World"))
                return (p.RefKind == RefKind.Ref ? "mut " : "") + "World " + p.Name;
            if (p.Type is INamedTypeSymbol query && IsTide(query, "Query") && query.TypeArguments.Length == 1)
                return Query(query.TypeArguments[0], p.Name, at, WrittenRowFields(p));
            if (Has(p, "Sender"))
            {
                if (!IsTide(p.Type, "PlayerID"))
                    Report(at, "TCS0027", $"[Sender] is the player who sent the command: `[Sender] PlayerID {p.Name}`");
                return "PlayerID " + p.Name;
            }
            if (IsMarked(p.Type) && !IsRow(p.Type) || (p.Type is INamedTypeSymbol t && IsTideApi(t) && t.IsValueType))
            {
                if (p.RefKind == RefKind.Out)
                {
                    Report(at, "TCS0028", $"`{p.Name}` is `out`, and Tide hands a {kind} what it reads (`in`) or changes (`ref`)");
                    return null;
                }
                Reach(p.Type);
                return (p.RefKind == RefKind.Ref || asyncWritten.Contains(p) ? "mut " : "") + (Has(p, "Local") ? "local " : "") + (Has(p, "Verified") ? "verified " : "")
                    + PassedAttributes(p) + TypeName(p.Type, at) + " " + p.Name;
            }
            Report(at, "TCS0017", $"`{p.Name}` is a {p.Type.Name}, which Tide can't hand a {kind}: its parameters are components, singletons, the input, rows of a query, the World and Tide's own (Time, Session, Devices). Keep the value in a component or a singleton and take that");
            return null;
        }

        // `Query<FighterRow> fighters` is `query (Body body, with Fighter) fighters`: the row's fields are the bindings.
        string Query(ITypeSymbol rowType, string name, SyntaxNode at, HashSet<string> written = null)
        {
            if (!IsRow(rowType) || !(rowType is INamedTypeSymbol row))
            {
                Report(at, "TCS0029", $"A query's rows are a struct that implements IRow, whose fields are what each row has: `public struct {Capitalize(name)}Row : IRow {{ public Entity entity; public Body body; }}`");
                return null;
            }
            var bindings = new List<string>();
            foreach (var field in row.GetMembers().OfType<IFieldSymbol>().Where(f => !f.IsStatic && !f.IsImplicitlyDeclared))
            {
                if (IsTide(field.Type, "Entity") || IsTide(field.Type, "LocalEntity"))
                {
                    if (field.Name != "entity")
                        Report(field.Locations[0], "TCS0030", $"A row's handle is named `entity`, as Tide names it: rename `{field.Name}`");
                    continue;
                }
                if (!IsComponent(field.Type))
                {
                    Report(field.Locations[0], "TCS0031", $"`{field.Name}` is a {field.Type.Name}: a row's fields are components (and its `entity`)");
                    continue;
                }
                Reach(field.Type);
                bindings.Add((written != null && written.Contains(field.Name) ? "mut " : "") + (Has(field, "Previous") ? "previous " : "") + (Has(field, "Verified") ? "verified " : "") + (Has(field, "Local") ? "local " : "")
                    + TypeName(field.Type, at) + " " + field.Name);
            }
            bindings.AddRange(Filters(row));
            if (bindings.Count == 0)
                Report(at, "TCS0032", $"`{row.Name}` has no components: a query needs one, or a [With] filter");
            return "query (" + string.Join(", ", bindings) + ") " + name;
        }

        // The row fields code writes through a loop over `query` (`foreach (ref var f in fighters) f.fighter.flash = 1;`):
        // Tide's `mut` bindings, which local code may write the local fields of.
        HashSet<string> WrittenRowFields(IParameterSymbol query)
        {
            var written = new HashSet<string>(StringComparer.Ordinal);
            var method = query.ContainingSymbol.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax();
            if (method == null)
                return written;
            foreach (var loop in method.DescendantNodes().OfType<ForEachStatementSyntax>())
            {
                var source = loop.Expression;
                while (source is InvocationExpressionSyntax call && call.Expression is MemberAccessExpressionSyntax access)
                    source = access.Expression;
                if (!(source is IdentifierNameSyntax id) || !Same(model.GetSymbolInfo(id).Symbol, query))
                    continue;
                var row = model.GetDeclaredSymbol(loop);
                foreach (var target in Writes(loop.Statement))
                {
                    // f.fighter.flash: the binding is the member right after the loop's variable
                    ExpressionSyntax e = target, below = null;
                    while (e is MemberAccessExpressionSyntax m)
                    {
                        below = e;
                        e = m.Expression;
                    }
                    if (e is IdentifierNameSyntax variable && Same(model.GetSymbolInfo(variable).Symbol, row) && below is MemberAccessExpressionSyntax binding)
                        written.Add(binding.Name.Identifier.ValueText);
                }
            }
            return written;
        }

        IEnumerable<string> Filters(ISymbol symbol)
        {
            foreach (var word in new[] { "With", "Without" })
            {
                foreach (var a in Attributes(symbol, word))
                {
                    var t = a.AttributeClass.IsGenericType ? a.AttributeClass.TypeArguments[0] as INamedTypeSymbol
                        : a.ConstructorArguments.Length == 1 ? a.ConstructorArguments[0].Value as INamedTypeSymbol : null;
                    if (t == null)
                        continue;
                    if (!IsComponent(t) && !Implements(t, "IScene"))
                    {
                        Report(a.ApplicationSyntaxReference.GetSyntax(), "TCS0014", $"[{word}] filters by a component or a scene, and `{t.Name}` is neither (a component is a struct that implements IComponent)");
                        continue;
                    }
                    Reach(t);
                    bool local = a.NamedArguments.Any(n => n.Key == "Local" && n.Value.Value is bool b && b);
                    yield return word.ToLowerInvariant() + (local ? " local " : " ") + Reference(t);
                }
            }
            if (Has(symbol, "WithOwnership"))
                yield return "with ownership";
            if (Has(symbol, "WithoutOwnership"))
                yield return "without ownership";
        }

        // [Stage], [Before], [After], [Channel], [Unordered]: on the line before.
        void Order(ISymbol symbol)
        {
            var attributes = PassedAttributes(symbol);
            if (attributes.Length > 0)
                Line(0, attributes.TrimEnd());
        }

        void Command(MethodDeclarationSyntax syntax, IMethodSymbol method)
        {
            Begin(syntax, "command");
            entityParameter = method.Parameters.FirstOrDefault(p => IsTide(p.Type, "Entity"));
            if (!method.Parameters.Any(p => Has(p, "Sender")))
            {
                Report(syntax.Identifier, "TCS0036", $"`{method.Name}` doesn't take the player who sent it. A command comes from a player, who may not be allowed to do it: add `[Sender] PlayerID sender` and check it before acting");
                return;
            }
            var payload = new List<string>();
            var bindings = new List<string>();
            foreach (var p in method.Parameters.Where(p => !Same(p, entityParameter)))
            {
                bool binding = Has(p, "Sender") || IsTide(p.Type, "World") || IsMarked(p.Type) || (p.Type is INamedTypeSymbol q && IsTide(q, "Query"))
                    || (p.Type is INamedTypeSymbol t && IsTideApi(t) && t.IsValueType && !IsTide(t, "PlayerID") && !IsTide(t, "Entity"));
                if (binding)
                {
                    var lowered = BindingParameter(p, "command");
                    if (lowered == null)
                        return;
                    bindings.Add(lowered);
                    continue;
                }
                if (p.RefKind != RefKind.None)
                {
                    Report(p.DeclaringSyntaxReferences[0].GetSyntax(), "TCS0033", $"`{p.Name}` is what a call sends: a copy, never `ref` or `out`");
                    return;
                }
                payload.Add(PassedAttributes(p) + TypeName(p.Type, syntax) + " " + p.Name + DefaultArgument(p));
            }
            bindings.AddRange(Filters(method));
            Declare(method, syntax, syntax.Identifier);
            Order(method);
            Line(0, "command(" + string.Join(", ", payload) + ") " + method.Name + "(" + string.Join(", ", bindings) + ")");
            Body(syntax, 0);
        }

        void Shader(MethodDeclarationSyntax syntax, IMethodSymbol method, string kind)
        {
            Begin(syntax, "shader");
            // A frag's pixel, a vert's placed vertex, a compute shader's invocation: Tide's `this`, taken as a parameter
            entityParameter = method.Parameters.FirstOrDefault(p => IsTide(p.Type, "Pixel") || IsTide(p.Type, "PlacedVertex") || IsTide(p.Type, "Invocation"));
            Declare(method, syntax, syntax.Identifier);
            Order(method);
            Line(0, kind + " " + method.Name + "(" + Parameters(method.Parameters.Where(p => !Same(p, entityParameter)), syntax) + ")");
            Body(syntax, 0);
        }

        // A function lowered code reaches: a static method, an extern C function or a constant's or asset's field.
        void Function(MethodDeclarationSyntax syntax, IMethodSymbol method)
        {
            if (Entries.Any(k => Has(method, k)))
                return;
            Begin(syntax, "function");
            Declare(method, syntax, syntax.Identifier);
            if (method.IsExtern)
            {
                var import = method.GetAttributes().FirstOrDefault(a => a.AttributeClass?.Name == "DllImportAttribute");
                var entry = import?.NamedArguments.FirstOrDefault(n => n.Key == "EntryPoint").Value.Value as string;
                if (entry != null && entry != method.Name)
                    Line(0, "[NativeName(" + Quote(entry) + ")]");
                var passed = PassedAttributes(method);
                if (passed.Length > 0)
                    Line(0, passed.TrimEnd());
                Line(0, "extern " + Signature(method, syntax) + ";");
                return;
            }
            var attributes = PassedAttributes(method);
            if (attributes.Length > 0)
                Line(0, attributes.TrimEnd());
            Line(0, Signature(method, syntax));
            Body(syntax, 0);
        }

        // `[async ]Type Name<T>(parameters)[ fails E][ where ...]`
        string Signature(IMethodSymbol method, SyntaxNode at)
        {
            var text = new StringBuilder();
            var returns = method.ReturnType;
            if (IsTask(returns, out var awaited))
            {
                text.Append("async ");
                returns = awaited;
            }
            string fails = null;
            if (IsResult(returns, out var value, out var error))
            {
                fails = TypeName(error, at);
                returns = value;
            }
            text.Append(returns == null ? "void" : TypeName(returns, at)).Append(' ').Append(method.Name).Append(TypeParameters(method.TypeParameters, at));
            text.Append('(').Append(Parameters(method.Parameters, at)).Append(')');
            if (fails != null)
                text.Append(" fails ").Append(fails);
            text.Append(Constraints(method.TypeParameters, at));
            return text.ToString();
        }

        string Parameters(IEnumerable<IParameterSymbol> parameters, SyntaxNode at)
        {
            var list = new List<string>();
            foreach (var p in parameters)
            {
                if (p.IsParams)
                    Report(p.Locations[0], "TCS0034", $"`params` takes any number of arguments, which Tide's functions don't: take a `List<{(p.Type as IArrayTypeSymbol)?.ElementType.Name ?? "T"}>`");
                if (p.Type is INamedTypeSymbol q && IsTide(q, "Query"))
                {
                    list.Add(Query(q.TypeArguments[0], p.Name, at));
                    continue;
                }
                string modifier = p.RefKind switch
                {
                    RefKind.Ref => "mut ",
                    RefKind.Out => "out ",
                    _ => "",
                };
                list.Add(PassedAttributes(p) + modifier + (Has(p, "Local") ? "local " : "") + TypeName(p.Type, at) + " " + p.Name + DefaultArgument(p));
            }
            return string.Join(", ", list);
        }

        string DefaultArgument(IParameterSymbol p)
        {
            if (!p.HasExplicitDefaultValue)
                return "";
            var syntax = p.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax() as ParameterSyntax;
            return syntax?.Default != null ? " = " + Expression(syntax.Default.Value) : "";
        }

        string TypeParameters(IEnumerable<ITypeParameterSymbol> parameters, SyntaxNode at)
        {
            var list = parameters.Select(p => p.Name).ToList();
            return list.Count == 0 ? "" : "<" + string.Join(", ", list) + ">";
        }

        // C#'s constraints that say what Tide's do: `IComparable<T>` is `comparable`; `struct` says nothing in Tide.
        string Constraints(IEnumerable<ITypeParameterSymbol> parameters, SyntaxNode at)
        {
            var text = new StringBuilder();
            foreach (var p in parameters)
            {
                var words = new List<string>();
                foreach (var c in p.ConstraintTypes)
                {
                    if (c is INamedTypeSymbol n && n.Name == "IComparable" && n.ContainingNamespace?.ToDisplayString() == "System")
                        words.Add("comparable");
                    else
                        Report(p.Locations[0], "TCS0035", $"`{p.Name}` is constrained to {c.ToDisplayString()}, which Tide's generics can't say: Tide's are `comparable` (C#'s `IComparable<T>`). A Tide-only constraint goes in a `.tide` file");
                }
                if (words.Count > 0)
                    text.Append(" where ").Append(p.Name).Append(" : ").Append(string.Join(", ", words));
            }
            return text.ToString();
        }

        // ---- Bodies ----

        void Body(SyntaxNode syntax, int depth)
        {
            Analyze(syntax);
            Line(depth, "{");
            switch (syntax)
            {
                case BaseMethodDeclarationSyntax method when method.ExpressionBody != null:
                    bool returns = model.GetDeclaredSymbol(method) is IMethodSymbol m && !m.ReturnsVoid && !(IsTask(m.ReturnType, out var t) && t == null);
                    ExpressionBody(method.ExpressionBody.Expression, returns, depth + 1);
                    break;
                case BaseMethodDeclarationSyntax method when method.Body != null:
                    foreach (var statement in method.Body.Statements)
                        Statement(statement, depth + 1);
                    break;
            }
            Line(depth, "}");
        }

        void ExpressionBody(ExpressionSyntax expression, bool returns, int depth)
        {
            if (returns)
                Line(depth, Return(expression));
            else
                ExpressionStatement(expression, depth);
        }

        // Which locals change after they're declared (`mut var`), which are another place's list, and which
        // parameters the code writes that Tide hands read-only.
        void Analyze(SyntaxNode body)
        {
            foreach (var target in Writes(body))
            {
                var symbol = model.GetSymbolInfo(Root(target)).Symbol;
                if (symbol is ILocalSymbol)
                    mutableLocals.Add(symbol);
                else if (symbol is IParameterSymbol p && p.RefKind == RefKind.None && !Same(p, entityParameter) && !asyncWritten.Contains(p))
                    Report(target, "TCS0015", $"`{p.Name}` is a parameter, and Tide's parameters don't change: copy it into a local first (`var {p.Name}Copy = {p.Name};`), or take it as `ref` to change the caller's");
            }
            // A local whose struct a call changes is changed too.
            foreach (var call in body.DescendantNodes().OfType<InvocationExpressionSyntax>())
            {
                if (call.Expression is MemberAccessExpressionSyntax access && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && Changes(m)
                    && model.GetSymbolInfo(Root(access.Expression)).Symbol is ILocalSymbol local)
                    mutableLocals.Add(local);
            }
        }

        // Whether calling `method` on a value changes it: a list's or a map's changes, or a struct's method that writes its fields.
        bool Changes(IMethodSymbol method)
        {
            if (method.IsStatic)
                return false;
            var owner = method.ContainingType;
            if (owner.ContainingNamespace?.ToDisplayString() == "System.Collections.Generic")
                return method.Name is "Add" or "Insert" or "RemoveAt" or "Remove" or "Clear" or "Sort" or "Reverse" or "TryAdd";
            // A generator rolls by stepping its state; a grid's Clear and a list's Resize change them
            if (IsTide(owner, "Random"))
                return method.Name.StartsWith("Next", StringComparison.Ordinal);
            if ((IsTide(owner, "Grid2") || IsTide(owner, "Grid3")) && method.Name == "Clear")
                return true;
            if (method.IsExtensionMethod && method.Name == "Resize")
                return true;
            if (method.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax() is MethodDeclarationSyntax syntax && owner.TypeKind == TypeKind.Struct)
            {
                var saved = model;
                model = compilation.GetSemanticModel(syntax.SyntaxTree);
                bool writes = WritesOwnFields(syntax, owner);
                model = saved;
                return writes;
            }
            return false;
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

        static string Capitalize(string s) => s.Length == 0 ? s : char.ToUpperInvariant(s[0]) + s.Substring(1);
    }
}
