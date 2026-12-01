using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using Mono.Cecil;
using Mono.Cecil.Cil;
using Mono.Cecil.Rocks;
using Unity.CompilationPipeline.Common.Diagnostics;
using Unity.CompilationPipeline.Common.ILPostProcessing;

namespace Tide.CodeGen
{
    // One assembly's weave. What it rewrites:
    //
    // - Each struct of the assembly with defaults gets `public static void <TideDefaults>(ref T value)`, which makes
    //   the value Tide's `default` of it: zeroed, then each [Default] field's value written and each field of a struct
    //   with defaults given its own. A struct with an explicit parameterless constructor (C# 10 and later, where field
    //   initializers say the defaults) is made by that constructor instead. The method is public so that other
    //   assemblies call it, whatever its fields' access; C# can't name it.
    // - In such a struct's constructors, a [Default] field the constructor leaves to C# (the zero C# 11 and later
    //   store into a field nothing assigns) gets its value there instead, as an initializer's would be: so
    //   `new T()`, `default(T)` and a constructor taking arguments agree, and a value the constructor gives wins.
    // - Every `initobj T` of such a struct (`new T()`, `new T { ... }`, `default(T)`, `this = default` in a
    //   constructor) calls that method. `initobj` of a type parameter calls `<TideDefaults>`1<T>.Apply`, which copies a
    //   value made once a type (the struct's method run by reflection, or zeros for a type without defaults).
    // - `Activator.CreateInstance<T>()` (C#'s `new T()` of a type parameter) of a struct, or of a type parameter, takes
    //   that cached value for a struct and calls Activator for a class.
    // - A class's instance constructors that call a base constructor (not `this(...)`) start by giving its fields of
    //   such structs their defaults, and its own [Default] fields their values, before its field initializers run.
    //
    // Arrays aren't touched: the runtime zeroes them, with no instruction to rewrite.
    sealed class DefaultsWeave : IDisposable
    {
        internal const string MethodName = "<TideDefaults>";
        const string DefaultAttribute = "Tide.DefaultAttribute";

        readonly Resolver resolver;
        readonly AssemblyDefinition assembly;
        readonly ModuleDefinition module;
        readonly List<DiagnosticMessage> messages = new List<DiagnosticMessage>();
        readonly Dictionary<TypeDefinition, MethodDefinition> own = new Dictionary<TypeDefinition, MethodDefinition>();
        readonly Dictionary<TypeDefinition, bool> needs = new Dictionary<TypeDefinition, bool>();
        readonly Dictionary<string, bool> closed = new Dictionary<string, bool>();
        readonly Dictionary<string, bool> reaches = new Dictionary<string, bool>();
        readonly HashSet<MethodDefinition> made = new HashSet<MethodDefinition>();
        TypeDefinition holder;
        MethodReference preserve;
        List<string> documents;
        bool changed;

        internal DefaultsWeave(ICompiledAssembly compiled)
        {
            resolver = new Resolver(compiled.References);
            var pdb = compiled.InMemoryAssembly.PdbData;
            var symbols = pdb != null && pdb.Length > 0;
            var parameters = new ReaderParameters
            {
                AssemblyResolver = resolver,
                ReadingMode = ReadingMode.Immediate,
                ReadSymbols = symbols,
                SymbolStream = symbols ? new MemoryStream(pdb) : null,
                SymbolReaderProvider = symbols ? new PortablePdbReaderProvider() : null,
            };
            assembly = AssemblyDefinition.ReadAssembly(new MemoryStream(compiled.InMemoryAssembly.PeData), parameters);
            resolver.Self = assembly;
            module = assembly.MainModule;
        }

        public void Dispose()
        {
            assembly.Dispose();
            resolver.Dispose();
        }

