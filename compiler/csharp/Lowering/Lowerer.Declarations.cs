// Data: components, singletons, events, inputs, scenes and structs, their fields, methods, properties and operators;
// enums, constants, assets and the game's settings.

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
        // Attributes the C# spelling uses to say what something is: they're lowered into Tide's own words, not copied.
        static readonly HashSet<string> Spelling = new HashSet<string>(StringComparer.Ordinal)
        {
            "SystemAttribute", "OnAttribute", "ViewAttribute", "CommandAttribute", "VertAttribute", "FragAttribute", "ComputeAttribute", "AudioAttribute",
            "WithAttribute", "WithoutAttribute", "WithOwnershipAttribute", "WithoutOwnershipAttribute", "DefaultAttribute",
            "LocalAttribute", "VerifiedAttribute", "PreviousAttribute", "SenderAttribute", "SettingsAttribute", "AssetAttribute",
            "LengthAttribute",
        };

        // ---- Settings ----

        void Settings()
        {
            foreach (var attribute in compilation.Assembly.GetAttributes().Where(a => a.AttributeClass?.Name == "SettingsAttribute" && InNamespace(a.AttributeClass, "Tide")))
            {
                if (attribute.NamedArguments.Length == 0)
                    continue;
                Line(0, "settings");
                Line(0, "{");
                foreach (var setting in attribute.NamedArguments)
                    Line(1, setting.Key + " = " + Constant(setting.Value) + ";");
                Line(0, "}");
            }
        }

        // ---- Structs ----

        void Data(StructDeclarationSyntax syntax, INamedTypeSymbol symbol)
        {
            string kind = Kind(symbol);
            bool local = Has(symbol, "Local");
            if (local && kind != "component" && kind != "singleton" && kind != "event" && kind != "scene")
                Report(syntax.Identifier, "TCS0002", $"[Local] on a {kind}: only singletons, events and scenes can be this machine's own, and a field of a component or a singleton");
            // A component is this machine's by the entity it's on, not by its declaration: one type serves both worlds
            if (local && kind == "component")
            {
                Report(syntax.Identifier, "TCS0037", $"[Local] on the component `{symbol.Name}`: a component is this machine's by being on a local entity, `Local.Spawn(new {symbol.Name} {{ ... }})`, and the match's on one the match spawns. Remove [Local]; to keep one field of a match entity's `{symbol.Name}` to this machine, put [Local] on that field");
                local = false;
            }

            var fields = symbol.GetMembers().OfType<IFieldSymbol>().Where(f => !f.IsStatic && !f.IsConst && !f.IsImplicitlyDeclared).ToList();
            var autoProperties = symbol.GetMembers().OfType<IPropertySymbol>().Where(IsAutoProperty).ToList();
            foreach (var constructor in syntax.Members.OfType<ConstructorDeclarationSyntax>())
            {
                // C# 10's parameterless constructor is what lets fields have initializers: those are the defaults.
                if (constructor.ParameterList.Parameters.Count == 0 && (constructor.Body == null || constructor.Body.Statements.Count == 0) && constructor.ExpressionBody == null)
                    continue;
                Report(constructor.Identifier, "TCS0003", $"`{symbol.Name}` has a constructor. A Tide value is made from its fields: give a field its default with [Default(...)], and set the others where the value is made: `new {symbol.Name} {{ ... }}`");
            }
            foreach (var staticField in symbol.GetMembers().OfType<IFieldSymbol>().Where(f => f.IsStatic && !f.IsConst && !f.IsReadOnly && !f.IsImplicitlyDeclared))
                Report(staticField.Locations[0], "TCS0020", $"`{staticField.Name}` is a static field that changes. Match state lives in components and singletons, which snapshots and rollback see: move it into a singleton");

            Declare(symbol, syntax, syntax.Identifier);
            var header = new StringBuilder();
            header.Append(PassedAttributes(symbol));
            if (local)
                header.Append("local ");
            header.Append(kind).Append(' ').Append(symbol.Name).Append(TypeParameters(symbol.TypeParameters, syntax));
            // C# asks for Equals and GetHashCode beside an `==` operator; Tide's `==` is the operator alone.
            var members = syntax.Members.Where(m => m is MethodDeclarationSyntax method && !IsObjectOverride(model.GetDeclaredSymbol(method))
                || m is OperatorDeclarationSyntax || (m is PropertyDeclarationSyntax p && !IsAutoProperty(model.GetDeclaredSymbol(p)))).ToList();
            if (fields.Count == 0 && autoProperties.Count == 0 && members.Count == 0)
            {
                Line(0, header + " { }");
                return;
            }
            Line(0, header.ToString());
            Line(0, "{");
            foreach (var field in fields)
                Field(field);
            foreach (var property in autoProperties)
                Field(property);
            foreach (var member in members)
            {
                output.Append('\n');
                switch (member)
                {
                    case MethodDeclarationSyntax method:
                        Method(method, symbol, kind);
                        break;
                    case OperatorDeclarationSyntax op:
                        Operator(op);
                        break;
                    case PropertyDeclarationSyntax property:
                        Property(property);
                        break;
                }
            }
            Line(0, "}");
        }

        static bool IsObjectOverride(IMethodSymbol method)
        {
            for (var m = method?.OverriddenMethod; m != null; m = m.OverriddenMethod)
                if (m.ContainingType.SpecialType == SpecialType.System_Object || m.ContainingType.SpecialType == SpecialType.System_ValueType)
                    return true;
            return false;
        }

        static bool IsAutoProperty(IPropertySymbol property) =>
            property != null && !property.IsStatic && property.ContainingType.GetMembers().OfType<IFieldSymbol>().Any(f => Same(f.AssociatedSymbol, property));

        void Field(ISymbol member)
        {
            var type = member is IFieldSymbol f ? f.Type : ((IPropertySymbol)member).Type;
            var syntax = member.DeclaringSyntaxReferences[0].GetSyntax();
            var at = syntax is VariableDeclaratorSyntax v ? v.Identifier : ((PropertyDeclarationSyntax)syntax).Identifier;
            if (member.DeclaredAccessibility != Accessibility.Public)
                Report(at, "TCS0004", $"`{member.Name}` isn't public. Make it `public`: views and Unity scripts read a component's fields, and Tide has no private fields");

            var text = new StringBuilder("    ");
            text.Append(PassedAttributes(member));
            if (Has(member, "Local"))
                text.Append("local ");
            var length = Attribute(member, "Length");
            if (type is IArrayTypeSymbol array)
            {
                if (length == null || !(length.ConstructorArguments[0].Value is int n))
                {
                    Report(at, "TCS0021", $"`{member.Name}` is an array, and a Tide array has its length in its type: say it with [Length(n)], as `[Length(8)] public {TypeName(array.ElementType, syntax)}[] {member.Name};`");
                    return;
                }
                text.Append(TypeName(array.ElementType, syntax)).Append('[').Append(n.ToString(CultureInfo.InvariantCulture)).Append(']');
            }
            else
            {
                text.Append(TypeName(type, syntax));
            }
            text.Append(' ').Append(member.Name);

            var def = Attribute(member, "Default");
            var initializer = (syntax as VariableDeclaratorSyntax)?.Initializer?.Value ?? (syntax as PropertyDeclarationSyntax)?.Initializer?.Value;
            if (def != null && initializer != null)
                Report(at, "TCS0022", $"`{member.Name}` has its default twice, in [Default] and after `=`. Keep one");
            else if (def != null)
                text.Append(" = ").Append(DefaultValue(member, type, def, syntax));
            else if (initializer != null)
                text.Append(" = ").Append(Expression(initializer));
            From(syntax);
            Line(0, text.Append(';').ToString());
        }

        string DefaultValue(ISymbol member, ITypeSymbol fieldType, AttributeData attribute, SyntaxNode at)
        {
            var args = attribute.ConstructorArguments;
            // Text, an enum's member and a list's elements: [Default("Player")], [Default(Wrap.Repeat)], [Default(new[] { 0, 1 })]
            if (args.Length == 1 && fieldType.SpecialType == SpecialType.System_String)
            {
                if (args[0].Value is string text)
                    return Quote(text);
                Report(at, "TCS0007", $"`{member.Name}` is text: its default is text, [Default(\"...\")]");
                return "\"\"";
            }
            if (args.Length == 1 && fieldType.TypeKind == TypeKind.Enum)
            {
                if (args[0].Kind == TypedConstantKind.Enum && Same(args[0].Type, fieldType))
                    return Constant(args[0]);
                Report(at, "TCS0007", $"`{member.Name}` is a {fieldType.Name}: its default is one of its members, [Default({fieldType.Name}.{fieldType.GetMembers().OfType<IFieldSymbol>().FirstOrDefault()?.Name ?? "..."})]");
                return "default";
            }
            if (args.Length == 1 && IsCollection(fieldType, "List"))
            {
                if (args[0].Kind == TypedConstantKind.Array)
                    return "[" + string.Join(", ", args[0].Values.Select(Constant)) + "]";
                Report(at, "TCS0007", $"`{member.Name}` is a list: its default lists its elements, [Default(new[] {{ ... }})]");
                return "[]";
            }
            if ((IsTide(fieldType, "Grid2") || IsTide(fieldType, "Grid3")) && args.Length == 1 && args[0].Kind == TypedConstantKind.Array)
                return fieldType.Name + "(" + string.Join(", ", args[0].Values.Select(v => Convert.ToInt32(v.Value, CultureInfo.InvariantCulture).ToString(CultureInfo.InvariantCulture))) + ")";
            var values = args.Length == 1 && args[0].Kind == TypedConstantKind.Array
                ? args[0].Values.Select(v => v.Value).ToList()
                : args.Select(v => v.Value).ToList();
            string type = TypeName(fieldType, at);
            int wanted = Components(type);
            if (values.Count != wanted && !(type == "Color" && values.Count == 3))
            {
                Report(at, "TCS0006", $"`{member.Name}` is a {type}, which takes {wanted} number{(wanted == 1 ? "" : "s")} in [Default(...)], and this gives {values.Count}");
                return "0";
            }
            if (wanted == 1)
            {
                var value = values[0];
                switch (fieldType.SpecialType)
                {
                    case SpecialType.System_Single when value is float || value is int:
                    case SpecialType.System_Double when value is float || value is int || value is double:
                        return Number(Convert.ToDouble(value, CultureInfo.InvariantCulture), fieldType.SpecialType == SpecialType.System_Single);
                    case SpecialType.System_Int32 when value is int i:
                        return i.ToString(CultureInfo.InvariantCulture);
                    case SpecialType.System_Boolean when value is bool b:
                        return b ? "true" : "false";
                }
                Report(at, "TCS0007", $"`{member.Name}` is a {type}, and [Default({Show(value)})] isn't one. Give it a {type}: {Example(fieldType)}");
                return "0";
            }
            if (values.Any(v => !(v is float || v is int)))
            {
                Report(at, "TCS0007", $"`{member.Name}` is a {type}: its [Default(...)] takes numbers, one for each of its parts");
                return "0";
            }
            return type + "(" + string.Join(", ", values.Select(v => Number(Convert.ToDouble(v, CultureInfo.InvariantCulture), true))) + ")";
        }

        static int Components(string type) => type switch
        {
            "float2" or "int2" or "bool2" => 2,
            "float3" or "int3" or "bool3" => 3,
            "float4" or "int4" or "bool4" or "Color" or "quaternion" => 4,
            _ => 1,
        };

        static string Show(object value) => value is bool b ? (b ? "true" : "false") : value is float f ? Number(f, true) + "f" : Convert.ToString(value, CultureInfo.InvariantCulture);

        static string Example(ITypeSymbol type) => type.SpecialType switch
        {
            SpecialType.System_Single => "[Default(1f)]",
            SpecialType.System_Int32 => "[Default(1)]",
            SpecialType.System_Boolean => "[Default(true)]",
            _ => "[Default(...)]",
        };

        // A struct's method: an input's Sample, Sanitize and Predict have no return type in Tide.
        void Method(MethodDeclarationSyntax syntax, INamedTypeSymbol owner, string kind)
        {
            var symbol = model.GetDeclaredSymbol(syntax);
            if (symbol.IsStatic)
            {
                // A static method of a struct is a function of its namespace.
                Reach(symbol);
                return;
            }
            Begin(syntax, "method");
            if (kind == "input" && (symbol.Name == "Sample" || symbol.Name == "Sanitize" || symbol.Name == "Predict"))
            {
                Line(1, symbol.Name + "(" + Parameters(symbol.Parameters, syntax) + ")");
                Body(syntax, 1);
                return;
            }
            string mut = WritesOwnFields(syntax, owner) ? "mut " : "";
            Line(1, PassedAttributes(symbol) + mut + Signature(symbol, syntax));
            Body(syntax, 1);
        }

        void Operator(OperatorDeclarationSyntax syntax)
        {
            var symbol = model.GetDeclaredSymbol(syntax);
            Begin(syntax, "method");
            Line(1, TypeName(symbol.ReturnType, syntax) + " operator " + syntax.OperatorToken.Text + "(" + Parameters(symbol.Parameters, syntax) + ")");
            Body(syntax, 1);
        }

        void Property(PropertyDeclarationSyntax syntax)
        {
            var symbol = model.GetDeclaredSymbol(syntax);
            Line(1, TypeName(symbol.Type, syntax) + " " + symbol.Name);
            Line(1, "{");
            if (syntax.ExpressionBody != null)
            {
                Begin(syntax, "method");
                Line(2, "get");
                Line(2, "{");
                Line(3, "return " + Expression(syntax.ExpressionBody.Expression) + ";");
                Line(2, "}");
            }
            foreach (var accessor in syntax.AccessorList?.Accessors ?? default)
            {
                Begin(accessor, "method");
                Line(2, accessor.Keyword.Text);
                Line(2, "{");
                if (accessor.ExpressionBody != null)
                    Line(3, (accessor.Keyword.Text == "get" ? "return " : "") + Expression(accessor.ExpressionBody.Expression) + ";");
                else if (accessor.Body != null)
                    foreach (var statement in accessor.Body.Statements)
                        Statement(statement, 3);
                Line(2, "}");
            }
            Line(1, "}");
        }

        bool WritesOwnFields(SyntaxNode syntax, INamedTypeSymbol owner) =>
            Writes(syntax).Any(target => model.GetSymbolInfo(Root(target)).Symbol is ISymbol s && (s is IFieldSymbol || s is IPropertySymbol) && Same(s.ContainingType, owner) && !s.IsStatic
                || Root(target) is ThisExpressionSyntax)
            || syntax.DescendantNodes().OfType<InvocationExpressionSyntax>().Any(call =>
                model.GetSymbolInfo(call).Symbol is IMethodSymbol m && Same(m.ContainingType, owner) && !m.IsStatic && call.Expression is IdentifierNameSyntax
                && m.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax() is MethodDeclarationSyntax callee && callee != syntax && WritesOwnFields(callee, owner));

        // ---- Enums, constants, assets ----

        void Enum(EnumDeclarationSyntax syntax, INamedTypeSymbol symbol)
        {
            Declare(symbol, syntax, syntax.Identifier);
            string backing = symbol.EnumUnderlyingType?.SpecialType switch
            {
                SpecialType.System_Byte => " : byte",
                SpecialType.System_UInt16 => " : ushort",
                SpecialType.System_Int32 => "",
                _ => null,
            };
            if (backing == null)
            {
                Report(syntax.Identifier, "TCS0023", $"`{symbol.Name}` is stored as a {symbol.EnumUnderlyingType}. A Tide enum is an int, a byte or a ushort");
                backing = "";
            }
            Line(0, "enum " + symbol.Name + backing);
            Line(0, "{");
            foreach (var member in syntax.Members)
                Line(1, member.Identifier.ValueText + (member.EqualsValue != null ? " = " + Expression(member.EqualsValue.Value) : "") + ",");
            Line(0, "}");
        }

        void Constant(VariableDeclaratorSyntax syntax, IFieldSymbol field)
        {
            if (Has(field, "Asset"))
            {
                Asset(syntax, field);
                return;
            }
            Declare(field, syntax, syntax.Identifier);
            if (!field.IsConst && !(field.IsStatic && field.IsReadOnly))
            {
                Report(syntax.Identifier, "TCS0020", $"`{field.Name}` is a static field that changes. Match state lives in components and singletons, which snapshots and rollback see: move it into a singleton, or make it `const`");
                return;
            }
            if (syntax.Initializer == null)
            {
                Report(syntax.Identifier, "TCS0024", $"`{field.Name}` is read-only with no value. Give it one where it's declared: Tide's constants are known while compiling");
                return;
            }
            Begin(syntax, "constant");
            Line(0, "const " + TypeName(field.Type, syntax) + " " + field.Name + " = " + Expression(syntax.Initializer.Value) + ";");
        }

        void Asset(VariableDeclaratorSyntax syntax, IFieldSymbol field)
        {
            Declare(field, syntax, syntax.Identifier);
            if (!field.IsStatic || !field.IsReadOnly)
                Report(syntax.Identifier, "TCS0025", $"An asset is `static readonly`: `[Asset(\"...\")] public static readonly {field.Type.Name} {field.Name};`");
            var path = Attribute(field, "Asset").ConstructorArguments[0].Value as string;
            Line(0, PassedAttributes(field) + "asset " + TypeName(field.Type, syntax) + " " + field.Name + " = " + Quote(path) + ";");
        }

        // ---- Attributes Tide has too: written as they are ----

        string PassedAttributes(ISymbol symbol)
        {
            var list = new List<string>();
            foreach (var a in symbol.GetAttributes())
            {
                if (a.AttributeClass == null || !InNamespace(a.AttributeClass, "Tide") || Spelling.Contains(a.AttributeClass.Name))
                    continue;
                string name = a.AttributeClass.Name.EndsWith("Attribute", StringComparison.Ordinal) ? a.AttributeClass.Name.Substring(0, a.AttributeClass.Name.Length - 9) : a.AttributeClass.Name;
                var args = a.ConstructorArguments.Select((v, i) => AttributeArgument(name, i, v)).Where(s => s != null).ToList();
                list.Add(args.Count == 0 ? name : name + "(" + string.Join(", ", args) + ")");
            }
            return list.Count == 0 ? "" : "[" + string.Join(", ", list) + "] ";
        }

        // [Before(nameof(Move))] names a declaration, so its text is a name, not text; an offset of 0 says nothing.
        string AttributeArgument(string attribute, int index, TypedConstant value)
        {
            if ((attribute == "Before" || attribute == "After") && value.Value is string declaration)
                return declaration;
            if (attribute == "Stage" && index == 1 && value.Value is int offset && offset == 0)
                return null;
            return Constant(value);
        }

        string Constant(TypedConstant value)
        {
            switch (value.Kind)
            {
                case TypedConstantKind.Enum:
                    var type = (INamedTypeSymbol)value.Type;
                    var member = type.GetMembers().OfType<IFieldSymbol>().FirstOrDefault(f => f.HasConstantValue && Equals(f.ConstantValue, value.Value));
                    Reach(type);
                    return member != null ? Reference(type) + "." + member.Name : Reference(type) + "(" + value.Value + ")";
                case TypedConstantKind.Type:
                    return TypeName((ITypeSymbol)value.Value, null);
                case TypedConstantKind.Array:
                    return "[" + string.Join(", ", value.Values.Select(Constant)) + "]";
            }
            return value.Value switch
            {
                string s => Quote(s),
                bool b => b ? "true" : "false",
                float f => Number(f, true),
                double d => Number(d, false),
                null => "default",
                _ => Convert.ToString(value.Value, CultureInfo.InvariantCulture),
            };
        }

        static string Quote(string s) => "\"" + (s ?? "").Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", "\\n") + "\"";
    }
}
