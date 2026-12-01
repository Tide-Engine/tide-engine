using System;
using System.Collections.Generic;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

namespace Tide.CodeGen
{
    // A [Default]'s value checked against its field's type and written as IL. Tide.DefaultAttribute takes a float, an
    // int, a bool or numbers (`params float[]`): one number for a number or an enum, true or false for a bool, one
    // number a component for a vector, a quaternion or a color.
    static class DefaultValues
    {
        // Values of several numbers, each its component's type: the constructor taking that many is called
        static readonly Dictionary<string, (int count, MetadataType element, string parts)> vectors = new Dictionary<string, (int, MetadataType, string)>
        {
            ["UnityEngine.Vector2"] = (2, MetadataType.Single, "x, y"),
            ["UnityEngine.Vector3"] = (3, MetadataType.Single, "x, y, z"),
            ["UnityEngine.Vector4"] = (4, MetadataType.Single, "x, y, z, w"),
            ["UnityEngine.Quaternion"] = (4, MetadataType.Single, "x, y, z, w"),
            ["UnityEngine.Color"] = (4, MetadataType.Single, "r, g, b, a"),
            ["UnityEngine.Vector2Int"] = (2, MetadataType.Int32, "x, y"),
            ["UnityEngine.Vector3Int"] = (3, MetadataType.Int32, "x, y, z"),
            ["Unity.Mathematics.float2"] = (2, MetadataType.Single, "x, y"),
            ["Unity.Mathematics.float3"] = (3, MetadataType.Single, "x, y, z"),
            ["Unity.Mathematics.float4"] = (4, MetadataType.Single, "x, y, z, w"),
            ["Unity.Mathematics.double2"] = (2, MetadataType.Double, "x, y"),
            ["Unity.Mathematics.double3"] = (3, MetadataType.Double, "x, y, z"),
            ["Unity.Mathematics.double4"] = (4, MetadataType.Double, "x, y, z, w"),
            ["Unity.Mathematics.int2"] = (2, MetadataType.Int32, "x, y"),
            ["Unity.Mathematics.int3"] = (3, MetadataType.Int32, "x, y, z"),
            ["Unity.Mathematics.int4"] = (4, MetadataType.Int32, "x, y, z, w"),
            ["Unity.Mathematics.uint2"] = (2, MetadataType.UInt32, "x, y"),
            ["Unity.Mathematics.uint3"] = (3, MetadataType.UInt32, "x, y, z"),
            ["Unity.Mathematics.uint4"] = (4, MetadataType.UInt32, "x, y, z, w"),
            ["Unity.Mathematics.quaternion"] = (4, MetadataType.Single, "x, y, z, w"),
        };

        // The attribute's values: one for its float, int or bool constructor, each of its numbers for params float[]
        internal static object[] Of(CustomAttribute given)
        {
            if (given.ConstructorArguments.Count != 1) return Array.Empty<object>();
            var argument = given.ConstructorArguments[0].Value;
            return argument is CustomAttributeArgument[] items ? items.Select(i => i.Value).ToArray() : new[] { argument };
        }

