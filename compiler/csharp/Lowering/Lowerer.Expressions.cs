// Expressions: what C# and Tide write alike lowers as it is; names, calls, values made, casts, text, switch
// expressions, patterns, lambdas and awaits are rewritten where Tide spells them its own way.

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
    public sealed partial class Lowerer
    {
        string Condition(ExpressionSyntax e) => Expression(e);

        string Expression(ExpressionSyntax e)
        {
            switch (e)
            {
                case LiteralExpressionSyntax literal:
                    return Literal(literal);
                case ParenthesizedExpressionSyntax p:
                    return "(" + Expression(p.Expression) + ")";
                case BinaryExpressionSyntax b when b.IsKind(SyntaxKind.AsExpression) || b.IsKind(SyntaxKind.IsExpression):
                    Report(b, "TCS0130", "Tide has no type tests or `as`: a value's type is known where it's written");
                    return "false";
                case BinaryExpressionSyntax b when b.IsKind(SyntaxKind.EqualsExpression) || b.IsKind(SyntaxKind.NotEqualsExpression):
                    return Equality(b);
                case BinaryExpressionSyntax b:
                    return Expression(b.Left) + " " + b.OperatorToken.Text + " " + Expression(b.Right);
                case AssignmentExpressionSyntax a:
                    return Expression(a.Left) + " " + a.OperatorToken.Text + " " + Expression(a.Right);
                case PrefixUnaryExpressionSyntax u:
                    return u.OperatorToken.Text + Expression(u.Operand);
                case PostfixUnaryExpressionSyntax u when u.IsKind(SyntaxKind.SuppressNullableWarningExpression):
                    return Expression(u.Operand);
                case PostfixUnaryExpressionSyntax u:
                    return Expression(u.Operand) + u.OperatorToken.Text;
                case ConditionalExpressionSyntax c:
                    return Expression(c.Condition) + " ? " + Expression(c.WhenTrue) + " : " + Expression(c.WhenFalse);
                case IdentifierNameSyntax id:
                    return Identifier(id);
                case GenericNameSyntax g:
                    return g.Identifier.ValueText + TypeArguments(g, g);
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
                case CastExpressionSyntax cast:
                    return Cast(cast);
                case InterpolatedStringExpressionSyntax text:
                    return Interpolated(text);
                case SwitchExpressionSyntax sw:
                    return SwitchExpression(sw);
                case IsPatternExpressionSyntax pattern:
                    return Pattern(pattern);
                case AwaitExpressionSyntax wait:
                    return "await " + Expression(wait.Expression);
                case CheckedExpressionSyntax c:
                    return Expression(c.Expression);
                case LambdaExpressionSyntax lambda:
                    return Lambda(lambda);
                case ThisExpressionSyntax t:
                    Report(t, "TCS0131", "`this` alone is the whole struct, which Tide's methods don't have: name its fields, or pass what's needed");
                    return "this";
                case ConditionalAccessExpressionSyntax ca:
                    Report(ca.OperatorToken, "TCS0132", "Tide has no null: `?.` has nothing to skip. A value that may be missing is a `T?`, read with `??` or `is`");
                    return "default";
                case TupleExpressionSyntax t:
                    Report(t, "TCS0133", "Tide has no tuples: a struct names what goes together");
                    return "default";
                case ThrowExpressionSyntax t:
                    Report(t, "TCS0110", "Tide has no exceptions: errors are values. Return a `Result<T, E>` and `return Fail(error);`");
                    return "default";
                case ArrayCreationExpressionSyntax a:
                    Report(a, "TCS0134", "A Tide array is a field with its length in its type (`[Length(8)] public int[] lanes`); for a list of any length, `new List<T>()`");
                    return "default";
                case ImplicitArrayCreationExpressionSyntax a:
                    Report(a, "TCS0134", "A Tide array is a field with its length in its type (`[Length(8)] public int[] lanes`); for a list of any length, `new List<T> { ... }`");
                    return "default";
                case DeclarationExpressionSyntax d when d.Designation is SingleVariableDesignationSyntax single:
                    return (d.Type.IsVar ? "var" : TypeName(model.GetTypeInfo(d.Type).Type, d)) + " " + single.Identifier.ValueText;
                case DeclarationExpressionSyntax d when d.Designation is DiscardDesignationSyntax:
                    return "_";
                case RangeExpressionSyntax r:
                    Report(r, "TCS0135", "Tide has no ranges: `Substring(start, length)` for text, a loop for lists");
                    return "default";
                case SizeOfExpressionSyntax s:
                    Report(s, "TCS0136", "`sizeof` is .NET's layout, which isn't Tide's");
                    return "0";
                case TypeOfExpressionSyntax t:
                    Report(t, "TCS0137", "`typeof` names a type for an attribute only: Tide code has no type values");
                    return "default";
                default:
                    Report(e, "TCS0102", $"A `{e.Kind()}` can't be lowered to Tide yet");
                    return "default";
            }
        }

        string Literal(LiteralExpressionSyntax literal)
        {
            switch (literal.Kind())
            {
                case SyntaxKind.NumericLiteralExpression:
                    // A float stays one where `var` takes its type: 1e9f is 1000000000.0, never the int 1000000000.
                    return literal.Token.Value switch
                    {
                        float f => Fractional(Number(f, true)),
                        double d => Fractional(Number(d, false)),
                        _ => literal.Token.Text.TrimEnd('u', 'U', 'l', 'L'),
                    };
                case SyntaxKind.TrueLiteralExpression:
                    return "true";
                case SyntaxKind.FalseLiteralExpression:
                    return "false";
                case SyntaxKind.DefaultLiteralExpression:
                    return "default";
                case SyntaxKind.NullLiteralExpression:
                    // Nothing, for a T?: Tide's null is that alone.
                    if (model.GetTypeInfo(literal).ConvertedType is INamedTypeSymbol n && n.OriginalDefinition.SpecialType == SpecialType.System_Nullable_T)
                        return "null";
                    Report(literal, "TCS0103", "Tide has no null but a `T?`'s nothing: an entity that's none is `default`, and a value that may be missing is a `T?`");
                    return "default";
                case SyntaxKind.StringLiteralExpression:
                    return literal.Token.Text.StartsWith("@", StringComparison.Ordinal) ? Quote((string)literal.Token.Value) : literal.Token.Text;
                case SyntaxKind.CharacterLiteralExpression:
                    return literal.Token.Text;
            }
            Report(literal, "TCS0104", $"`{literal}` can't be lowered to Tide yet");
            return "default";
        }

        // A float as Tide writes it: the shortest text that reads back as the same float.
        static string Number(double value, bool single)
        {
            string text = single ? ((float)value).ToString("R", CultureInfo.InvariantCulture) : value.ToString("R", CultureInfo.InvariantCulture);
            if (text.Contains("E"))
                text = single ? ((decimal)(float)value).ToString(CultureInfo.InvariantCulture) : ((decimal)value).ToString(CultureInfo.InvariantCulture);
            return text;
        }

        static string Fractional(string number) =>
            number.IndexOfAny(new[] { '.', 'E', 'e' }) >= 0 || number.Contains("Infinity") || number.Contains("NaN") ? number : number + ".0";

        string Identifier(IdentifierNameSyntax id)
        {
            var symbol = model.GetSymbolInfo(id).Symbol;
            if (symbol is IParameterSymbol p && Same(p, entityParameter))
                return "this";
            if (symbol is ILocalSymbol local && borrows.TryGetValue(local, out var place))
                return place;
            switch (symbol)
            {
                case IFieldSymbol f when f.IsStatic && f.DeclaringSyntaxReferences.Length > 0 && !IsGenerated(f):
                    Reach(f);
                    return Reference(f);
                case IFieldSymbol f when f.ContainingType?.TypeKind == TypeKind.Enum:
                    Reach(f.ContainingType);
                    return Reference(f.ContainingType) + "." + f.Name;
                case IMethodSymbol m when m.IsStatic && m.DeclaringSyntaxReferences.Length > 0:
                    // A function named as a value (a Func, a shader handed to a draw).
                    Reach(m);
                    return Reference(m);
                case INamedTypeSymbol t:
                    if (IsUnity(t))
                        return UnityTypeName(t, id);
                    Reach(t);
                    return Reference(t);
            }
            return id.Identifier.ValueText;
        }

        string MemberAccess(MemberAccessExpressionSyntax m)
        {
            var symbol = model.GetSymbolInfo(m).Symbol;
            if (symbol == null)
            {
                Report(m, "TCS0138", $"`{m}` names nothing one thing here");
                return "default";
            }
            if (IsUnity(symbol.ContainingType) || IsMathematics(symbol.ContainingType))
                return UnityMember(m, symbol);
            var library = LibraryMember(m, symbol);
            if (library != null)
                return library;
            // `this.x` in a struct's method is x: Tide's methods see their fields by name.
            if (m.Expression is ThisExpressionSyntax)
                return m.Name.Identifier.ValueText;
            switch (symbol)
            {
                case IFieldSymbol f when f.ContainingType?.TypeKind == TypeKind.Enum:
                    Reach(f.ContainingType);
                    return Reference(f.ContainingType) + "." + f.Name;
                case IFieldSymbol f when f.IsStatic && f.DeclaringSyntaxReferences.Length > 0 && !IsGenerated(f):
                    // A constant of a class or a struct: Tide's constants belong to their namespace.
                    Reach(f);
                    return Reference(f);
                case INamedTypeSymbol t:
                    if (IsUnity(t))
                        return UnityTypeName(t, m);
                    Reach(t);
                    return Reference(t);
                case IMethodSymbol method when method.IsStatic && method.DeclaringSyntaxReferences.Length > 0:
                    Reach(method);
                    return Reference(method);
            }
            return Expression(m.Expression) + "." + m.Name.Identifier.ValueText;
        }

        // ---- Calls ----

        string Invocation(InvocationExpressionSyntax call)
        {
            if (call.Expression is IdentifierNameSyntax nameof && nameof.Identifier.ValueText == "nameof" && model.GetSymbolInfo(call).Symbol == null)
                return Quote(call.ArgumentList.Arguments[0].Expression.ToString().Split('.').Last());
            if (!(model.GetSymbolInfo(call).Symbol is IMethodSymbol method))
            {
                Report(call, "TCS0105", $"`{call.Expression}` names no one method here");
                return "default";
            }
            if (IsBlockCall(call))
            {
                Report(call, "TCS0123", "A call that takes a block is a statement of its own in Tide: write it on its own line");
                return "default";
            }
            // A Func's or an Action's value called: `content()`, `pick(a, b)`.
            if (method.MethodKind == MethodKind.DelegateInvoke)
                return Expression(call.Expression) + "(" + Arguments(call) + ")";
            if (IsUnity(method.ContainingType) || IsMathematics(method.ContainingType))
                return UnityCall(call, method);
            var library = LibraryCall(call, method);
            if (library != null)
                return library;
            if (method.DeclaringSyntaxReferences.Length > 0 && !IsGenerated(method))
            {
                if (Entries.Any(k => Has(method, k)))
                {
                    Report(call, "TCS0106", $"`{method.Name}` is a system, handler, view, command or shader: Tide runs it, and code doesn't call it. Move what both need into a helper method and call that");
                    return "default";
                }
                if (!method.IsStatic && method.ContainingType.TypeKind != TypeKind.Struct)
                {
                    Report(call, "TCS0107", $"`{method.Name}` is a method of a class, which Tide code can't reach: make it static, or a struct's");
                    return "default";
                }
            }
            if (method.DeclaringSyntaxReferences.Length == 0 && !IsTideApi(method) && !IsGenerated(method))
            {
                Report(call, "TCS0108", $"`{method.ContainingType.ToDisplayString()}.{method.Name}` isn't available in Tide code: it's .NET's, which match code can't reach (it runs as C, on every machine alike). Write it with Tide's API, `math` or `Mathf`");
                return "default";
            }
            return Callee(call, method) + "(" + Arguments(call) + ")";
        }

        // What's written before a call's arguments: a function's name (reached), a method on its receiver, a built-in's.
        string Callee(InvocationExpressionSyntax call, IMethodSymbol method)
        {
            string typeArguments = (call.Expression as GenericNameSyntax ?? (call.Expression as MemberAccessExpressionSyntax)?.Name as GenericNameSyntax) is GenericNameSyntax g
                ? TypeArguments(g, call) : "";
            var receiver = (call.Expression as MemberAccessExpressionSyntax)?.Expression;
            if (method.IsExtensionMethod && method.ReducedFrom != null && receiver != null)
                return Expression(receiver) + "." + method.Name + typeArguments;
            if (method.IsStatic)
            {
                if (IsTideApi(method))
                    return (receiver != null && !(model.GetSymbolInfo(receiver).Symbol is INamedTypeSymbol owner && owner.Name == "Match") ? Expression(receiver) + "." : "") + method.Name + typeArguments;
                Reach(method);
                return Reference(method) + typeArguments;
            }
            return (receiver != null ? Expression(receiver) + "." : "") + method.Name + typeArguments;
        }

        string Arguments(InvocationExpressionSyntax call) => string.Join(", ", call.ArgumentList.Arguments.Select(Argument));

        string Argument(ArgumentSyntax a)
        {
            string name = a.NameColon != null ? a.NameColon.Name.Identifier.ValueText + ": " : "";
            if (a.RefKindKeyword.IsKind(SyntaxKind.OutKeyword))
                return name + "out " + Expression(a.Expression);
            return name + Expression(a.Expression);
        }

        string TypeArguments(GenericNameSyntax g, SyntaxNode at) =>
            "<" + string.Join(", ", g.TypeArgumentList.Arguments.Select(t => TypeName(model.GetTypeInfo(t).Type, at))) + ">";

        // ---- Values made ----

        string Creation(BaseObjectCreationExpressionSyntax creation)
        {
            var type = model.GetTypeInfo(creation).Type as INamedTypeSymbol;
            if (type == null)
            {
                Report(creation, "TCS0140", "The type made here isn't known");
                return "default";
            }
            var args = creation.ArgumentList?.Arguments ?? default;
            if (IsShared(type))
                return NewCollection(creation, type, args);
            if (IsUnity(type) || IsMathematics(type) || IsTideApi(type) && args.Count > 0)
            {
                if (creation.Initializer != null)
                    Report(creation.Initializer, "TCS0141", $"Set a {type.Name}'s parts through its constructor: `new {type.Name}(...)`");
                return TypeName(type, creation) + "(" + string.Join(", ", args.Select(a => Expression(a.Expression))) + ")";
            }
            string name = TypeName(type, creation);
            if (args.Count > 0)
            {
                Report(creation, "TCS0109", $"Tide values have no constructors: set `{type.Name}`'s fields by name instead, as `new {type.Name} {{ field = value }}`");
                return "default";
            }
            var inits = creation.Initializer?.Expressions ?? default;
            if (inits.Count == 0)
                return creation.Parent is ArgumentSyntax arg && IsSpawnArgument(arg) ? name : name + " { }";
            var fields = new List<string>();
            foreach (var init in inits)
            {
                if (init is AssignmentExpressionSyntax a && a.Left is IdentifierNameSyntax field)
                    fields.Add(field.Identifier.ValueText + " = " + Expression(a.Right));
                else
                    Report(init, "TCS0142", "Set fields by name here: `field = value`");
            }
            return name + " { " + string.Join(", ", fields) + " }";
        }

        bool IsSpawnArgument(ArgumentSyntax arg) =>
            arg.Parent?.Parent is InvocationExpressionSyntax call && model.GetSymbolInfo(call).Symbol is IMethodSymbol m && IsTideApi(m) && (m.Name == "Spawn" || m.Name == "Add");

        // A new list, map or set is empty (`[]`), or holds what its initializer lists; one made from another is a copy.
        string NewCollection(BaseObjectCreationExpressionSyntax creation, INamedTypeSymbol type, SeparatedSyntaxList<ArgumentSyntax> args)
        {
            if (args.Count == 1 && model.GetTypeInfo(args[0].Expression).Type is ITypeSymbol from && IsShared(from))
                return Expression(args[0].Expression);
            if (args.Count > 0)
            {
                Report(creation, "TCS0143", $"A {CollectionKind(type)} is made empty, `new {type.Name}<...>()`, with its elements (`{{ a, b }}`), or as a copy of another; a capacity means nothing in Tide");
                return "[]";
            }
            var inits = creation.Initializer?.Expressions ?? default;
            if (inits.Count == 0)
                return "[]";
            if (IsCollection(type, "Dictionary"))
            {
                Report(creation.Initializer, "TCS0144", "A Tide map is made empty and filled after: `var m = new Dictionary<K, V>(); m[k] = v;`");
                return "[]";
            }
            return "[" + string.Join(", ", inits.Select(Expression)) + "]";
        }

        // ---- Rewritten forms ----

        // (int)x is int(x), (Phase)n is Phase(n); a cast C# needs between Tide's same types says nothing.
        string Cast(CastExpressionSyntax cast)
        {
            var to = model.GetTypeInfo(cast.Type).Type;
            var from = model.GetTypeInfo(cast.Expression).Type;
            if (to == null)
                return Expression(cast.Expression);
            if (from != null && TypeName(to, cast) == TypeName(from, cast))
                return Expression(cast.Expression);
            if (to.SpecialType == SpecialType.System_Object || to.TypeKind == TypeKind.Interface)
            {
                Report(cast, "TCS0145", "Tide has no boxing: a value keeps its own type");
                return Expression(cast.Expression);
            }
            return TypeName(to, cast) + "(" + Expression(cast.Expression) + ")";
        }

        // $"score {s:F2}": Tide's interpolation is C#'s.
        string Interpolated(InterpolatedStringExpressionSyntax text)
        {
            if (text.StringStartToken.Text.Contains("@"))
            {
                Report(text, "TCS0146", "A verbatim interpolated string (`$@\"...\"`) isn't Tide's: write `$\"...\"` with `\\n` and `\\\\`");
                return "\"\"";
            }
            var result = new StringBuilder("$\"");
            foreach (var content in text.Contents)
            {
                switch (content)
                {
                    case InterpolatedStringTextSyntax t:
                        result.Append(t.TextToken.Text);
                        break;
                    case InterpolationSyntax i:
                        if (i.AlignmentClause != null)
                            Report(i.AlignmentClause, "TCS0147", "Tide's interpolation has no alignment (`{x,8}`): pad the text yourself");
                        result.Append('{').Append(Expression(i.Expression));
                        if (i.FormatClause != null)
                            result.Append(':').Append(i.FormatClause.FormatStringToken.Text);
                        result.Append('}');
                        break;
                }
            }
            return result.Append('"').ToString();
        }

        string SwitchExpression(SwitchExpressionSyntax sw)
        {
            var arms = new List<string>();
            foreach (var arm in sw.Arms)
            {
                string pattern;
                switch (arm.Pattern)
                {
                    case DiscardPatternSyntax _:
                        pattern = "_";
                        break;
                    case ConstantPatternSyntax constant when arm.WhenClause == null:
                        pattern = Expression(constant.Expression);
                        break;
                    default:
                        Report(arm.Pattern, "TCS0148", "A Tide switch expression's arms are constants and `_`: test anything else with `?:`");
                        pattern = "_";
                        break;
                }
                arms.Add(pattern + " => " + Expression(arm.Expression));
            }
            return Expression(sw.GoverningExpression) + " switch { " + string.Join(", ", arms) + " }";
        }

        // `x is int v` on a T? is Tide's; `x is null` is `x == null`; a constant is `==`.
        string Pattern(IsPatternExpressionSyntax pattern)
        {
            var value = Expression(pattern.Expression);
            switch (pattern.Pattern)
            {
                case ConstantPatternSyntax constant when constant.Expression.IsKind(SyntaxKind.NullLiteralExpression):
                    return value + " == null";
                case UnaryPatternSyntax not when not.Pattern is ConstantPatternSyntax c && c.Expression.IsKind(SyntaxKind.NullLiteralExpression):
                    return value + " != null";
                case ConstantPatternSyntax constant:
                    return value + " == " + Expression(constant.Expression);
                case DeclarationPatternSyntax declaration when declaration.Designation is SingleVariableDesignationSyntax single:
                    return value + " is " + TypeName(model.GetTypeInfo(declaration.Type).Type, declaration) + " " + single.Identifier.ValueText;
                case TypePatternSyntax type:
                    return value + " is " + TypeName(model.GetTypeInfo(type.Type).Type, type);
            }
            Report(pattern.Pattern, "TCS0149", "Tide's `is` tests a `T?` or a result: `is int v`, `is null`. Compare anything else with `==` or `<`");
            return "false";
        }

        // `==` of two vectors in Unity is "within 1e-5"; everything else is Tide's own `==`.
        string Equality(BinaryExpressionSyntax b)
        {
            if (model.GetSymbolInfo(b).Symbol is IMethodSymbol op && IsUnity(op.ContainingType) && (op.ContainingType.Name.StartsWith("Vector", StringComparison.Ordinal) && !op.ContainingType.Name.EndsWith("Int", StringComparison.Ordinal)))
            {
                var helper = UnityVectorEquals(op.ContainingType.Name);
                var test = helper + "(" + Expression(b.Left) + ", " + Expression(b.Right) + ")";
                return b.IsKind(SyntaxKind.EqualsExpression) ? test : "!" + test;
            }
            return Expression(b.Left) + " " + b.OperatorToken.Text + " " + Expression(b.Right);
        }

        // A lambda as a value: a Func. Its parameters' types come from where it goes, as Tide's do.
        string Lambda(LambdaExpressionSyntax lambda)
        {
            if (lambda.Body is BlockSyntax)
            {
                Report(lambda, "TCS0150", "A Tide lambda is one expression, `x => x * 2`: a lambda with a block goes last in a call that takes one, or becomes a method");
                return "default";
            }
            // Tide's lambdas name their parameters' types, which C# worked out from where the lambda goes.
            var symbol = model.GetSymbolInfo(lambda).Symbol as IMethodSymbol;
            string parameters = symbol == null ? "()" : "(" + string.Join(", ", symbol.Parameters.Select(p =>
                (p.RefKind == RefKind.Ref ? "mut " : "") + TypeName(p.Type, lambda) + " " + p.Name)) + ")";
            return parameters + " => " + Expression((ExpressionSyntax)lambda.Body);
        }
    }
}