        internal ILPostProcessResult Run()
        {
            var types = module.GetTypes().ToList();
            foreach (var type in types)
            {
                foreach (var field in type.Fields.Where(f => f.IsStatic && DefaultOf(f) != null))
                {
                    Report(field, $"{Named(field)} is static, and a [Default] is for a field each value has: give a static field its value with an initializer");
                }
            }
            foreach (var type in types.Where(t => IsStruct(t) && Needs(t))) Declare(type);
            foreach (var pair in own.ToList()) Fill(pair.Key, pair.Value);
            foreach (var type in types.Where(t => IsStruct(t) && Parameterless(t) != null)) GiveInConstructors(type);
            foreach (var type in types)
            {
                foreach (var method in type.Methods.Where(m => m.HasBody && !made.Contains(m)).ToList()) Rewrite(method);
            }
            foreach (var type in types) InitializeFields(type);
            if (!changed) return new ILPostProcessResult(null, messages);
            var pe = new MemoryStream();
            var pdb = new MemoryStream();
            var writing = new WriterParameters { WriteSymbols = module.HasSymbols };
            if (writing.WriteSymbols)
            {
                writing.SymbolWriterProvider = new PortablePdbWriterProvider();
                writing.SymbolStream = pdb;
            }
            assembly.Write(pe, writing);
            return new ILPostProcessResult(new InMemoryAssembly(pe.ToArray(), pdb.ToArray()), messages);
        }

        // What has defaults

        static bool IsStruct(TypeDefinition type)
        {
            return type.IsValueType && !type.IsEnum && !type.IsPrimitive;
        }

        static CustomAttribute DefaultOf(FieldDefinition field)
        {
            return field.HasCustomAttributes ? field.CustomAttributes.FirstOrDefault(a => a.AttributeType.FullName == DefaultAttribute) : null;
        }

        static MethodDefinition Parameterless(TypeDefinition type)
        {
            return type.Methods.FirstOrDefault(m => m.IsConstructor && !m.IsStatic && !m.HasParameters);
        }

        static TypeReference Unmodified(TypeReference type)
        {
            while (type is IModifierType modified) type = modified.ElementType;
            return type;
        }

        // The struct a type names, where it's of an assembly this weave's rules have woven (this one, or one reaching
        // Tide.Api): only those have a <TideDefaults>
        TypeDefinition Struct(TypeReference type)
        {
            type = Unmodified(type);
            if (type == null || type.IsGenericParameter || type.IsArray || type.IsPointer || type.IsByReference || type.IsFunctionPointer || type.IsPrimitive) return null;
            TypeDefinition definition;
            try
            {
                definition = type.Resolve();
            }
            catch (AssemblyResolutionException)
            {
                return null;
            }
            return definition != null && IsStruct(definition) && Woven(definition.Module) ? definition : null;
        }

        bool Woven(ModuleDefinition other)
        {
            return other == module || (other.Assembly.Name.Name != TideDefaultsWeaver.Api && Reaches(other));
        }

        bool Reaches(ModuleDefinition other)
        {
            var name = other.Assembly.Name.Name;
            if (reaches.TryGetValue(name, out var known)) return known;
            reaches[name] = false;
            foreach (var reference in other.AssemblyReferences)
            {
                if (reference.Name == TideDefaultsWeaver.Api) return reaches[name] = true;
                var found = resolver.Resolve(reference);
                if (found != null && found.Name.Name != TideDefaultsWeaver.Api && Reaches(found.MainModule)) return reaches[name] = true;
            }
            return false;
        }

        // A struct definition has a <TideDefaults>: a parameterless constructor, a [Default] field, a field of a struct
        // with defaults, or (generic) a field whose type depends on its type parameters
        bool Needs(TypeDefinition type)
        {
            if (needs.TryGetValue(type, out var known)) return known;
            needs[type] = false; // A struct can't hold itself; a loop through generic arguments has none
            var has = Parameterless(type) != null || type.Fields.Any(f => !f.IsStatic && (DefaultOf(f) != null || Contributes(f.FieldType)));
            needs[type] = has;
            return has;
        }

        bool Contributes(TypeReference type)
        {
            type = Unmodified(type);
            if (type.IsGenericParameter) return true;
            if (type.ContainsGenericParameter)
            {
                var definition = Struct(type);
                return definition != null && Needs(definition);
            }
            return HasDefaults(type);
        }