        // Appends `ldarg.0, the value, stfld` (or a constructor call on the field), or says why it can't
        internal static string Write(ILProcessor il, List<Instruction> into, ModuleDefinition module, TypeReference type, FieldReference field, string named, object[] values)
        {
            if (values.Length == 0) return $"{named}'s [Default] gives no value";
            if (Scalar(type, out var kind, out var spoken))
            {
                if (values.Length != 1) return $"{named} is {spoken}, so its [Default] gives one {Takes(kind)}: [Default({Example(kind)})]";
                var load = Constant(il, kind, values[0], named, spoken, out var problem);
                if (load == null) return problem;
                into.Add(il.Create(OpCodes.Ldarg_0));
                into.Add(load);
                into.Add(il.Create(OpCodes.Stfld, field));
                return null;
            }
            if (vectors.TryGetValue(type.FullName, out var vector))
            {
                var color = type.FullName == "UnityEngine.Color";
                if (values.Length != vector.count && !(color && values.Length == 3))
                {
                    var example = string.Join(", ", Enumerable.Repeat("0", vector.count));
                    var or = color ? ", or 3 (r, g, b) with a = 1" : "";
                    return $"{named} is a {type.Name}, so its [Default] gives {vector.count} numbers ({vector.parts}){or}: [Default({example})], where it gives {values.Length}";
                }
                var element = ElementType(module, vector.element);
                var constructor = new MethodReference(".ctor", module.TypeSystem.Void, type) { HasThis = true };
                var loads = new List<Instruction>();
                foreach (var value in values)
                {
                    var load = Constant(il, vector.element, value, named, $"a {type.Name} of {Spoken(vector.element)}s", out var problem);
                    if (load == null) return problem;
                    loads.Add(load);
                    constructor.Parameters.Add(new ParameterDefinition(element));
                }
                if (!HasConstructor(type, values.Length, vector.element))
                    return $"{named} is a {type.Name}, which has no constructor of {values.Length} numbers for a [Default] to call";
                into.Add(il.Create(OpCodes.Ldarg_0));
                into.Add(il.Create(OpCodes.Ldflda, field));
                into.AddRange(loads);
                into.Add(il.Create(OpCodes.Call, constructor));
                return null;
            }
            var shown = type.MetadataType == MetadataType.String ? "string" : type.Name;
            return $"{named} is a {shown}, which [Default] can't give:a default is a number, a bool, an enum's number, or a vector's, quaternion's or color's numbers. Give it its value where the value is made";
        }

        static bool HasConstructor(TypeReference type, int count, MetadataType element)
        {
            TypeDefinition definition;
            try
            {
                definition = type.Resolve();
            }
            catch (AssemblyResolutionException)
            {
                return true; // The call is checked as it runs
            }
            return definition == null || definition.Methods.Any(m => m.IsConstructor && !m.IsStatic && m.Parameters.Count == count
                                                                      && m.Parameters.All(p => p.ParameterType.MetadataType == element));
        }

        static TypeReference ElementType(ModuleDefinition module, MetadataType kind)
        {
            switch (kind)
            {
                case MetadataType.Single: return module.TypeSystem.Single;
                case MetadataType.Double: return module.TypeSystem.Double;
                case MetadataType.UInt32: return module.TypeSystem.UInt32;
                default: return module.TypeSystem.Int32;
            }
        }

        // A number, bool or char, or an enum by its underlying type
        static bool Scalar(TypeReference type, out MetadataType kind, out string spoken)
        {
            kind = type.MetadataType;
            spoken = null;
            if (IsScalar(kind))
            {
                spoken = Article(Spoken(kind));
                return true;
            }
            TypeDefinition definition;
            try
            {
                definition = type.Resolve();
            }
            catch (AssemblyResolutionException)
            {
                return false;
            }
            if (definition == null || !definition.IsEnum) return false;
            var underlying = definition.Fields.FirstOrDefault(f => !f.IsStatic);
            if (underlying == null) return false;
            kind = underlying.FieldType.MetadataType;
            spoken = $"the enum {type.Name} (its numbers are {Spoken(kind)}s)";
            return IsScalar(kind);
        }

        static bool IsScalar(MetadataType kind)
        {
            switch (kind)
            {
                case MetadataType.Boolean:
                case MetadataType.Char:
                case MetadataType.SByte:
                case MetadataType.Byte:
                case MetadataType.Int16:
                case MetadataType.UInt16:
                case MetadataType.Int32:
                case MetadataType.UInt32:
                case MetadataType.Int64:
                case MetadataType.UInt64:
                case MetadataType.Single:
                case MetadataType.Double:
                    return true;
                default:
                    return false;
            }
        }

