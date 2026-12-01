using System;
using System.Collections.Generic;
using System.Reflection;
using Unity.Collections.LowLevel.Unsafe;
using UnityEngine;

namespace Tide
{
    // How a struct of the game's own C# is read from a value as the game's C lays it out. A type the game declares in
    // C# (notes/csharp-front-end.md, In Unity) has no class or Value of tide's: TideEntity.Get<Body>() and
    // TideRunner.TryGetSingleton<T>() read the project's own struct, which C# laid out as it likes. Its fields are
    // found in the schema's type by name and copied where C# has them; a struct C# lays out as the schema does is
    // copied whole.
    internal static class TideLayout
    {
        // The copies that read `type` from the schema's type `index`: triples of the field's place in C#, its place in
        // the schema's bytes and its size. Null where the whole value is the schema's bytes as they are.
        internal static int[] Plan(Type type, TideSchema schema, int index)
        {
            var laid = schema.Type(index);
            if (laid == null) return Array.Empty<int>();
            var copies = new List<int>();
            var same = Add(type, schema, laid, 0, 0, copies, type.Name);
            return same && UnsafeUtility.SizeOf(type) == laid.size ? null : copies.ToArray();
        }

        // Whether each field of `type` is where the schema's `laid` has it, adding the copies that read them
        static bool Add(Type type, TideSchema schema, TideSchemaType laid, int to, int from, List<int> copies, string path)
        {
            var same = true;
            var fields = type.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
            if (fields.Length != laid.fields.Length) same = false;
            foreach (var field in fields)
            {
                var at = UnsafeUtility.GetFieldOffset(field);
                var size = UnsafeUtility.SizeOf(field.FieldType);
                var tide = laid.Field(field.Name);
                if (tide == null)
                {
                    // A local field ([Local]) is the type's local part's, which the match's value hasn't
                    if (!Local(field)) Say($"Tide: {path}.{field.Name} isn't a field of Tide's {laid.name}, so it reads as zero");
                    same = false;
                    continue;
                }
                if (tide.offset != at) same = false;
                var inner = tide.kind == "struct" ? schema.Type(tide.@ref) : null;
                if (inner != null && field.FieldType.IsValueType && !field.FieldType.IsPrimitive && !field.FieldType.IsEnum &&
                    field.FieldType.Namespace != "UnityEngine")
                {
                    same &= Add(field.FieldType, schema, inner, to + at, from + (int)tide.offset, copies, path + "." + field.Name);
                    continue;
                }
                if (size != tide.size)
                {
                    Say($"Tide: {path}.{field.Name} is {size} bytes in C# and Tide's {tide.type} is {tide.size}, so it reads as zero");
                    same = false;
                    continue;
                }
                copies.Add(to + at);
                copies.Add(from + (int)tide.offset);
                copies.Add(size);
            }
            return same;
        }

        static bool Local(FieldInfo field)
        {
            foreach (var attribute in field.GetCustomAttributes(false))
            {
                var kind = attribute.GetType();
                if (kind.Name == "LocalAttribute" && kind.Namespace == "Tide") return true;
            }
            return false;
        }

        static readonly HashSet<string> said = new HashSet<string>();

        static void Say(string text)
        {
            if (said.Add(text)) Debug.LogWarning(text);
        }

        // `bytes` (the schema's value) into `into` by the copies Plan made
        internal static unsafe void Copy(int[] copies, byte* bytes, uint stride, byte* into)
        {
            for (var i = 0; i + 2 < copies.Length; i += 3)
            {
                var from = copies[i + 1];
                var size = copies[i + 2];
                if (from < 0 || (uint)(from + size) > stride) continue;
                UnsafeUtility.MemCpy(into + copies[i], bytes + from, size);
            }
        }
    }
}