        // A closed type has defaults
        bool HasDefaults(TypeReference type)
        {
            var definition = Struct(type);
            if (definition == null) return false;
            if (!(Unmodified(type) is GenericInstanceType generic)) return Needs(definition);
            var key = generic.FullName;
            if (closed.TryGetValue(key, out var known)) return known;
            closed[key] = false;
            var has = Parameterless(definition) != null || definition.Fields.Any(f => !f.IsStatic && (DefaultOf(f) != null || Contributes(Substitute(f.FieldType, generic))));
            closed[key] = has;
            return has;
        }

        static TypeReference Substitute(TypeReference type, GenericInstanceType arguments)
        {
            type = Unmodified(type);
            if (type is GenericParameter parameter && parameter.Type == GenericParameterType.Type) return arguments.GenericArguments[parameter.Position];
            if (type is GenericInstanceType generic && generic.ContainsGenericParameter)
            {
                var substituted = new GenericInstanceType(generic.ElementType);
                foreach (var argument in generic.GenericArguments) substituted.GenericArguments.Add(Substitute(argument, arguments));
                return substituted;
            }
            return type;
        }

        // The call that gives a value of this type its defaults, or null for a type without any
        MethodReference InitOf(TypeReference type)
        {
            type = Unmodified(type);
            if (type.IsGenericParameter) return Holder("Apply", type);
            var definition = Struct(type);
            if (definition == null) return null;
            if (type.ContainsGenericParameter ? !Needs(definition) : !HasDefaults(type)) return null;
            if (definition.Module == module && !definition.HasGenericParameters) return own[definition];
            var open = module.ImportReference(definition);
            var self = definition.HasGenericParameters ? open.MakeGenericInstanceType(open.GenericParameters.ToArray()) : open;
            var reference = new MethodReference(MethodName, module.TypeSystem.Void, module.ImportReference(type)) { HasThis = false };
            reference.Parameters.Add(new ParameterDefinition(new ByReferenceType(self)));
            return reference;
        }

        // The structs' own methods

        static TypeReference Self(TypeDefinition type)
        {
            return type.HasGenericParameters ? type.MakeGenericInstanceType(type.GenericParameters.ToArray()) : type;
        }

        static FieldReference On(FieldDefinition field, TypeReference self)
        {
            return self is GenericInstanceType ? new FieldReference(field.Name, field.FieldType, self) : field;
        }

        void Declare(TypeDefinition type)
        {
            if (type.Methods.Any(m => m.Name == MethodName)) return; // Woven already
            var method = new MethodDefinition(MethodName, MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, module.TypeSystem.Void);
            method.Parameters.Add(new ParameterDefinition("value", ParameterAttributes.None, new ByReferenceType(Self(type))));
            Preserve(method);
            type.Methods.Add(method);
            own[type] = method;
            made.Add(method);
            changed = true;
        }

        void Fill(TypeDefinition type, MethodDefinition method)
        {
            var il = method.Body.GetILProcessor();
            var self = Self(type);
            var constructor = Parameterless(type);
            var body = new List<Instruction> { il.Create(OpCodes.Ldarg_0) };
            if (constructor != null)
            {
                // Its constructor gives every field its value: initializers, [Default]s (GiveInConstructors), and
                // structs' defaults through the `initobj` C# writes for a field nothing assigns, woven as any other
                body.Add(il.Create(OpCodes.Call, self is GenericInstanceType ? new MethodReference(".ctor", module.TypeSystem.Void, self) { HasThis = true } : constructor));
                body.Add(il.Create(OpCodes.Ret));
                foreach (var instruction in body) il.Append(instruction);
                return;
            }
            body.Add(il.Create(OpCodes.Initobj, self));
            foreach (var field in type.Fields.Where(f => !f.IsStatic))
            {
                var reference = On(field, self);
                var given = DefaultOf(field);
                if (given != null)
                {
                    Give(il, body, field, reference, given);
                    continue;
                }
                var init = InitOf(field.FieldType);
                if (init == null) continue;
                body.Add(il.Create(OpCodes.Ldarg_0));
                body.Add(il.Create(OpCodes.Ldflda, reference));
                body.Add(il.Create(OpCodes.Call, init));
            }
            body.Add(il.Create(OpCodes.Ret));
            foreach (var instruction in body) il.Append(instruction);
        }