        static string Spoken(MetadataType kind)
        {
            switch (kind)
            {
                case MetadataType.Boolean: return "bool";
                case MetadataType.Char: return "char";
                case MetadataType.SByte: return "sbyte";
                case MetadataType.Byte: return "byte";
                case MetadataType.Int16: return "short";
                case MetadataType.UInt16: return "ushort";
                case MetadataType.Int32: return "int";
                case MetadataType.UInt32: return "uint";
                case MetadataType.Int64: return "long";
                case MetadataType.UInt64: return "ulong";
                case MetadataType.Single: return "float";
                case MetadataType.Double: return "double";
                default: return kind.ToString();
            }
        }

        static string Article(string word)
        {
            return ("aeiou".IndexOf(word[0]) >= 0 ? "an " : "a ") + word;
        }

        static string Takes(MetadataType kind)
        {
            return kind == MetadataType.Boolean ? "true or false" : kind == MetadataType.Single || kind == MetadataType.Double ? "number" : "whole number";
        }

        static string Example(MetadataType kind)
        {
            return kind == MetadataType.Boolean ? "true" : kind == MetadataType.Single ? "1.5f" : kind == MetadataType.Double ? "1.5" : "3";
        }

        // The value as an instruction loading it as `kind`, or null with the problem
        static Instruction Constant(ILProcessor il, MetadataType kind, object value, string named, string spoken, out string problem)
        {
            problem = null;
            if (kind == MetadataType.Boolean)
            {
                if (value is bool flag) return il.Create(OpCodes.Ldc_I4, flag ? 1 : 0);
                problem = $"{named} is {spoken}: [Default(true)] or [Default(false)]";
                return null;
            }
            if (value is bool)
            {
                problem = $"{named} is {spoken}, which takes a {Takes(kind)}, not true or false: [Default({Example(kind)})]";
                return null;
            }
            if (kind == MetadataType.Single)
            {
                if (value is float single) return il.Create(OpCodes.Ldc_R4, single);
                var whole = Convert.ToInt64(value);
                if ((long)(float)whole != whole)
                {
                    problem = $"{named} is {spoken}, which can't hold {whole} exactly: give it as a float, [Default({(float)whole:R}f)]";
                    return null;
                }
                return il.Create(OpCodes.Ldc_R4, (float)whole);
            }
            if (kind == MetadataType.Double) return il.Create(OpCodes.Ldc_R8, value is float f ? (double)f : Convert.ToDouble(value));

            long number;
            if (value is float given)
            {
                if (float.IsNaN(given) || float.IsInfinity(given) || Math.Floor(given) != given || Math.Abs(given) > 9.2e18f)
                {
                    problem = $"{named} is {spoken}, which takes a whole number: [Default({Example(kind)})], where it's given {given:R}";
                    return null;
                }
                number = (long)given;
            }
            else
            {
                number = Convert.ToInt64(value);
            }
            var (low, high) = Range(kind);
            if (number < low || (kind != MetadataType.UInt64 && number > high))
            {
                problem = $"{named} is {spoken}, which holds {low} to {high}: {number} is outside that";
                return null;
            }
            if (kind == MetadataType.Int64 || kind == MetadataType.UInt64) return il.Create(OpCodes.Ldc_I8, number);
            return il.Create(OpCodes.Ldc_I4, unchecked((int)number));
        }

        static (long low, long high) Range(MetadataType kind)
        {
            switch (kind)
            {
                case MetadataType.SByte: return (sbyte.MinValue, sbyte.MaxValue);
                case MetadataType.Byte: return (0, byte.MaxValue);
                case MetadataType.Int16: return (short.MinValue, short.MaxValue);
                case MetadataType.UInt16: return (0, ushort.MaxValue);
                case MetadataType.Char: return (0, char.MaxValue);
                case MetadataType.Int32: return (int.MinValue, int.MaxValue);
                case MetadataType.UInt32: return (0, uint.MaxValue);
                case MetadataType.UInt64: return (0, long.MaxValue);
                default: return (long.MinValue, long.MaxValue);
            }
        }
    }
}
