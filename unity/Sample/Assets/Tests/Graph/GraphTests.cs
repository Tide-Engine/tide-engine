using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using NUnit.Framework;
using Tide.Editor;
using UnityEditor;
using UnityEngine;
using UnityEngine.TestTools;
using UnityEngine.UIElements;

// The graph editor of .tidegraph files: its file's layout is tidec's byte for byte, its edits make graphs tidec
// lowers to the Tide they stand for, and its window (one board: cards for data, frames for code) offers what's valid
// and nothing else, edits each thing where it's drawn, undoes, saves and closes cleanly.
public class GraphTests
{
    static string tidec;
    static ITideGraphChecker checker;
    static string clipboard = ""; // The tests' own: the user's clipboard isn't theirs to copy into

    // This checkout: the package's folder is unity/com.tide.unity in it
    static string Repository
    {
        get
        {
            var package = UnityEditor.PackageManager.PackageInfo.FindForAssetPath("Packages/com.tide.unity");
            return Path.GetFullPath(Path.Combine(package.resolvedPath, "..", ".."));
        }
    }

    // TIDE_TIDEC, else a build of this checkout's
    static string FindTidec()
    {
        var set = Environment.GetEnvironmentVariable("TIDE_TIDEC");
        if (!string.IsNullOrEmpty(set) && File.Exists(set)) return set;
        var exe = Application.platform == RuntimePlatform.WindowsEditor ? "tidec.exe" : "tidec";
        foreach (var preset in new[] { "sanitize", "debug", "release" })
        {
            var path = Path.Combine(Repository, "build", preset, "bin", exe);
            if (File.Exists(path)) return path;
        }
        return null;
    }

    [OneTimeSetUp]
    public void FindTheCompiler()
    {
        tidec = FindTidec();
        TideGraphCommand.TidecOverride = tidec;
        // The graph schema of that tidec
        GraphSchema.Reload();
        // What tidec lowers a graph to: these graphs are the format's, not games tidels would check (GraphLanguageTests)
        checker = TideGraphServices.Checker;
        TideGraphServices.Checker = new TidecGraphChecker();
        GraphBoard.ClipboardRead = () => clipboard;
        GraphBoard.ClipboardWrite = text => clipboard = text;
    }

    [OneTimeTearDown]
    public void Forget()
    {
        TideGraphCommand.TidecOverride = null;
        TideGraphServices.Checker = checker;
        GraphBoard.ClipboardRead = null;
        GraphBoard.ClipboardWrite = null;
    }

    static void NeedTidec()
    {
        if (tidec == null) Assert.Ignore("No tidec: build this checkout's (cmake --build --preset sanitize --target tidec) or set TIDE_TIDEC");
    }

    static string Scratch
    {
        get
        {
            var folder = Path.Combine(Path.GetFullPath("Temp"), "GraphTests");
            Directory.CreateDirectory(folder);
            return folder;
        }
    }

    // The Tide tidec writes for a graph
    static string Lower(GraphDocument doc)
    {
        NeedTidec();
        var file = Path.Combine(Scratch, "Lowered.tidegraph");
        File.WriteAllText(file, doc.Text, new UTF8Encoding(false));
        Assert.IsTrue(TideGraphCommand.GraphTextCommand(file, out var program, out var arguments, out var why), why);
        var code = TideGraphCommand.Run(program, arguments, Scratch, out var output, out var errors);
        Assert.AreEqual(0, code, $"tidec doesn't lower the graph:\n{errors}\n{doc.Text}");
        return output.Replace("\r\n", "\n").Trim('\n');
    }

    // ---------------------------------------------------------------------------------------------------------
    // The file

    [Test]
    public void ConvertedGraphsSaveAsTidecWritesThem()
    {
        NeedTidec();
        var files = new List<string>();
        foreach (var folder in new[] { "examples/sumo", "examples/towers", "compiler/tests/e2e" })
            files.AddRange(Directory.GetFiles(Path.Combine(Repository, folder), "*.tide"));
        Assert.Greater(files.Count, 300);
        var differ = new List<string>();
        var converted = 0;
        foreach (var tide in files)
        {
            var graph = Path.Combine(Scratch, "Converted.tidegraph");
            if (File.Exists(graph)) File.Delete(graph);
            var why = TideGraphCommand.Convert(tide, graph);
            Assert.IsNull(why, $"{tide} doesn't convert: {why}");
            converted++;
            var bytes = File.ReadAllBytes(graph);
            var text = Encoding.UTF8.GetString(bytes);
            var doc = GraphDocument.Parse(text);
            var saved = Path.Combine(Scratch, "Saved.tidegraph");
            doc.Save(saved);
            if (!File.ReadAllBytes(saved).SequenceEqual(bytes)) differ.Add(tide);
            // Ids are unique, and nextId is above them all
            var ids = new HashSet<int>();
            foreach (var e in doc.Elements) Assert.IsTrue(ids.Add(e.Id), $"{tide}: id {e.Id} twice");
            Assert.Greater(doc.NextId, ids.Count == 0 ? 0 : ids.Max(), tide);
        }
        Assert.IsEmpty(differ, $"Saved otherwise than tidec wrote them: {string.Join(", ", differ)}");
        Assert.AreEqual(files.Count, converted);
    }

    [Test]
    public void UnknownKeysAreKept()
    {
        var text = "{\n  \"tidegraph\": 1,\n  \"nextId\": 3,\n  \"extra\": {\"a\": [1, 2]},\n  \"decls\": [\n    {\"kind\": \"text\", \"id\": 1, \"text\": \"// hi\", \"future\": true}\n  ]\n}\n";
        var doc = GraphDocument.Parse(text);
        Assert.AreEqual(text, doc.Text);
        var id = doc.NewId();
        Assert.AreEqual(3, id);
        Assert.AreEqual(4, doc.NextId);
    }

    [Test]
    public void AnEmptyGraphIsAFile()
    {
        var text = GraphDocument.Empty().Text;
        // As tidec writes an empty file's: nothing nested in it, so on one line
        Assert.AreEqual("{\"tidegraph\": 1, \"nextId\": 1, \"decls\": []}\n", text);
        if (tidec != null) Assert.AreEqual("", Lower(GraphDocument.Parse(text)));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Edits

    // A function F and its body, with nodes made by kind and keys: an int is a wire (0 none), a string a string,
    // a bool a flag, an int[] wires, a string[] strings
    sealed class Body
    {
        public readonly GraphDocument Doc = GraphDocument.Empty();
        public readonly JValue Function;
        public JValue Graph => Function.Get("body");

        public Body(string returnType = "void")
        {
            Function = Doc.NewDecl("function", "F");
            Function.Set("returnType", JValue.Of(returnType));
            Doc.Decls.Items.Add(Function);
            Doc.Reindex();
        }

        public int N(string k, params object[] keys)
        {
            var n = Doc.AddNode(Graph, k, 0, 0);
            var order = GraphSchema.NodeOrder(k);
            for (var i = 0; i < keys.Length; i += 2)
            {
                var key = (string)keys[i];
                var v = keys[i + 1];
                switch (v)
                {
                    case int id: n.Set(key, id == 0 ? JValue.Null() : JValue.Of(id), order); break;
                    case string s: n.Set(key, JValue.Of(s), order); break;
                    case bool b: n.Set(key, JValue.Of(b), order); break;
                    case int[] ids: n.Set(key, JValue.ArrayOf(ids.Select(x => x == 0 ? JValue.Null() : JValue.Of(x))), order); break;
                    case string[] ss: n.Set(key, JValue.Strings(ss), order); break;
                    case JValue j: n.Set(key, j, order); break;
                }
            }
            return n.Wire("id");
        }

        public JValue Node(int id) => GraphDocument.NodeIn(Graph, id);

        // Statements one after another, from the body's start
        public void Run(params int[] statements)
        {
            Graph.Set("entry", JValue.Of(statements[0]));
            for (var i = 0; i + 1 < statements.Length; i++) Node(statements[i]).Set("next", JValue.Of(statements[i + 1]), GraphSchema.NodeOrder(Node(statements[i]).Str("k")));
        }

        public void Wire(int node, string key, int from)
        {
            Assert.IsTrue(GraphDocument.Connect(Graph, node, new WirePath(key), from, out var why), why);
        }

        public string Text()
        {
            Doc.Reindex();
            return Lower(Doc);
        }

        // The body's lines, without F's
        public string Code()
        {
            var lines = Text().Split('\n');
            return string.Join("\n", lines.Skip(1).Take(lines.Length - 2).Select(l => l.Length >= 4 ? l.Substring(4) : l));
        }

        // What `return value;` says
        public string Expr(int value)
        {
            Run(N("return", "value", value));
            return Code();
        }
    }

    [Test]
    public void NodesWiredMakeTheTideTheyStandFor()
    {
        NeedTidec();
        var b = new Body();
        var p = b.Doc.NewParam("int", "a");
        b.Function.Arr("params").Items.Add(p);
        var @if = b.N("if");
        var less = b.N("binary", "op", "<");
        var a = b.N("name", "name", "a");
        var three = b.N("int", "text", "3");
        var add = b.N("assign", "op", "+=");
        var x = b.N("name", "name", "x");
        var one = b.N("int", "text", "1");
        b.Wire(less, "lhs", a);
        b.Wire(less, "rhs", three);
        b.Wire(@if, "cond", less);
        b.Wire(add, "target", x);
        b.Wire(add, "value", one);
        b.Wire(@if, "then", add);
        b.Graph.Set("entry", JValue.Of(@if));
        Assert.AreEqual("void F(int a) {\n    if (a < 3) {\n        x += 1;\n    }\n}", b.Text());
    }

    [Test]
    public void EveryStatementKind()
    {
        NeedTidec();
        Body b;
        string S(Func<Body, int[]> make)
        {
            b = new Body();
            b.Run(make(b));
            return b.Code();
        }
        Assert.AreEqual("int v = 5;", S(g => new[] { g.N("var", "type", "int", "name", "v", "value", g.N("int", "text", "5")) }));
        Assert.AreEqual("mut var v = 5;", S(g => new[] { g.N("var", "mut", true, "name", "v", "value", g.N("int", "text", "5")) }));
        Assert.AreEqual("shared int v;", S(g => new[] { g.N("var", "type", "int", "name", "v", "shared", true) }));
        Assert.AreEqual("x = 1;", S(g => new[] { g.N("assign", "op", "=", "target", g.N("name", "name", "x"), "value", g.N("int", "text", "1")) }));
        Assert.AreEqual("x++;", S(g => new[] { g.N("assign", "op", "++", "target", g.N("name", "name", "x")) }));
        Assert.AreEqual("Print(\"hi\");", S(g => new[] { g.N("eval", "value", g.N("call", "name", "Print", "args", new[] { g.N("string", "text", "hi") })) }));
        Assert.AreEqual("list.Add(1);", S(g => new[] { g.N("eval", "value", g.N("method", "object", g.N("name", "name", "list"), "name", "Add", "args", new[] { g.N("int", "text", "1") })) }));
        Assert.AreEqual("Vertical() {\n    Label();\n}", S(g => new[] { g.N("eval", "value", g.N("call", "name", "Vertical"), "block", g.N("eval", "value", g.N("call", "name", "Label"))) }));
        Assert.AreEqual("Vertical() { }", S(g => new[] { g.N("eval", "value", g.N("call", "name", "Vertical"), "withBlock", true) }));
        Assert.AreEqual("Blend(), Clip() {\n    Draw();\n}", S(g =>
        {
            var draw = g.N("eval", "value", g.N("call", "name", "Draw"));
            var clip = g.N("eval", "value", g.N("call", "name", "Clip"), "stacked", true, "block", draw);
            return new[] { g.N("eval", "value", g.N("call", "name", "Blend"), "block", clip) };
        }));
        Assert.AreEqual("if (c) {\n    x = 1;\n} else {\n    x = 2;\n}", S(g => new[]
        {
            g.N("if", "cond", g.N("name", "name", "c"),
                "then", g.N("assign", "op", "=", "target", g.N("name", "name", "x"), "value", g.N("int", "text", "1")),
                "else", g.N("assign", "op", "=", "target", g.N("name", "name", "x"), "value", g.N("int", "text", "2"))),
        }));
        Assert.AreEqual("while (c) {\n    continue;\n}", S(g => new[] { g.N("while", "cond", g.N("name", "name", "c"), "body", g.N("continue")) }));
        Assert.AreEqual("for (int i = 0; i < 3; i++) {\n    break;\n}", S(g =>
        {
            var i = g.N("var", "type", "int", "name", "i", "value", g.N("int", "text", "0"));
            var less = g.N("binary", "op", "<", "lhs", g.N("local", "ref", i), "rhs", g.N("int", "text", "3"));
            var step = g.N("assign", "op", "++", "target", g.N("local", "ref", i));
            return new[] { g.N("for", "init", i, "cond", less, "step", step, "body", g.N("break")) };
        }));
        Assert.AreEqual("foreach (var item in list) {\n    Use(item);\n}", S(g =>
        {
            var loop = g.N("foreach", "name", "item", "collection", g.N("name", "name", "list"));
            g.Node(loop).Set("body", JValue.Of(g.N("eval", "value", g.N("call", "name", "Use", "args", new[] { g.N("local", "ref", loop) }))));
            return new[] { loop };
        }));
        Assert.AreEqual("indexed foreach (Cell c in cells) {\n}", S(g => new[] { g.N("foreach", "indexed", true, "type", "Cell", "name", "c", "collection", g.N("name", "name", "cells")) }));
        Assert.AreEqual("parallel (var at in g by 8 offset 1) {\n}", S(g => new[] { g.N("parallel", "name", "at", "grid", g.N("name", "name", "g"), "by", g.N("int", "text", "8"), "offset", g.N("int", "text", "1")) }));
        Assert.AreEqual("switch (s) {\ncase 1:\ncase 2:\n    x = 1;\ndefault:\n    break;\n}", S(g =>
        {
            var cases = JValue.NewArray();
            var first = JValue.NewObject();
            first.Set("labels", JValue.ArrayOf(new[] { JValue.Of(g.N("int", "text", "1")), JValue.Of(g.N("int", "text", "2")) }));
            first.Set("body", JValue.Of(g.N("assign", "op", "=", "target", g.N("name", "name", "x"), "value", g.N("int", "text", "1"))));
            cases.Items.Add(first);
            var second = JValue.NewObject();
            second.Set("labels", JValue.ArrayOf(new[] { JValue.Null() }));
            second.Set("body", JValue.Of(g.N("break")));
            cases.Items.Add(second);
            return new[] { g.N("switch", "value", g.N("name", "name", "s"), "cases", cases) };
        }));
        Assert.AreEqual("return;", S(g => new[] { g.N("return") }));
        Assert.AreEqual("fail Oops;", S(g => new[] { g.N("fail", "value", g.N("name", "name", "Oops")) }));
        Assert.AreEqual("{\n    x = 1;\n}", S(g => new[] { g.N("block", "body", g.N("assign", "op", "=", "target", g.N("name", "name", "x"), "value", g.N("int", "text", "1"))) }));
        Assert.AreEqual("_ = F();", S(g => new[] { g.N("discard", "value", g.N("call", "name", "F")) }));
        var inputs = JValue.NewObject();
        Assert.AreEqual("Debug((7));", S(g =>
        {
            inputs.Set("a", JValue.Of(g.N("int", "text", "7")));
            return new[] { g.N("code", "text", "Debug(a);", "inputs", inputs) };
        }));
        // A statement's value read after it: kept in a local of its own
        b = new Body("int");
        var kept = b.N("eval", "value", b.N("call", "name", "Roll"));
        b.Run(kept, b.N("return", "value", kept));
        Assert.AreEqual($"var _graph{kept} = Roll();\nreturn _graph{kept};", b.Code());
        // A comment before a statement
        b = new Body();
        var said = b.N("break", "comment", "Out of here\ntwo lines");
        b.Run(said);
        Assert.AreEqual("// Out of here\n// two lines\nbreak;", b.Code());
    }

    [Test]
    public void EveryValueKind()
    {
        NeedTidec();
        string E(Func<Body, int> make)
        {
            var b = new Body("int");
            var code = b.Expr(make(b));
            StringAssert.StartsWith("return ", code);
            return code.Substring(7, code.Length - 8);
        }
        Assert.AreEqual("12", E(g => g.N("int", "text", "12")));
        Assert.AreEqual("1.5", E(g => g.N("float", "text", "1.5")));
        Assert.AreEqual("'a'", E(g => g.N("char", "text", "'a'")));
        Assert.AreEqual("\"hi\"", E(g => g.N("string", "text", "hi")));
        Assert.AreEqual("true", E(g => g.N("bool", "value", true)));
        Assert.AreEqual("this", E(g => g.N("this")));
        Assert.AreEqual("default", E(g => g.N("default")));
        Assert.AreEqual("null", E(g => g.N("null")));
        Assert.AreEqual("speed", E(g => g.N("name", "name", "speed")));
        Assert.AreEqual("local Fx", E(g => g.N("name", "name", "Fx", "local", true)));
        Assert.AreEqual("t.position", E(g => g.N("member", "object", g.N("name", "name", "t"), "member", "position")));
        Assert.AreEqual(".Red", E(g => g.N("member", "shorthand", true, "member", "Red")));
        Assert.AreEqual("local Hit<int>(1, crit: 2)", E(g => g.N("call", "name", "Hit", "typeArgs", new[] { "int" }, "local", true, "args", new[] { g.N("int", "text", "1"), g.N("int", "text", "2") }, "argNames", new[] { "", "crit" })));
        Assert.AreEqual("t.Get<int>()", E(g => g.N("method", "object", g.N("name", "name", "t"), "name", "Get", "typeArgs", new[] { "int" })));
        Assert.AreEqual("TryGet(out mut var r, out Health h, out x, out _)", E(g => g.N("call", "name", "TryGet", "args", new[]
        {
            g.N("outVar", "mut", true, "name", "r"), g.N("outVar", "type", "Health", "name", "h"), g.N("out", "target", g.N("name", "name", "x")), g.N("out", "target", g.N("name", "name", "_")),
        })));
        foreach (var (op, _) in GraphSchema.BinaryOps)
            Assert.AreEqual($"a {op} b", E(g => g.N("binary", "op", op, "lhs", g.N("name", "name", "a"), "rhs", g.N("name", "name", "b"))));
        Assert.AreEqual("(a + b) * c", E(g => g.N("binary", "op", "*", "lhs", g.N("binary", "op", "+", "lhs", g.N("name", "name", "a"), "rhs", g.N("name", "name", "b")), "rhs", g.N("name", "name", "c"))));
        foreach (var op in GraphSchema.UnaryOps) Assert.AreEqual($"{op}a", E(g => g.N("unary", "op", op, "value", g.N("name", "name", "a"))));
        Assert.AreEqual("++x", E(g => g.N("step", "op", "++", "target", g.N("name", "name", "x"))));
        Assert.AreEqual("x--", E(g => g.N("step", "op", "--", "postfix", true, "target", g.N("name", "name", "x"))));
        Assert.AreEqual("c ? 1 : 2", E(g => g.N("conditional", "cond", g.N("name", "name", "c"), "then", g.N("int", "text", "1"), "else", g.N("int", "text", "2"))));
        Assert.AreEqual("s switch { 1 => 10, _ => 0 }", E(g =>
        {
            var arms = JValue.NewArray();
            var one = JValue.NewObject();
            one.Set("pattern", JValue.Of(g.N("int", "text", "1")));
            one.Set("value", JValue.Of(g.N("int", "text", "10")));
            arms.Items.Add(one);
            var rest = JValue.NewObject();
            rest.Set("pattern", JValue.Null());
            rest.Set("value", JValue.Of(g.N("int", "text", "0")));
            arms.Items.Add(rest);
            return g.N("switchExpr", "value", g.N("name", "name", "s"), "arms", arms);
        }));
        Assert.AreEqual("$\"a {x:F2} b\"", E(g => g.N("interp", "parts", new[] { "a ", " b" }, "formats", new[] { "F2" }, "values", new[] { g.N("name", "name", "x") })));
        Assert.AreEqual("g[1, 2]", E(g => g.N("index", "object", g.N("name", "name", "g"), "index", new[] { g.N("int", "text", "1"), g.N("int", "text", "2") })));
        Assert.AreEqual("[1, 2]", E(g => g.N("list", "items", new[] { g.N("int", "text", "1"), g.N("int", "text", "2") })));
        Assert.AreEqual("Transform { position = p }", E(g =>
        {
            var inits = JValue.NewArray();
            var init = JValue.NewObject();
            init.Set("name", JValue.Of("position"));
            init.Set("value", JValue.Of(g.N("name", "name", "p")));
            inits.Items.Add(init);
            return g.N("literal", "type", "Transform", "inits", inits);
        }));
        Assert.AreEqual("(float p) => p * 2", E(g =>
        {
            var ps = JValue.NewArray();
            var p = JValue.NewObject();
            p.Set("type", JValue.Of("float"));
            p.Set("name", JValue.Of("p"));
            ps.Items.Add(p);
            return g.N("lambda", "params", ps, "body", g.N("binary", "op", "*", "lhs", g.N("name", "name", "p"), "rhs", g.N("int", "text", "2")));
        }));
        Assert.AreEqual("a ?? b", E(g => g.N("coalesce", "lhs", g.N("name", "name", "a"), "rhs", g.N("name", "name", "b"))));
        Assert.AreEqual("v is Hit h", E(g => g.N("is", "value", g.N("name", "name", "v"), "type", "Hit", "binding", "h")));
        Assert.AreEqual("V has float3 normal", E(g => g.N("has", "subject", "V", "type", "float3", "field", "normal")));
        Assert.AreEqual("try F()", E(g => g.N("try", "value", g.N("call", "name", "F"))));
        Assert.AreEqual("await F()", E(g => g.N("await", "value", g.N("call", "name", "F"))));
        Assert.AreEqual("F()!", E(g => g.N("defaulted", "value", g.N("call", "name", "F"))));
        Assert.AreEqual("((1) + (2) + x.a)", E(g =>
        {
            var inputs = JValue.NewObject();
            inputs.Set("a", JValue.Of(g.N("int", "text", "1")));
            inputs.Set("b", JValue.Of(g.N("int", "text", "2")));
            return g.N("text", "text", "a + b + x.a", "inputs", inputs);
        }));
        // A local's read
        var lb = new Body("int");
        var v = lb.N("var", "type", "int", "name", "v", "value", lb.N("int", "text", "1"));
        lb.Run(v, lb.N("return", "value", lb.N("local", "ref", v)));
        Assert.AreEqual("int v = 1;\nreturn v;", lb.Code());
    }

    // Every node kind of the schema is offered by the search, under its category's title and with what it does, and
    // what it makes is the kind it says
    [Test]
    public void TheSearchOffersEveryKind()
    {
        var b = new Body();
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("int", "speed"));
        var v = b.N("var", "type", "int", "name", "v");
        b.Run(v);
        b.Doc.Reindex();
        var context = new GraphSearchContext { Doc = b.Doc, Graph = b.Graph, Slot = new GraphSlot(b.Function.Wire("id"), "body") };
        var entries = TideGraphServices.Searches.SelectMany(s => s.Entries(context)).ToList();
        var kinds = new HashSet<string>();
        foreach (var e in entries)
        {
            var made = e.Make(b.Doc, b.Graph, Vector2.zero);
            if (made == null) continue;
            kinds.Add(made.Str("k"));
            // A call statement is an eval with its call
            if (made.Str("k") == "eval" && made.Wire("value") != 0) kinds.Add(GraphDocument.NodeIn(b.Graph, made.Wire("value")).Str("k"));
        }
        foreach (var spec in GraphSchema.Nodes) Assert.IsTrue(kinds.Contains(spec.K), $"The search doesn't offer '{spec.K}'");
        // Gets of what the code has, as Blueprint's context menu offers them
        Assert.IsTrue(entries.Any(e => e.Reads && e.Title == "Get v" && e.Variable == "v" && e.Group == GraphCatalog.VariablesGroup), "the local");
        Assert.IsTrue(entries.Any(e => e.Reads && e.Title == "Get speed" && e.Type == "int"), "what the code takes");
        Assert.AreEqual(GraphSchema.BinaryOps.Length, entries.Count(e => e.Make != null && e.Keywords.StartsWith("binary")));
        // In the schema's words: a kind's title, its category's, and what it does
        var schema = GraphSchema.Json;
        foreach (var n in schema.Arr("nodes").Items)
        {
            if (n.Str("k") == "local" || (schema.Get("operators").Has(n.Str("k")) && !n.Flag("exec"))) continue;
            // `this` is "self", as Blueprint says it
            var title = n.Str("k") == "this" ? GraphFrame.SelfWord : n.Str("title");
            var entry = entries.FirstOrDefault(e => e.Title == title && e.Detail == n.Str("help"));
            Assert.IsNotNull(entry, n.Str("k") + " is offered by its title, with its help");
            Assert.AreEqual(schema.Arr("categories").Items.Single(c => c.Str("name") == n.Str("category")).Str("title"), entry.Group);
            Assert.AreEqual(n.Flag("exec"), entry.Statement);
        }
        // A value's graph has no statements
        var value = new GraphSearchContext { Doc = b.Doc, Graph = b.Graph, Slot = new GraphSlot(b.Function.Wire("id"), "value") };
        Assert.IsFalse(TideGraphServices.Searches.SelectMany(s => s.Entries(value)).Any(e => e.Statement));
        // Every node the search made has an id of its own
        b.Doc.Reindex();
        var ids = GraphDocument.Nodes(b.Graph).Items.Select(n => n.Wire("id")).ToList();
        Assert.AreEqual(ids.Count, ids.Distinct().Count());
    }