        // A struct with constructors (C# 10 and later): where a constructor starts by storing zero into a [Default]
        // field nothing assigns (C# 11's auto-default, before field initializers and the body), that store writes the
        // default. A field the constructor assigns, by an initializer or in its body, has no such store and keeps its
        // value.
        void GiveInConstructors(TypeDefinition type)
        {
            var given = type.Fields.Where(f => !f.IsStatic && DefaultOf(f) != null).ToDictionary(f => f, DefaultOf);
            if (given.Count == 0) return;
            var self = Self(type);
            foreach (var constructor in type.Methods.Where(m => m.IsConstructor && !m.IsStatic && m.HasBody && !ChainsToThis(m)))
            {
                var il = constructor.Body.GetILProcessor();
                var instructions = constructor.Body.Instructions;
                var i = 0;
                while (i + 2 < instructions.Count && instructions[i].OpCode == OpCodes.Ldarg_0)
                {
                    var value = instructions[i + 1];
                    var store = instructions[i + 2];
                    if (store.OpCode.Name.StartsWith("conv.") && i + 3 < instructions.Count) store = instructions[i + 3];
                    FieldReference target;
                    if (Zero(value) && store.OpCode == OpCodes.Stfld) target = (FieldReference)store.Operand;
                    else if (value.OpCode == OpCodes.Ldflda && store.OpCode == OpCodes.Initobj && store == instructions[i + 2]) target = (FieldReference)value.Operand;
                    else break;
                    var field = target.Resolve();
                    if (field != null && given.TryGetValue(field, out var attribute))
                    {
                        var written = new List<Instruction>();
                        var problem = DefaultValues.Write(il, written, module, Unmodified(field.FieldType), On(field, self), Named(field), DefaultValues.Of(attribute));
                        if (problem != null)
                        {
                            Report(field, problem);
                        }
                        else if (store.OpCode == OpCodes.Stfld && written.Count == 3 && written[2].OpCode == OpCodes.Stfld)
                        {
                            value.OpCode = written[1].OpCode;
                            value.Operand = written[1].Operand;
                            changed = true;
                        }
                        else if (store.OpCode == OpCodes.Initobj && written[written.Count - 1].OpCode == OpCodes.Call)
                        {
                            foreach (var load in written.Skip(2).Take(written.Count - 3)) il.InsertBefore(store, load);
                            store.OpCode = OpCodes.Call;
                            store.Operand = written[written.Count - 1].Operand;
                            changed = true;
                        }
                    }
                    i = instructions.IndexOf(store) + 1;
                }
            }
        }

        static bool Zero(Instruction load)
        {
            switch (load.OpCode.Code)
            {
                case Code.Ldc_I4_0:
                case Code.Ldnull:
                    return true;
                case Code.Ldc_I4:
                case Code.Ldc_I4_S:
                    return Convert.ToInt64(load.Operand) == 0;
                case Code.Ldc_I8:
                    return (long)load.Operand == 0;
                case Code.Ldc_R4:
                    return BitConverter.ToInt32(BitConverter.GetBytes((float)load.Operand), 0) == 0;
                case Code.Ldc_R8:
                    return BitConverter.DoubleToInt64Bits((double)load.Operand) == 0;
                default:
                    return false;
            }
        }

        // Use sites

        void Rewrite(MethodDefinition method)
        {
            // The constructor a struct's <TideDefaults> calls: its own `this = default` stays zeros, or it would call itself
            var making = method.IsConstructor && !method.IsStatic && !method.HasParameters && method.DeclaringType.IsValueType ? method.DeclaringType : null;
            foreach (var instruction in method.Body.Instructions)
            {
                if (instruction.OpCode == OpCodes.Initobj && instruction.Operand is TypeReference type)
                {
                    if (making != null && Struct(type) == making) continue;
                    var init = InitOf(type);
                    if (init == null) continue;
                    instruction.OpCode = OpCodes.Call;
                    instruction.Operand = init;
                    changed = true;
                }
                else if (instruction.OpCode == OpCodes.Call && instruction.Operand is GenericInstanceMethod call && call.GenericArguments.Count == 1
                         && call.Parameters.Count == 0 && call.Name == "CreateInstance" && call.ElementMethod.DeclaringType.FullName == "System.Activator")
                {
                    var created = Unmodified(call.GenericArguments[0]);
                    if (!created.IsGenericParameter && InitOf(created) == null) continue;
                    instruction.Operand = Holder("Create", created);
                    changed = true;
                }
            }
        }

