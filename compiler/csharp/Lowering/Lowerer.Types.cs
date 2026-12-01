// C#'s types as Tide's.

using System.Linq;
using Microsoft.CodeAnalysis;

namespace Tide.CSharp
{
    public sealed partial class Lowerer
    {
        string TypeName(ITypeSymbol type, SyntaxNode at)
        {
            if (type == null)
                return "int";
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
                case SpecialType.System_UInt16:
                case SpecialType.System_UInt32:
                case SpecialType.System_UInt64:
                case SpecialType.System_Int16:
                case SpecialType.System_SByte:
                    return TypeRefused(type, at, $"Tide's whole numbers are int, long and byte (and an enum's ushort): use `{(type.SpecialType == SpecialType.System_UInt64 ? "long" : "int")}`");
            }
            if (type is ITypeParameterSymbol parameter)
                return parameter.Name;
            if (type is IArrayTypeSymbol)
                return TypeRefused(type, at, "A Tide array is a field with its length in its type (`[Length(8)] public int[] lanes`); anywhere else, use a `List<T>`");
            if (!(type is INamedTypeSymbol named))
                return TypeRefused(type, at, null);

            if (named.OriginalDefinition.SpecialType == SpecialType.System_Nullable_T)
                return TypeName(named.TypeArguments[0], at) + "?";
            if (IsUnity(named))
                return UnityTypeName(named, at);
            if (IsMathematics(named))
                return named.Name;
            if (IsCollection(named, "List"))
                return "List<" + TypeName(named.TypeArguments[0], at) + ">";
            if (IsCollection(named, "Dictionary"))
                return "Map<" + TypeName(named.TypeArguments[0], at) + ", " + TypeName(named.TypeArguments[1], at) + ">";
            if (IsCollection(named, "HashSet"))
                return "Set<" + TypeName(named.TypeArguments[0], at) + ">";
            if (named.ContainingNamespace?.ToDisplayString() == "System" && (named.Name == "Action" || named.Name == "Func"))
                return named.Name + (named.TypeArguments.Length == 0 ? "" : "<" + string.Join(", ", named.TypeArguments.Select(t => TypeName(t, at))) + ">");
            // A delegate of the game's (one with a `ref` parameter, which C#'s Func can't say): Tide's Func, `mut` there
            if (named.TypeKind == TypeKind.Delegate && named.DelegateInvokeMethod is IMethodSymbol invoke)
                return "Func<" + string.Join(", ", invoke.Parameters.Select(p => (p.RefKind == RefKind.Ref ? "mut " : "") + TypeName(p.Type, at))
                    .Concat(new[] { invoke.ReturnsVoid ? "void" : TypeName(invoke.ReturnType, at) })) + ">";
            // A game shader's configured stage, which the generator writes: Tide's own type of the shader's name
            if (named.GetAttributes().Any(a => a.AttributeClass?.Name == "ConfiguredStageAttribute"))
                return Reference(named);
            if (IsTide(named, "Query") || IsResultType(named) || IsTide(named, "TideTask"))
                return TypeRefused(type, at, $"A {named.Name} is written where Tide takes one: a query as a parameter, a result or a task as what a function returns");
            if (IsTideApi(named))
                return named.Name + Generic(named, at);
            if (named.TypeKind == TypeKind.Enum || named.TypeKind == TypeKind.Struct)
            {
                if (named.DeclaringSyntaxReferences.Length == 0 && !IsGenerated(named))
                    return TypeRefused(type, at, null);
                if (IsRow(named))
                    return TypeRefused(type, at, $"`{named.Name}` is a query's row, which Tide hands as `Query<{named.Name}>` and its foreach");
                Reach(named);
                return Reference(named) + Generic(named, at);
            }
            if (named.TypeKind == TypeKind.Class && named.DeclaringSyntaxReferences.Length > 0)
                return TypeRefused(type, at, $"`{named.Name}` is a class: Tide's values are copied whole, which a class isn't. Make it a struct");
            return TypeRefused(type, at, null);
        }

        string Generic(INamedTypeSymbol type, SyntaxNode at) =>
            type.TypeArguments.Length == 0 ? "" : "<" + string.Join(", ", type.TypeArguments.Select(t => TypeName(t, at))) + ">";

        string TypeRefused(ITypeSymbol type, SyntaxNode at, string why)
        {
            var message = $"`{type.ToDisplayString()}` has no Tide type. " + (why ?? "Tide's values are numbers, bool, char, string, vectors and matrices, colors, List<T>, Dictionary<K, V>, HashSet<T>, Tide's own types and the game's structs and enums");
            if (at != null)
                Report(at, "TCS0300", message);
            else
                Report(Location.None, "TCS0300", message);
            return "int";
        }
    }
}