    [Test]
    public void WiresFollowTheFormatsRules()
    {
        var b = new Body();
        var first = b.N("break");
        var second = b.N("continue");
        var third = b.N("return");
        b.Run(first);
        // A statement runs from one place only
        Assert.IsTrue(GraphDocument.Connect(b.Graph, first, new WirePath("next"), second, out _));
        Assert.IsFalse(GraphDocument.Connect(b.Graph, third, new WirePath("next"), second, out var why));
        StringAssert.Contains("one place", why);
        Assert.IsFalse(GraphDocument.Connect(b.Graph, second, new WirePath("next"), first, out _), "the body's start runs from its start");
        // A statement has no value, a value isn't a statement
        var add = b.N("binary", "op", "+");
        Assert.IsFalse(GraphDocument.Connect(b.Graph, add, new WirePath("lhs"), first, out _));
        Assert.IsFalse(GraphDocument.Connect(b.Graph, first, new WirePath("next"), add, out _));
        // An input takes one wire: a new one replaces it
        var x = b.N("name", "name", "x");
        var y = b.N("name", "name", "y");
        Assert.IsTrue(GraphDocument.Connect(b.Graph, add, new WirePath("lhs"), x, out _));
        Assert.IsTrue(GraphDocument.Connect(b.Graph, add, new WirePath("lhs"), y, out _));
        Assert.AreEqual(y, b.Node(add).Wire("lhs"));
        // No value made of itself
        Assert.IsFalse(GraphDocument.Connect(b.Graph, add, new WirePath("rhs"), add, out _));
        var outer = b.N("unary", "op", "-", "value", add);
        Assert.IsFalse(GraphDocument.Connect(b.Graph, add, new WirePath("rhs"), outer, out _));
        // Lists of inputs
        var call = b.N("call", "name", "F", "args", new[] { 0, 0 });
        Assert.IsTrue(GraphDocument.Connect(b.Graph, call, new WirePath("args", 1), x, out _));
        Assert.AreEqual("[null, " + x + "]", GraphJson.Write(b.Node(call).Get("args")));
        GraphDocument.Disconnect(b.Graph, call, new WirePath("args", 1));
        Assert.AreEqual("[null, null]", GraphJson.Write(b.Node(call).Get("args")));
        GraphDocument.Disconnect(b.Graph, add, new WirePath("lhs"));
        Assert.IsFalse(b.Node(add).Has("lhs"), "an unwired key isn't written");
        // What's reached: the statements from the start and what they read
        var reached = GraphDocument.Reached(b.Graph);
        Assert.IsTrue(reached.Contains(first) && reached.Contains(second));
        Assert.IsFalse(reached.Contains(third) || reached.Contains(add));
    }

    [Test]
    public void DeletingAStatementJoinsTheOnesAroundIt()
    {
        var b = new Body();
        var a = b.N("break");
        var c = b.N("continue");
        var d = b.N("return", "value", b.N("int", "text", "1"));
        b.Run(a, c, d);
        b.Doc.DeleteNodes(b.Graph, new[] { c });
        Assert.AreEqual(d, b.Node(a).Wire("next"));
        b.Doc.DeleteNodes(b.Graph, new[] { a });
        Assert.AreEqual(d, b.Graph.Wire("entry"));
        // A value deleted leaves its input unwired
        var value = b.Node(d).Wire("value");
        b.Doc.DeleteNodes(b.Graph, new[] { value });
        Assert.IsFalse(b.Node(d).Has("value"));
        Assert.IsNull(b.Doc.Find(value));
    }

    [Test]
    public void CopiesPasteWithIdsOfTheirOwn()
    {
        var b = new Body();
        var outside = b.N("var", "type", "int", "name", "o");
        var v = b.N("var", "type", "int", "name", "v", "value", b.N("int", "text", "1"));
        var readV = b.N("local", "ref", v);
        var readO = b.N("local", "ref", outside);
        var sum = b.N("binary", "op", "+", "lhs", readV, "rhs", readO);
        var other = b.N("name", "name", "z");
        var assign = b.N("assign", "op", "=", "target", other, "value", sum);
        b.Run(outside, v, assign);
        var copied = new[] { v, readV, readO, sum, assign };
        var clip = GraphDocument.Copy(b.Graph, copied);
        Assert.IsTrue(GraphDocument.IsClip(clip));
        // Into another file's graph
        var into = new Body();
        into.N("break");
        var made = into.Doc.Paste(into.Graph, clip, new Vector2(100, 50));
        Assert.AreEqual(copied.Length, made.Count);
        var ids = into.Doc.Elements.Select(e => e.Id).ToList();
        Assert.AreEqual(ids.Count, ids.Distinct().Count(), "ids are unique in the file");
        Assert.Greater(into.Doc.NextId, ids.Max());
        var nodes = made.Select(id => into.Node(id)).ToList();
        var newV = nodes.First(n => n.Str("k") == "var");
        var newSum = nodes.First(n => n.Str("k") == "binary");
        var newAssign = nodes.First(n => n.Str("k") == "assign");
        var newReadV = into.Node(newSum.Wire("lhs"));
        Assert.AreEqual(newV.Wire("id"), newReadV.Wire("ref"), "a read of a local copied with it follows it");
        Assert.AreEqual(outside, into.Node(newSum.Wire("rhs")).Wire("ref"), "a read of a local not copied keeps its declaration's id");
        Assert.AreEqual(newSum.Wire("id"), newAssign.Wire("value"));
        Assert.IsFalse(newAssign.Has("target"), "a wire to a node not copied is dropped");
        Assert.AreEqual(100 + (b.Node(v).Get("x")?.Number ?? 0), newV.Get("x").Number);
        // Into the same graph
        var again = b.Doc.Paste(b.Graph, clip, Vector2.zero);
        Assert.AreEqual(copied.Length, again.Count);
        Assert.IsEmpty(again.Intersect(copied));
    }