        // A class's fields, in its constructors
        void InitializeFields(TypeDefinition type)
        {
            if (type.IsValueType || type.IsInterface || type.Name.StartsWith("<") || made.Any(m => m.DeclaringType == type)
                || type.CustomAttributes.Any(a => a.AttributeType.FullName == "System.Runtime.CompilerServices.CompilerGeneratedAttribute"))
            {
                return;
            }
            var self = Self(type);
            var fields = type.Fields.Where(f => !f.IsStatic && (DefaultOf(f) != null || InitOf(f.FieldType) != null)).ToList();
            if (fields.Count == 0) return;
            foreach (var constructor in type.Methods.Where(m => m.IsConstructor && !m.IsStatic && m.HasBody && !ChainsToThis(m)))
            {
                var il = constructor.Body.GetILProcessor();
                var start = new List<Instruction>();
                foreach (var field in fields)
                {
                    var reference = On(field, self);
                    var given = DefaultOf(field);
                    if (given != null)
                    {
                        Give(il, start, field, reference, given);
                        continue;
                    }
                    start.Add(il.Create(OpCodes.Ldarg_0));
                    start.Add(il.Create(OpCodes.Ldflda, reference));
                    start.Add(il.Create(OpCodes.Call, InitOf(field.FieldType)));
                }
                var first = constructor.Body.Instructions[0];
                foreach (var instruction in start) il.InsertBefore(first, instruction);
                changed = true;
            }
        }

        static bool ChainsToThis(MethodDefinition constructor)
        {
            foreach (var instruction in constructor.Body.Instructions)
            {
                if (instruction.OpCode != OpCodes.Call || !(instruction.Operand is MethodReference called) || called.Name != ".ctor") continue;
                try
                {
                    if (called.DeclaringType.Resolve() == constructor.DeclaringType) return true;
                }
                catch (AssemblyResolutionException)
                {
                }
            }
            return false;
        }

        // `<TideDefaults>`1<T>`: Apply(ref T) and Create() for type parameters, by a value made once a type

        MethodReference Holder(string name, TypeReference argument)
        {
            var generic = MakeHolder();
            var instance = generic.MakeGenericInstanceType(argument);
            var parameter = generic.GenericParameters[0];
            if (name == "Apply")
            {
                var apply = new MethodReference("Apply", module.TypeSystem.Void, instance) { HasThis = false };
                apply.Parameters.Add(new ParameterDefinition(new ByReferenceType(parameter)));
                return apply;
            }
            return new MethodReference("Create", parameter, instance) { HasThis = false };
        }

        TypeReference Corlib(string space, string name, bool valueType = false)
        {
            return new TypeReference(space, name, module, module.TypeSystem.CoreLibrary, valueType);
        }

