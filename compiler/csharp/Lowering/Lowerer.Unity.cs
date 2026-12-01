// UnityEngine's and Unity.Mathematics' types and math, as Tide's. Unity.Mathematics is Tide's own naming, so `math`
// lowers one to one; UnityEngine's Mathf and Vector members keep Unity's behavior, through helpers written once into
// the output where Tide's built-in differs. Anything else is refused with what to write.

using System;
using System.Collections.Generic;
using System.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Tide.CSharp
{
    public sealed partial class Lowerer
    {
        static bool IsUnity(INamedTypeSymbol type) => type != null && type.ContainingNamespace?.ToDisplayString() == "UnityEngine";
        static bool IsMathematics(INamedTypeSymbol type) => type != null && type.ContainingNamespace?.ToDisplayString() == "Unity.Mathematics";

        static readonly Dictionary<string, string> UnityTypes = new Dictionary<string, string>
        {
            ["Vector2"] = "float2", ["Vector3"] = "float3", ["Vector4"] = "float4",
            ["Vector2Int"] = "int2", ["Vector3Int"] = "int3",
            ["Quaternion"] = "quaternion", ["Matrix4x4"] = "float4x4",
            ["Color"] = "Color", ["Rect"] = "Rect",
            // Unity's own objects, which a [Local] field holds as Tide's does (`local UnityEngine.Mesh badge;`): a script
            // or the Inspector gives one, and Tide's code hands it back (Draw.UnityMesh, Audio.Play)
            ["Mesh"] = "UnityEngine.Mesh", ["Material"] = "UnityEngine.Material", ["AudioClip"] = "UnityEngine.AudioClip",
        };

        string UnityTypeName(INamedTypeSymbol type, SyntaxNode at)
        {
            if (UnityTypes.TryGetValue(type.Name, out var name))
                return name;
            Report(at, "TCS0300", $"`UnityEngine.{type.Name}` has no Tide type: Tide code holds numbers, text, vectors, colors, its own types and the game's structs. A Unity object goes in a MonoBehaviour, or a [Local] field the Unity integration fills");
            return "int";
        }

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

        static readonly Dictionary<string, string[]> Directions = new Dictionary<string, string[]>
        {
            ["zero"] = new[] { "0", "0", "0", "0" },
            ["one"] = new[] { "1", "1", "1", "1" },
            ["up"] = new[] { "0", "1", "0" },
            ["down"] = new[] { "0", "-1", "0" },
            ["left"] = new[] { "-1", "0", "0" },
            ["right"] = new[] { "1", "0", "0" },
            ["forward"] = new[] { "0", "0", "1" },
            ["back"] = new[] { "0", "0", "-1" },
        };

        static int VectorSize(string unityType) => unityType switch
        {
            "Vector2" or "Vector2Int" => 2,
            "Vector3" or "Vector3Int" => 3,
            _ => 4,
        };

        string UnityMember(MemberAccessExpressionSyntax m, ISymbol symbol)
        {
            string type = symbol.ContainingType.Name, name = symbol.Name;
            string receiver() => Expression(m.Expression);

            if (IsMathematics(symbol.ContainingType))
            {
                // Unity.Mathematics is how Tide names its math: its members are Tide's.
                if (type == "math")
                {
                    if (name == "PI" || TideMathHas(MathName(name)))
                        return "Math." + (name == "PI" ? "PI" : MathName(name));
                    return Refused(m, $"`math.{name}` has no Tide value; Tide's Math has the functions of the generated API's `Math`");
                }
                if (symbol.IsStatic && !MathematicsStatics.Contains(type + "." + name))
                    return Refused(m, $"`{type}.{name}` isn't one of Tide's: Tide's {type} has " + string.Join(", ", MathematicsStatics.Where(s => s.StartsWith(type + ".", StringComparison.Ordinal))));
                return symbol.IsStatic ? type + "." + name : receiver() + "." + name;
            }
            if (type == "Color" && symbol.IsStatic && Colors.TryGetValue(name, out var color))
                return color;
            if (UnityTypes.TryGetValue(type, out var tide) && type.StartsWith("Vector", StringComparison.Ordinal))
            {
                if (symbol.IsStatic && Directions.TryGetValue(name, out var parts))
                {
                    int size = VectorSize(type);
                    if (parts.Length < size || name == "forward" && size == 2 || name == "back" && size == 2)
                        return Refused(m, $"`{type}.{name}` has no {size}-part value");
                    return tide + "(" + string.Join(", ", parts.Take(size)) + ")";
                }
                if (!symbol.IsStatic)
                {
                    switch (name)
                    {
                        case "x": case "y": case "z": case "w": return receiver() + "." + name;
                        case "magnitude": return "Math.Length(" + receiver() + ")";
                        case "sqrMagnitude": return "Math.LengthSq(" + receiver() + ")";
                        case "normalized": return UnityNormalized(type) + "(" + receiver() + ")";
                    }
                }
            }
            if (type == "Color" && !symbol.IsStatic && (name == "r" || name == "g" || name == "b" || name == "a"))
                return receiver() + "." + name;
            if (type == "Rect" && !symbol.IsStatic && (name is "x" or "y" or "width" or "height" or "position" or "size" or "center"))
                return receiver() + "." + name;
            if (type == "Quaternion" && name == "identity")
                return "quaternion.identity";
            if (type == "Mathf")
            {
                switch (name)
                {
                    case "PI": return "3.1415927";
                    case "Deg2Rad": return "0.017453292";
                    case "Rad2Deg": return "57.29578";
                    case "Epsilon": return "1.401298E-45";
                }
            }
            if (type == "Random")
                return Roll(name, null, m); // In Tide code, Unity's rolls are Tide's: the run's own generator, the same on every machine
            if (type == "Time" && (name == "deltaTime" || name == "unscaledDeltaTime"))
            {
                if (localCode)
                    return "Frame.dt";
                return Refused(m, $"`Time.{name}` is the frame's, which match code never reads: take Tide's `in Time time` and read `time.dt`, the tick's");
            }
            return Refused(m, $"`{type}.{name}` isn't mapped to Tide: write it with `math` (Unity.Mathematics), Tide's API, or a helper of your own");
        }

        string UnityCall(InvocationExpressionSyntax call, IMethodSymbol method)
        {
            string type = method.ContainingType.Name, name = method.Name;
            var args = call.ArgumentList.Arguments.Select(a => Expression(a.Expression)).ToList();
            string all = string.Join(", ", args);

            if (IsMathematics(method.ContainingType))
            {
                if (type == "math")
                {
                    // math.float2(1, 2) makes a float2, as `new float2(1, 2)` does
                    if (name.StartsWith("float", StringComparison.Ordinal) || name.StartsWith("int", StringComparison.Ordinal) || name.StartsWith("bool", StringComparison.Ordinal) || name == "quaternion")
                        return name + "(" + all + ")";
                    if (name == "radians" && args.Count == 1 && model.GetConstantValue(call.ArgumentList.Arguments[0].Expression) is { HasValue: true } degrees
                        && (degrees.Value is int || degrees.Value is float || degrees.Value is double))
                        return Number(Convert.ToDouble(degrees.Value, System.Globalization.CultureInfo.InvariantCulture), true) + "deg";
                    if (!TideMathHas(MathName(name)))
                        return Refused(call, $"`math.{name}` has no Tide function; Tide's Math has the functions of the generated API's `Math`");
                    return "Math." + MathName(name) + "(" + all + ")";
                }
                // quaternion.EulerZXY is Unity.Mathematics' spelling of the order Tide's Euler takes.
                if (type == "quaternion" && name == "EulerZXY")
                    return "quaternion.Euler(" + all + ")";
                if (method.IsStatic && !MathematicsStatics.Contains(type + "." + name))
                    return Refused(call, $"`{type}.{name}` isn't one of Tide's: Tide's {type} has " + string.Join(", ", MathematicsStatics.Where(s => s.StartsWith(type + ".", StringComparison.Ordinal))));
                return (method.IsStatic ? type : Expression(((MemberAccessExpressionSyntax)call.Expression).Expression)) + "." + name + "(" + all + ")";
            }
            switch (type)
            {
                case "Mathf":
                    switch (name)
                    {
                        case "Abs": case "Min" when args.Count == 2: case "Max" when args.Count == 2: case "Sqrt": case "Sin": case "Cos": case "Tan":
                        case "Asin": case "Acos": case "Atan": case "Atan2": case "Floor": case "Pow": case "Exp":
                            return "Math." + name + "(" + all + ")";
                        case "Ceil": return "Math.Ceil(" + all + ")";
                        case "Log" when args.Count == 1: return "Math.Log(" + all + ")";
                        case "FloorToInt": return "int(Math.Floor(" + all + "))";
                        case "CeilToInt": return "int(Math.Ceil(" + all + "))";
                        case "Sign": return Use("UnityMathfSign", MathfSign) + "(" + all + ")";
                        case "Clamp" when method.Parameters[0].Type.SpecialType == SpecialType.System_Single: return Use("UnityMathfClamp", MathfClamp) + "(" + all + ")";
                        case "Clamp": return Use("UnityMathfClampInt", MathfClampInt) + "(" + all + ")";
                        case "Clamp01": return Use("UnityMathfClamp", MathfClamp) + "(" + all + ", 0, 1)";
                        case "Lerp":
                            Use("UnityMathfClamp", MathfClamp);
                            return Use("UnityMathfLerp", MathfLerp) + "(" + all + ")";
                        case "LerpUnclamped": return "(" + args[0] + " + (" + args[1] + " - " + args[0] + ") * " + args[2] + ")";
                        case "InverseLerp":
                            Use("UnityMathfClamp", MathfClamp);
                            return Use("UnityMathfInverseLerp", MathfInverseLerp) + "(" + all + ")";
                        case "MoveTowards": return Use("UnityMathfMoveTowards", MathfMoveTowards) + "(" + all + ")";
                        case "Repeat": return Use("UnityMathfRepeat", MathfRepeat) + "(" + all + ")";
                        case "Approximately": return Use("UnityMathfApproximately", MathfApproximately) + "(" + all + ")";
                    }
                    break;
                case "Vector2":
                case "Vector3":
                case "Vector4":
                    switch (name)
                    {
                        case "Dot": return "Math.Dot(" + all + ")";
                        case "Cross" when type == "Vector3": return "Math.Cross(" + all + ")";
                        case "Distance": return "Math.Distance(" + all + ")";
                        case "Normalize" when method.IsStatic: return UnityNormalized(type) + "(" + all + ")";
                        case "LerpUnclamped": return "(" + args[0] + " + (" + args[1] + " - " + args[0] + ") * " + args[2] + ")";
                        case "Lerp":
                            Use("UnityMathfClamp", MathfClamp);
                            return "(" + args[0] + " + (" + args[1] + " - " + args[0] + ") * UnityMathfClamp(" + args[2] + ", 0, 1))";
                        case "Scale" when method.IsStatic: return "(" + args[0] + " * " + args[1] + ")";
                    }
                    break;
                case "Quaternion":
                    switch (name)
                    {
                        // Unity's Euler angles are degrees, applied about z, then x, then y: Unity.Mathematics' EulerZXY.
                        case "Euler" when args.Count == 3: return "quaternion.Euler(float3(" + all + ") * 0.017453292)";
                        case "Euler" when args.Count == 1: return "quaternion.Euler(" + args[0] + " * 0.017453292)";
                        case "AngleAxis": return "quaternion.AxisAngle(Math.Normalize(" + args[1] + "), " + args[0] + " * 0.017453292)";
                    }
                    break;
                case "Rect" when name == "Contains" && !method.IsStatic:
                    return Expression(((MemberAccessExpressionSyntax)call.Expression).Expression) + ".Contains(" + all + ")";
                case "Debug":
                    if (name == "Log" && args.Count == 1)
                    {
                        var text = model.GetTypeInfo(call.ArgumentList.Arguments[0].Expression).Type?.SpecialType == SpecialType.System_String ? args[0] : "$\"{" + args[0] + "}\"";
                        return "Debug.Log(" + text + ")";
                    }
                    break;
                case "Random":
                    // Unity's int Range leaves its max out, as Tide's NextInt does; its float Range may give the max,
                    // which Tide's NextFloat doesn't: a difference of one value in four billion.
                    return Roll(name, method, call);
            }
            return Refused(call, $"`{type}.{name}` isn't mapped to Tide: write it with `math` (Unity.Mathematics), Tide's API, or a helper of your own");
        }

        // Unity.Mathematics' lowercase names as Tide's: math.lengthsq is Math.LengthSq.
        static string MathName(string name) => name switch
        {
            "lengthsq" => "LengthSq",
            "distancesq" => "DistanceSq",
            "normalizesafe" => "Normalize",
            "smoothstep" => "SmoothStep",
            _ => name.Length == 0 ? name : char.ToUpperInvariant(name[0]) + name.Substring(1),
        };

        // Whether Tide's Math has `name`: the generated API declares every one of them.
        bool TideMathHas(string name) =>
            compilation.GetTypeByMetadataName("Tide.Math")?.GetMembers(name).Length > 0;

        // Unity.Mathematics' statics of its own types that Tide has by the same name.
        static readonly HashSet<string> MathematicsStatics = new HashSet<string>
        {
            "quaternion.identity", "quaternion.AxisAngle", "quaternion.Euler", "quaternion.LookRotation",
            "float4x4.identity", "float4x4.TRS", "float4x4.Translate", "float4x4.Scale", "float4x4.PerspectiveFov", "float4x4.Ortho",
            "float3x3.identity", "float2x2.identity",
        };

        string Use(string name, string code)
        {
            helpers[name] = code;
            return name;
        }

        string UnityNormalized(string vector)
        {
            string tide = UnityTypes[vector];
            string name = "Unity" + vector + "Normalized";
            return Use(name,
                $"// Unity's {vector}.normalized: the vector over its length, or zero when its length is 1e-5 or less.\n" +
                $"{tide} {name}({tide} value)\n" +
                "{\n" +
                "    var length = Math.Length(value);\n" +
                "    if (length > 0.00001) return value / length;\n" +
                $"    return {tide}(0);\n" +
                "}\n");
        }

        string UnityVectorEquals(string vector)
        {
            string tide = UnityTypes[vector];
            string name = "Unity" + vector + "Equals";
            return Use(name,
                $"// Unity's {vector} ==: equal when less than 1e-5 apart.\n" +
                $"bool {name}({tide} a, {tide} b)\n" +
                "{\n" +
                "    return Math.LengthSq(a - b) < 0.0000000001;\n" +
                "}\n");
        }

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

        const string MathfClampInt =
            "// Unity's Mathf.Clamp of ints: min first, so a min above max gives min.\n" +
            "int UnityMathfClampInt(int value, int min, int max)\n" +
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

        const string MathfInverseLerp =
            "// Unity's Mathf.InverseLerp: where value is from a to b, kept between 0 and 1; 0 when a is b.\n" +
            "float UnityMathfInverseLerp(float a, float b, float value)\n" +
            "{\n" +
            "    if (a == b) return 0;\n" +
            "    return UnityMathfClamp((value - a) / (b - a), 0, 1);\n" +
            "}\n";

        const string MathfMoveTowards =
            "// Unity's Mathf.MoveTowards: current moved toward target by at most maxDelta.\n" +
            "float UnityMathfMoveTowards(float current, float target, float maxDelta)\n" +
            "{\n" +
            "    if (Math.Abs(target - current) <= maxDelta) return target;\n" +
            "    return current + UnityMathfSign(target - current) * maxDelta;\n" +
            "}\n";

        const string MathfRepeat =
            "// Unity's Mathf.Repeat: t wrapped into 0 to length.\n" +
            "float UnityMathfRepeat(float t, float length)\n" +
            "{\n" +
            "    var wrapped = t - Math.Floor(t / length) * length;\n" +
            "    if (wrapped < 0) return 0;\n" +
            "    if (wrapped > length) return length;\n" +
            "    return wrapped;\n" +
            "}\n";

        const string MathfApproximately =
            "// Unity's Mathf.Approximately: within a millionth of the larger, or 8 float epsilons.\n" +
            "bool UnityMathfApproximately(float a, float b)\n" +
            "{\n" +
            "    return Math.Abs(b - a) < Math.Max(0.000001 * Math.Max(Math.Abs(a), Math.Abs(b)), 1.121039E-44);\n" +
            "}\n";
    }
}
