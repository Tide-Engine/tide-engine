using System;
using System.Collections.Generic;
using System.Reflection;
using Unity.Collections.LowLevel.Unsafe;
using UnityEngine;

namespace Tide.Unity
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
                // Text, lists and what holds them are handles in the schema's bytes and references in C#: never copied
                // into one
                if (!UnsafeUtility.IsUnmanaged(field.FieldType))
                {
                    Say($"Tide: {path}.{field.Name} is a {field.FieldType.Name}, which isn't read from the match in Unity yet, so it reads as nothing");
                    same = false;
                    continue;
                }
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

        // How many bytes the Value of `type` is, where its C# lays out the schema's bytes whole
        internal static int SizeOf(Type type) => UnsafeUtility.SizeOf(type);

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

    // A command's payload values from C# (TideRunner.SendCommand), each into its field of the command's value as the
    // schema lays it out
    internal static unsafe class TideCommandValues
    {
        // Null once `value` is in `bytes` at `field`'s place; else what's wrong, said after the field's name
        internal static string Pack(byte[] bytes, TideSchemaField field, object value, TideCommandWriter writer)
        {
            if (field.offset + field.size > bytes.Length) return "is past the command's value";
            fixed (byte* start = bytes)
            {
                var at = start + field.offset;
                if (field.kind == "text")
                {
                    if (value != null && !(value is string)) return $"is text, and a {value.GetType().Name} was given";
                    *(TideText*)at = writer.Text((string)value);
                    return null;
                }
                if (field.kind == "list") return "is a list, which a command called from C# can't carry yet";
                if (value == null) return "was given nothing";
                if (value is IConvertible number && !(value is string))
                {
                    try
                    {
                        switch (field.type)
                        {
                            case "float": *(float*)at = Convert.ToSingle(number); return null;
                            case "double": *(double*)at = Convert.ToDouble(number); return null;
                            case "bool": *at = Convert.ToBoolean(number) ? (byte)1 : (byte)0; return null;
                            case "byte": *at = Convert.ToByte(number); return null;
                            case "long": *(long*)at = Convert.ToInt64(number); return null;
                        }
                        if (field.size == 4 && (field.kind == "int" || field.kind == "enum"))
                        {
                            *(int*)at = value is Enum ? Convert.ToInt32(number) : unchecked((int)Convert.ToInt64(number));
                            return null;
                        }
                    }
                    catch (Exception e) when (e is InvalidCastException || e is OverflowException || e is FormatException)
                    {
                        return $"is a {field.type}, and {value} isn't one";
                    }
                    return $"is a {field.type}, and a {value.GetType().Name} was given";
                }
                // A struct laid out as Tide's is: vectors, colors, quaternions, a PlayerID, an Entity
                var size = System.Runtime.InteropServices.Marshal.SizeOf(value.GetType());
                if (size != field.size) return $"is a {field.type} of {field.size} bytes, and a {value.GetType().Name} of {size} was given";
                System.Runtime.InteropServices.Marshal.StructureToPtr(value, (IntPtr)at, false);
                return null;
            }
        }
    }

    // The last value of `T` read by something that reads it again (an entity's Get<T>, the runner's Get<T>), whose
    // lists, maps, sets, grids and text the next read fills where they are: held in a class, so keeping it boxes
    // nothing
    internal sealed class TideKept<T>
    {
        internal T Value;
    }

    // What reads a data struct of com.tide.game's (Tide.Game.Ball) from the schema's bytes, as tide writes it
    public unsafe delegate T TideDataReader<T>(byte* bytes, TidePacket packet, TideRunner runner, T had);

    internal static class TideData<T>
    {
        internal static string Name;
        internal static TideDataReader<T> Read;
        internal static TideDataReader<T> ReadLocal; // Its local fields, from its type's local part
    }

    // What com.tide.game's readers call
    public static unsafe class TideConvert
    {
        // A value as another type of its size, bit for bit: a layout's Vector2 as Unity.Mathematics' float2, a uint as
        // a PlayerID
        public static To Bits<From, To>(From value) where From : unmanaged where To : unmanaged
        {
            return sizeof(From) == sizeof(To) ? *(To*)&value : default;
        }

        // A value of any type of the schema's (Tide's own built-in structs, as Tide.Api has them) from its bytes
        public static T Value<T>(byte* bytes, uint size, TidePacket packet, TideRunner runner)
        {
            return TideValue<T>.Read(runner != null ? runner.Schema : null, bytes, size, packet, runner, default);
        }
    }

    // A struct's value read from the schema's bytes, for what takes any type (TideRunner.Get<T>, On<T>): a Value of
    // tide's (TideTypeAttribute names its type) whole, a struct of the game's own C# by TideLayout.
    internal static unsafe class TideValue<T>
    {
        static TideSchema seen;
        static int index = -1;
        static int[] copies;
        static readonly bool Own;
        internal static readonly bool Local;
        internal static readonly string Name, Qualified;
        static readonly int Size;
        static readonly bool Unmanaged;
        // Whether a value of it holds references (text, lists, maps, sets, grids, Unity's objects), which a read fills
        // where the value read before has them: what reads one again keeps that value (TideKept)
        internal static readonly bool Holds;

        static TideValue()
        {
            Unmanaged = typeof(T).IsValueType && UnsafeUtility.IsUnmanaged(typeof(T));
            Holds = typeof(T).IsValueType && !Unmanaged;
            var attribute = (TideTypeAttribute)Attribute.GetCustomAttribute(typeof(T), typeof(TideTypeAttribute));
            Name = attribute?.Name ?? typeof(T).Name;
            Local = attribute?.Local ?? false;
            Own = attribute == null;
            Qualified = typeof(T).Namespace != null ? typeof(T).Namespace + "." + typeof(T).Name : typeof(T).Name;
            Size = typeof(T).IsValueType ? TideLayout.SizeOf(typeof(T)) : 0;
        }

        // Its Tide name: a data struct's of com.tide.game as registered (TideTypes.Data), a Value's by its attribute, else
        // a C# struct's own name
        internal static string TideName => TideData<T>.Name ?? Name;

        // The schema's type of `T`, or -1
        internal static int Index(TideSchema schema)
        {
            if (schema == null || !typeof(T).IsValueType) return -1;
            if (schema != seen || registered != TideData<T>.Read)
            {
                seen = schema;
                registered = TideData<T>.Read;
                var i = schema.TypeIndex(TideName);
                if (i < 0 && Own && registered == null) i = schema.TypeIndex(Qualified);
                index = Local && i >= 0 ? schema.types[i].local : i;
                copies = Own && registered == null && index >= 0 ? TideLayout.Plan(typeof(T), schema, index) : null;
                local = !Local && index >= 0 && TideData<T>.ReadLocal != null ? schema.types[index].local : -1;
            }
            return index;
        }

        static TideDataReader<T> registered;
        static int local = -1;

        // The schema's type of `T`'s local fields, for a data struct of com.tide.game's with any; else -1
        internal static int LocalIndex(TideSchema schema)
        {
            return Index(schema) >= 0 ? local : -1;
        }

        // `had` with its local fields read from the local part's value at `bytes`
        internal static T ReadLocal(byte* bytes, TidePacket packet, TideRunner runner, T had)
        {
            var read = TideData<T>.ReadLocal;
            return bytes != null && read != null ? read(bytes, packet, runner, had) : had;
        }

        // The schema's value of `T`, `stride` bytes; zero for none, or a Value of another size. A data struct of
        // com.tide.game's reads its text and containers from `packet`, filling `had`'s.
        internal static T Read(TideSchema schema, byte* bytes, uint stride, TidePacket packet, TideRunner runner, T had)
        {
            T value = default;
            if (bytes == null || Index(schema) < 0) return value;
            if (registered != null) return registered(bytes, packet, runner, had);
            if (copies == null && !Unmanaged) return value;
            ref var start = ref UnsafeUtility.As<T, byte>(ref value);
            fixed (byte* into = &start)
            {
                if (copies != null) TideLayout.Copy(copies, bytes, stride, into);
                else if (stride == (uint)Size) UnsafeUtility.MemCpy(into, bytes, Size);
            }
            return value;
        }
    }
}