    [Test]
    public void DuplicatesAndLayoutsLowerTheSame()
    {
        NeedTidec();
        var b = new Body();
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("int", "a"));
        var loop = b.N("foreach", "name", "item", "collection", b.N("name", "name", "items"));
        b.Node(loop).Set("body", JValue.Of(b.N("eval", "value", b.N("call", "name", "Use", "args", new[] { b.N("local", "ref", loop), b.N("name", "name", "a") }))));
        b.Run(b.N("var", "type", "int", "name", "n", "value", b.N("int", "text", "2")), loop);
        var before = b.Text();
        // A layout as tidels gives one (tide/graphLayout): it moves the nodes, and nothing else
        var layout = JValue.NewObject();
        var place = 0;
        foreach (var n in GraphDocument.Nodes(b.Graph).Items) layout.Set(n.Wire("id").ToString(), JValue.ArrayOf(new[] { JValue.Of(100 * place), JValue.Of(40 * place++) }));
        Assert.AreEqual(GraphDocument.Nodes(b.Graph).Items.Count, TideGraphLanguage.Place(b.Graph, layout));
        Assert.AreEqual(100.0, GraphDocument.Nodes(b.Graph).Items[1].Get("x").Number);
        Assert.AreEqual(before, b.Text(), "laying out moves nodes, nothing else");
        var copy = b.Doc.Duplicate(b.Function);
        copy.Set("name", JValue.Of("G"));
        b.Doc.Decls.Items.Add(copy);
        b.Doc.Reindex();
        var ids = b.Doc.Elements.Select(e => e.Id).ToList();
        Assert.AreEqual(ids.Count, ids.Distinct().Count());
        var text = b.Text();
        Assert.AreEqual(before + "\n" + before.Replace("void F(", "void G("), text);
    }

    // Declarations and members of every kind, made as the board makes them, lower to Tide
    [Test]
    public void EveryDeclarationAndMemberKind()
    {
        NeedTidec();
        var doc = GraphDocument.Empty();
        foreach (var kind in GraphSchema.DeclKinds) doc.Decls.Items.Add(doc.NewDecl(kind, char.ToUpperInvariant(kind[0]) + kind.Substring(1)));
        var type = doc.Decls.Items.First(d => d.Str("kind") == "input");
        foreach (var kind in GraphSchema.MemberKinds) type.Arr("members").Items.Add(doc.NewMember(kind, "m" + kind));
        doc.Reindex();
        var text = Lower(doc);
        foreach (var line in new[]
        {
            "component Component {", "singleton Singleton {", "struct Struct {", "event Event {", "input Input {", "scene Scene {", "enum Enum {",
            "const int Const = 0;", "asset Texture Asset = \"image.png\";", "using Alias = int;", "settings {", "void Function() {", "system System() {",
            "view View() {", "event(Spawned) Handler() {", "command() Command(PlayerID sender) {", "audio Audio() {", "frag Frag() {", "vert Vert() {", "compute Compute() {",
            "prefab Prefab {", "namespace Namespace {", "// Tide text",
            "int mfield;", "int mproperty {", "get {", "void mmethod() {", "int operator +() {", "tweak float mtweak = 1.0;", "Sample() {", "Sanitize() {", "Predict() {", "prepare() {",
        })
            StringAssert.Contains(line, text);
    }

    // ---------------------------------------------------------------------------------------------------------
    // The importer and the window

    [TearDown]
    public void CloseWindows()
    {
        // A window left by a test that failed: Unity says again, closing it, that there's no graphics device
        if (SystemInfo.graphicsDeviceType == UnityEngine.Rendering.GraphicsDeviceType.Null) LogAssert.ignoreFailingMessages = true;
        foreach (var w in Resources.FindObjectsOfTypeAll<TideGraphWindow>()) w.Close();
    }

    // The warnings and errors logged while a window is open, but for Unity's own, in a run with no graphics
    // device, that a window has none to draw with
    sealed class Logged : IDisposable
    {
        readonly List<string> said = new List<string>();

        public Logged()
        {
            LogAssert.ignoreFailingMessages = true;
            Application.logMessageReceived += Log;
        }

        void Log(string message, string stack, LogType type)
        {
            if (type == LogType.Log) return;
            if (SystemInfo.graphicsDeviceType == UnityEngine.Rendering.GraphicsDeviceType.Null && message.StartsWith("No graphic device is available")) return;
            said.Add($"{type}: {message}\n{stack}");
        }

        public void Dispose()
        {
            Application.logMessageReceived -= Log;
            Assert.IsEmpty(said, "Logged:\n" + string.Join("\n", said));
        }
    }

    // A graph's file for a window to open: in Temp, outside the game, so that a Sample building while it's edited
    // doesn't build it
    static string Write(string name, string text)
    {
        var path = Path.Combine(Scratch, name);
        File.WriteAllText(path, text, new UTF8Encoding(false));
        return path;
    }

    static IEnumerator Checked(TideGraphWindow window)
    {
        for (var clock = System.Diagnostics.Stopwatch.StartNew(); window.CheckPending && clock.Elapsed.TotalSeconds < 60;) yield return null;
        Assert.IsFalse(window.CheckPending, "the check finishes");
    }

    [Test]
    public void AGraphImportsWithTidesIcon()
    {
        // An empty graph, as Assets > Create > Tide > Graph makes one
        const string folder = "Assets/GraphTestFiles";
        if (!AssetDatabase.IsValidFolder(folder)) AssetDatabase.CreateFolder("Assets", "GraphTestFiles");
        try
        {
            var path = TideGraphImporter.Create(folder);
            Assert.AreEqual(folder + "/New Graph.tidegraph", path);
            Assert.IsInstanceOf<TideGraphImporter>(AssetImporter.GetAtPath(path));
            var text = AssetDatabase.LoadMainAssetAtPath(path) as TextAsset;
            Assert.IsNotNull(text);
            Assert.AreEqual(TideGraphImporter.EmptyText, text.text);
            // Tide's icon, not plain text's
            System.IO.File.WriteAllText(folder + "/plain.txt", "text");
            AssetDatabase.ImportAsset(folder + "/plain.txt");
            Assert.IsNotNull(AssetDatabase.GetCachedIcon(path));
            Assert.AreNotEqual(AssetDatabase.GetCachedIcon(folder + "/plain.txt"), AssetDatabase.GetCachedIcon(path));
            // The importer's script loads, as Unity finds it by its file's name
            var script = new SerializedObject(AssetImporter.GetAtPath(path)).FindProperty("m_Script").objectReferenceValue as MonoScript;
            Assert.IsNotNull(script);
            Assert.AreEqual(typeof(TideGraphImporter), script.GetClass());
        }
        finally
        {
            AssetDatabase.DeleteAsset(folder);
        }
    }

    [UnityTest]
    public IEnumerator TheWindowEditsUndoesSavesAndCloses()
    {
        NeedTidec();
        var b = new Body();
        b.Run(b.N("return"));
        var path = Write("Edited.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        Assert.IsNotNull(window.Doc);
        Assert.IsNull(window.ReadError);
        Assert.IsFalse(window.Dirty);
        var board = window.Board;
        var frame = board.Frame(b.Function.Wire("id"));
        Assert.IsNotNull(frame, "the function is a frame on the board");
        Assert.AreEqual(GraphLevel.Near, frame.Level, "on screen, so drawn");
        Assert.AreEqual(1, frame.Views.Count, "its statement");
        Assert.IsNotNull(frame.Entry, "and its entry");
        var original = window.Doc.Text;

        // An edit through the window: recorded, shown, and undone
        var graph = frame.Graph;
        window.Edit("Add break", () =>
        {
            var n = window.Doc.AddNode(graph, "break", 200, 0);
            GraphDocument.NodeIn(graph, graph.Wire("entry")).Set("next", JValue.Of(n.Wire("id")));
        }, frame.Id);
        Assert.IsTrue(window.Dirty);
        Assert.AreEqual(2, board.Frame(frame.Id).Views.Count);
        var edited = window.Doc.Text;
        Undo.PerformUndo();
        Assert.AreEqual(original, window.Doc.Text);
        Assert.AreEqual(1, board.Frame(frame.Id).Views.Count);
        Undo.PerformRedo();
        Assert.AreEqual(edited, window.Doc.Text);
        Assert.AreEqual(2, board.Frame(frame.Id).Views.Count);

        // What tidec says of it
        yield return Checked(window);
        Assert.IsNotNull(window.Checked);
        Assert.IsNull(window.Checked.Failure);
        Assert.IsEmpty(window.Checked.Diagnostics);
        Assert.AreEqual("Checked", window.ChipText);
        StringAssert.Contains("return;\n    break;", window.Checked.Text.Replace("\r\n", "\n"));
        // The Tide isn't on screen until it's asked for
        Assert.IsNull(window.TideView);
        window.ShowTide(true);
        StringAssert.Contains("return;", window.TideView.Text);
        window.ShowTide(false);
        Assert.IsNull(window.TideView);

        window.Save();
        Assert.IsFalse(window.Dirty);
        Assert.AreEqual(edited, File.ReadAllText(path));
        window.Close();
    }

    // An error is on what it's about, and gone with its cause: nothing of a check before the last stays anywhere
    [UnityTest]
    public IEnumerator TidecsErrorsMarkTheirNodesAndGoWithTheirCause()
    {
        NeedTidec();
        var b = new Body();
        var add = b.N("binary", "op", "+", "lhs", b.N("int", "text", "1"));
        b.Run(b.N("return", "value", add));
        var path = Write("Broken.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        window.CheckSoon(0);
        yield return null;
        yield return Checked(window);
        var error = window.Checked.Diagnostics.FirstOrDefault(d => d.Id == add);
        Assert.IsNotNull(error, "tidec names the node: " + string.Join("; ", window.Checked.Diagnostics.Select(d => $"@{d.Id} {d.Message}")));
        StringAssert.Contains("rhs", error.Message);
        var board = window.Board;
        var frame = board.Frame(b.Function.Wire("id"));
        StringAssert.Contains("rhs", frame.Views[add].ProblemText, "said under its node");
        Assert.IsTrue(board.ProblemsShown().Any(t => t.Contains("rhs")));
        StringAssert.Contains("problem", window.ChipText);
        Assert.IsTrue(window.ProblemOptions().Any(o => o.Title.Contains("rhs")), "and in the chip's list");
        window.JumpTo(error);
        Assert.AreEqual(add, window.SelectedElement);
        Assert.IsTrue(board.Nodes.Contains(add));

        // Its cause removed (a value typed on the empty input): the next check has no problem, and none is drawn
        frame.TypeInto(frame.Views[add].Node, new WirePath("rhs"), "2", frame.Views[add]);
        yield return null;
        yield return Checked(window);
        Assert.IsEmpty(window.Checked.Diagnostics, string.Join("; ", window.Checked.Diagnostics.Select(d => d.Message)));
        Assert.IsEmpty(board.ProblemsShown(), "no message of the check before stays");
        Assert.IsNull(board.Frame(frame.Id).Views[add].ProblemText);
        Assert.AreEqual("Checked", window.ChipText);
        Assert.IsTrue(window.ProblemOptions().All(o => o.Off), "the list says nothing's wrong");
        window.Close();
    }

    // Every declaration, member and node of real games' files is on the board, and looking changes nothing
    [Test]
    public void ConvertedGamesShowOnTheBoard()
    {
        NeedTidec();
        using var logged = new Logged();
        int folded = 0, drawn = 0;
        foreach (var tide in Directory.GetFiles(Path.Combine(Repository, "examples", "sumo"), "*.tide").Concat(Directory.GetFiles(Path.Combine(Repository, "examples", "towers"), "*.tide")))
        {
            var path = Path.Combine(Scratch, Path.GetFileNameWithoutExtension(tide) + ".tidegraph");
            Assert.IsNull(TideGraphCommand.Convert(tide, path));
            var window = TideGraphWindow.Open(path);
            Assert.IsNull(window.ReadError);
            var board = window.Board;
            foreach (var e in window.Doc.Elements.ToList())
            {
                var item = board.ItemOf(e.Id);
                if (e.Role == GraphRole.Decl && e.Value.Str("kind") == "namespace") continue;
                if ((e.Role == GraphRole.Node || e.Role == GraphRole.Note) && !e.Slot.IsBody) continue; // A value's graph is on its card's row
                Assert.IsNotNull(item, $"{path}: @{e.Id} ({e.Role}) is on the board");
            }
            // Each frame, brought on screen, draws every node of its code: as a node, with its statement, or on
            // the input that reads it
            foreach (var frame in board.Items.OfType<GraphFrame>().ToList())
            {
                window.Reveal(frame.Id);
                Assert.AreEqual(GraphLevel.Near, frame.Level, $"{path}: {frame.Title} is drawn when it's shown");
                var nodes = frame.Graph?.Arr("nodes")?.Items.Count ?? 0;
                Assert.AreEqual(nodes, frame.Views.Count + frame.Absorbed.Count + frame.Hidden.Count, $"{path}: {frame.Title}");
                foreach (var hidden in frame.Hidden) Assert.IsTrue(frame.Readers.ContainsKey(hidden), $"{path}: what isn't drawn as a node is read by one");
                // What's shown in an input or a title is what tidec's layout gives no room (graph_layout_fold): it
                // puts such a value at its reader's x, and one it draws to the left of it
                foreach (var n in frame.ById.Values)
                {
                    var id = n.Wire("id");
                    if (!frame.Readers.TryGetValue(id, out var readers) || readers.Count != 1 || readers[0].node <= 0 || frame.Absorbed.ContainsKey(id) || !frame.Reached.Contains(id)) continue;
                    var reader = frame.ById[readers[0].node];
                    var shown = frame.Hidden.Contains(id);
                    if (shown) folded++;
                    else drawn++;
                    Assert.AreEqual(shown, n.Get("x").Number == reader.Get("x").Number, $"{path}: node {id} ({n.Str("k")} {n.Str("name") ?? n.Str("member")}) at x {n.Get("x").Number}, read by {reader.Wire("id")} ({reader.Str("k")}) at x {reader.Get("x").Number}, is {(shown ? "" : "not ")}shown in it");
                }
            }
            foreach (var card in board.Items.OfType<GraphCard>().ToList())
            {
                window.Reveal(card.Id);
                Assert.AreEqual(GraphLevel.Near, card.Level);
                Assert.Greater(card.childCount, 0);
            }
            Assert.IsFalse(window.Dirty, "looking changes nothing");
            Assert.AreEqual(File.ReadAllText(path), window.Doc.Text);
            window.Close();
        }
        Assert.Greater(folded, 100, $"{folded} shown in inputs and titles, {drawn} drawn");
        Assert.Greater(drawn, 100, $"{folded} shown in inputs and titles, {drawn} drawn");
    }

    // The biggest converted file: only what's on screen is drawn, an edit builds its own node again and no other,
    // and from far away a frame is its name
    [UnityTest]
    public IEnumerator AThousandNodeFileOpens()
    {
        NeedTidec();
        var path = Path.Combine(Scratch, "Arena.tidegraph");
        Assert.IsNull(TideGraphCommand.Convert(Path.Combine(Repository, "examples", "sumo", "arena.tide"), path));
        using var logged = new Logged();
        var clock = System.Diagnostics.Stopwatch.StartNew();
        var window = TideGraphWindow.Open(path);
        yield return null;
        var opened = clock.Elapsed.TotalSeconds;
        var board = window.Board;
        var nodes = window.Doc.Elements.Count(e => e.Role == GraphRole.Node);
        Assert.Greater(nodes, 1000);
        Assert.Less(opened, 5, "it opens at once");
        Assert.Less(board.NodesDrawn, nodes / 4, "what's off screen isn't drawn");
        var frames = board.Items.OfType<GraphFrame>().ToList();
        Assert.IsTrue(frames.Any(f => f.Level == GraphLevel.None), "a frame off screen is an empty box");
        // The last frame, far down the board: shown, it's drawn, and the first isn't any more
        var last = frames.OrderByDescending(f => f.At.y).First();
        var first = frames.OrderBy(f => f.At.y).First();
        window.Reveal(last.Id);
        Assert.AreEqual(GraphLevel.Near, last.Level);
        Assert.AreEqual(GraphLevel.None, first.Level);
        Assert.Greater(last.Views.Count, 0);
        // An edit of one node builds that node's view again, and keeps the others
        var view = last.Views.Values.First(v => v.Node.Str("k") == "call" || v.Call != null || v.Node.Str("k") == "binary" || v.Node.Str("k") == "var");
        var other = last.Views.Values.First(v => v != view);
        var before = other.childCount > 0 ? other[0] : null;
        var was = view[0];
        last.Edit("Note", () => (view.Call ?? view.Node).Set("comment", JValue.Of("looked at")));
        Assert.AreSame(view, last.Views[view.Id], "the same view");
        Assert.AreNotSame(was, view[0], "built again");
        Assert.AreSame(before, other.childCount > 0 ? other[0] : null, "the others aren't");
        Undo.PerformUndo();
        // From far away: names, no nodes
        board.FitAll();
        Assert.AreEqual(0, board.NodesDrawn);
        Assert.IsTrue(frames.All(f => board.Frame(f.Id).Level != GraphLevel.Near), "zoom " + board.Zoom);
        Assert.IsTrue(frames.Any(f => board.Frame(f.Id).Level == GraphLevel.Far));
        Assert.IsFalse(window.Dirty);
        window.Close();
    }

    // What "+ Add" and a right click on the board list is the schema's: every kind once, under its group, with
    // what it is; the start's big choices are the schema's common kinds
    [Test]
    public void TheAddMenuIsTheSchemas()
    {
        var path = Write("Add.tidegraph", TideGraphImporter.EmptyText);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var options = board.AddOptions(null);
        var schema = GraphSchema.Json;
        var kinds = schema.Arr("declarations").Items;
        options = options.Where(o => o.Data is string).ToList(); // But "Paste", when something's copied
        CollectionAssert.AreEquivalent(kinds.Select(d => d.Str("title")), options.Select(o => o.Title), "every kind, by its title");
        foreach (var d in kinds)
        {
            var option = options.Single(o => (string)o.Data == d.Str("kind"));
            var group = schema.Arr("groups").Items.Single(g => g.Str("name") == d.Str("group"));
            Assert.AreEqual(group.Str("title"), option.Section, d.Str("kind") + " is under its group");
            Assert.AreEqual(group.Str("summary"), option.SectionSummary);
            Assert.AreEqual(d.Str("summary"), option.Detail, d.Str("kind") + " says what it is");
        }
        // In the groups' order: Data, Behaviour, More
        CollectionAssert.AreEqual(schema.Arr("groups").Items.Select(g => g.Str("title")), options.Select(o => o.Section).Distinct());
        CollectionAssert.AreEqual(kinds.Where(d => d.Flag("common")).Select(d => d.Str("kind")), board.StartKinds);
        // An empty board says what can be made, with those as its choices
        foreach (var kind in board.StartKinds) Assert.IsNotNull(board.Q<Button>("start:" + kind), kind);
        Assert.IsNotNull(board.Q<Button>("start:more"));
        // The menu itself, searched: typing narrows it
        var menu = board.OpenAdd(new Vector2(200, 200));
        Assert.AreSame(menu, window.Popup);
        menu.Type("every tick");
        Assert.AreEqual(GraphSchema.DeclTitle("system"), menu.Shown.First().Title);
        menu.Type("");
        // A pick makes it, and the start goes
        Assert.IsTrue(menu.Pick(GraphSchema.DeclTitle("enum")));
        Assert.IsNull(window.Popup);
        Assert.AreEqual("enum", window.Doc.Decls.Items.Single().Str("kind"));
        Assert.IsNull(board.Q<Button>("start:more"));
        window.Close();
    }

    // A card's menu offers the members its kind can have and no other, and one of a kind only until it has one
    [Test]
    public void OnlyValidMembersAreOffered()
    {
        var path = Write("Members.tidegraph", TideGraphImporter.EmptyText);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var schema = GraphSchema.Json;
        foreach (var d in schema.Arr("declarations").Items)
        {
            var kind = d.Str("kind");
            if (GraphSchema.HasBody(kind, false) || kind == "namespace") continue;
            var id = board.AddDeclaration(kind);
            var card = board.Card(id);
            Assert.IsNotNull(card, kind + " is a card");
            var allowed = (d.Arr("memberKinds")?.Items ?? new List<JValue>()).Select(m => m.String).ToList();
            // Its menu adds what its kind can have: its rows (a field, a choice, a setting), each other kind of member
            var adds = card.MenuOptions().Where(o => (o.Data as string) == GraphMenu.Add).Select(o => o.Title).ToList();
            var expected = allowed.Where(m => m != "field").Select(GraphMenu.AddMember).ToList();
            if (card.RowAdd() != null) expected.Insert(0, card.RowAdd().Value.title);
            CollectionAssert.AreEqual(expected, adds, $"a {kind}'s menu adds its kind's members");
            // Its title bar's "+" adds a field (an enum's a choice, the settings' a setting)
            if (kind != "enum" && kind != "settings") Assert.AreEqual(allowed.Contains("field"), card.Q<Button>("add") != null, $"a {kind} has a + that adds a field iff it can have fields");
            Assert.IsFalse(card.MenuOptions().Any(o => o.Checked != null), "no options in a menu: they're in Details");
            // Its options are its kind's modifiers, by their labels, as ticks in Details
            board.SelectItem(card, false);
            window.ShowDetails(true);
            var ticks = window.Details.Query<Toggle>().ToList().Where(t => t.name.StartsWith("tick:")).Select(t => t.name.Substring(5)).ToList();
            CollectionAssert.AreEquivalent((d.Arr("modifiers")?.Items ?? new List<JValue>()).Select(m => m.String), ticks, kind);
            // "Generic over" only where the kind has type parameters
            var keys = d.Arr("keys").Items.Select(k => k.String).ToList();
            Assert.AreEqual(keys.Contains("typeParams"), window.Details.Query<Label>().ToList().Any(l => l.text == GraphSchema.KeyInfo("typeParams").Label), kind);
        }
        // Sample is an input's alone, and once
        var component = board.Card(window.Doc.Decls.Items.First(x => x.Str("kind") == "component").Wire("id"));
        Assert.IsFalse(component.OfferedMembers().Contains("sample"), "a component can't have a Sample");
        Assert.AreEqual(0, component.AddMember("sample"), "and isn't given one");
        var input = board.Card(window.Doc.Decls.Items.First(x => x.Str("kind") == "input").Wire("id"));
        CollectionAssert.Contains(input.OfferedMembers(), "sample");
        var sample = input.AddMember("sample");
        Assert.AreNotEqual(0, sample);
        Assert.IsNotNull(board.Frame(sample), "its code is a frame of its own");
        Assert.AreEqual("Input.Sample", board.Frame(sample).Title);
        input = board.Card(input.Id);
        CollectionAssert.DoesNotContain(input.OfferedMembers(), "sample", "one Sample: not offered again");
        Assert.IsFalse(input.MenuOptions().Any(o => o.Title == GraphMenu.AddMember("sample")));
        Assert.AreEqual(0, input.AddMember("sample"));
        // An operator is a struct's alone
        var schemaStruct = window.Doc.Decls.Items.First(x => x.Str("kind") == "struct").Wire("id");
        CollectionAssert.Contains(board.Card(schemaStruct).OfferedMembers(), "operator");
        Assert.IsFalse(board.Card(window.Doc.Decls.Items.First(x => x.Str("kind") == "event").Wire("id")).OfferedMembers().Contains("method"), "an event has fields alone");
        window.Close();
    }

    // A card's rows are edited where they're drawn: a name typed, a field added by its last row, a value by its
    // type's control, and nothing a type can't be
    [Test]
    public void ACardsFieldsAreEditedInPlace()
    {
        NeedTidec();
        var path = Write("Card.tidegraph", TideGraphImporter.EmptyText);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var id = board.AddDeclaration("component");
        Assert.AreEqual(id, board.Fresh, "its name is ready to be typed over");
        GraphShots.Enter(board.Card(id).Q<TextField>("name"), "Wobble");
        var decl = window.Doc.Get(id);
        Assert.AreEqual("Wobble", decl.Str("name"));
        StringAssert.StartsWith(GraphSchema.Word("card.rows.empty", "what", "x").Split('x')[0], board.Card(id).Q<Label>(className: "tg-rows-empty")?.text, "an empty card says what goes in it");

        // The + in its title adds a field, of the first of the common types
        GraphShots.Click(board.Card(id).Q<Button>("add"));
        var frequency = decl.Arr("members").Items.Single();
        Assert.AreEqual("field", frequency.Str("kind"));
        Assert.AreEqual(GraphSchema.TypeCommon[0], frequency.Str("type"));
        GraphShots.Enter(board.Card(id).Q<TextField>("name" + frequency.Wire("id")), "frequency");
        Assert.AreEqual("frequency", frequency.Str("name"));
        // Its type is picked from a list, never typed: the list, searched, takes the first match
        GraphShots.Click(board.Card(id).Q<GraphTypeChip>("type" + frequency.Wire("id")));
        var picker = window.Popup as GraphTypePicker;
        Assert.IsNotNull(picker, "a click on the type opens the picker");
        CollectionAssert.AreEqual(GraphSchema.TypeCommon, picker.Shown.Take(GraphSchema.TypeCommon.Length).Select(o => o.Title), "the common types first");
        Assert.IsTrue(picker.Shown.Any(o => o.Title == "Wobble" && o.Section == GraphSchema.TypeGroup("file")), "the file's own");
        picker.Type("flo");
        Assert.AreEqual("float", picker.Shown.First().Title);
        Assert.IsTrue(picker.PickCurrent());
        Assert.AreEqual("float", frequency.Str("type"));
        Assert.IsNull(window.Popup);
        // A type made of others: what it holds is picked with the same list
        GraphShots.Click(board.Card(id).Q<GraphTypeChip>("type" + frequency.Wire("id")));
        picker = (GraphTypePicker)window.Popup;
        picker.Type("list");
        Assert.AreEqual("List of…", picker.Shown.First().Title);
        picker.PickCurrent();
        Assert.AreSame(picker, window.Popup, "it asks what the list holds");
        StringAssert.Contains("what it holds", picker.Title);
        Assert.IsTrue(picker.Choose("int"));
        Assert.AreEqual("List<int>", frequency.Str("type"));
        Undo.PerformUndo();
        Assert.AreEqual("float", window.Doc.Get(frequency.Wire("id")).Str("type"));
        decl = window.Doc.Get(id);
        frequency = decl.Arr("members").Items.Single();

        // Enter in the last field's name goes on to a new field, of the same type
        var name = board.Card(id).Q<TextField>("name" + frequency.Wire("id"));
        GraphShots.Key(name, KeyCode.Return);
        Assert.AreEqual(2, decl.Arr("members").Items.Count);
        var amplitude = decl.Arr("members").Items[1];
        Assert.AreEqual("float", amplitude.Str("type"));
        Assert.AreEqual(amplitude.Wire("id"), board.Fresh);
        // ...and Escape in the new one, left as it is, takes it back
        GraphShots.Key(board.Card(id).Q<TextField>("name" + amplitude.Wire("id")), KeyCode.Escape);
        Assert.AreEqual(1, decl.Arr("members").Items.Count);
        var second = board.Card(id).AddField();
        amplitude = window.Doc.Get(second);
        // Two fields can't share a name: said, and left as it was
        GraphShots.Enter(board.Card(id).Q<TextField>("name" + second), "frequency");
        Assert.AreNotEqual("frequency", amplitude.Str("name"));
        StringAssert.Contains("already", window.LastSaid);
        GraphShots.Enter(board.Card(id).Q<TextField>("name" + second), "amp litude");
        Assert.AreEqual("ampLitude", amplitude.Str("name"), "what's typed is made a name");

        // A starting value, by the type's control: a float takes a number and nothing else
        TextField Value(int field) => board.Card(id).Q("row" + field).Q<VisualElement>(className: "tg-row-value").Q<TextField>();
        var text = window.Doc.Text;
        GraphShots.Enter(Value(second), "fast");
        Assert.AreEqual(text, window.Doc.Text, "not a number: nothing changes");
        StringAssert.Contains("number", window.LastSaid);
        GraphShots.Enter(Value(second), "1.5");
        Assert.AreEqual("float", GraphDocument.NodeIn(amplitude.Get("default"), amplitude.Get("default").Wire("root")).Str("k"));
        GraphShots.Enter(Value(second), "");
        Assert.IsNull(amplitude.Get("default"), "nothing typed is no starting value");
        // A bool is a tick box, a vector its numbers, an enum its choices
        var flag = window.Doc.Get(board.Card(id).AddField());
        window.Edit("bool", () => flag.Set("type", JValue.Of("bool")), id);
        var toggle = board.Card(id).Q("row" + flag.Wire("id")).Q<Toggle>();
        Assert.IsNotNull(toggle);
        toggle.value = true;
        Assert.IsTrue(GraphDocument.NodeIn(flag.Get("default"), flag.Get("default").Wire("root")).Flag("value"));
        var where = window.Doc.Get(board.Card(id).AddField());
        window.Edit("float3", () => where.Set("type", JValue.Of("float3")), id);
        var parts = board.Card(id).Q("row" + where.Wire("id")).Query<TextField>().ToList().Where(f => f.name != "name" + where.Wire("id")).ToList();
        Assert.AreEqual(3, parts.Count);
        GraphShots.Enter(parts[1], "2");
        var enumId = board.AddDeclaration("enum");
        window.Edit("Mood", () =>
        {
            var e = window.Doc.Get(enumId);
            e.Set("name", JValue.Of("Mood"));
            e.Arr("members").Items.Add(window.Doc.NewNamed("Calm"));
            e.Arr("members").Items.Add(window.Doc.NewNamed("Wild"));
        });
        var mood = window.Doc.Get(board.Card(id).AddField());
        window.Edit("Mood", () => mood.Set("type", JValue.Of("Mood")), id);
        GraphShots.Click(board.Card(id).Q("row" + mood.Wire("id")).Q<VisualElement>(className: "tg-row-value").Q<Button>());
        var choices = window.Popup as GraphOptionList;
        Assert.IsNotNull(choices);
        CollectionAssert.AreEqual(new[] { "Calm", "Wild" }, choices.Shown.Where(o => o.Section == "Mood").Select(o => o.Title));
        Assert.IsTrue(choices.Pick("Wild"));

        var tide = Lower(window.Doc);
        StringAssert.Contains("component Wobble {\n    float frequency;\n    float ampLitude;\n    bool value = true;\n    float3 value2 = float3(0.0, 2, 0.0);\n    Mood value3 = Mood.Wild;\n}", tide);
        window.Close();
    }

    // A frame's code is added to from its entry: what it takes are rows with pins, a read of one is a wire from
    // its pin (no node), a value typed on an input is that value (no node), and a wire can't leave its frame
    [UnityTest]
    public IEnumerator AFrameIsMadeOnTheBoard()
    {
        NeedTidec();
        var path = Write("Made.tidegraph", TideGraphImporter.EmptyText);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;

        // A function, from the add menu: a frame, its name ready
        var f = board.AddDeclaration("function");
        var frame = board.Frame(f);
        Assert.IsNotNull(frame);
        Assert.AreEqual(f, window.SelectedElement);
        GraphShots.Enter(frame.Q<TextField>("name"), "Greet");
        var decl = window.Doc.Get(f);
        Assert.AreEqual("Greet", decl.Str("name"));
        Assert.AreEqual(GraphSchema.Sentence("function", false), frame.Entry.Q<Label>(className: "tg-node-title").text, "its entry reads as its kind's sentence");
        Assert.AreEqual("← " + GraphSchema.Word("frame.empty"), frame.Q<Label>(className: "tg-frame-hint").text, "an empty frame says what to do");

        // An input, added from the entry: a row with a pin
        var times = frame.AddParam(null, "int", "read");
        frame = board.Frame(f);
        Assert.AreEqual("value", window.Doc.Get(times).Str("name"), "named for its type");
        GraphShots.Enter(frame.Entry.Q<TextField>("name" + times), "times");
        Assert.IsNotNull(frame.Entry.ReadPin("times"));
        Assert.IsFalse(frame.Entry.ReadPin("times").Connected);

        // A call wired from the entry's arrow: one node, the statement with its call
        var start = frame.Entry.Ports.First(p => p.Port.Exec);
        var search = board.OpenSearch(frame, new Vector2(520, 60), start.Port);
        Assert.AreSame(search, window.Popup);
        Assert.IsTrue(search.Entries.All(e => e.Statement), "an arrow takes a step");
        Assert.IsTrue(search.Pick("Call a function"));
        Assert.IsNull(window.Popup, "the search closes");
        var graph = frame.Graph;
        var eval = GraphDocument.NodeIn(graph, graph.Wire("entry"));
        Assert.AreEqual("eval", eval.Str("k"));
        Assert.IsTrue(frame.Absorbed.ContainsKey(eval.Wire("value")), "the call is drawn with its statement");
        Assert.AreEqual(1, frame.Views.Count);
        var call = GraphDocument.NodeIn(graph, eval.Wire("value"));
        GraphShots.Enter(frame.Views[eval.Wire("id")].Q<TextField>("title"), "Print");
        Assert.AreEqual("Print", call.Str("name"));
        // An argument, and the parameter dragged into it: a Get of it beside the input, wired in
        GraphShots.Click(frame.Views[eval.Wire("id")].Q<Button>("add:" + GraphSchema.Spec("call").Lists[0].Label));
        var arg = frame.Views[eval.Wire("id")].Input("args.0");
        Assert.IsNotNull(arg);
        Assert.IsTrue(board.Connect(frame.Entry.ReadPin("times"), arg, out var why), why);
        var read = GraphDocument.NodeIn(graph, call.Arr("args").Items[0].Number > 0 ? (int)call.Arr("args").Items[0].Number : 0);
        Assert.AreEqual("name", read.Str("k"));
        Assert.AreEqual("times", read.Str("name"));
        Assert.IsFalse(frame.Hidden.Contains(read.Wire("id")), "a variable is a Get: a node of its own");
        Assert.AreEqual(2, frame.Views.Count, "the call and the Get");
        var get = frame.Views[read.Wire("id")];
        Assert.IsTrue(get.ClassListContains("tg-get"), "a Get is compact");
        Assert.IsNull(get.Q(className: "tg-node-head"), "with no title bar");
        Assert.AreEqual("times", get.Q<GraphName>("title").Value);
        Assert.Less(read.Get("x").Number + GraphNodeView.EstimateOf(read, null, frame).x, eval.Get("x").Number, "left of what reads it");
        Assert.IsTrue(frame.Entry.ReadPin("times").Connected, "the parameter's pin says it's used");
        Assert.AreSame(get.DataOut, frame.SourcePin(read.Wire("id")), "the input's wire comes from the Get's pin");
        Assert.IsNull(frame.Views[eval.Wire("id")].Q("in:args.0").Q("chip"), "a variable isn't in the input");
        Assert.AreEqual("argument 1", frame.Views[eval.Wire("id")].Q("in:args.0").Q<Label>(className: "tg-port-label").text, "until a check names it");
        // Renaming the parameter renames what reads it
        GraphShots.Enter(frame.Entry.Q<TextField>("name" + times), "count");
        Assert.AreEqual("count", read.Str("name"));

        // An if after it, from the search in the frame, wired by its pins
        search = board.OpenSearch(frame, new Vector2(800, 60), null);
        Assert.IsTrue(search.Pick("If"));
        var @if = GraphDocument.Nodes(graph).Items.Last(n => n.Str("k") == "if");
        Assert.IsTrue(frame.Views[@if.Wire("id")].ClassListContains("tg-node--unreached"), "nothing runs it yet: faded");
        Assert.IsTrue(board.Connect(frame.Views[eval.Wire("id")].Output("next"), frame.Views[@if.Wire("id")].ExecIn, out why), why);
        Assert.AreEqual(@if.Wire("id"), eval.Wire("next"));
        Assert.IsFalse(frame.Views[@if.Wire("id")].ClassListContains("tg-node--unreached"));
        Assert.IsFalse(board.Connect(frame.Entry.Ports.First(p => p.Port.Exec), frame.Views[@if.Wire("id")].ExecIn, out why), "a step runs from one place");
        StringAssert.Contains("one place", why);
        // Its condition typed on its input: true, with no node drawn for it
        frame.TypeInto(@if, new WirePath("cond"), "true", frame.Views[@if.Wire("id")]);
        var cond = GraphDocument.NodeIn(graph, @if.Wire("cond"));
        Assert.AreEqual("bool", cond.Str("k"));
        Assert.IsTrue(frame.Hidden.Contains(cond.Wire("id")));
        Assert.AreEqual(3, frame.Views.Count, "the call, its Get and the if");
        Assert.IsTrue(frame.Views[@if.Wire("id")].Q("in:cond").Q<Toggle>("ticked").value, "a tick is its control");
        // Typing nothing takes it away again, and the input says "pick…"
        frame.TypeInto(@if, new WirePath("cond"), "", frame.Views[@if.Wire("id")]);
        Assert.AreEqual(0, @if.Wire("cond"));
        Assert.IsNull(window.Doc.Find(cond.Wire("id")), "what was typed is gone with it");
        Assert.AreEqual("pick…", frame.Views[@if.Wire("id")].Q("in:cond").Q<Button>("pick").text);
        Assert.AreEqual("bool", frame.Wanted(@if, new WirePath("cond")), "a condition takes true or false");
        // A path typed is a node for each part in the file (count, its digits, their first), drawn as one Get,
        // count.digits.first, before the input, wired; the Get that was there stays, unwired, as Blueprint leaves
        // it. A '-' before a number is a node of its own in the file, as tidec writes it, typed in the input.
        frame.TypeInto(call, new WirePath("args", 0), "count.digits.first", frame.Views[eval.Wire("id")]);
        var leaf = GraphDocument.NodeIn(graph, call.Arr("args").Items[0].Number > 0 ? (int)call.Arr("args").Items[0].Number : 0);
        Assert.AreEqual("member", leaf.Str("k"));
        Assert.AreEqual("first", leaf.Str("member"));
        var digits = GraphDocument.NodeIn(graph, leaf.Wire("object"));
        Assert.AreEqual("digits", digits.Str("member"));
        var counted = GraphDocument.NodeIn(graph, digits.Wire("object"));
        Assert.AreEqual("count", counted.Str("name"));
        Assert.IsNotNull(window.Doc.Find(read.Wire("id")), "the Get that was there stays");
        Assert.IsTrue(frame.Views[read.Wire("id")].ClassListContains("tg-node--unreached"), "read by nothing, it's faded");
        Assert.IsNull(frame.ShownIn(leaf.Wire("id")), "a variable's field is no chip");
        var drawnPath = frame.Views[leaf.Wire("id")];
        Assert.IsTrue(drawnPath.ClassListContains("tg-get"));
        Assert.AreEqual("count.digits.first", drawnPath.Q<Label>(className: "tg-get-name").text, "a path of variables is one Get");
        Assert.IsNull(drawnPath.Q("in:object"), "with no Target pin: it starts at a variable");
        foreach (var part in new[] { counted, digits }) Assert.IsTrue(frame.Hidden.Contains(part.Wire("id")) && frame.Chained.Contains(part.Wire("id")), part.Str("member") ?? part.Str("name"));
        Assert.Less(leaf.Get("x").Number, eval.Get("x").Number, "before the input");
        Assert.AreEqual(4, frame.Views.Count, "the call, the if, the Get that was there and the path's");
        var nodes = GraphDocument.Nodes(graph).Items.Count;
        frame.TypeInto(call, new WirePath("args", 0), "-3", frame.Views[eval.Wire("id")]);
        var minus = GraphDocument.NodeIn(graph, call.Arr("args").Items[0].Number > 0 ? (int)call.Arr("args").Items[0].Number : 0);
        Assert.AreEqual("unary", minus.Str("k"));
        Assert.AreEqual("-", minus.Str("op"));
        Assert.AreEqual("3", GraphDocument.NodeIn(graph, minus.Wire("value")).Str("text"));
        Assert.AreEqual(nodes + 2, GraphDocument.Nodes(graph).Items.Count, "the Gets stay, and two came");
        Assert.AreEqual("-3", frame.Views[eval.Wire("id")].Q("in:args.0").Q<TextField>("typed").value);
        // The Gets read by nothing, deleted
        board.SelectNode(frame, read.Wire("id"), false);
        board.SelectNode(frame, leaf.Wire("id"), true);
        board.DeleteSelection();
        frame = board.Frame(f);
        Assert.AreEqual(nodes - 2, GraphDocument.Nodes(graph).Items.Count);
        Assert.AreEqual(2, frame.Views.Count);
        // A value two inputs read is a node, wired to both: it has to be seen to be one
        frame.TypeInto(@if, new WirePath("cond"), "false", frame.Views[@if.Wire("id")]);
        var shared = @if.Wire("cond");
        Assert.IsTrue(frame.Hidden.Contains(shared));
        window.Edit("Read twice", () => call.Arr("args").Items.Add(JValue.Of(shared)), f);
        frame = board.Frame(f);
        Assert.IsFalse(frame.Hidden.Contains(shared), "read by two inputs, it's a node");
        Assert.IsTrue(frame.Views.ContainsKey(shared));
        Assert.IsTrue(frame.Views[@if.Wire("id")].Input("cond").Connected);
        Assert.AreSame(frame.Views[shared].DataOut, frame.SourcePin(shared));
        // ...and every node is one, for a picture of the file as it is
        GraphFrame.DrawEveryNode = true;
        try
        {
            frame.Classify();
            Assert.IsEmpty(frame.Hidden);
        }
        finally
        {
            GraphFrame.DrawEveryNode = false;
            frame.Classify();
        }
        window.Edit("Read once", () => call.Arr("args").Items.RemoveAt(1), f);
        frame = board.Frame(f);
        Assert.IsTrue(frame.Hidden.Contains(shared), "read by one again, it's in the input again");
        // The parameter's name typed puts a Get of it back
        frame.TypeInto(call, new WirePath("args", 0), "count", frame.Views[eval.Wire("id")]);
        var again = call.Arr("args").Items[0].Number > 0 ? (int)call.Arr("args").Items[0].Number : 0;
        Assert.AreEqual("count", GraphDocument.NodeIn(graph, again).Str("name"));
        Assert.IsTrue(board.Frame(f).Views.ContainsKey(again));

        // A wire can't leave its frame, and the board says why
        var g = board.AddDeclaration("function");
        var other = board.Frame(g);
        var text = window.Doc.Text;
        Assert.IsFalse(board.Connect(frame.Entry.ReadPin("count"), other.Entry.Ports.First(p => p.Port.Exec), out why));
        StringAssert.Contains("stays inside its frame", why);
        var into = board.OpenSearch(other, new Vector2(520, 60), other.Entry.Ports.First(p => p.Port.Exec).Port);
        into.Pick("Return");
        other = board.Frame(g);
        var ret = other.Views.Values.Single();
        text = window.Doc.Text;
        Assert.IsFalse(board.Connect(frame.Entry.ReadPin("count"), ret.ExecIn, out why));
        StringAssert.Contains("stays inside its frame", why);
        StringAssert.Contains("Greet", why);
        Assert.AreEqual(text, window.Doc.Text, "nothing changes");
        board.Delete(g);
        Assert.IsNull(board.Frame(g));

        // Copied, pasted, deleted and undone
        frame = board.Frame(f);
        graph = frame.Graph;
        board.SelectNode(frame, @if.Wire("id"), false);
        board.CopySelection();
        var count = GraphDocument.Nodes(graph).Items.Count;
        board.Paste(new Vector2(700, 500));
        graph = board.Frame(f).Graph;
        Assert.AreEqual(count + 2, GraphDocument.Nodes(graph).Items.Count, "the if, and the value typed on it");
        board.DeleteSelection();
        Assert.AreEqual(count, GraphDocument.Nodes(board.Frame(f).Graph).Items.Count);
        Undo.PerformUndo();
        Assert.AreEqual(count + 2, GraphDocument.Nodes(board.Frame(f).Graph).Items.Count);
        board.SelectItem(board.Frame(f), false);
        board.SelectAll();
        board.DuplicateSelection();
        Assert.AreEqual(2 * (count + 2), GraphDocument.Nodes(board.Frame(f).Graph).Items.Count);
        Undo.PerformUndo();
        Undo.PerformUndo();
        Assert.AreEqual(count, GraphDocument.Nodes(board.Frame(f).Graph).Items.Count);

        // A note, and the layout
        frame = board.Frame(f);
        board.AddNote(frame, new Vector2(400, 300));
        Assert.AreEqual(1, board.Frame(f).Notes.Count);
        board.Tidy(board.Frame(f));
        for (var clock = System.Diagnostics.Stopwatch.StartNew(); board.LayoutPending && clock.Elapsed.TotalSeconds < 60;) yield return null;
        Assert.IsFalse(board.LayoutPending, "tidels lays it out");

        // What it lowers to
        window.CheckSoon(0);
        yield return null;
        yield return Checked(window);
        Assert.IsNull(window.Checked.Failure);
        Assert.IsEmpty(window.Checked.Diagnostics, string.Join("; ", window.Checked.Diagnostics.Select(d => d.Message)));
        Assert.AreEqual("void Greet(int count) {\n    Print(count);\n    if (false) {\n    }\n}", window.Checked.Text.Replace("\r\n", "\n").Trim('\n'));

        // Duplicated, moved to a place of its own, and deleted
        var copy = board.Duplicate(f);
        Assert.AreEqual(2, window.Doc.Decls.Items.Count);
        Assert.AreEqual("Greet2", window.Doc.Get(copy).Str("name"));
        Assert.AreNotEqual(board.Frame(f).At, board.Frame(copy).At, "beside the one it's a copy of");
        Assert.IsTrue(GraphDocument.HasPlace(window.Doc.Get(copy)), "where it is is the file's");
        board.Delete(copy);
        Assert.AreEqual(1, window.Doc.Decls.Items.Count);

        window.Save();
        Assert.AreEqual(window.Doc.Text, File.ReadAllText(path));
        // What's written is in tidec's key order: x and y after id
        var keys = window.Doc.Get(f).Keys;
        CollectionAssert.AreEqual(new[] { "kind", "id", "x", "y", "name" }, keys.Take(5));
        window.Close();
    }

    // The mouse and the keys, as the system sends them: no click does nothing. Needs the window laid out, which a
    // run with no graphics device (-nographics) doesn't do: there this is left out, and says so.
    [UnityTest]
    public IEnumerator TheMouseAndTheKeysWorkTheBoard()
    {
        NeedTidec();
        var b = new Body();
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("int", "count"));
        var ret = b.N("return");
        var print = b.N("eval", "value", b.N("call", "name", "Print", "args", new[] { 0 }));
        b.Node(ret).Set("x", JValue.Of(420));
        b.Node(print).Set("x", JValue.Of(60));
        b.Node(print).Set("y", JValue.Of(160));
        var other = b.Doc.NewDecl("function", "Other");
        b.Doc.Decls.Items.Add(other);
        var ball = b.Doc.NewDecl("component", "Ball");
        var hits = b.Doc.NewMember("field", "hits");
        ball.Arr("members").Items.Add(hits);
        b.Doc.Decls.Items.Add(ball);
        b.Doc.Reindex();
        var path = Write("Mouse.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        GraphShots.Size(window);
        yield return GraphShots.Settle(6);
        var board = window.Board;
        // The board alone, the panels as they're left
        window.ShowPanels(false);
        yield return GraphShots.Settle(4);
        if (float.IsNaN(board.layout.width) || board.layout.width <= 0)
        {
            window.Close();
            Assert.Ignore("The window isn't laid out without a graphics device (-nographics): the mouse has nothing to land on. Run it with one, on a desktop of its own.");
        }
        var f = b.Function.Wire("id");
        var frame = board.Frame(f);
        var text = window.Doc.Text;

        // A right click on the empty board: what to add, there
        var empty = new Vector2(board.worldBound.xMax - 60, board.worldBound.yMax - 80);
        GraphShots.Click(window, empty, 1);
        var add = window.Popup as GraphOptionList;
        Assert.IsNotNull(add, "a right click on the board opens what to add");
        Assert.AreEqual("What do you want to make?", add.Title);
        // Typing narrows it, and Enter takes the first match; Escape closes it without a pick
        yield return GraphShots.Settle(2);
        GraphShots.Keys(window, "enu");
        yield return GraphShots.Settle(2);
        Assert.AreEqual(GraphSchema.DeclTitle("enum"), add.Shown[0].Title, "what's typed narrows the list");
        GraphShots.Press(window, KeyCode.Escape);
        Assert.IsNull(window.Popup, "Escape closes it");
        Assert.AreEqual(text, window.Doc.Text);
        // Space there does the same
        GraphShots.Mouse(window, EventType.MouseMove, empty);
        GraphShots.Press(window, KeyCode.Space);
        Assert.IsNotNull(window.Popup as GraphOptionList, "Space on the board opens what to add");
        Assert.IsFalse(window.Popup is GraphSearchPopup);
        // A click outside it closes it
        GraphShots.Click(window, empty + new Vector2(-400, -200));
        Assert.IsNull(window.Popup, "a click outside closes it");

        // A click on a node selects it, and a drag moves it: where it is is the file's, and Undo's
        var returns = frame.Views[ret];
        // (where it's seen)
        window.Reveal(ret);
        yield return GraphShots.Settle(4);
        var was = GraphDocument.PlaceOf(returns.Node);
        var head = new Vector2(returns.worldBound.x + 60, returns.worldBound.y + 10);
        GraphShots.Click(window, head);
        Assert.IsTrue(board.Nodes.Contains(ret), "a click selects the node");
        Assert.AreSame(frame, board.Active);
        GraphShots.Drag(window, head, head + new Vector2(80, 40));
        Assert.AreEqual(was + new Vector2(80, 40), GraphDocument.PlaceOf(window.Doc.Get(ret)), "a drag moves it");
        Undo.PerformUndo();
        Assert.AreEqual(was, GraphDocument.PlaceOf(window.Doc.Get(ret)));
        yield return GraphShots.Settle(3);
        frame = board.Frame(f);

        // A wire dragged from the entry's arrow to a step's arrow
        var start = frame.Entry.Ports.First(p => p.Port.Exec);
        GraphShots.Drag(window, GraphShots.Middle(start), GraphShots.Middle(frame.Views[print].ExecIn));
        Assert.AreEqual(print, frame.Graph.Wire("entry"), "a drag from pin to pin wires them");
        yield return GraphShots.Settle(3);
        // ...and from a parameter's pin to an input: a Get of it beside the input, wired
        frame = board.Frame(f);
        GraphShots.Drag(window, GraphShots.Middle(frame.Entry.ReadPin("count")), GraphShots.Middle(frame.Views[print].Input("args.0")));
        var call = GraphDocument.NodeIn(frame.Graph, window.Doc.Get(print).Wire("value"));
        var read = GraphDocument.NodeIn(frame.Graph, JValue.AsId(call.Arr("args").Items[0]));
        Assert.IsNotNull(read, "a drag from a parameter's pin to an input reads it");
        Assert.AreEqual("count", read.Str("name"));
        Assert.IsTrue(frame.Views.ContainsKey(read.Wire("id")), "a Get");
        yield return GraphShots.Settle(3);
        // Alt and a click on the input empties it: the wire goes, the Get stays
        frame = board.Frame(f);
        var input = GraphShots.Middle(frame.Views[print].Input("args.0"));
        GraphShots.Mouse(window, EventType.MouseDown, input, 0, EventModifiers.Alt);
        GraphShots.Mouse(window, EventType.MouseUp, input, 0, EventModifiers.Alt);
        Assert.AreEqual(0, JValue.AsId(GraphDocument.NodeIn(frame.Graph, call.Wire("id")).Arr("args").Items[0]), "Alt+click empties the input");
        Assert.IsNotNull(window.Doc.Find(read.Wire("id")), "and the Get stays");
        // ...and the Get, deleted
        board.SelectNode(board.Frame(f), read.Wire("id"), false);
        board.DeleteSelection();
        yield return GraphShots.Settle(3);

        // A wire dropped on nothing in its frame asks what to add for it
        frame = board.Frame(f);
        var next = frame.Views[print].Output("next");
        var inside = new Vector2(frame.worldBound.xMax - 30, frame.worldBound.yMax - 12);
        GraphShots.Drag(window, GraphShots.Middle(next), inside);
        var search = window.Popup as GraphSearchPopup;
        Assert.IsNotNull(search, "a wire dropped in its frame opens the search for it");
        Assert.AreEqual("What happens next?", search.Title);
        Assert.IsTrue(search.Entries.All(e => e.Statement));
        GraphShots.Press(window, KeyCode.Escape);
        Assert.IsNull(window.Popup);
        // ...one dropped right of or under its frame, on nothing, too: the frame grows to what's added there
        var besideIt = new Vector2(frame.worldBound.xMax + 40, frame.worldBound.center.y);
        if (besideIt.x < board.worldBound.xMax - 20)
        {
            GraphShots.Drag(window, GraphShots.Middle(next), besideIt);
            Assert.IsInstanceOf<GraphSearchPopup>(window.Popup, "a wire dropped beside its frame opens the search for it");
            GraphShots.Press(window, KeyCode.Escape);
            Assert.IsNull(window.Popup);
        }
        // ...and one dropped left of its frame, or on another frame's pin, is told why not
        text = window.Doc.Text;
        var left = new Vector2(frame.worldBound.xMin - 20, frame.worldBound.center.y);
        if (left.x > board.worldBound.xMin + 20)
        {
            GraphShots.Drag(window, GraphShots.Middle(next), left);
            Assert.IsNull(window.Popup);
            StringAssert.Contains("stays inside its frame", window.LastSaid);
        }
        window.Reveal(other.Wire("id"));
        yield return GraphShots.Settle(4);
        frame = board.Frame(f);
        var across = board.Frame(other.Wire("id"));
        if (frame.Level == GraphLevel.Near && frame.Views[print].Output("next").worldBound.yMin > board.worldBound.yMin)
        {
            GraphShots.Drag(window, GraphShots.Middle(frame.Views[print].Output("next")), GraphShots.Middle(across.Entry.Ports.First(p => p.Port.Exec)));
            StringAssert.Contains("Other", window.LastSaid, "it says whose pin that is");
        }
        Assert.AreEqual(text, window.Doc.Text, "and nothing is wired");
        window.Reveal(f);
        yield return GraphShots.Settle(4);

        // A right click in a frame, and Space with the pointer in it: the search for that frame
        frame = board.Frame(f);
        inside = new Vector2(frame.worldBound.xMax - 30, frame.worldBound.yMax - 12);
        GraphShots.Click(window, inside, 1);
        search = window.Popup as GraphSearchPopup;
        Assert.IsNotNull(search, "a right click in a frame opens its search");
        Assert.AreEqual("Add to F", search.Title);
        // What's typed and Enter: the node, where the click was
        yield return GraphShots.Settle(2);
        GraphShots.Keys(window, "brea");
        yield return GraphShots.Settle(2);
        Assert.AreEqual("Break", search.Entries[0].Title);
        GraphShots.Press(window, KeyCode.Return);
        Assert.IsNull(window.Popup);
        var made = GraphDocument.Nodes(board.Frame(f).Graph).Items.Last();
        Assert.AreEqual("break", made.Str("k"), "Enter takes the first match");
        Assert.IsTrue(board.Nodes.Contains(made.Wire("id")), "and it's selected");
        yield return GraphShots.Settle(3);
        // Delete takes what's selected away
        GraphShots.Press(window, KeyCode.Delete);
        Assert.IsNull(window.Doc.Find(made.Wire("id")), "Delete deletes the selected node");
        GraphShots.Mouse(window, EventType.MouseMove, inside);
        GraphShots.Press(window, KeyCode.Space);
        Assert.IsNotNull(window.Popup as GraphSearchPopup, "Space in a frame opens its search");
        GraphShots.Press(window, KeyCode.Escape);

        // A frame is moved by its title, with all that's in it
        yield return GraphShots.Settle(2);
        frame = board.Frame(f);
        var title = new Vector2(frame.worldBound.x + 300, frame.worldBound.y + 14);
        var place = frame.At;
        GraphShots.Drag(window, title, title + new Vector2(30, 50));
        Assert.AreEqual(place + new Vector2(30, 50), GraphDocument.PlaceOf(window.Doc.Get(f)), "a drag of its title moves the frame");
        Assert.AreEqual(place + new Vector2(30, 50), board.Frame(f).At);
        Undo.PerformUndo();
        yield return GraphShots.Settle(3);

        // A box dragged in a frame selects its nodes; on the board, cards and frames
        frame = board.Frame(f);
        var corner = new Vector2(frame.worldBound.xMax - 6, frame.worldBound.yMax - 6);
        GraphShots.Drag(window, corner, new Vector2(frame.worldBound.x + 260, frame.worldBound.y + 40));
        CollectionAssert.IsSubsetOf(new[] { ret, print }, board.Nodes.ToList(), "a box in a frame selects its nodes");
        GraphShots.Press(window, KeyCode.Escape);
        Assert.IsEmpty(board.Nodes);

        // The wheel zooms about the pointer, and F shows everything
        var zoom = board.Zoom;
        var panned = board.Pan;
        window.SendEvent(new Event { type = EventType.ScrollWheel, mousePosition = inside, delta = new Vector2(0, 3) });
        Assert.AreEqual(zoom, board.Zoom, "the wheel looks around");
        Assert.Less(board.Pan.y, panned.y, "down");
        window.SendEvent(new Event { type = EventType.ScrollWheel, mousePosition = inside, delta = new Vector2(0, 3), modifiers = EventModifiers.Control });
        Assert.Less(board.Zoom, zoom, "Ctrl and the wheel zooms out");
        GraphShots.Click(window, empty);
        GraphShots.Press(window, KeyCode.F);
        yield return GraphShots.Settle(2);

        // A click on a type opens the picker by it, and what's typed with Enter picks
        var result = board.Frame(f).Entry.Q<GraphTypeChip>("result");
        if (result.worldBound.yMin > board.worldBound.yMin && result.worldBound.yMax < board.worldBound.yMax)
        {
            GraphShots.Click(window, GraphShots.Middle(result));
            var picker = window.Popup as GraphTypePicker;
            Assert.IsNotNull(picker, "a click on a type opens the picker");
            yield return GraphShots.Settle(2);
            GraphShots.Keys(window, "boo");
            yield return GraphShots.Settle(2);
            Assert.AreEqual("bool", picker.Shown[0].Title);
            GraphShots.Press(window, KeyCode.Return);
            Assert.AreEqual("bool", window.Doc.Get(f).Str("returnType"), "Enter takes the first match");
        }

        // A wire being dragged lights where it can go, and dims the rest
        window.Reveal(f);
        yield return GraphShots.Settle(4);
        frame = board.Frame(f);
        var countPin = GraphShots.Middle(frame.Entry.ReadPin("count"));
        GraphShots.Mouse(window, EventType.MouseMove, countPin);
        GraphShots.Mouse(window, EventType.MouseDown, countPin);
        GraphShots.Mouse(window, EventType.MouseDrag, countPin + new Vector2(30, 10));
        Assert.IsTrue(frame.Views[print].Input("args.0").ClassListContains("tg-port--can"), "an input it can fill is lit");
        Assert.IsTrue(frame.Views[print].ExecIn.ClassListContains("tg-port--cannot"), "a step's arrow is dimmed");
        GraphShots.Mouse(window, EventType.MouseUp, countPin + new Vector2(30, 10));
        Assert.IsFalse(frame.Views[print].Input("args.0").ClassListContains("tg-port--can"), "and back as it was once it's dropped");
        if (window.Popup != null) GraphShots.Press(window, KeyCode.Escape);
        yield return GraphShots.Settle(2);

        // A card is dragged by its name, and renamed by a double click on it
        var cardId = ball.Wire("id");
        window.Reveal(cardId);
        yield return GraphShots.Settle(4);
        GraphShots.Click(window, empty);
        var nameText = board.Card(cardId).Q<GraphName>("name").Q<Label>();
        var cardWas = board.Card(cardId).At;
        var zoomNow = board.Zoom;
        GraphShots.Drag(window, GraphShots.Middle(nameText), GraphShots.Middle(nameText) + new Vector2(60, 30));
        var moved = GraphDocument.PlaceOf(window.Doc.Get(cardId)) - cardWas;
        Assert.Less((moved - new Vector2(60, 30) / zoomNow).magnitude, 1.5f, "a drag on its name moves the card: " + moved);
        yield return GraphShots.Settle(3);
        nameText = board.Card(cardId).Q<GraphName>("name").Q<Label>();
        GraphShots.DoubleClick(window, GraphShots.Middle(nameText));
        Assert.IsTrue(board.Card(cardId).Q<GraphName>("name").Editing, "a double click on its name opens it");
        GraphShots.Press(window, KeyCode.Escape);
        yield return GraphShots.Settle(2);
        // A drag on the space beside a row moves the card too; a click there selects the row
        var row = board.Card(cardId).Q("row" + hits.Wire("id"));
        var fieldName = row.Q<GraphName>("name" + hits.Wire("id")).Q<Label>();
        var beside = new Vector2(fieldName.worldBound.xMax + 4, row.worldBound.center.y);
        GraphShots.Click(window, beside);
        Assert.AreEqual(hits.Wire("id"), board.Row, "a click on a row selects it");
        cardWas = GraphDocument.PlaceOf(window.Doc.Get(cardId));
        GraphShots.Drag(window, beside, beside + new Vector2(0, 40));
        Assert.Greater(GraphDocument.PlaceOf(window.Doc.Get(cardId)).y, cardWas.y + 10, "a drag on a row's space moves its card");
        yield return GraphShots.Settle(3);
        // A right click on it: its menu, the one every card has
        var cardHead = board.Card(cardId).Q(className: "tg-card-head");
        GraphShots.Click(window, new Vector2(cardHead.worldBound.x + cardHead.worldBound.width * 0.6f, cardHead.worldBound.center.y), 1);
        var cardMenu = window.Popup as GraphOptionList;
        Assert.IsNotNull(cardMenu, "a right click on a card opens its menu");
        Assert.AreEqual(GraphMenu.AddA(GraphSchema.MemberTitle("field")), cardMenu.Shown[0].Title);
        GraphShots.Press(window, KeyCode.Escape);
        // A box dragged on the empty board selects the cards and frames in it
        GraphShots.Click(window, empty);
        var box = board.Card(cardId).worldBound;
        GraphShots.Drag(window, new Vector2(box.xMin - 20, box.yMin - 20), new Vector2(box.xMax + 10, box.yMax + 10));
        Assert.IsTrue(board.Chosen.Contains(cardId), "a box selects what's in it");
        window.ShowPanels(true);
        window.Close();
    }

    // ---------------------------------------------------------------------------------------------------------
    // Round three: like Blueprint (notes/visual-scripting.md, "Round three")

    // The owner's file: a component with a float, and a system over it and Transform with a Set in it, and a local
    // that can be changed
    static GraphDocument ScaleFile(out int component, out int field, out int system, out int param, out int set, out int local)
    {
        var doc = GraphDocument.Empty();
        var c = doc.NewDecl("component", "TestFromGraph");
        c.Set("x", JValue.Of(0), GraphSchema.DeclOrder("component"));
        c.Set("y", JValue.Of(0), GraphSchema.DeclOrder("component"));
        var f = doc.NewMember("field", "frequency");
        f.Set("type", JValue.Of("float"), GraphSchema.MemberOrder("field"));
        c.Arr("members").Items.Add(f);
        doc.Decls.Items.Add(c);
        var s = doc.NewDecl("system", "ScaleTest");
        s.Set("x", JValue.Of(380), GraphSchema.DeclOrder("system"));
        s.Set("y", JValue.Of(0), GraphSchema.DeclOrder("system"));
        s.Arr("params").Items.Add(doc.NewParam("TestFromGraph", "testFromGraph"));
        var mut = doc.NewParam("Transform", "transform");
        mut.Set("mode", JValue.Of("mut"));
        s.Arr("params").Items.Add(mut);
        doc.Decls.Items.Add(s);
        doc.Reindex();
        var body = s.Get("body");
        var v = doc.AddNode(body, "var", 0, 0);
        var vo = GraphSchema.NodeOrder("var");
        v.SetFlag("mut", true, vo);
        v.Set("type", JValue.Of("float"), vo);
        v.Set("name", JValue.Of("scale"), vo);
        var a = doc.AddNode(body, "assign", 300, 0);
        var ao = GraphSchema.NodeOrder("assign");
        a.Set("op", JValue.Of("="), ao);
        a.Set("target", JValue.Null(), ao);
        a.Set("value", JValue.Null(), ao);
        v.Set("next", JValue.Of(a.Wire("id")), vo);
        body.Set("entry", JValue.Of(v.Wire("id")), GraphSchema.BodyOrder);
        doc.Reindex();
        component = c.Wire("id");
        field = f.Wire("id");
        system = s.Wire("id");
        param = mut.Wire("id");
        set = a.Wire("id");
        local = v.Wire("id");
        return doc;
    }

    static List<string> Ticks(VisualElement details) => details.Query<Toggle>().ToList().Where(t => t.name.StartsWith("tick:")).Select(t => t.name.Substring(5)).ToList();

    // A card, a frame and a node are moved by dragging them: where each is is the file's, and Undo's
    [Test]
    public void MovingACardOrANodeIsAnEditThatUndoes()
    {
        var doc = ScaleFile(out var component, out _, out var system, out _, out var set, out _);
        var path = Write("Move.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var was = GraphDocument.PlaceOf(window.Doc.Get(component));
        board.MoveItemsBy(new GraphItem[] { board.Card(component) }, new Vector2(120, 60));
        Assert.AreEqual(was + new Vector2(120, 60), GraphDocument.PlaceOf(window.Doc.Get(component)), "where it's dropped is written");
        Assert.AreEqual(was + new Vector2(120, 60), board.Card(component).At);
        Undo.PerformUndo();
        Assert.AreEqual(was, GraphDocument.PlaceOf(window.Doc.Get(component)), "and undone");
        // What's selected moves together
        var frameWas = GraphDocument.PlaceOf(window.Doc.Get(system));
        board.MoveItemsBy(new GraphItem[] { board.Card(component), board.Frame(system) }, new Vector2(0, 200));
        Assert.AreEqual(was + new Vector2(0, 200), GraphDocument.PlaceOf(window.Doc.Get(component)));
        Assert.AreEqual(frameWas + new Vector2(0, 200), GraphDocument.PlaceOf(window.Doc.Get(system)));
        Undo.PerformUndo();
        Assert.AreEqual(frameWas, GraphDocument.PlaceOf(window.Doc.Get(system)));
        // A node, in its frame
        var frame = board.Frame(system);
        Assert.AreEqual(GraphLevel.Near, frame.Level);
        var nodeWas = GraphDocument.PlaceOf(GraphDocument.NodeIn(frame.Graph, set));
        board.MoveNodesBy(frame, new[] { set }, new Vector2(30, 40));
        frame = board.Frame(system);
        Assert.AreEqual(nodeWas + new Vector2(30, 40), GraphDocument.PlaceOf(GraphDocument.NodeIn(frame.Graph, set)));
        Undo.PerformUndo();
        frame = board.Frame(system);
        Assert.AreEqual(nodeWas, GraphDocument.PlaceOf(GraphDocument.NodeIn(frame.Graph, set)));
        // A click on a name doesn't take it: a name is its text, which drags what it names
        var name = board.Card(component).Q<GraphName>("name");
        Assert.IsFalse(GraphLook.TakesClicks(name.Q<Label>(), board.Card(component)), "a name's text drags its card");
        Assert.IsFalse(name.Editing);
        window.Close();
    }

    // tidec's graph of: system Spin(mut Wobble wobble) { wobble.phase = 1.5 + wobble.frequency; wobble.frequency =
    // wobble.phase; } (the web editor's tests have it too). Its frame is 5; the first Set 13, its target the path
    // 7.8 (wobble.phase), its value the node 12 (1.5 + wobble.frequency: the literal 9, the path 10.11); the
    // second Set 18.
    static string SpinFile => File.ReadAllText(Path.Combine(Repository, "tools", "tide-graph", "test", "spin.tidegraph"));

    static void Near(Vector2 expected, Vector2 actual, string what) =>
        Assert.IsTrue((expected - actual).magnitude < 0.6f, $"{what}: {actual} is {expected}");

    // A node goes wherever it's dragged: left of and above where its frame's nodes start, the frame grows that way,
    // its own place on the board moving by as much so nothing else moves on screen, and its entry stays at its
    // corner. The move is one edit, the frame's place with the node's, undone as one.
    [Test]
    public void ANodeGoesWhereverItsDragged()
    {
        var path = Write("Anywhere.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var frame = board.Frame(5);
        Assert.AreEqual(GraphLevel.Near, frame.Level);
        var text = window.Doc.Text;
        Vector2 OnBoard(int id) => board.Frame(5).At + board.Frame(5).Views[id].Shown;
        var frameWas = frame.At;
        var entryWas = frame.Entry.Shown;
        var set = OnBoard(13);
        var plus = OnBoard(12);
        var other = OnBoard(18);
        // Past the frame's own corner, by 150 and 110
        var by = -frame.Views[13].Shown - new Vector2(150, 110);
        board.MoveNodesBy(frame, new[] { 13 }, by);
        frame = board.Frame(5);
        Near(set + by, OnBoard(13), "the node where it's dropped");
        Near(plus, OnBoard(12), "the node not moved where it was");
        Near(other, OnBoard(18), "the other node where it was");
        Assert.Less(frame.At.x, frameWas.x, "the frame grew to the left");
        Assert.Less(frame.At.y, frameWas.y, "and up");
        Assert.AreEqual(GraphDocument.PlaceOf(window.Doc.Get(5)), frame.At, "the frame's place is the file's");
        Near(entryWas, frame.Entry.Shown, "the entry at the frame's corner");
        Assert.Greater(frame.Views[13].Shown.x, frame.Entry.Shown.x + frame.Entry.SizeNow.x, "the node right of the entry");
        Assert.Less(GraphDocument.PlaceOf(GraphDocument.NodeIn(frame.Graph, 13)).x, 0, "the node left of where the nodes started");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text, "one edit, undone as one");
        Near(frameWas, board.Frame(5).At, "the frame back where it was");
        Near(set, OnBoard(13), "the node back where it was");
        // Right and down it grows as before, and stays where it is (measured again once it's arranged as drawn)
        board.Frame(5).Arrange();
        other = OnBoard(18);
        board.MoveNodesBy(board.Frame(5), new[] { 18 }, new Vector2(300, 200));
        Assert.AreEqual(frameWas, board.Frame(5).At, "grown right and down, the frame stays");
        Near(other + new Vector2(300, 200), OnBoard(18), "the node where it's dropped");
        window.Close();
    }

    // An input is emptied by its ×, by Delete or Backspace on it, and by Empty it in its pin's menu: what was shown in
    // it goes with it (a path's names, a literal), a node wired into it stays where it was, unwired; each is one
    // edit, undone
    // A frame that grows right or down onto a card pushes the card out of its way (right when it's beside it, else
    // down), in the same edit: one undo puts both back
    [Test]
    public void AFrameGrowingPushesWhatItWouldCover()
    {
        var path = Write("Clear.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);
        void Put(Vector2 at) => window.Edit("Move Wobble", () => GraphDocument.SetPlace(window.Doc.Find(1), at), 1);

        // Wobble's card just right of Spin's frame: a node put further right grows the frame onto it
        var frame = board.Frame(5).World;
        Put(new Vector2(frame.xMax + 20, frame.yMin + 40));
        var beside = board.Card(1).World;
        window.Edit("Move", () => Node(18).Set("x", JValue.Of(Node(18).Get("x").Number + 700)), 5);
        frame = board.Frame(5).World;
        var card = board.Card(1).World;
        Assert.IsTrue(frame.xMax > beside.xMin, $"the frame grew past where the card was: {frame} {beside}");
        Assert.IsFalse(frame.Overlaps(card), $"the card out of its way: {frame} {card}");
        Assert.IsTrue(card.xMin > beside.xMin && card.yMin == beside.yMin, $"pushed right, at its height: {card}");

        // ...and under it: a node put further down pushes it down
        Put(new Vector2(frame.xMin + 40, frame.yMax + 20));
        var under = board.Card(1).World;
        window.Edit("Move", () => Node(18).Set("y", JValue.Of(Node(18).Get("y").Number + 600)), 5);
        frame = board.Frame(5).World;
        card = board.Card(1).World;
        Assert.IsFalse(frame.Overlaps(card), $"the card out of its way: {frame} {card}");
        Assert.IsTrue(card.yMin > under.yMin && card.xMin == under.xMin, $"pushed down: {card}");
        Undo.PerformUndo();
        Assert.AreEqual(under.position, board.Card(1).World.position, "undone with the edit that grew the frame");
        window.Close();
    }

    [Test]
    public void AnInputIsEmptiedByItsXByDeleteAndFromItsMenu()
    {
        var path = Write("Empty.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var text = window.Doc.Text;
        GraphNodeView View(int id) => board.Frame(5).Views[id];
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);

        // The ×, on an input a Get is wired into (Add's b, from wobble.frequency): its tooltip says what it does; the
        // wire goes, the Get stays. What a Set changes is all in its title, with no input to empty.
        Assert.IsNull(View(13).Q("in:target"), "what it changes is in its title, no row");
        Assert.IsNull(View(13).Q("in:object"), "nor its Target: a path of variables");
        Assert.AreEqual("wobble.phase", View(13).Q<Button>("changes").text);
        var x = View(12).Q("in:rhs").Q<Button>("empty");
        Assert.IsNotNull(x, "a filled input has its ×");
        StringAssert.Contains("Empty '", x.tooltip);
        GraphShots.Click(x);
        Assert.AreEqual(0, Node(12).Wire("rhs"), "the × empties it");
        Assert.IsNotNull(Node(11), "the Get wired in stays");
        Assert.AreEqual(10, Node(11).Wire("object"), "with its path");
        Assert.IsNull(View(12).Q("in:rhs").Q<Button>("empty"), "an empty input has no ×");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text, "undone");

        // Delete or Backspace on an input (what the board does with the pointer there): a typed value, a wire
        Assert.IsTrue(View(12).EmptyAt(View(12).Q("in:lhs").Q<TextField>("typed")), "Delete on a typed value");
        Assert.AreEqual(0, Node(12).Wire("lhs"));
        Assert.IsNull(Node(9), "the literal goes with it");
        Undo.PerformUndo();
        Assert.IsTrue(View(12).EmptyAt(View(12).Q("in:rhs")), "Backspace on an input with a Get wired in");
        Assert.AreEqual(0, Node(12).Wire("rhs"));
        Assert.IsNotNull(Node(11), "the Get stays");
        Assert.IsNotNull(Node(10));
        Assert.IsFalse(View(12).EmptyAt(View(12).Q("in:rhs")), "nothing to empty: Delete deletes what's selected");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);

        // A wired value: its × at the row's end, and Empty it in its pin's menu, after Pick a value… and Work it out…
        Assert.IsNotNull(View(13).Q("in:value").Q<Button>("empty"), "a wired input has its ×");
        var menu = GraphMenu.ForPin(View(13).Input("value")).Where(o => !o.Separator).ToList();
        CollectionAssert.AreEqual(new[] { "Break links", "Pick a value…", "Work it out…", "Empty it" }, menu.Select(o => o.Title));
        Assert.IsFalse(menu.Last().Off);
        var placed = GraphDocument.PlaceOf(Node(12));
        menu.Last().Pick();
        Assert.AreEqual(0, Node(13).Wire("value"), "Empty it empties it");
        Assert.IsNotNull(Node(12), "the node wired in stays");
        Assert.AreEqual(placed, GraphDocument.PlaceOf(Node(12)), "where it was");
        Assert.AreEqual(9, Node(12).Wire("lhs"), "with what's in it");
        Assert.IsTrue(GraphMenu.ForPin(View(13).Input("value")).First(o => o.Title == "Empty it").Off, "an empty input's Empty it is off");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        window.Close();
    }

    // ---------------------------------------------------------------------------------------------------------
    // Round four: full Blueprint (notes/visual-scripting.md)

    // A variable is a Get node, compact, wired to any number of inputs, a path of variables one Get (wobble.frequency);
    // what never changes is in the pin; what a Set changes is in its title (Set wobble.phase). Hovering a Get lights
    // where its variable comes from and its other Gets.
    [Test]
    public void VariablesAreGetsWiredToAnyNumberOfInputs()
    {
        NeedTidec();
        var path = Write("Gets.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var frame = board.Frame(5);
        var text = window.Doc.Text;
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);
        CollectionAssert.AreEquivalent(new[] { 11, 12, 13, 17, 18 }, frame.Views.Keys, "the Gets, what works out a value, the Sets");
        CollectionAssert.AreEquivalent(new[] { 7, 8, 9, 10, 14, 15, 16 }, frame.Hidden, "what the Sets change, the variables in their paths and the number");
        CollectionAssert.AreEquivalent(new[] { 7, 10, 14, 16 }, frame.Chained, "wobble, in each path's Get or Set");
        Assert.AreEqual(8, frame.Titles[13]);
        Assert.AreEqual(15, frame.Titles[18]);
        // A Get: no title bar, its path and its pin; a path of variables is one Get, with no Target pin
        var frequency = frame.Views[11];
        Assert.IsTrue(frequency.ClassListContains("tg-get"));
        Assert.IsFalse(frequency.ClassListContains("tg-get-member"));
        Assert.IsNull(frequency.Q(className: "tg-node-head"), "no title bar");
        Assert.AreEqual("wobble.frequency", frequency.Q<Label>(className: "tg-get-name").text);
        Assert.IsNull(frequency.Q("in:object"), "no Target: it starts at a variable");
        Assert.IsNotNull(frequency.DataOut);
        Assert.AreEqual(new Vector2(Mathf.Max(48 + 8 * "frequency".Length + 60, 48 + 8 * "wobble.frequency".Length), 32), GraphNodeView.EstimateOf(Node(11), null, frame), "compact: one row, as Doc.sizes measures it");
        Assert.AreEqual("1.5", frame.Views[12].Q("in:lhs").Q<TextField>("typed").value, "a number is in the pin");
        // Set wobble.phase: the whole path in its title, no Target row
        var set = frame.Views[13];
        Assert.AreEqual(GraphSchema.Spec("assign").Title, set.Q<Label>(className: "tg-node-title").text);
        Assert.AreEqual("wobble.phase", set.Q<Button>("changes").text);
        Assert.IsNull(set.Q("in:target"), "no row for what it changes");
        Assert.IsNull(set.Q("in:object"), "nor for what it's a field of");
        Assert.AreEqual("=", set.Q("in:value").Q<Button>("op").text, "the operator stays, then the value");
        // One Get wired to a second input: dragged again from its pin, which keeps its first wire
        Assert.IsTrue(board.Connect(frequency.DataOut, frame.Views[18].Input("value"), out var why), why);
        frame = board.Frame(5);
        Assert.AreEqual(11, Node(18).Wire("value"));
        Assert.AreEqual(11, Node(12).Wire("rhs"), "its first wire stays");
        Assert.AreEqual(2, frame.Readers[11].Count);
        Assert.IsTrue(frame.Views.ContainsKey(11), "a Get read twice is one node");
        Assert.AreEqual("system Spin(mut Wobble wobble) {\n    wobble.phase = 1.5 + wobble.frequency;\n    wobble.frequency = wobble.frequency;\n}", SystemText(window.Doc));
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text, "one edit, undone");
        // Hovering a Get lights the variable's row and its other Gets: a path's start is its variable
        frame = board.Frame(5);
        frame.Light("wobble", 0, true);
        foreach (var id in new[] { 11, 17 }) Assert.IsTrue(frame.Views[id].ClassListContains("tg-lit"), $"Get {id} is lit");
        Assert.IsTrue(frame.Views[13].Q<Button>("changes").ClassListContains("tg-lit"), "and what a Set changes from it");
        Assert.IsTrue(frame.Entry.RowOf("wobble").ClassListContains("tg-lit"), "and where it comes from");
        frame.Light("wobble", 0, false);
        Assert.IsFalse(frame.Views[11].ClassListContains("tg-lit"));
        window.Close();
    }

    // A Set's target is read by it alone (owner, 2026-11-30): wired to another input as well, the Set gets a Get of
    // its own after the edit, so it keeps its title ("Set wobble.phase"); unwired from the other again, it's still so.
    // The Tide is the same throughout.
    [Test]
    public void ASetKeepsItsTitleWhenItsTargetIsReadElsewhere()
    {
        NeedTidec();
        var path = Write("KeepsShape.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var text = window.Doc.Text;
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);
        var before = SystemText(window.Doc);
        window.Edit("Read it twice", () => Node(12).Set("lhs", JValue.Of(8)), 5);
        var frame = board.Frame(5);
        Assert.AreEqual(8, Node(12).Wire("lhs"), "the other reader keeps what was wired");
        Assert.AreNotEqual(8, Node(13).Wire("target"), "the Set has a Get of its own");
        Assert.AreNotEqual(Node(8).Wire("object"), Node(Node(13).Wire("target")).Wire("object"), "its path is its own too");
        Assert.IsTrue(frame.Titles.ContainsKey(13), "and keeps its title");
        Assert.AreEqual("wobble.phase", frame.Views[13].Q<Button>("changes").text);
        Assert.IsNull(frame.Views[13].Q("in:target"));
        Assert.IsTrue(frame.Views.ContainsKey(8), "the other reads a Get, wobble.phase");
        Assert.AreEqual("wobble.phase", frame.Views[8].Q<Label>(className: "tg-get-name").text);
        Assert.AreSame(frame.Views[8].DataOut, frame.SourcePin(8));
        Assert.AreEqual(before.Replace("1.5 + wobble.frequency", "wobble.phase + wobble.frequency"), SystemText(window.Doc), "the same Tide but what was wired");
        Assert.IsFalse(window.Doc.Unshare(), "nothing more to do");
        // Unwired from the other again: the Set is as it was
        var own = Node(13).Wire("target");
        window.Edit("Read it once", () => Node(12).Set("lhs", JValue.Null()), 5);
        frame = board.Frame(5);
        Assert.AreEqual(own, Node(13).Wire("target"));
        Assert.AreEqual("wobble.phase", frame.Views[13].Q<Button>("changes").text, "Set wobble.phase still");
        Assert.IsTrue(frame.Views.ContainsKey(8), "the other Get stays, unwired");
        Undo.PerformUndo();
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text, "undone");
        window.Close();
    }

    // A path of variables is one Get (ball.position.x), titled by it, with one pin; a path from what's worked out
    // keeps a Target pin, on its innermost member's object; a Set of a path is titled by all of it; constants still
    // go in their input (Math.PI)
    [Test]
    public void APathOfVariablesIsOneGet()
    {
        NeedTidec();
        var b = new Body("float");
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("Ball", "ball"));
        var ball = b.N("name", "name", "ball");
        var position = b.N("member", "object", ball, "member", "position");
        var x = b.N("member", "object", position, "member", "x");
        var made = b.N("call", "name", "Make", "args", new int[0]);
        var size = b.N("member", "object", made, "member", "size");
        var y = b.N("member", "object", size, "member", "y");
        var sum = b.N("binary", "op", "+", "lhs", x, "rhs", y);
        var times = b.N("binary", "op", "*", "lhs", sum, "rhs", b.N("member", "object", b.N("name", "name", "Math"), "member", "PI"));
        var set = b.N("assign", "op", "=", "target", b.N("member", "object", b.N("member", "object", b.N("name", "name", "ball"), "member", "position"), "member", "z"), "value", b.N("int", "text", "1"));
        var ret = b.N("return", "value", times);
        b.Run(set, ret);
        b.Doc.Reindex();
        var path = Write("Paths.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var frame = window.Board.Frame(b.Function.Wire("id"));
        CollectionAssert.IsSubsetOf(new[] { ball, position, size }, frame.Chained);
        Assert.IsFalse(frame.Views.ContainsKey(ball) || frame.Views.ContainsKey(position), "in the Get of x");
        var get = frame.Views[x];
        Assert.AreEqual("ball.position.x", get.Q<Label>(className: "tg-get-name").text);
        Assert.IsNull(get.Q("in:object"), "one pin");
        Assert.AreEqual(1, get.Ports.Count);
        // From what's worked out: Make().size.y is one Get, size.y, its Target the innermost member's object
        var worked = frame.Views[y];
        Assert.AreEqual("size.y", worked.Q<Label>(className: "tg-get-name").text);
        Assert.IsTrue(worked.ClassListContains("tg-get-member"));
        var target = worked.Q("in:object").Q<PortView>();
        Assert.AreEqual(size, target.Port.Node, "on size's object");
        Assert.AreEqual(GraphNodeView.TargetWord, target.Port.Label);
        Assert.IsTrue(target.Connected);
        Assert.AreSame(frame.ViewOf(made)?.DataOut, frame.SourcePin(made), "wired from the call");
        // A constant is still in its input; a Set of a path says all of it
        Assert.IsFalse(frame.Chained.Contains(GraphDocument.NodeIn(frame.Graph, b.Node(times).Wire("rhs")).Wire("object")), "Math is a name in the input");
        Assert.IsNotNull(frame.Views[times].Q("in:rhs").Q("chip"), "Math.PI in its input");
        Assert.AreEqual("ball.position.z", frame.Views[set].Q<Button>("changes").text);
        Assert.IsNull(frame.Views[set].Q("in:object"), "no Target row");
        StringAssert.Contains("ball.position.z = 1;\n    return (ball.position.x + Make().size.y) * Math.PI;", Lower(window.Doc));
        window.Close();
    }

    // The path in a Set's title opens the picker of what can be changed
    [Test]
    public void WhatASetChangesOpensThePickerOfWhatCanBeChanged()
    {
        NeedTidec();
        var path = Write("GetsPicker.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var text = window.Doc.Text;
        // The name in its title opens the picker of what can be changed
        GraphShots.Click(board.Frame(5).Views[13].Q<Button>("changes"));
        var picker = window.Popup as GraphValuePicker;
        Assert.IsNotNull(picker, "a click on what a Set changes picks something else");
        Assert.AreEqual("What does it change? Something this code can change.", picker.Title);
        window.ClosePopup(picker);
        Assert.AreEqual(text, window.Doc.Text, "looking changes nothing");
        window.Close();
    }

    // The system's lines as tidec writes them
    static string SystemText(GraphDocument doc)
    {
        var lines = Lower(doc).Split('\n').ToList();
        var start = lines.FindIndex(l => l.StartsWith("system "));
        var end = lines.FindIndex(start, l => l == "}");
        return string.Join("\n", lines.Skip(start).Take(end - start + 1));
    }

    // A method's object is its Target pin; a call on a type or a namespace says it beneath its name, as Blueprint's
    // "Target is Math": Clamp, with Math under it. `this` is "self".
    [Test]
    public void CallsSayWhatTheyreOf()
    {
        NeedTidec();
        var b = new Body("float");
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("Ball", "ball"));
        var clamp = b.N("method", "object", b.N("name", "name", "Math"), "name", "Clamp", "args", new[] { b.N("float", "text", "1.5"), b.N("int", "text", "0"), b.N("int", "text", "1") });
        var bounce = b.N("method", "object", b.N("name", "name", "ball"), "name", "Bounce", "args", new[] { b.N("this") });
        var first = b.N("eval", "value", bounce);
        var ret = b.N("return", "value", clamp);
        b.Run(first, ret);
        b.Doc.Reindex();
        var path = Write("Calls.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var frame = window.Board.Frame(b.Function.Wire("id"));
        var math = frame.Views[clamp];
        Assert.AreEqual("Clamp", math.Q<GraphName>("title").Value);
        Assert.AreEqual("Math", math.Q(className: "tg-node-sub").Q("chip").Q<Button>("part0").text, "what it's of, beneath its name");
        Assert.IsNull(math.Q("in:object"), "and no Target row");
        var ball = frame.ViewOf(bounce);
        Assert.AreEqual("Bounce", ball.Q<GraphName>("title").Value);
        Assert.IsNull(ball.Q(className: "tg-node-sub"));
        Assert.AreEqual(GraphNodeView.TargetWord, ball.Q("in:object").Q<Label>(className: "tg-port-label").text, "a value's method: its Target pin");
        Assert.AreSame(frame.Views[b.Node(bounce).Wire("object")].DataOut, frame.SourcePin(b.Node(bounce).Wire("object")), "wired from a Get of ball");
        Assert.AreEqual(GraphFrame.SelfWord, ball.Q("in:args.0").Q("chip").Q<Button>("part0").text, "this is self");
        Assert.AreEqual("float F(Ball ball) {", Lower(window.Doc).Split('\n')[0]);
        StringAssert.Contains("ball.Bounce(this);\n    return Math.Clamp(1.5, 0, 1);", Lower(window.Doc));
        window.Close();
    }

    // A local's Set is titled by it too (Set speed), its name opening the picker of what can be changed, lit with the
    // node that declares it; a Get of it elsewhere keeps it a node
    [Test]
    public void ALocalsSetIsTitledByIt()
    {
        NeedTidec();
        var b = new Body();
        var speed = b.N("var", "mut", true, "type", "float", "name", "speed", "value", b.N("float", "text", "1.5"));
        var set = b.N("assign", "op", "+=", "target", b.N("local", "ref", speed), "value", b.N("int", "text", "2"));
        b.Run(speed, set);
        b.Doc.Reindex();
        var path = Write("LocalSet.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var frame = window.Board.Frame(b.Function.Wire("id"));
        var target = b.Node(set).Wire("target");
        Assert.AreEqual(target, frame.Titles[set], "a local read by the Set alone is in its title");
        Assert.IsTrue(frame.Hidden.Contains(target));
        var view = frame.Views[set];
        Assert.AreEqual("speed", view.Q<Button>("changes").text, "Set speed");
        Assert.IsNull(view.Q("in:target"));
        Assert.IsNull(view.Q("in:object"), "a local has no Target");
        frame.Light(null, speed, true);
        Assert.IsTrue(frame.Views[speed].LocalRowOf(speed).ClassListContains("tg-lit"), "lit with where it's declared");
        frame.Light(null, speed, false);
        GraphShots.Click(view.Q<Button>("changes"));
        var picker = window.Popup as GraphValuePicker;
        Assert.IsNotNull(picker);
        Assert.AreEqual("What does it change? Something this code can change.", picker.Title);
        window.ClosePopup(picker);
        StringAssert.Contains("mut float speed = 1.5;\n    speed += 2;", Lower(window.Doc));
        // Renamed where it's declared, the title follows
        window.Edit("Rename", () => GraphDocument.NodeIn(frame.Graph, speed).Set("name", JValue.Of("pace")), b.Function.Wire("id"));
        Assert.AreEqual("pace", window.Board.Frame(b.Function.Wire("id")).Views[set].Q<Button>("changes").text);
        window.Close();
    }

    // A reroute: a knot put on a data wire (double-clicking it, or "Add a reroute" in its menu), wired from what the
    // wire came from and into what it went to; its value goes to any number of inputs; deleting it joins its input to
    // all its readers, in one edit; tidec lowers it to what's wired into it
    [Test]
    public void ARerouteIsAKnotOnAWire()
    {
        NeedTidec();
        var path = Write("Knot.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var text = window.Doc.Text;
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);
        // From the wire's menu: the Get of frequency into the sum
        var frame = board.Frame(5);
        var wire = new FrameWires.Wire { From = 11, Reader = 12, Path = new WirePath("rhs") };
        var menu = GraphMenu.ForWire(frame, wire, new Vector2(200, 300)).Where(o => !o.Separator).ToList();
        CollectionAssert.AreEqual(new[] { GraphMenu.RerouteWord, "Break this link" }, menu.Select(o => o.Title));
        menu[0].Pick();
        frame = board.Frame(5);
        var knot = Node(12).Wire("rhs");
        Assert.AreNotEqual(11, knot);
        Assert.AreEqual("reroute", Node(knot).Str("k"));
        Assert.AreEqual(11, Node(knot).Wire("value"), "wired from what the wire came from");
        var view = frame.Views[knot];
        Assert.IsTrue(view.ClassListContains("tg-knot"));
        Assert.AreSame(frame.Views[11].DataOut, frame.SourcePin(11));
        Assert.AreSame(view.DataOut, frame.SourcePin(knot), "and into what it went to");
        Assert.IsTrue(board.Nodes.Contains(knot), "selected, to be dragged");
        // Its value fans out
        Assert.IsTrue(board.Connect(view.DataOut, frame.Views[18].Input("value"), out var why), why);
        Assert.AreEqual(knot, Node(18).Wire("value"));
        Assert.AreEqual("system Spin(mut Wobble wobble) {\n    wobble.phase = 1.5 + wobble.frequency;\n    wobble.frequency = wobble.frequency;\n}", SystemText(window.Doc), "a knot is what's wired into it");
        // Dragged like a node
        var at = GraphDocument.PlaceOf(Node(knot));
        board.MoveNodesBy(board.Frame(5), new[] { knot }, new Vector2(40, 20));
        Assert.AreEqual(at + new Vector2(40, 20), GraphDocument.PlaceOf(Node(knot)));
        // Deleted: what it passed on goes straight to all its readers, one edit
        var before = window.Doc.Text;
        board.SelectNode(board.Frame(5), knot, false);
        board.DeleteSelection();
        Assert.IsNull(Node(knot));
        Assert.AreEqual(11, Node(12).Wire("rhs"), "joined to the sum");
        Assert.AreEqual(11, Node(18).Wire("value"), "and to the Set");
        Undo.PerformUndo();
        Assert.AreEqual(before, window.Doc.Text, "undone as one");
        Undo.PerformUndo();
        Undo.PerformUndo();
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        window.Close();
    }

    // "Keep it as a local" (Blueprint's Promote to Variable), in a worked-out node's value pin's menu: a Local just
    // before the first step that reads it, in the scope every reader is in, its value the node, and Gets of it where
    // the node's wires went: one edit, undone as one, lowering to Tide where it's worked out once
    [Test]
    public void AWorkedOutValueIsKeptAsALocal()
    {
        NeedTidec();
        var path = Write("Keep.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var text = window.Doc.Text;
        JValue Node(int id) => GraphDocument.NodeIn(board.Frame(5).Graph, id);
        var frame = board.Frame(5);
        // Offered on what's worked out, not on a Get
        Assert.IsTrue(GraphMenu.ForPin(frame.Views[12].DataOut).Any(o => o.Title == GraphMenu.KeepLocalWord), "the sum's pin");
        Assert.IsFalse(GraphMenu.ForPin(frame.Views[11].DataOut).Any(o => o.Title == GraphMenu.KeepLocalWord), "a Get's is a variable already");
        // Read by both Sets
        Assert.IsTrue(board.Connect(frame.Views[12].DataOut, board.Frame(5).Views[18].Input("value"), out var why), why);
        var wired = window.Doc.Text;
        GraphMenu.ForPin(board.Frame(5).Views[12].DataOut).First(o => o.Title == GraphMenu.KeepLocalWord).Pick();
        frame = board.Frame(5);
        var local = frame.Graph.Wire("entry");
        Assert.AreEqual("var", Node(local).Str("k"), "declared before the first that reads it");
        Assert.AreEqual(13, Node(local).Wire("next"));
        Assert.AreEqual(12, Node(local).Wire("value"), "its value the node");
        var name = Node(local).Str("name");
        foreach (var set in new[] { 13, 18 })
        {
            var get = Node(Node(set).Wire("value"));
            Assert.AreEqual("local", get.Str("k"), $"Set {set} reads a Get of it");
            Assert.AreEqual(local, get.Wire("ref"));
            Assert.IsTrue(frame.Views.ContainsKey(get.Wire("id")));
        }
        Assert.AreEqual($"system Spin(mut Wobble wobble) {{\n    var {name} = 1.5 + wobble.frequency;\n    wobble.phase = {name};\n    wobble.frequency = {name};\n}}", SystemText(window.Doc));
        Undo.PerformUndo();
        Assert.AreEqual(wired, window.Doc.Text, "one edit, undone as one");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        window.Close();

        // Read in an if's code and after it: declared before the if, where both can read it
        var b = new Body();
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("int", "a"));
        var sum = b.N("binary", "op", "+", "lhs", b.N("name", "name", "a"), "rhs", b.N("int", "text", "1"));
        var inner = b.N("eval", "value", b.N("call", "name", "Print", "args", new[] { sum }));
        var @if = b.N("if", "cond", b.N("bool", "value", true), "then", inner);
        var after = b.N("eval", "value", b.N("call", "name", "Print", "args", new[] { sum }));
        b.Run(@if, after);
        b.Doc.Reindex();
        path = Write("KeepScoped.tidegraph", b.Doc.Text);
        window = TideGraphWindow.Open(path);
        frame = window.Board.Frame(b.Function.Wire("id"));
        Assert.IsTrue(frame.CanKeepAsLocal(sum));
        var made = frame.KeepAsLocal(sum);
        Assert.AreNotEqual(0, made);
        StringAssert.Contains("void F(int a) {\n    var value = a + 1;\n    if (true) {\n        Print(value);\n    }\n    Print(value);\n}", Lower(window.Doc));
        window.Close();
    }

    // My game lists the selected code's Variables (what it takes, its locals); one dragged onto its code asks "Get
    // <name>" or "Set <name>" (only a Get of what's only read), Ctrl making a Get and Alt a Set at once
    [Test]
    public void MyGameListsTheVariablesToGetAndSet()
    {
        NeedTidec();
        var doc = ScaleFile(out _, out _, out var system, out _, out var set, out var local);
        var path = Write("Vars.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        window.ShowMyGame(true);
        var board = window.Board;
        var mine = window.MyGame;
        board.ClearSelection();
        Assert.IsNull(mine.VariablesOf, "nothing selected: no code's variables");
        StringAssert.Contains("Select some code", mine.Q("variables").parent.Query<Label>(className: "tg-empty").First().text);
        board.SelectNode(board.Frame(system), set, false);
        Assert.AreSame(board.Frame(system), mine.VariablesOf, "the selected node's code");
        CollectionAssert.AreEqual(new[] { "testFromGraph", "transform", "scale" }, mine.VariablesShown.Select(v => v.title), "what it takes, then its locals");
        // Dropped on its code: Get or Set, asked
        var frame = board.Frame(system);
        Vector2 Panel(Vector2 inFrame) => board.LocalToWorld(board.ToBoard(frame.At + inFrame));
        var transform = mine.VariablesShown.First(v => v.title == "transform").parts;
        var asked = board.GetOrSet(frame, transform, new Vector2(frame.Size.x - 120, frame.Size.y - 60), false, false);
        Assert.IsNotNull(asked, "a drop on its code asks");
        CollectionAssert.AreEqual(new[] { "Get transform", "Set transform" }, asked.Shown.Select(o => o.Title));
        Assert.IsTrue(asked.Pick("Set transform"));
        frame = board.Frame(system);
        var made = frame.Views.Values.Last(v => v.Node.Str("k") == "assign");
        Assert.AreNotEqual(set, made.Id);
        Assert.AreEqual("transform", made.Q<Button>("changes").text, "Set transform");
        Assert.IsTrue(board.Nodes.Contains(made.Id));
        Undo.PerformUndo();
        // What's only read: a Get alone (the undo read the file again: its code is selected again)
        board.SelectNode(board.Frame(system), set, false);
        frame = board.Frame(system);
        var read = mine.VariablesShown.First(v => v.title == "testFromGraph").parts;
        asked = board.GetOrSet(frame, read, new Vector2(frame.Size.x - 120, frame.Size.y - 60), false, false);
        Assert.IsTrue(asked.Shown.First(o => o.Title == "Set testFromGraph").Off, "it's only read here");
        StringAssert.Contains(GraphSchema.ParamModeInfo("mut").Label, asked.Shown.First(o => o.Title == "Set testFromGraph").Help, "and how to change that");
        window.ClosePopup(asked);
        Assert.IsNull(board.GetOrSet(frame, read, new Vector2(frame.Size.x - 120, frame.Size.y - 60), false, true), "Alt: a Set, refused");
        StringAssert.Contains("taken to be read", window.LastSaid);
        // Ctrl: a Get at once, where it's dropped
        var count = GraphDocument.Nodes(board.Frame(system).Graph).Items.Count;
        board.GetOrSet(board.Frame(system), read, new Vector2(frame.Size.x - 120, frame.Size.y - 60), true, false);
        frame = board.Frame(system);
        Assert.AreEqual(count + 1, GraphDocument.Nodes(frame.Graph).Items.Count);
        var get = frame.Views.Values.Single(v => v.Node.Str("k") == "name" && v.Node.Str("name") == "testFromGraph");
        Assert.IsTrue(get.ClassListContains("tg-get"));
        // A local, and elsewhere than its code: said why
        board.DropVariable(frame, mine.VariablesShown.First(v => v.title == "scale").parts, Panel(new Vector2(-400, -200)), true, false);
        StringAssert.Contains("drop it in that frame", window.LastSaid);
        window.Close();
    }

    // A wire dragged from an input asks what goes there with the variables of the type it takes first
    [Test]
    public void AWireFromAnInputListsItsTypesVariablesFirst()
    {
        var b = new Body();
        var count = b.Doc.NewParam("int", "count");
        count.Set("mode", JValue.Of("mut"));
        b.Function.Arr("params").Items.Add(b.Doc.NewParam("float", "speed"));
        b.Function.Arr("params").Items.Add(count);
        var set = b.N("assign", "op", "=", "target", b.N("name", "name", "count"));
        b.Run(set);
        b.Doc.Reindex();
        var path = Write("FromInput.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var frame = window.Board.Frame(b.Function.Wire("id"));
        Assert.AreEqual("int", frame.Wanted(b.Node(set), new WirePath("value")));
        var search = window.Board.OpenSearch(frame, new Vector2(100, 200), frame.Views[set].Input("value").Port);
        var gets = search.Entries.Where(e => e.Reads).Select(e => e.Title).ToList();
        CollectionAssert.AreEqual(new[] { "Get count", "Get speed" }, gets, "an int's first");
        Assert.AreEqual("Get count", search.Entries[0].Title);
        Assert.IsTrue(search.Pick("Get count"));
        var graph = window.Board.Frame(b.Function.Wire("id")).Graph;
        var get = GraphDocument.Nodes(graph).Items.Last();
        Assert.AreEqual("name", get.Str("k"));
        Assert.AreEqual("count", get.Str("name"));
        Assert.AreEqual(get.Wire("id"), GraphDocument.NodeIn(graph, set).Wire("value"), "a Get wired in");
        // The catalog offers a Set of what can be changed, titled by it
        var steps = window.Board.OpenSearch(window.Board.Frame(b.Function.Wire("id")), new Vector2(400, 60), null);
        Assert.IsTrue(steps.Entries.Any(e => e.Title == "Set count" && e.Statement));
        Assert.IsFalse(steps.Entries.Any(e => e.Title == "Set speed"), "what's only read can't be set");
        window.Close();
    }

    // ---------------------------------------------------------------------------------------------------------
    // Round five: one look (notes/visual-scripting.md). The page's features in the window, and what the board drew,
    // written as the page writes it.

    // The page's toolbar and zoom buttons: Find… jumps to a declaration, ↶ and ↷ are Unity's Undo and Redo, − 100% +
    // Fit zoom; a deletion says so with an Undo; the wheel looks around (Ctrl: zooms); and the board is drawn in Inter
    // at the page's sizes
    [UnityTest]
    public IEnumerator ThePagesFeaturesAreInTheWindow()
    {
        var path = Write("Features.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        GraphShots.Size(window);
        window.ShowPanels(false);
        yield return GraphShots.Settle(6);
        var board = window.Board;
        var root = window.rootVisualElement;
        var text = window.Doc.Text;
        // Find…: the file's declarations, a pick goes to it
        var find = window.OpenFind(root.Q<Button>("find"));
        Assert.IsNotNull(find, "Find… is in the toolbar");
        CollectionAssert.AreEquivalent(new[] { "Wobble", "Spin" }, find.Shown.Select(o => o.Title).ToList());
        yield return GraphShots.Take(window, "90-find");
        Assert.IsTrue(find.Pick("Spin"));
        Assert.IsTrue(board.Chosen.Contains(5), "it goes to what's picked");
        // ↶ and ↷: Unity's Undo and Redo
        board.MoveItemsBy(new GraphItem[] { board.Frame(5) }, new Vector2(30, 0));
        var moved = window.Doc.Text;
        GraphShots.Click(root.Q<Button>("undo"));
        Assert.AreEqual(text, window.Doc.Text, "↶ undoes");
        GraphShots.Click(root.Q<Button>("redo"));
        Assert.AreEqual(moved, window.Doc.Text, "↷ redoes");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        // − 100% + Fit
        var label = root.Q<Button>("zoom-label");
        GraphShots.Click(label);
        Assert.AreEqual(1, board.Zoom, 0.001f);
        Assert.AreEqual("100%", label.text);
        GraphShots.Click(root.Q<Button>("zoom-in"));
        Assert.AreEqual(1.25f, board.Zoom, 0.001f);
        Assert.AreEqual("125%", label.text);
        GraphShots.Click(root.Q<Button>("zoom-out"));
        Assert.AreEqual("100%", label.text);
        GraphShots.Click(root.Q<Button>("zoom-fit"));
        Assert.AreEqual(Mathf.RoundToInt(board.Zoom * 100) + "%", label.text, "Fit says how near it is");
        // A deletion says so, with a way back
        board.SelectNode(board.Frame(5), 18, false);
        board.DeleteSelection();
        Assert.AreEqual("Deleted Set", window.LastSaid);
        var back = root.Q<Button>("toast-action");
        Assert.AreEqual("Undo", back.text);
        yield return GraphShots.Take(window, "91-deleted-with-undo");
        GraphShots.Click(back);
        Assert.AreEqual(text, window.Doc.Text, "Undo in it undoes");
        // The page's words for the board's hint
        Assert.AreEqual(GraphSchema.Word("board.hint"), board.Q<Label>(className: "tg-hint").text);
        // Inter, at the page's 13px, where the editor has drawn it
        var hint = board.Q<Label>(className: "tg-hint");
        if (!float.IsNaN(hint.layout.width) && hint.layout.width > 0)
        {
            var font = hint.resolvedStyle.unityFontDefinition;
            var name = font.fontAsset != null ? font.fontAsset.name : font.font != null ? font.font.name : "";
            StringAssert.Contains("Inter", name, "the editor's font, the page's");
            Assert.AreEqual(13, root.Q(className: "tg-root").resolvedStyle.fontSize, "the page's size");
            Assert.AreEqual(13 * 0.86f, hint.resolvedStyle.fontSize, 0.01f, "0.86em");
            Assert.AreEqual(13 * 0.92f, board.Frame(5).Views[13].Q(className: "tg-port-label").resolvedStyle.fontSize, 0.01f, "a row's label, 0.92em");
        }
        window.Close();
    }

    // What the board draws for the page's three fixtures is what the page draws (tools/tide-graph/test/drawn): every
    // box within 4 px, every word and colour the same. Drawn as the page's test draws them: with no language server
    // answering (a type is only what the file says), in the dark skin, at zoom 1, every card and frame up close.
    // TIDE_GRAPH_DRAWN names a folder to write what was drawn to. Laying out needs a graphics device: on a run with
    // none it's skipped (the hidden desktop's run has one).
    [UnityTest]
    public IEnumerator TheBoardDrawsWhatThePageDraws()
    {
        if (SystemInfo.graphicsDeviceType == UnityEngine.Rendering.GraphicsDeviceType.Null) Assert.Ignore("Nothing is laid out with no graphics device");
        NeedTidec();
        var fixtures = new[]
        {
            ("spin.tidegraph", Path.Combine("tools", "tide-graph", "test", "spin.tidegraph")),
            ("shapes.tidegraph", Path.Combine("tools", "tide-graph", "test", "shapes.tidegraph")),
            ("stars.tidegraph", Path.Combine("docs", "playground", "stars.tidegraph")),
        };
        var folder = Environment.GetEnvironmentVariable("TIDE_GRAPH_DRAWN");
        if (string.IsNullOrEmpty(folder)) folder = Path.Combine(Scratch, "drawn");
        Directory.CreateDirectory(folder);
        var was = TideGraphServices.Checker;
        TideGraphServices.Checker = new Unchecked();
        var differ = new List<string>();
        try
        {
            foreach (var (name, file) in fixtures)
            {
                var path = Write(name, File.ReadAllText(Path.Combine(Repository, file)));
                var window = TideGraphWindow.Open(path);
                window.ForceTheme(false);
                GraphShots.Size(window);
                window.ShowPanels(false);
                yield return GraphShots.Settle(6);
                var board = window.Board;
                board.AllNear = true;
                board.ZoomStep(1 / board.Zoom);
                board.Cull();
                yield return GraphShots.Settle(10);
                var drawn = GraphDrawn.Dump(window, name);
                var json = Path.ChangeExtension(name, ".json");
                File.WriteAllText(Path.Combine(folder, json), GraphDrawn.Write(drawn), new UTF8Encoding(false));
                var want = GraphJson.Parse(File.ReadAllText(Path.Combine(Repository, "tools", "tide-graph", "test", "drawn", json)));
                differ.AddRange(Differences(drawn, want, name));
                // No two nodes of one frame overlap
                var boxes = drawn.Arr("nodes").Items.Select(x => (id: (int)x.Get("id").Number, frame: (int)x.Get("frame").Number, r: new Rect((float)x.Arr("box").Items[0].Number, (float)x.Arr("box").Items[1].Number, (float)x.Arr("box").Items[2].Number, (float)x.Arr("box").Items[3].Number))).ToList();
                for (var i = 0; i < boxes.Count; i++)
                    for (var j = i + 1; j < boxes.Count; j++)
                        if (boxes[i].frame == boxes[j].frame && boxes[i].r.Overlaps(boxes[j].r))
                            differ.Add($"{name}: nodes {boxes[i].id} and {boxes[j].id} overlap: {boxes[i].r}, {boxes[j].r}");
                // Its pictures, in dark and in light, as it was drawn: at zoom 1, from its top left
                var shot = Path.GetFileNameWithoutExtension(name);
                board.AllNear = false;
                yield return GraphShots.Take(window, "r6-" + shot);
                window.ForceTheme(true);
                window.ShowPanels(false);
                window.Board.ZoomStep(1 / window.Board.Zoom);
                yield return GraphShots.Settle(8);
                yield return GraphShots.Take(window, "r6-" + shot);
                window.ForceTheme(null);
                window.Close();
            }
        }
        finally
        {
            TideGraphServices.Checker = was;
        }
        Assert.IsEmpty(differ, $"{differ.Count} differences from the page (what was drawn is in {folder}):\n" + string.Join("\n", differ.Take(80)));
    }

    // The board's look is the schema's: a sheet of its variables made for dark and for light; and the package's
    // dark one, which a Unity that can't make a sheet from text is drawn in, is the same as the schema's
    [Test]
    public void TheLooksSheetIsMadeFromTheSchema()
    {
        NeedTidec();
        var dark = GraphLook.LookSheet(false);
        var light = GraphLook.LookSheet(true);
        Assert.IsTrue(GraphLook.LookMade, "made from the schema, not the package's dark look");
        Assert.IsNotNull(dark);
        Assert.IsNotNull(light);
        Assert.AreNotSame(dark, light);
        StringAssert.Contains("--tg-board: " + GraphSchema.LookHex("board", false) + ";", GraphLook.LookText(false));
        StringAssert.Contains("--tg-board: " + GraphSchema.LookHex("board", true) + ";", GraphLook.LookText(true));
        var made = GraphLook.LookText(false);
        var file = Path.Combine(Repository, "unity", "com.tide.unity", "Editor", "Graph", "GraphLookDark.uss");
        if (File.ReadAllText(file).Replace("\r\n", "\n") == made) return;
        // (where it's kept after the run: TIDE_GRAPH_DRAWN's folder)
        var folder = Environment.GetEnvironmentVariable("TIDE_GRAPH_DRAWN");
        if (!string.IsNullOrEmpty(folder)) Directory.CreateDirectory(folder);
        var now = Path.Combine(string.IsNullOrEmpty(folder) ? Scratch : folder, "GraphLookDark.uss");
        File.WriteAllText(now, made, new UTF8Encoding(false));
        Assert.Fail($"The package's dark look isn't the schema's: {now} is what it should be");
    }

    // A tide older than the package (one whose schema has no words or look, as a package following dev with the
    // newest release has): the window says the package's words and draws its look, not the words' keys
    [Test]
    public void AnOlderTidesSchemaTakesThePackagesWordsAndLook()
    {
        NeedTidec();
        Assert.IsNotNull(GraphSchema.Shipped, "the package has its schema");
        Assert.AreEqual(File.ReadAllText(Path.Combine(Repository, "compiler", "src", "graph_schema.json")),
            File.ReadAllText(Path.Combine(Repository, "unity", "com.tide.unity", "Editor", "Graph", "graph_schema.json")), "the package's is the compiler's");
        var older = GraphJson.Parse(GraphJson.Write(GraphSchema.Json));
        older.Remove("words");
        older.Remove("look");
        try
        {
            GraphSchema.Adopt(older, "an older tide");
            Assert.IsNull(GraphSchema.Json.Get("words"), "the older one is in use");
            Assert.AreEqual(GraphSchema.Shipped.Get("words").Str("toolbar.add"), GraphSchema.Word("toolbar.add"));
            Assert.IsTrue(GraphSchema.HasWord("card.rows.empty"));
            Assert.AreEqual(GraphSchema.Shipped.Get("look").Get("colors").Get("board").Str("dark"), GraphSchema.LookHex("board", false));
            Assert.AreEqual("Inter", GraphSchema.FontFamily);
        }
        finally
        {
            // (adopted, it was kept in the Library as that tidec's: asked of the tidec again)
            File.Delete(GraphSchema.CachePath);
            GraphSchema.Reload();
        }
        Assert.IsNotNull(GraphSchema.Json.Get("words"), "the tidec's own again");
    }

    // The panels' rows line up: in My game, each column's cells start at one x (a nested row's indent is inside its
    // name); in Details, the labels are one column, as wide as the widest. Laid out only with a graphics device.
    [UnityTest]
    public IEnumerator ThePanelsRowsLineUp()
    {
        if (SystemInfo.graphicsDeviceType == UnityEngine.Rendering.GraphicsDeviceType.Null) Assert.Ignore("Nothing is laid out with no graphics device");
        NeedTidec();
        var path = Write("spin.tidegraph", SpinFile);
        var window = TideGraphWindow.Open(path);
        GraphShots.Size(window);
        window.ShowPanels(true);
        window.ShowMyGame(true);
        window.ShowDetails(true);
        yield return GraphShots.Settle(6);
        // (a field of Wobble: its name, its type, its value, its options)
        window.Board.SelectRow(window.Board.Card(1), window.Doc.Get(1).Arr("members").Items[0].Wire("id"));
        yield return GraphShots.Settle(8);
        var mine = window.MyGame.Q(className: "tg-cols");
        Assert.IsNotNull(mine, "My game's list is in columns");
        var columns = new Dictionary<int, List<float>>();
        foreach (var cell in mine.Query(className: "tg-cell").ToList())
        {
            if (cell.resolvedStyle.display == DisplayStyle.None || cell.childCount == 0 || cell.Children().All(c => c.ClassListContains("tg-indent"))) continue;
            var n = Enumerable.Range(1, 3).First(i => cell.ClassListContains("tg-c" + i));
            if (!columns.TryGetValue(n, out var xs)) columns[n] = xs = new List<float>();
            xs.Add(cell.worldBound.x + cell.resolvedStyle.paddingLeft);
        }
        Assert.GreaterOrEqual(columns.Count, 2, "a name and a kind");
        foreach (var pair in columns) Assert.LessOrEqual(pair.Value.Max() - pair.Value.Min(), 0.5f, $"My game's column {pair.Key} starts at one x: {string.Join(", ", pair.Value)}");
        var labels = window.Details.Query<Label>(className: "tg-details-label").ToList().Where(l => !l.parent.ClassListContains("tg-details-line") && l.resolvedStyle.display != DisplayStyle.None && l.worldBound.width > 0).ToList();
        Assert.Greater(labels.Count, 1, "Details has labelled rows");
        Assert.LessOrEqual(labels.Max(l => l.worldBound.x) - labels.Min(l => l.worldBound.x), 0.5f, "Details' labels start at one x");
        Assert.LessOrEqual(labels.Max(l => l.worldBound.width) - labels.Min(l => l.worldBound.width), 0.5f, "and are one width");
        var values = labels.Select(l => l.parent.IndexOf(l) + 1 < l.parent.childCount ? l.parent[l.parent.IndexOf(l) + 1] : null).Where(v => v != null && v.worldBound.width > 0).ToList();
        Assert.LessOrEqual(values.Max(v => v.worldBound.x) - values.Min(v => v.worldBound.x), 0.5f, "what each says starts at one x");
        window.Close();
    }

    // A check that answers with nothing: no types, no calls' parameters, as when no language server is running
    sealed class Unchecked : ITideGraphChecker
    {
        public void Check(string path, string json, Action<GraphCheckResult> done) => done(new GraphCheckResult());
        public void Closed(string path)
        {
        }
    }

    // Where what was drawn differs from what the page drew: boxes by more than 4 px, anything else at all
    static IEnumerable<string> Differences(JValue have, JValue want, string name)
    {
        foreach (var key in new[] { "frames", "cards", "nodes" })
        {
            var mine = have.Arr(key).Items;
            var theirs = want.Arr(key).Items;
            string Id(JValue x) => x.Get("id").Number + (key == "nodes" ? "/" + x.Get("frame").Number : "");
            var ids = mine.Select(Id).ToList();
            var wanted = theirs.Select(Id).ToList();
            foreach (var gone in wanted.Except(ids)) yield return $"{name}: {key} {gone} isn't drawn";
            foreach (var extra in ids.Except(wanted)) yield return $"{name}: {key} {extra} is drawn and the page has none";
            foreach (var x in mine)
            {
                var c = theirs.FirstOrDefault(t => Id(t) == Id(x));
                if (c == null) continue;
                var a = x.Arr("box").Items.Select(v => v.Number).ToArray();
                var b = c.Arr("box").Items.Select(v => v.Number).ToArray();
                if (a.Length != 4 || a.Where((v, i) => Math.Abs(v - b[i]) > 4).Any())
                    yield return $"{name}: {key} {Id(x)}'s box [{string.Join(",", a)}], not [{string.Join(",", b)}]";
                // Where columns start, within 4 px too
                var cols = x.Arr("columns")?.Items ?? new List<JValue>();
                var colsWant = c.Arr("columns")?.Items ?? new List<JValue>();
                if (c.Get("columns") != null && (cols.Count != colsWant.Count || cols.Where((box, i) => box.Items.Count != colsWant[i].Items.Count || box.Items.Where((v, j) => Math.Abs(v.Number - colsWant[i].Items[j].Number) > 4).Any()).Any()))
                    yield return $"{name}: {key} {Id(x)}'s columns {GraphJson.Write(x.Get("columns"))}, not {GraphJson.Write(c.Get("columns"))}";
                foreach (var field in c.Keys)
                {
                    if (field == "box" || field == "columns") continue;
                    var mineText = GraphJson.Write(x.Get(field) ?? JValue.Null());
                    var theirText = GraphJson.Write(c.Get(field));
                    if (mineText != theirText) yield return $"{name}: {key} {Id(x)}'s {field} {mineText}, not {theirText}";
                }
            }
        }
        var wiresHave = have.Arr("wires").Items.Select(w => GraphJson.Write(w)).ToList();
        var wiresWant = want.Arr("wires").Items.Select(w => GraphJson.Write(w)).ToList();
        foreach (var w in wiresWant.Except(wiresHave)) yield return $"{name}: a wire isn't drawn: {w}";
        foreach (var w in wiresHave.Except(wiresWant)) yield return $"{name}: a wire the page hasn't: {w}";
        if (wiresHave.SequenceEqual(wiresWant) == false && !wiresWant.Except(wiresHave).Any() && !wiresHave.Except(wiresWant).Any())
            yield return $"{name}: the wires are in another order";
    }

    // The same with the pointer, through the window (on a desktop of its own: a run with no graphics device lays
    // nothing out): a node dragged by its title above and to the left of where the frame's nodes start, and Delete
    // with the pointer on an input
    [UnityTest]
    public IEnumerator ThePointerDragsANodeAnywhereAndDeleteEmptiesWhatsUnderIt()
    {
        var path = Write("Pointer.tidegraph", SpinFile);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        GraphShots.Size(window);
        yield return GraphShots.Settle(6);
        var board = window.Board;
        window.ShowPanels(false);
        yield return GraphShots.Settle(4);
        if (float.IsNaN(board.layout.width) || board.layout.width <= 0)
        {
            window.Close();
            Assert.Ignore("The window isn't laid out without a graphics device (-nographics): the pointer has nothing to land on. Run it with one, on a desktop of its own.");
        }
        // The Set on screen, the Gets beside it taking room now
        window.Reveal(13);
        board.ClearSelection();
        yield return GraphShots.Settle(4);
        var text = window.Doc.Text;
        var frame = board.Frame(5);
        var zoom = board.Zoom;
        var set = frame.Views[13];
        var plusWas = frame.Views[12].worldBound.position;
        var entryWas = frame.Entry.worldBound.position;
        var frameWas = frame.At;
        // From its title to 60 left of and 40 above where the frame's nodes start (the file's places start at 0)
        var corner = frame.Origin;
        var by = (new Vector2(corner.x - 60, corner.y - 40) - set.Shown) * zoom;
        // By its title's word: the name beside it is a button (what it changes)
        var head = GraphShots.Middle(set.Q<Label>(className: "tg-node-title"));
        var setWas = set.worldBound.position;
        GraphShots.Drag(window, head, head + by);
        yield return GraphShots.Settle(3);
        frame = board.Frame(5);
        Near(setWas + by, frame.Views[13].worldBound.position, "the node under the pointer");
        Near(plusWas, frame.Views[12].worldBound.position, "the node not dragged where it was");
        Assert.Less(frame.At.x, frameWas.x, "the frame grew to the left");
        Assert.Less(frame.At.y, frameWas.y, "and up");
        Near(entryWas - (frameWas - frame.At) * zoom, frame.Entry.worldBound.position, "the entry at the frame's corner");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text, "one edit, undone");
        yield return GraphShots.Settle(3);
        // Delete with the pointer on an input: it's emptied, and the selected node isn't deleted
        frame = board.Frame(5);
        board.SelectNode(frame, 13, false);
        GraphShots.Mouse(window, EventType.MouseMove, GraphShots.Middle(frame.Views[12].Q("in:rhs").Q<Label>(className: "tg-port-label")));
        GraphShots.Press(window, KeyCode.Delete);
        frame = board.Frame(5);
        Assert.AreEqual(0, GraphDocument.NodeIn(frame.Graph, 12).Wire("rhs"), "Delete empties the input under the pointer");
        Assert.IsNotNull(GraphDocument.NodeIn(frame.Graph, 13), "and deletes nothing selected");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        yield return GraphShots.Settle(4);

        // A data wire under the pointer is lit; a double click on it puts a reroute there, and a right click opens
        // its menu
        frame = board.Frame(5);
        var wire = frame.Wires.Drawn.FirstOrDefault(w => w.Reader == 12 && w.Path.ToString() == "rhs");
        Assert.IsNotNull(wire, "the wire into the sum is drawn");
        var on = board.LocalToWorld(board.ToBoard(frame.At + wire.Points[wire.Points.Length / 2]));
        GraphShots.Mouse(window, EventType.MouseMove, on);
        Assert.IsNotNull(frame.Wires.Hot, "the wire under the pointer is lit");
        GraphShots.Click(window, on, 1);
        var wireMenu = window.Popup as GraphOptionList;
        Assert.IsNotNull(wireMenu, "a right click on a wire opens its menu");
        Assert.AreEqual(GraphMenu.RerouteWord, wireMenu.Shown[0].Title);
        GraphShots.Press(window, KeyCode.Escape);
        GraphShots.DoubleClick(window, on);
        var knot = GraphDocument.NodeIn(board.Frame(5).Graph, GraphDocument.NodeIn(board.Frame(5).Graph, 12).Wire("rhs"));
        Assert.AreEqual("reroute", knot?.Str("k"), "a double click on a wire puts a knot on it");
        Assert.AreEqual(11, knot.Wire("value"));
        yield return GraphShots.Take(window, "80-a-reroute-by-a-double-click");
        Undo.PerformUndo();
        Assert.AreEqual(text, window.Doc.Text);
        window.Close();
    }

    // Names are renamed by a double click, by F2 and by Rename in the menu: a card's, a field's, a frame's, a
    // parameter's, a local's
    [Test]
    public void NamesAreRenamedByADoubleClick()
    {
        var doc = ScaleFile(out var component, out var field, out var system, out var param, out _, out var local);
        var path = Write("Rename.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var name = board.Card(component).Q<GraphName>("name");
        GraphShots.DoubleClick(name.Q<Label>());
        Assert.IsTrue(name.Editing, "a double click opens the card's name");
        GraphShots.Enter(name.Field, "Wobbly");
        Assert.AreEqual("Wobbly", window.Doc.Get(component).Str("name"));
        Undo.PerformUndo();
        Assert.AreEqual("TestFromGraph", window.Doc.Get(component).Str("name"));
        // F2 opens the selected card's
        board.SelectItem(board.Card(component), false);
        board.RenameSelection();
        Assert.IsTrue(board.Card(component).Q<GraphName>("name").Editing, "F2 opens the selected card's name");
        // A field's, by its row's menu
        GraphMenu.ForRow(board.Card(component), field).First(o => o.Title == GraphMenu.RenameWord).Pick();
        var fieldName = board.Card(component).Q<GraphName>("name" + field);
        Assert.IsTrue(fieldName.Editing, "Rename in a row's menu opens its name");
        GraphShots.Enter(fieldName.Field, "speed");
        Assert.AreEqual("speed", window.Doc.Get(field).Str("name"));
        // A frame's, and a parameter's: its reads follow it
        GraphShots.DoubleClick(board.Frame(system).Q<GraphName>("name").Q<Label>());
        Assert.IsTrue(board.Frame(system).Q<GraphName>("name").Editing);
        var paramName = board.Frame(system).Entry.Q<GraphName>("name" + param);
        GraphShots.DoubleClick(paramName.Q<Label>());
        Assert.IsTrue(paramName.Editing);
        GraphShots.Enter(paramName.Field, "body");
        Assert.AreEqual("body", window.Doc.Get(param).Str("name"));
        // A local's, on the node that makes it, by F2 with the node selected
        var frame = board.Frame(system);
        board.SelectNode(frame, local, false);
        board.RenameSelection();
        var localName = board.Frame(system).Views[local].Q<GraphName>("local");
        Assert.IsTrue(localName.Editing, "F2 opens a selected node's name");
        GraphShots.Enter(localName.Field, "size");
        Assert.AreEqual("size", GraphDocument.NodeIn(board.Frame(system).Graph, local).Str("name"));
        window.Close();
    }

    // What the editor places goes into free space: a node asked for on a node, a node pasted or duplicated, a card
    // added where a card is
    [Test]
    public void WhatIsPlacedNeverLiesOnWhatsThere()
    {
        var doc = ScaleFile(out var component, out _, out var system, out _, out var set, out _);
        var path = Write("Free.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var frame = board.Frame(system);
        void NoneOverlap(string what)
        {
            frame = board.Frame(system);
            var rects = frame.Views.Values.Select(v => (v.Id, rect: new Rect(v.Shown, v.SizeNow))).ToList();
            foreach (var a in rects)
                foreach (var b in rects)
                    if (a.Id < b.Id) Assert.IsFalse(a.rect.Overlaps(b.rect), $"{what}: node {a.Id} at {a.rect} lies on {b.Id} at {b.rect}");
        }
        // Where the owner dropped a wire: on the Set
        var entry = new GraphSearchEntry { Title = "Break", Statement = true, Make = (d, g, at) => d.AddNode(g, "break", at.x, at.y) };
        var made = board.Insert(frame, entry, frame.Views[set].Shown + new Vector2(10, 10), null);
        Assert.IsNotNull(made);
        NoneOverlap("a node asked for on a node");
        // A copy of it, and one pasted where it is
        board.SelectNode(board.Frame(system), set, false);
        board.DuplicateSelection();
        NoneOverlap("a duplicate");
        board.SelectNode(board.Frame(system), set, false);
        board.CopySelection();
        frame = board.Frame(system);
        board.Paste(board.ToBoard(frame.At + frame.Views[set].Shown + new Vector2(5, 5)));
        NoneOverlap("a paste");
        // A card added where a card is
        var added = board.AddDeclaration("component", board.Card(component).At + new Vector2(10, 10));
        Assert.IsFalse(board.Card(added).World.Overlaps(board.Card(component).World), "a card added on a card goes beside it");
        Assert.IsFalse(board.Card(added).World.Overlaps(board.Frame(system).World));
        window.Close();
    }

    // One menu for every kind of thing: the same sections in the same order, the same words and keys, no options
    [Test]
    public void EveryThingsMenuIsTheSameMenu()
    {
        var doc = ScaleFile(out var component, out var field, out var system, out var param, out var set, out _);
        var path = Write("Menus.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        var frame = board.Frame(system);
        var menus = new Dictionary<string, List<GraphOption>>
        {
            ["a card"] = GraphMenu.ForItem(board.Card(component)),
            ["a frame"] = GraphMenu.ForItem(frame),
            ["a node"] = GraphMenu.ForNode(frame.Views[set]),
            ["a field"] = GraphMenu.ForRow(board.Card(component), field),
            ["a parameter"] = GraphMenu.ForRow(frame, param),
        };
        string Clip(List<GraphOption> menu) => string.Join(", ", menu.Where(o => (o.Data as string) == GraphMenu.Clipboard).Select(o => o.Title + " " + o.Detail));
        foreach (var pair in menus)
        {
            var sections = pair.Value.Where(o => !o.Separator).Select(o => (string)o.Data).Distinct().Select(s => Array.IndexOf(GraphMenu.Sections, s)).ToList();
            Assert.IsTrue(sections.All(i => i >= 0), pair.Key);
            CollectionAssert.IsOrdered(sections, $"{pair.Key}'s menu: added, Rename, the clipboard, Note, in that order");
            Assert.IsFalse(pair.Value.Any(o => o.Checked != null), $"{pair.Key}'s menu has no options: they're in Details");
            Assert.IsFalse(pair.Value.Any(o => !o.Separator && (o.Title.StartsWith("Remove") || o.Title.StartsWith("Take it away"))), $"{pair.Key}: Delete, never Remove");
            Assert.AreEqual("Cut Ctrl+X, Copy Ctrl+C, Paste Ctrl+V, Duplicate Ctrl+D, Delete Del", Clip(pair.Value), pair.Key);
            Assert.AreEqual(GraphSchema.KeyInfo("comment").Label + "…", pair.Value.Last().Title, $"{pair.Key}'s ends with its note");
        }
        foreach (var named in new[] { "a card", "a frame", "a field", "a parameter" })
            Assert.AreEqual("F2", menus[named].First(o => o.Title == GraphMenu.RenameWord).Detail, named);
        Assert.IsFalse(menus["a node"].Any(o => o.Title == GraphMenu.RenameWord), "a Set has no name to change");
        Assert.AreEqual(GraphMenu.AddA(GraphSchema.MemberTitle("field")), menus["a card"][0].Title, "a card's first: its rows");
        Assert.IsTrue(menus["a card"].Any(o => o.Title == GraphMenu.AddMember("method")));
        CollectionAssert.AreEqual(new[] { "Add a node…", "Add a note box", "Add what it needs…" }, menus["a frame"].Where(o => (o.Data as string) == GraphMenu.Add).Select(o => o.Title), "a system's adds");
        Assert.AreEqual("Space", menus["a frame"][0].Detail);
        // A pin's own: break its links, pick what goes in it, work it out
        CollectionAssert.AreEqual(new[] { "Break links", "Pick a value…", "Work it out…", "Empty it" }, GraphMenu.ForPin(frame.Views[set].Input("target")).Where(o => !o.Separator).Select(o => o.Title));
        CollectionAssert.AreEqual(new[] { "Break links", "Add what happens next…" }, GraphMenu.ForPin(frame.Views[set].Output("next")).Where(o => !o.Separator).Select(o => o.Title));
        // Copy and paste a field onto the card: another of it, named for itself; Delete from the menu takes it away
        menus["a field"].First(o => o.Title == "Copy").Pick();
        GraphMenu.ForItem(board.Card(component)).First(o => o.Title == "Paste").Pick();
        var members = window.Doc.Get(component).Arr("members").Items;
        CollectionAssert.AreEqual(new[] { "frequency", "frequency2" }, members.Select(m => m.Str("name")));
        GraphMenu.ForRow(board.Card(component), members[1].Wire("id")).First(o => o.Title == GraphMenu.DeleteWord).Pick();
        Assert.AreEqual(1, window.Doc.Get(component).Arr("members").Items.Count);
        // Deleting the card from its menu, and back
        GraphMenu.ForItem(board.Card(component)).First(o => o.Title == GraphMenu.DeleteWord).Pick();
        Assert.IsNull(window.Doc.Find(component));
        Undo.PerformUndo();
        Assert.IsNotNull(window.Doc.Find(component));
        window.Close();
    }

    // Details shows what's selected, and of it only its kind's options: as ticks with their help, the rare ones in
    // Advanced (closed); a field's name, type and starting value; a node's own flags; the file's own with nothing
    [Test]
    public void DetailsShowOnlyTheKindsOptions()
    {
        var doc = ScaleFile(out var component, out var field, out var system, out var param, out _, out var local);
        var path = Write("Details.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var board = window.Board;
        window.ShowDetails(true);
        board.ClearSelection();
        Assert.AreEqual("file", window.Details.Showing);
        Assert.IsNotNull(window.Details.Q<TextField>("namespace"), "with nothing selected, the file's own");
        // A system: its kind's options, and nothing else
        board.SelectItem(board.Frame(system), false);
        Assert.AreEqual("item:" + system, window.Details.Showing);
        var expected = GraphSchema.Modifiers("system", false).Concat(new[] { "mut", "extern" }.Where(k => GraphSchema.HasKey("system", false, k))).ToList();
        CollectionAssert.AreEquivalent(expected, Ticks(window.Details));
        Assert.IsFalse(window.Details.Q<Foldout>("advanced").value, "Advanced is closed");
        Assert.IsTrue(window.Details.Query<Label>(className: "tg-details-help").ToList().Any(l => l.text == GraphSchema.ModifierInfo("dev").Help), "each option with its help under it");
        // Ticking one is an edit
        window.Details.Q<Toggle>("tick:dev").value = true;
        CollectionAssert.Contains(GraphLists.Strings(window.Doc.Get(system).Arr("modifiers")).ToList(), "dev");
        Undo.PerformUndo();
        Assert.IsNull(window.Doc.Get(system).Arr("modifiers"));
        // A component: its own
        board.SelectItem(board.Card(component), false);
        CollectionAssert.AreEquivalent(GraphSchema.Modifiers("component", false), Ticks(window.Details));
        // A field: its name, type, starting value (typed or worked out), This machine only
        board.SelectRow(board.Card(component), field);
        Assert.AreEqual("row:" + field, window.Details.Showing);
        CollectionAssert.AreEquivalent(new[] { "local" }, Ticks(window.Details));
        Assert.AreEqual("frequency", window.Details.Q<TextField>("name").value);
        Assert.IsNotNull(window.Details.Q<Button>("work-out"), "its starting value can be worked out");
        window.Details.Q<TextField>("name").value = "speed";
        Assert.AreEqual("speed", window.Doc.Get(field).Str("name"), "renamed from Details");
        // A parameter: how it's taken, and its own options
        board.SelectRow(board.Frame(system), param);
        Assert.AreEqual("row:" + param, window.Details.Showing);
        CollectionAssert.AreEquivalent(new[] { "local", "verified", "previous" }, Ticks(window.Details));
        // A node: its own flags alone, and its note
        board.SelectNode(board.Frame(system), local, false);
        Assert.AreEqual("node:" + local, window.Details.Showing);
        CollectionAssert.AreEquivalent(GraphSchema.Spec("var").Keys.Where(GraphSchema.IsFlag), Ticks(window.Details));
        window.Details.Q<TextField>("note").value = "How big";
        Assert.AreEqual("How big", GraphDocument.NodeIn(board.Frame(system).Graph, local).Str("comment"));
        // Closed, it stays closed for the next window
        window.ShowDetails(false);
        Assert.IsNull(window.Details);
        window.Close();
        window = TideGraphWindow.Open(path);
        Assert.IsNull(window.Details, "it stays as it was left");
        window.ShowDetails(true);
        window.Close();
    }

    // My game lists the file by the schema's groups, finds by name, renames, and adds one of a group's kinds
    [Test]
    public void MyGameListsTheFileByGroups()
    {
        var doc = ScaleFile(out var component, out _, out var system, out _, out _, out _);
        var speed = doc.NewDecl("const", "Speed");
        doc.Decls.Items.Add(speed);
        doc.Reindex();
        var path = Write("Mine.tidegraph", doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        window.ShowMyGame(true);
        var mine = window.MyGame;
        Assert.IsNotNull(mine);
        CollectionAssert.AreEqual(GraphSchema.Groups.Select(g => g.Title.ToUpperInvariant()), mine.Groups, "by the schema's groups");
        var titles = mine.Shown.Select(s => s.title).ToList();
        Assert.Less(titles.IndexOf("TestFromGraph"), titles.IndexOf("ScaleTest"), "in the groups' order");
        Assert.Less(titles.IndexOf("ScaleTest"), titles.IndexOf("Speed"));
        // Found by name
        mine.Type("scale");
        CollectionAssert.AreEqual(new[] { "ScaleTest" }, mine.Shown.Select(s => s.title));
        mine.Type("");
        // Renamed there, as on the board
        mine.Q<GraphName>("name" + component).Commit("Wobble");
        Assert.AreEqual("Wobble", window.Doc.Get(component).Str("name"));
        // Its group's "+" offers the group's kinds, and adds one
        GraphShots.Click(window.MyGame.Q<Button>("add:Data"));
        var kinds = window.Popup as GraphOptionList;
        Assert.IsNotNull(kinds);
        CollectionAssert.AreEqual(GraphSchema.DeclKinds.Where(k => GraphSchema.DeclGroup(k) == "Data").Select(GraphSchema.DeclTitle), kinds.Shown.Select(o => o.Title));
        var count = window.Doc.Decls.Items.Count;
        Assert.IsTrue(kinds.Pick(GraphSchema.DeclTitle("event")));
        Assert.AreEqual(count + 1, window.Doc.Decls.Items.Count);
        Assert.IsTrue(window.MyGame.Shown.Any(s => s.title == window.Doc.Decls.Items.Last().Str("name")), "and it's listed");
        window.Close();
    }

    // Both of the editor's themes build the board, with Unity's own variables: the light one too
    [Test]
    public void TheBoardBuildsInBothThemes()
    {
        var b = new Body();
        b.Run(b.N("return"));
        var path = Write("Themes.tidegraph", b.Doc.Text);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        foreach (var light in new[] { true, false })
        {
            window.ForceTheme(light);
            Assert.AreEqual(light, window.Light);
            Assert.AreEqual(light, window.rootVisualElement.Q(className: "tg-root").ClassListContains("tg-light"));
            Assert.IsNotNull(window.Board.Frame(b.Function.Wire("id")));
        }
        window.ForceTheme(null);
        window.Close();
    }

    // A file that changes on disk is read again, when nothing in the window is unsaved
    [UnityTest]
    public IEnumerator AFileChangedOnDiskIsReadAgain()
    {
        var path = Write("Changed.tidegraph", TideGraphImporter.EmptyText);
        using var logged = new Logged();
        var window = TideGraphWindow.Open(path);
        var b = new Body();
        b.Run(b.N("break"));
        File.WriteAllText(path, b.Doc.Text);
        File.SetLastWriteTimeUtc(path, DateTime.UtcNow.AddSeconds(5));
        for (var clock = System.Diagnostics.Stopwatch.StartNew(); window.Doc.Decls.Items.Count == 0 && clock.Elapsed.TotalSeconds < 10;) yield return null;
        Assert.AreEqual(b.Doc.Text, window.Doc.Text);
        Assert.IsFalse(window.Dirty);
        Assert.IsNotNull(window.Board.Frame(b.Function.Wire("id")), "and shown");
        window.Close();
    }
}