        TypeDefinition MakeHolder()
        {
            if (holder != null) return holder;
            holder = new TypeDefinition("", MethodName + "`1",
                TypeAttributes.NotPublic | TypeAttributes.Abstract | TypeAttributes.Sealed | TypeAttributes.BeforeFieldInit | TypeAttributes.Class,
                module.TypeSystem.Object);
            var t = new GenericParameter("T", holder);
            holder.GenericParameters.Add(t);
            var value = new FieldDefinition("Value", FieldAttributes.Assembly | FieldAttributes.Static | FieldAttributes.InitOnly, t);
            var isStruct = new FieldDefinition("IsStruct", FieldAttributes.Assembly | FieldAttributes.Static | FieldAttributes.InitOnly, module.TypeSystem.Boolean);
            holder.Fields.Add(value);
            holder.Fields.Add(isStruct);
            var self = holder.MakeGenericInstanceType(t);
            var valueOf = new FieldReference(value.Name, t, self);
            var isStructOf = new FieldReference(isStruct.Name, module.TypeSystem.Boolean, self);

            var type = Corlib("System", "Type");
            var methodInfo = Corlib("System.Reflection", "MethodInfo");
            var getTypeFromHandle = new MethodReference("GetTypeFromHandle", type, type) { HasThis = false };
            getTypeFromHandle.Parameters.Add(new ParameterDefinition(Corlib("System", "RuntimeTypeHandle", true)));
            var isValueType = new MethodReference("get_IsValueType", module.TypeSystem.Boolean, type) { HasThis = true };
            var getMethod = new MethodReference("GetMethod", methodInfo, type) { HasThis = true };
            getMethod.Parameters.Add(new ParameterDefinition(module.TypeSystem.String));
            getMethod.Parameters.Add(new ParameterDefinition(Corlib("System.Reflection", "BindingFlags", true)));
            var invoke = new MethodReference("Invoke", module.TypeSystem.Object, Corlib("System.Reflection", "MethodBase")) { HasThis = true };
            invoke.Parameters.Add(new ParameterDefinition(module.TypeSystem.Object));
            invoke.Parameters.Add(new ParameterDefinition(new ArrayType(module.TypeSystem.Object)));

            // static <TideDefaults>`1(): IsStruct = typeof(T).IsValueType; a struct's <TideDefaults>, where it has one, makes Value
            var cctor = new MethodDefinition(".cctor", MethodAttributes.Private | MethodAttributes.Static | MethodAttributes.HideBySig
                                                       | MethodAttributes.SpecialName | MethodAttributes.RTSpecialName, module.TypeSystem.Void);
            var typeLocal = new VariableDefinition(type);
            var methodLocal = new VariableDefinition(methodInfo);
            var argumentsLocal = new VariableDefinition(new ArrayType(module.TypeSystem.Object));
            cctor.Body.Variables.Add(typeLocal);
            cctor.Body.Variables.Add(methodLocal);
            cctor.Body.Variables.Add(argumentsLocal);
            cctor.Body.InitLocals = true;
            var il = cctor.Body.GetILProcessor();
            var end = il.Create(OpCodes.Ret);
            il.Emit(OpCodes.Ldtoken, t);
            il.Emit(OpCodes.Call, getTypeFromHandle);
            il.Emit(OpCodes.Stloc, typeLocal);
            il.Emit(OpCodes.Ldloc, typeLocal);
            il.Emit(OpCodes.Callvirt, isValueType);
            il.Emit(OpCodes.Stsfld, isStructOf);
            il.Emit(OpCodes.Ldloc, typeLocal);
            il.Emit(OpCodes.Ldstr, MethodName);
            il.Emit(OpCodes.Ldc_I4, 16 | 8); // BindingFlags.Public | BindingFlags.Static
            il.Emit(OpCodes.Callvirt, getMethod);
            il.Emit(OpCodes.Stloc, methodLocal);
            il.Emit(OpCodes.Ldloc, methodLocal);
            il.Emit(OpCodes.Brfalse, end);
            il.Emit(OpCodes.Ldc_I4_1);
            il.Emit(OpCodes.Newarr, module.TypeSystem.Object);
            il.Emit(OpCodes.Stloc, argumentsLocal);
            il.Emit(OpCodes.Ldloc, argumentsLocal);
            il.Emit(OpCodes.Ldc_I4_0);
            il.Emit(OpCodes.Ldsfld, valueOf);
            il.Emit(OpCodes.Box, t);
            il.Emit(OpCodes.Stelem_Ref);
            il.Emit(OpCodes.Ldloc, methodLocal);
            il.Emit(OpCodes.Ldnull);
            il.Emit(OpCodes.Ldloc, argumentsLocal);
            il.Emit(OpCodes.Callvirt, invoke);
            il.Emit(OpCodes.Pop);
            il.Emit(OpCodes.Ldloc, argumentsLocal);
            il.Emit(OpCodes.Ldc_I4_0);
            il.Emit(OpCodes.Ldelem_Ref);
            il.Emit(OpCodes.Unbox_Any, t);
            il.Emit(OpCodes.Stsfld, valueOf);
            il.Append(end);
            holder.Methods.Add(cctor);

            // static void Apply(ref T value) => value = Value;
            var apply = new MethodDefinition("Apply", MethodAttributes.Assembly | MethodAttributes.Static | MethodAttributes.HideBySig, module.TypeSystem.Void);
            apply.Parameters.Add(new ParameterDefinition("value", ParameterAttributes.None, new ByReferenceType(t)));
            il = apply.Body.GetILProcessor();
            il.Emit(OpCodes.Ldarg_0);
            il.Emit(OpCodes.Ldsfld, valueOf);
            il.Emit(OpCodes.Stobj, t);
            il.Emit(OpCodes.Ret);
            holder.Methods.Add(apply);

            // static T Create() => IsStruct ? Value : Activator.CreateInstance<T>();
            var activator = new MethodReference("CreateInstance", module.TypeSystem.Void, Corlib("System", "Activator")) { HasThis = false };
            var createdType = new GenericParameter("T", activator);
            activator.GenericParameters.Add(createdType);
            activator.ReturnType = createdType;
            var activate = new GenericInstanceMethod(activator);
            activate.GenericArguments.Add(t);
            var create = new MethodDefinition("Create", MethodAttributes.Assembly | MethodAttributes.Static | MethodAttributes.HideBySig, t);
            il = create.Body.GetILProcessor();
            var instance = il.Create(OpCodes.Call, activate);
            il.Emit(OpCodes.Ldsfld, isStructOf);
            il.Emit(OpCodes.Brfalse, instance);
            il.Emit(OpCodes.Ldsfld, valueOf);
            il.Emit(OpCodes.Ret);
            il.Append(instance);
            il.Emit(OpCodes.Ret);
            holder.Methods.Add(create);

            foreach (var method in holder.Methods) made.Add(method);
            module.Types.Add(holder);
            changed = true;
            return holder;
        }

