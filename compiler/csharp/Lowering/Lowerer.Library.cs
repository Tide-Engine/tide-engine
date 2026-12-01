// .NET's types Tide has too (text, lists, maps, sets, nullables), Tide's own API's special forms (Spawn, Local.Spawn,
// Remove<T>, results, commands, shader handles), and the tasks and results the C# spelling uses.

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
        static readonly HashSet<string> TextMethods = new HashSet<string>(StringComparer.Ordinal)
        {
            "Contains", "EndsWith", "IndexOf", "Replace", "StartsWith", "Substring", "Split", "ToBytes", "ToUpper", "ToLower", "Trim",
        };

        static readonly HashSet<string> ListMethods = new HashSet<string>(StringComparer.Ordinal)
        {
            "Add", "Insert", "RemoveAt", "Clear", "Contains", "IndexOf", "Remove",
        };

        // A member of .NET's or Tide's own that Tide writes its own way, or null for the plain `receiver.name`.
        string LibraryMember(MemberAccessExpressionSyntax m, ISymbol symbol)
        {
            var owner = symbol.ContainingType;
            string name = symbol.Name;
            string receiver() => Expression(m.Expression);

            if (owner?.Name == "TideShaders" || owner?.Name == "TideCommands")
                return name;
            if (IsTide(owner, "Random") && symbol.IsStatic)
                return Roll(name, null, m);
            if (owner?.SpecialType == SpecialType.System_String)
            {
                if (name == "Length")
                    return receiver() + ".length";
                if (name == "Empty")
                    return "\"\"";
            }
            if (owner != null && (IsCollection(owner, "List") || IsCollection(owner, "Dictionary") || IsCollection(owner, "HashSet")) && name == "Count")
                return receiver() + ".count";
            if (owner?.SpecialType == SpecialType.System_Array && name == "Length")
                return receiver() + ".count";
            if (owner != null && owner.Name == "KeyValuePair" && owner.ContainingNamespace?.ToDisplayString() == "System.Collections.Generic")
                return receiver() + "." + name.ToLowerInvariant();
            if (owner?.OriginalDefinition.SpecialType == SpecialType.System_Nullable_T)
            {
                if (name == "HasValue")
                    return "(" + receiver() + " != null)";
                if (name == "Value")
                    return receiver() + "!";
            }
            if (owner != null && (owner.SpecialType == SpecialType.System_Int32 || owner.SpecialType == SpecialType.System_Single) && symbol is IFieldSymbol constant && constant.HasConstantValue)
            {
                return constant.ConstantValue switch
                {
                    int i => i.ToString(System.Globalization.CultureInfo.InvariantCulture),
                    float f when !float.IsInfinity(f) && !float.IsNaN(f) => Number(f, true),
                    _ => Refused(m, $"`{owner.Name}.{name}` has no Tide value: the simulation never holds infinities or NaN"),
                };
            }
            if (owner != null && IsDotNet(owner))
                return Refused(m, $"`{owner.Name}.{name}` is .NET's, which Tide code can't reach (it runs as C, on every machine alike)");
            return null;
        }

        // A call of .NET's or Tide's own that Tide writes its own way, or null for the plain call.
        string LibraryCall(InvocationExpressionSyntax call, IMethodSymbol method)
        {
            var owner = method.ContainingType;
            string name = method.Name;
            var args = call.ArgumentList.Arguments;
            var receiver = (call.Expression as MemberAccessExpressionSyntax)?.Expression;
            string target() => receiver != null ? Expression(receiver) : "";

            if (owner?.Name == "TideCommands")
                return (method.IsExtensionMethod && receiver != null ? target() + "." : "") + name + "(" + Arguments(call) + ")";
            if (owner?.Name == "TideAudio")
                return name + "(" + Arguments(call) + ")";

            if (IsResultType(owner))
            {
                switch (name)
                {
                    case "Try": return "try " + target();
                    case "Or": return target() + " ?? " + Expression(args[0].Expression);
                    case "OrDefault": return target() + "!";
                    case "TryGet": return target() + " is " + TypeName(owner.TypeArguments[0], call) + " " + OutName(args[0]);
                    case "Failed" when args.Count == 1: return target() + " is " + TypeName(owner.TypeArguments.Last(), call) + " " + OutName(args[0]);
                    case "Is": return target() + " is " + Expression(args[0].Expression);
                    case "Succeeded": return "!(" + target() + " is " + TypeName(owner.TypeArguments.Last(), call) + ")";
                }
            }
            if (IsTide(owner, "Random") && method.IsStatic)
                return Roll(name, method, call);
            if (IsTideApi(method))
            {
                switch (owner.Name)
                {
                    // input.jump.Down() is Tide's input.jump.down: the bool against the previous tick
                    case "InputEdges":
                        return Expression(receiver ?? call.ArgumentList.Arguments[0].Expression) + "." + name.ToLowerInvariant();
                    case "Results" when name == "Fail":
                        return Refused(call, "`Fail(...)` ends the function with an error: write it as `return Fail(error);`");
                    case "Colors" when name == "Of":
                        return "Color(" + Arguments(call) + ")";
                    case "Local" when name == "Spawn":
                        return "local Spawn(" + Arguments(call) + ")";
                    case "EntityOperations" when name == "Remove":
                        return target() + ".Remove(" + TypeName(method.TypeArguments[0], call) + ")";
                    case "Query" when name == "Indexed":
                        return Refused(call, "`Indexed()` says a loop is indexed: it goes in a foreach or a parallel loop, `foreach (var o in others.Indexed())`");
                }
                return null;
            }

            if (owner?.SpecialType == SpecialType.System_String || method.ReducedFrom?.ContainingType.SpecialType == SpecialType.System_String)
            {
                if (method.IsStatic && name == "IsNullOrEmpty")
                    return "(" + Expression(args[0].Expression) + ".length == 0)";
                if (!method.IsStatic && TextMethods.Contains(name))
                    return target() + "." + name + "(" + Arguments(call) + ")";
                return Refused(call, $"Tide's text has no `{name}`: it has Contains, StartsWith, EndsWith, IndexOf, Substring, Replace, ToUpper, ToLower, Trim, Split and ToBytes, and `$\"...\"` to build text");
            }
            // C#'s three-way comparison, of numbers and of `comparable` type parameters: Tide compares with < and >.
            if (name == "CompareTo" && args.Count == 1 && receiver != null)
            {
                string a = target(), b = Expression(args[0].Expression);
                return "(" + a + " < " + b + " ? -1 : " + a + " > " + b + " ? 1 : 0)";
            }
            if (name == "ToString" && args.Count == 0 && receiver != null)
                return "$\"{" + target() + "}\"";
            if ((owner?.SpecialType == SpecialType.System_Int32 || owner?.SpecialType == SpecialType.System_Single) && method.IsStatic)
            {
                if (name == "TryParse" && args.Count == 2)
                    return TypeName(owner, call) + ".TryParse(" + Arguments(call) + ")";
                return Refused(call, $"`{owner.Name}.{name}` isn't Tide's: read numbers with `{owner.Name}.TryParse(text, out var value)`");
            }
            if (owner != null && IsCollection(owner, "List"))
            {
                if (ListMethods.Contains(name))
                    return target() + "." + name + "(" + Arguments(call) + ")";
                return Refused(call, $"Tide's lists have no `{name}`: they have Add, Insert, RemoveAt, Remove, Clear, Contains, IndexOf and Sort; loop for anything else");
            }
            if (owner != null && IsCollection(owner, "Dictionary"))
            {
                switch (name)
                {
                    case "ContainsKey": return target() + ".Has(" + Arguments(call) + ")";
                    case "TryGetValue": return target() + ".TryGet(" + Arguments(call) + ")";
                    case "Remove" when args.Count == 1: return target() + ".Remove(" + Arguments(call) + ")";
                    case "Clear": return target() + ".Clear()";
                    case "Add": return Refused(call, "`Add` on a map is a statement of its own in Tide: `map[key] = value;`");
                }
                return Refused(call, $"Tide's maps have no `{name}`: they have `map[key]`, ContainsKey, TryGetValue, Remove and Clear, and a foreach over entries");
            }
            if (owner != null && IsCollection(owner, "HashSet"))
            {
                switch (name)
                {
                    case "Add": case "Remove": case "Clear": return target() + "." + name + "(" + Arguments(call) + ")";
                    case "Contains": return target() + ".Has(" + Arguments(call) + ")";
                }
                return Refused(call, $"Tide's sets have no `{name}`: they have Add, Contains, Remove and Clear, and a foreach over keys");
            }
            if (owner?.OriginalDefinition.SpecialType == SpecialType.System_Nullable_T && name == "GetValueOrDefault" && args.Count == 0)
                return target() + "!";
            if (owner != null && IsDotNet(owner))
                return Refused(call, $"`{owner.Name}.{name}` is .NET's, which Tide code can't reach (it runs as C, on every machine alike). Write it with Tide's API, `math` or `Mathf`");
            return null;
        }

        // Rolls on the type, written with Unity's names (Tide's own can't sit beside the generator's on one C# struct):
        // Range(int, int) leaves its max out as NextInt does, Range(float, float) is NextFloat's.
        string Roll(string name, IMethodSymbol method, SyntaxNode at)
        {
            var args = at is InvocationExpressionSyntax call ? string.Join(", ", call.ArgumentList.Arguments.Select(a => Expression(a.Expression))) : "";
            switch (name)
            {
                case "Range" when method != null:
                    return (method.Parameters[0].Type.SpecialType == SpecialType.System_Int32 ? "Random.NextInt(" : "Random.NextFloat(") + args + ")";
                case "value": return "Random.NextFloat()";
                case "onUnitSphere": return "Random.NextFloat3Direction()";
                case "rotation":
                case "rotationUniform": return "Random.NextQuaternionRotation()";
            }
            return Refused(at, $"`Random.{name}` has no Tide roll: rolls on the type are Range, value, onUnitSphere and rotation; a generator of the game's (`new Random(seed)`) has NextInt, NextFloat and the rest");
        }

        string OutName(ArgumentSyntax a) =>
            a.Expression is DeclarationExpressionSyntax d && d.Designation is SingleVariableDesignationSyntax single ? single.Identifier.ValueText
                : Refused(a, "This names the value it gives: `out var value`");

        string Refused(SyntaxNode at, string message)
        {
            Report(at, "TCS0200", message);
            return "default";
        }

        static bool IsDotNet(INamedTypeSymbol type)
        {
            var ns = type.ContainingNamespace?.ToDisplayString() ?? "";
            return ns == "System" || ns.StartsWith("System.", StringComparison.Ordinal) || ns.StartsWith("Microsoft", StringComparison.Ordinal);
        }

        // ---- Results and tasks ----

        static bool IsResultType(INamedTypeSymbol type) => type != null && type.Name == "Result" && type.ContainingNamespace?.ToDisplayString() == "Tide";

        // Result<T, E> is a T that fails with E; Result<E> fails with E and has no value.
        static bool IsResult(ITypeSymbol type, out ITypeSymbol value, out ITypeSymbol error)
        {
            value = error = null;
            if (!(type is INamedTypeSymbol n) || !IsResultType(n))
                return false;
            if (n.TypeArguments.Length == 2)
            {
                value = n.TypeArguments[0];
                error = n.TypeArguments[1];
            }
            else
            {
                error = n.TypeArguments[0];
            }
            return true;
        }

        // TideTask is an async void; TideTask<T> an async T.
        static bool IsTask(ITypeSymbol type, out ITypeSymbol value)
        {
            value = null;
            if (!(type is INamedTypeSymbol n) || n.Name != "TideTask" || n.ContainingNamespace?.ToDisplayString() != "Tide")
                return false;
            if (n.TypeArguments.Length == 1)
                value = n.TypeArguments[0];
            return true;
        }
    }
}
