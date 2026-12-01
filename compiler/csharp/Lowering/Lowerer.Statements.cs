// Statements, calls that take a block (a lambda as the last argument), and the collections rules: a C# program
// means what C# says, or doesn't compile.

using System;
using System.Collections.Generic;
using System.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp
{
    public sealed partial class Lowerer
    {
        // Inside a list's Sort comparison, which C# writes as a number (negative: before) and Tide as a bool.
        bool sortComparison;

        void Statement(StatementSyntax s, int depth)
        {
            From(s);
            switch (s)
            {
                case BlockSyntax block:
                    Line(depth, "{");
                    foreach (var inner in block.Statements)
                        Statement(inner, depth + 1);
                    Line(depth, "}");
                    break;
                case ExpressionStatementSyntax e:
                    ExpressionStatement(e.Expression, depth);
                    break;
                case LocalDeclarationStatementSyntax d:
                    var declared = Declaration(d.Declaration, allowMut: true);
                    if (declared != null)
                        Line(depth, declared + ";");
                    break;
                case IfStatementSyntax i:
                    Embedded("if (" + Condition(i.Condition) + ")", i.Statement, depth);
                    for (var e = i.Else; e != null;)
                    {
                        if (e.Statement is IfStatementSyntax elseIf)
                        {
                            Embedded("else if (" + Condition(elseIf.Condition) + ")", elseIf.Statement, depth);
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
                    Embedded("while (" + Condition(w.Condition) + ")", w.Statement, depth);
                    break;
                case ForStatementSyntax f:
                    string init = f.Declaration != null ? Declaration(f.Declaration, allowMut: false) : string.Join(", ", f.Initializers.Select(Expression));
                    Embedded("for (" + init + "; " + (f.Condition != null ? Condition(f.Condition) : "") + "; " + string.Join(", ", f.Incrementors.Select(Expression)) + ")", f.Statement, depth);
                    break;
                case ForEachStatementSyntax fe:
                    var source = fe.Expression;
                    string loop = "foreach", by = "", offset = "";
                    if (source is InvocationExpressionSyntax parallel && parallel.Expression is MemberAccessExpressionSyntax pa && pa.Name.Identifier.ValueText == "Parallel"
                        && model.GetSymbolInfo(parallel).Symbol is IMethodSymbol pm && IsTideApi(pm))
                    {
                        loop = "parallel";
                        foreach (var a in parallel.ArgumentList.Arguments)
                        {
                            var named = a.NameColon?.Name.Identifier.ValueText ?? (pm.ReducedFrom ?? pm).Parameters[parallel.ArgumentList.Arguments.IndexOf(a) + 1].Name;
                            if (named == "by") by = " by " + Expression(a.Expression);
                            else if (named == "offset") offset = " offset " + Expression(a.Expression);
                        }
                        source = pa.Expression;
                    }
                    string indexed = "";
                    if (IsIndexed(source, out var indexedSource))
                    {
                        indexed = "indexed ";
                        source = indexedSource;
                    }
                    var variableType = fe.Type is RefTypeSyntax refType ? refType.Type : fe.Type;
                    var variable = variableType.IsVar ? "var" : TypeName(model.GetTypeInfo(variableType).Type, variableType);
                    Embedded(indexed + loop + " (" + (loop == "parallel" ? "var" : variable) + " " + fe.Identifier.ValueText + " in " + Expression(source) + by + offset + ")", fe.Statement, depth);
                    break;
                case ForEachVariableStatementSyntax fv:
                    Report(fv.Variable, "TCS0103", "Tide's foreach names one element: `foreach (var entry in map)`, then `entry.Key` and `entry.Value`");
                    break;
                case SwitchStatementSyntax sw:
                    Switch(sw, depth);
                    break;
                case ReturnStatementSyntax r:
                    Line(depth, r.Expression == null ? "return;" : Return(r.Expression));
                    break;
                case BreakStatementSyntax _:
                    Line(depth, "break;");
                    break;
                case ContinueStatementSyntax _:
                    Line(depth, "continue;");
                    break;
                case EmptyStatementSyntax _:
                    break;
                case CheckedStatementSyntax c:
                    Statement(c.Block, depth);
                    break;
                case ThrowStatementSyntax t:
                    Report(t, "TCS0110", "Tide has no exceptions: errors are values. Return a `Result<T, E>` and `return Fail(error);`, which the caller handles");
                    break;
                case TryStatementSyntax t:
                    Report(t.TryKeyword, "TCS0110", "Tide has no exceptions, so nothing is caught: a call that can fail returns a `Result<T, E>`, handled with `.Or(...)`, `.TryGet(out var v)` or `.Try()`");
                    break;
                case DoStatementSyntax d:
                    Report(d.DoKeyword, "TCS0111", "Tide has no `do ... while` yet: write `while (true) { ...; if (!condition) break; }`");
                    break;
                case LocalFunctionStatementSyntax lf:
                    Report(lf.Identifier, "TCS0112", $"`{lf.Identifier.ValueText}` is a local function, which Tide doesn't have: make it a static method of the class");
                    break;
                case UsingStatementSyntax u when u.Expression is InvocationExpressionSyntax scope && model.GetTypeInfo(scope).Type is INamedTypeSymbol t && IsTide(t, "Scope"):
                    // using (GUILayout.Area(Anchor.UpperLeft)) { ... } is GUILayout.Area(Anchor.UpperLeft) { ... }
                    Line(depth, Expression(scope));
                    if (u.Statement is BlockSyntax body)
                        Statement(body, depth);
                    else
                    {
                        Line(depth, "{");
                        Statement(u.Statement, depth + 1);
                        Line(depth, "}");
                    }
                    break;
                case UsingStatementSyntax u:
                    Report(u.UsingKeyword, "TCS0113", "`using` disposes .NET objects, which Tide code has none of; a call that takes a block is written `using (GUILayout.Area(...)) { ... }`");
                    break;
                case LockStatementSyntax l:
                    Report(l.LockKeyword, "TCS0114", "`lock` guards .NET threads; Tide decides what runs at once from what code reads and writes, so nothing is locked");
                    break;
                case GotoStatementSyntax g:
                    Report(g, "TCS0115", "Tide has no `goto`: use a loop with `break` or `continue`");
                    break;
                case LabeledStatementSyntax l:
                    Report(l.Identifier, "TCS0115", "Tide has no labels or `goto`: use a loop with `break` or `continue`");
                    break;
                case YieldStatementSyntax y:
                    Report(y, "TCS0116", "Tide has no iterators: build a `List<T>` and return it");
                    break;
                default:
                    Report(s, "TCS0100", $"A `{s.Kind()}` can't be lowered to Tide yet");
                    break;
            }
        }

        // A statement as one line, or null when it needs more than one (or isn't one).
        string Simple(StatementSyntax s)
        {
            switch (s)
            {
                case ExpressionStatementSyntax e when !IsBlockCall(e.Expression):
                    return ExpressionLine(e.Expression);
                case LocalDeclarationStatementSyntax d:
                    var declared = Declaration(d.Declaration, allowMut: true);
                    return declared == null ? null : declared + ";";
                case ReturnStatementSyntax r:
                    return r.Expression == null ? "return;" : Return(r.Expression);
                case BreakStatementSyntax _:
                    return "break;";
                case ContinueStatementSyntax _:
                    return "continue;";
            }
            return null;
        }

        void Embedded(string head, StatementSyntax body, int depth)
        {
            if (body is BlockSyntax block)
            {
                Line(depth, head);
                Statement(block, depth);
                return;
            }
            var inline = Simple(body);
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

        void Switch(SwitchStatementSyntax sw, int depth)
        {
            Line(depth, "switch (" + Expression(sw.Expression) + ")");
            Line(depth, "{");
            foreach (var section in sw.Sections)
            {
                foreach (var label in section.Labels)
                {
                    switch (label)
                    {
                        case CaseSwitchLabelSyntax c:
                            Line(depth + 1, "case " + Expression(c.Value) + ":");
                            break;
                        case DefaultSwitchLabelSyntax _:
                            Line(depth + 1, "default:");
                            break;
                        case CasePatternSwitchLabelSyntax p when p.Pattern is ConstantPatternSyntax constant && p.WhenClause == null:
                            Line(depth + 1, "case " + Expression(constant.Expression) + ":");
                            break;
                        default:
                            Report(label, "TCS0117", "A Tide switch's cases are constants: `case Phase.Playing:`. Test anything else with `if`");
                            break;
                    }
                }
                foreach (var statement in section.Statements)
                    Statement(statement, depth + 2);
            }
            Line(depth, "}");
        }

        // ---- Statements that are expressions ----

        void ExpressionStatement(ExpressionSyntax e, int depth)
        {
            if (e is InvocationExpressionSyntax call && BlockCall(call, depth))
                return;
            var line = ExpressionLine(e);
            if (line != null)
                Line(depth, line);
        }

        string ExpressionLine(ExpressionSyntax e)
        {
            if (e is AssignmentExpressionSyntax assignment)
                SharesCollection(assignment);
            if (e is InvocationExpressionSyntax call && call.Expression is MemberAccessExpressionSyntax access && model.GetSymbolInfo(call).Symbol is IMethodSymbol m)
            {
                // A failable call as a statement: `try F();` or `F()!;`.
                if (IsResultType(m.ContainingType) && m.Name == "Try")
                    return "try " + Expression(access.Expression) + ";";
                if (IsResultType(m.ContainingType) && m.Name == "OrDefault")
                    return Expression(access.Expression) + "!;";
                // C#'s Dictionary.Add(key, value) adds; Tide's map[key] = value adds (or replaces).
                if (IsCollection(m.ContainingType, "Dictionary") && m.Name == "Add" && call.ArgumentList.Arguments.Count == 2)
                    return Expression(access.Expression) + "[" + Expression(call.ArgumentList.Arguments[0].Expression) + "] = " + Expression(call.ArgumentList.Arguments[1].Expression) + ";";
            }
            return Expression(e) + ";";
        }

        string Return(ExpressionSyntax value)
        {
            // `return Fail(error);` is `fail error;`, and a Result<E>'s `Ok` is a plain `return;`.
            if (value is InvocationExpressionSyntax call && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && m.Name == "Fail" && IsTideApi(m))
                return "fail " + Expression(call.ArgumentList.Arguments[0].Expression) + ";";
            if (model.GetSymbolInfo(value).Symbol is IPropertySymbol ok && ok.Name == "Ok" && IsResultType(ok.ContainingType))
                return "return;";
            if (sortComparison)
                return "return " + Comparison(value) + ";";
            return "return " + Expression(value) + ";";
        }

        // ---- Locals ----

        string Declaration(VariableDeclarationSyntax d, bool allowMut)
        {
            if (d.Variables.Count > 1)
            {
                Report(d, "TCS0101", "Declare one local per statement: Tide declares them one at a time");
                return null;
            }
            var v = d.Variables[0];
            var local = (ILocalSymbol)model.GetDeclaredSymbol(v);
            var type = local.Type;

            // `var items = bag.items;` in C# is bag's own list: Tide names bag.items wherever items is read.
            if (allowMut && v.Initializer != null && IsShared(type) && IsPlace(v.Initializer.Value))
            {
                if (Reassigned(local))
                {
                    Report(v.Identifier, "TCS0400", $"`{v.Identifier.ValueText}` is {Describe(v.Initializer.Value)}'s own {CollectionKind(type)} in C#, and it's assigned again later. Tide can't name two lists as one: use {Describe(v.Initializer.Value)} directly, or copy it, `new {type.ToDisplayString().Replace("System.Collections.Generic.", "")}({v.Initializer.Value})`");
                    return null;
                }
                borrows[local] = Expression(v.Initializer.Value);
                return null;
            }
            if (v.Initializer?.Value is ImplicitArrayCreationExpressionSyntax || v.Initializer?.Value is ArrayCreationExpressionSyntax)
            {
                var elements = (v.Initializer.Value as ImplicitArrayCreationExpressionSyntax)?.Initializer ?? (v.Initializer.Value as ArrayCreationExpressionSyntax)?.Initializer;
                if (elements != null && type is IArrayTypeSymbol arrayType)
                    return (allowMut && mutableLocals.Contains(local) ? "mut " : "") + TypeName(arrayType.ElementType, d.Type) + "[" + elements.Expressions.Count + "] "
                        + v.Identifier.ValueText + " = [" + string.Join(", ", elements.Expressions.Select(Expression)) + "]";
            }
            CopyChanged(v, local);
            if (type is INamedTypeSymbol func && func.ContainingNamespace?.ToDisplayString() == "System" && (func.Name == "Func" || func.Name == "Action") && IsMatchCode())
                Report(v.Identifier, "TCS0404", $"`{v.Identifier.ValueText}` holds a {func.Name}, which is this machine's own: match code can't keep one. Call the function directly here, or move this into a view");

            bool mut = allowMut && mutableLocals.Contains(local);
            // Tide's `[]` takes its type from where it goes, so a `var` holding a new list says its type.
            bool newCollection = v.Initializer?.Value is BaseObjectCreationExpressionSyntax && IsShared(type);
            string typeName = d.Type.IsVar && !newCollection ? "var" : TypeName(type, d.Type);
            string text = (mut ? "mut " : "") + typeName + " " + v.Identifier.ValueText;
            if (v.Initializer != null)
                text += " = " + Expression(v.Initializer.Value);
            return text;
        }

        // Code that runs as the match: systems, match handlers, commands, and the functions and constants they reach.
        bool IsMatchCode() => !localCode && (context == "system" || context == "event" || context == "command");

        bool Reassigned(ILocalSymbol local) =>
            local.DeclaringSyntaxReferences[0].GetSyntax().Ancestors().OfType<MemberDeclarationSyntax>().First().DescendantNodes()
                .OfType<AssignmentExpressionSyntax>().Any(a => a.Left is IdentifierNameSyntax id && Same(model.GetSymbolInfo(id).Symbol, local));

        // A struct copied out of a place, then changed through a list it holds: C# changes both, Tide the copy.
        void CopyChanged(VariableDeclaratorSyntax v, ILocalSymbol local)
        {
            if (v.Initializer == null || !IsPlace(v.Initializer.Value) || local.Type.TypeKind != TypeKind.Struct)
                return;
            var shared = local.Type.GetMembers().OfType<IFieldSymbol>().Where(f => !f.IsStatic && IsShared(f.Type)).ToList();
            if (shared.Count == 0)
                return;
            var scope = v.Ancestors().OfType<MemberDeclarationSyntax>().First();
            foreach (var call in scope.DescendantNodes().OfType<InvocationExpressionSyntax>())
            {
                if (call.Expression is MemberAccessExpressionSyntax access && access.Expression is MemberAccessExpressionSyntax field
                    && field.Expression is IdentifierNameSyntax id && Same(model.GetSymbolInfo(id).Symbol, local)
                    && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && Changes(m))
                {
                    var listField = (IFieldSymbol)model.GetSymbolInfo(field).Symbol;
                    Report(call, "TCS0401", $"`{v.Identifier.ValueText}` is a copy of {Describe(v.Initializer.Value)}, and in C# its `{field.Name}` is still {Describe(v.Initializer.Value)}'s, so this changes both. In Tide a copy is a copy: change `{v.Initializer.Value}.{field.Name}` directly, or copy the list first, `{v.Identifier.ValueText}.{field.Name} = new {listField.Type.ToDisplayString().Replace("System.Collections.Generic.", "")}({v.Identifier.ValueText}.{field.Name});`");
                }
            }
        }

        // `a.items = b.items;`: C# makes two places share one list. Tide copies; so it's refused, with the copy as the fix.
        void SharesCollection(AssignmentExpressionSyntax assignment)
        {
            if (!assignment.IsKind(SyntaxKind.SimpleAssignmentExpression))
                return;
            var type = model.GetTypeInfo(assignment.Right).Type;
            if (!IsShared(type) || !IsPlace(assignment.Right) || assignment.Right is IdentifierNameSyntax id && model.GetSymbolInfo(id).Symbol is ILocalSymbol)
                return;
            // A local taken from a place and pointed at another is reported where it's declared (TCS0400).
            if (assignment.Left is IdentifierNameSyntax left && model.GetSymbolInfo(left).Symbol is ILocalSymbol local
                && local.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax() is VariableDeclaratorSyntax declarator
                && declarator.Initializer != null && IsPlace(declarator.Initializer.Value))
                return;
            Report(assignment, "TCS0402", $"This makes {Describe(assignment.Left)} and {Describe(assignment.Right)} one {CollectionKind(type)} in C#, so changing one changes the other. In Tide each place has its own: copy it, `{assignment.Left} = new {type.ToDisplayString().Replace("System.Collections.Generic.", "")}({assignment.Right});`");
        }

        // Is `e` a place that holds a value (a field, an element, a parameter, a local), not a value made here?
        bool IsPlace(ExpressionSyntax e) => e switch
        {
            IdentifierNameSyntax id => model.GetSymbolInfo(id).Symbol is ILocalSymbol || model.GetSymbolInfo(id).Symbol is IParameterSymbol || model.GetSymbolInfo(id).Symbol is IFieldSymbol,
            MemberAccessExpressionSyntax m => model.GetSymbolInfo(m).Symbol is IFieldSymbol || model.GetSymbolInfo(m).Symbol is IPropertySymbol,
            ElementAccessExpressionSyntax _ => true,
            ParenthesizedExpressionSyntax p => IsPlace(p.Expression),
            _ => false,
        };

        static string Describe(ExpressionSyntax e) => "`" + e + "`";

        // C#'s reference types that Tide holds as values: lists, maps, sets and arrays.
        static bool IsShared(ITypeSymbol type) =>
            type is IArrayTypeSymbol || IsCollection(type, "List") || IsCollection(type, "Dictionary") || IsCollection(type, "HashSet");

        static string CollectionKind(ITypeSymbol type) =>
            type is IArrayTypeSymbol ? "array" : IsCollection(type, "Dictionary") ? "map" : IsCollection(type, "HashSet") ? "set" : "list";

        static bool IsCollection(ITypeSymbol type, string name) =>
            type is INamedTypeSymbol n && n.Name == name && n.ContainingNamespace?.ToDisplayString() == "System.Collections.Generic";

        // ---- Calls that take a block ----

        bool IsBlockCall(ExpressionSyntax e) =>
            e is InvocationExpressionSyntax call && call.ArgumentList.Arguments.Count > 0 && call.ArgumentList.Arguments.Any(a => a.Expression is LambdaExpressionSyntax)
            && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && (TakesBlock(m) || IsTide(m.ContainingType, "World") && m.Name == "Edit"
                || IsTide(m.ContainingType, "Parallel") || IsCollection(m.ContainingType, "List") && m.Name == "Sort");

        static bool TakesBlock(IMethodSymbol m) =>
            m.Parameters.Length > 0 && m.Parameters.Last().Type is INamedTypeSymbol last && last.Name == "Action" && last.ContainingNamespace?.ToDisplayString() == "System" && last.TypeArguments.Length == 0;

        // Writes a call whose last argument is a lambda as Tide's call with a block after it. False when it isn't one.
        bool BlockCall(InvocationExpressionSyntax call, int depth)
        {
            if (!IsBlockCall(call))
                return false;
            var m = (IMethodSymbol)model.GetSymbolInfo(call).Symbol;
            var args = call.ArgumentList.Arguments;
            var receiver = (call.Expression as MemberAccessExpressionSyntax)?.Expression;

            if (IsTide(m.ContainingType, "World") && m.Name == "Edit")
            {
                // world.Edit(target, (ref Health health) => { ... }) is world.Edit<Health>(target, health) { ... }
                var lambda = args[1].Expression as ParenthesizedLambdaExpressionSyntax;
                var parameter = lambda?.ParameterList.Parameters.FirstOrDefault();
                if (parameter == null)
                {
                    Report(args[1], "TCS0120", "An Edit's block names the component: `world.Edit(target, (ref Health health) => { ... })`");
                    return true;
                }
                Line(depth, Expression(receiver) + ".Edit<" + TypeName(m.TypeArguments[0], call) + ">(" + Expression(args[0].Expression) + ", " + parameter.Identifier.ValueText + ")");
                Block(lambda, depth);
                return true;
            }
            if (IsTide(m.ContainingType, "Parallel"))
            {
                var lambda = args.Select(a => a.Expression).OfType<LambdaExpressionSyntax>().First();
                string name = lambda is SimpleLambdaExpressionSyntax simple ? simple.Parameter.Identifier.ValueText : ((ParenthesizedLambdaExpressionSyntax)lambda).ParameterList.Parameters[0].Identifier.ValueText;
                var source = args[0].Expression;
                string indexed = "";
                if (IsIndexed(source, out var inner))
                {
                    indexed = "indexed ";
                    source = inner;
                }
                string by = "", offset = "";
                foreach (var a in args)
                {
                    if (a.NameColon?.Name.Identifier.ValueText == "by")
                        by = " by " + Expression(a.Expression);
                    else if (a.NameColon?.Name.Identifier.ValueText == "offset")
                        offset = " offset " + Expression(a.Expression);
                }
                Line(depth, indexed + "parallel (var " + name + " in " + Expression(source) + by + offset + ")");
                Block(lambda, depth);
                return true;
            }
            if (IsCollection(m.ContainingType, "List") && m.Name == "Sort")
            {
                // items.Sort((a, b) => a.x.CompareTo(b.x)) is items.Sort(a, b) { return a.x < b.x; }
                if (!(args[0].Expression is ParenthesizedLambdaExpressionSyntax lambda) || lambda.ParameterList.Parameters.Count != 2)
                {
                    Report(args[0], "TCS0121", "A sort's comparison is a lambda of two elements: `items.Sort((a, b) => a.x.CompareTo(b.x))`");
                    return true;
                }
                Line(depth, Expression(receiver) + ".Sort(" + lambda.ParameterList.Parameters[0].Identifier.ValueText + ", " + lambda.ParameterList.Parameters[1].Identifier.ValueText + ")");
                Line(depth, "{");
                bool saved = sortComparison;
                sortComparison = true;
                if (lambda.Body is ExpressionSyntax e)
                    Line(depth + 1, "return " + Comparison(e) + ";");
                else
                    foreach (var statement in ((BlockSyntax)lambda.Body).Statements)
                        Statement(statement, depth + 1);
                sortComparison = saved;
                Line(depth, "}");
                return true;
            }
            // A function or a built-in whose last parameter is an Action: Section("Audio", () => { ... }) is Section("Audio") { ... }
            var last = args.Last().Expression as LambdaExpressionSyntax;
            if (last == null)
            {
                Report(args.Last(), "TCS0122", "The block a call takes is written as a lambda, last: `Section(\"Audio\", () => { ... })`");
                return true;
            }
            var before = string.Join(", ", args.Take(args.Count - 1).Select(Argument));
            Line(depth, Callee(call, m) + "(" + before + ")");
            Block(last, depth);
            return true;
        }

        void Block(LambdaExpressionSyntax lambda, int depth)
        {
            Line(depth, "{");
            if (lambda.Body is BlockSyntax block)
                foreach (var statement in block.Statements)
                    Statement(statement, depth + 1);
            else
                ExpressionStatement((ExpressionSyntax)lambda.Body, depth + 1);
            Line(depth, "}");
        }

        // C#'s comparison is negative when a goes first; Tide's says whether it does.
        string Comparison(ExpressionSyntax e)
        {
            if (e is InvocationExpressionSyntax call && call.Expression is MemberAccessExpressionSyntax access && access.Name.Identifier.ValueText == "CompareTo" && call.ArgumentList.Arguments.Count == 1)
                return Expression(access.Expression) + " < " + Expression(call.ArgumentList.Arguments[0].Expression);
            return "(" + Expression(e) + ") < 0";
        }

        // `q.Indexed()` in a foreach or a parallel loop: `indexed foreach (... in q)`.
        bool IsIndexed(ExpressionSyntax e, out ExpressionSyntax inner)
        {
            inner = null;
            if (e is InvocationExpressionSyntax call && call.Expression is MemberAccessExpressionSyntax access && access.Name.Identifier.ValueText == "Indexed"
                && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && IsTideApi(m))
            {
                inner = access.Expression;
                return true;
            }
            return false;
        }
    }
}