        // Unity's linker keeps what an attribute named PreserveAttribute marks: a <TideDefaults> that only generic code
        // reaches (by reflection) stays in a stripped player
        void Preserve(ICustomAttributeProvider target)
        {
            if (preserve == null)
            {
                var engine = module.AssemblyReferences.FirstOrDefault(r => r.Name == "UnityEngine.CoreModule")
                             ?? module.AssemblyReferences.FirstOrDefault(r => r.Name == "UnityEngine");
                if (engine != null)
                {
                    preserve = new MethodReference(".ctor", module.TypeSystem.Void, new TypeReference("UnityEngine.Scripting", "PreserveAttribute", module, engine)) { HasThis = true };
                }
                else
                {
                    var attribute = Corlib("System", "Attribute");
                    var ownAttribute = new TypeDefinition("Tide.CodeGen", "PreserveAttribute",
                        TypeAttributes.NotPublic | TypeAttributes.Sealed | TypeAttributes.BeforeFieldInit | TypeAttributes.Class, attribute);
                    var constructor = new MethodDefinition(".ctor", MethodAttributes.Public | MethodAttributes.HideBySig | MethodAttributes.SpecialName
                                                                    | MethodAttributes.RTSpecialName, module.TypeSystem.Void);
                    var il = constructor.Body.GetILProcessor();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Call, new MethodReference(".ctor", module.TypeSystem.Void, attribute) { HasThis = true });
                    il.Emit(OpCodes.Ret);
                    ownAttribute.Methods.Add(constructor);
                    module.Types.Add(ownAttribute);
                    made.Add(constructor);
                    preserve = constructor;
                }
            }
            target.CustomAttributes.Add(new CustomAttribute(preserve));
        }

        // A [Default]'s value, written into the field `this` (argument 0) has: false where it can't be, said as an error

        void Give(ILProcessor il, List<Instruction> into, FieldDefinition field, FieldReference reference, CustomAttribute given)
        {
            var problem = DefaultValues.Write(il, into, module, Unmodified(field.FieldType), reference, Named(field), DefaultValues.Of(given));
            if (problem != null) Report(field, problem);
        }

        static string Named(FieldDefinition field)
        {
            var type = field.DeclaringType.Name;
            var tick = type.IndexOf('`');
            return $"`{(tick < 0 ? type : type.Substring(0, tick))}.{field.Name}`";
        }

        void Report(FieldDefinition field, string text)
        {
            var (file, line, column) = Locate(field);
            messages.Add(new DiagnosticMessage
            {
                DiagnosticType = DiagnosticType.Error,
                MessageData = text,
                File = file,
                Line = line,
                Column = column,
            });
        }

        // A field has no place in the symbols: the line that declares it in the files the assembly was compiled from.
        // The symbols name only files with code, so a file of data alone is looked for in the folder they share.
        (string file, int line, int column) Locate(FieldDefinition field)
        {
            if (documents == null)
            {
                documents = module.GetTypes().SelectMany(t => t.Methods)
                    .Where(m => m.DebugInformation != null && m.DebugInformation.HasSequencePoints)
                    .SelectMany(m => m.DebugInformation.SequencePoints.Select(p => p.Document.Url))
                    .Distinct().ToList();
                var shared = documents.Select(d => Path.GetDirectoryName(d.Replace('/', Path.DirectorySeparatorChar))).Where(d => !string.IsNullOrEmpty(d))
                    .Aggregate((string)null, (a, b) => a == null ? b : Shared(a, b));
                if (!string.IsNullOrEmpty(shared) && Directory.Exists(shared))
                {
                    try
                    {
                        documents.AddRange(Directory.EnumerateFiles(shared, "*.cs", SearchOption.AllDirectories).Take(4000)
                            .Where(f => !documents.Contains(f, StringComparer.OrdinalIgnoreCase)).ToList());
                    }
                    catch (Exception)
                    {
                        // A folder that can't be read: the documents alone
                    }
                }
            }
            var type = field.DeclaringType.Name;
            var tick = type.IndexOf('`');
            if (tick >= 0) type = type.Substring(0, tick);
            var declared = new Regex($@"\b(struct|class)\s+{Regex.Escape(type)}\b");
            var named = new Regex($@"\b{Regex.Escape(field.Name)}\b\s*[;=,]");
            foreach (var document in documents)
            {
                string[] lines;
                try
                {
                    lines = File.ReadAllLines(document);
                }
                catch (Exception)
                {
                    continue;
                }
                var start = Array.FindIndex(lines, l => declared.IsMatch(l));
                if (start < 0) continue;
                for (var i = start; i < lines.Length; i++)
                {
                    var match = named.Match(lines[i]);
                    if (match.Success) return (document, i + 1, match.Index + 1);
                }
                return (document, start + 1, 1);
            }
            return ("", 0, 0);
        }

        static string Shared(string a, string b)
        {
            while (!string.IsNullOrEmpty(a) && !(b + Path.DirectorySeparatorChar).StartsWith(a + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
            {
                a = Path.GetDirectoryName(a);
            }
            return a;
        }

        // Assemblies by the paths Unity compiled this one against
        sealed class Resolver : IAssemblyResolver
        {
            readonly Dictionary<string, string> paths = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            readonly Dictionary<string, AssemblyDefinition> read = new Dictionary<string, AssemblyDefinition>(StringComparer.OrdinalIgnoreCase);
            internal AssemblyDefinition Self;

            internal Resolver(IEnumerable<string> references)
            {
                foreach (var path in references) paths[Path.GetFileNameWithoutExtension(path)] = path;
            }

            public AssemblyDefinition Resolve(AssemblyNameReference name)
            {
                return Resolve(name, new ReaderParameters());
            }

            public AssemblyDefinition Resolve(AssemblyNameReference name, ReaderParameters parameters)
            {
                if (Self != null && name.Name == Self.Name.Name) return Self;
                if (read.TryGetValue(name.Name, out var known)) return known;
                AssemblyDefinition found = null;
                if (paths.TryGetValue(name.Name, out var path) && File.Exists(path))
                {
                    try
                    {
                        found = AssemblyDefinition.ReadAssembly(path, new ReaderParameters { AssemblyResolver = this, ReadingMode = ReadingMode.Deferred, InMemory = true });
                    }
                    catch (Exception)
                    {
                        found = null; // Not an assembly Cecil reads
                    }
                }
                read[name.Name] = found;
                return found;
            }

            public void Dispose()
            {
                foreach (var found in read.Values) found?.Dispose();
                read.Clear();
            }
        }
    }
}
