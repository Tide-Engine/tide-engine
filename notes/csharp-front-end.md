# C# as a front end

Game code written in C#, lowered to Tide by Roslyn, so people coming from Unity (and later Godot's C#) don't have to learn Tide's syntax first. Tide stays the language: the C# a game writes is a spelling of it, checked by Tide's rules, compiled by tidec like any `.tide` file.

Status (2026-12-01): a design the owner agreed to piece by piece, plus a prototype in `compiler/csharp/` that lowers the C# spelling of `docs/examples/first-game.tide`. Nothing user-facing: no docs page, no CMake target, no CI job, nothing in the Unity package. Decided points are the owner's; Proposed points are Claude's picks awaiting the owner; Open points have no answer yet.

Earlier context: compiling Tide *to* C# (the simulation running in .NET) was rejected the same day (it costs the C speed, cross-runtime determinism and the WebAssembly hosting sandbox, and changes nothing users write). Visual scripting (`notes/visual-scripting.md`) answered the same worry ("the Tide language might scare some people") with graphs; this is the text answer.

## Decided (owner, 2026-12-01)

- **Burst-style.** Game C# is ordinary C# that Unity compiles. Marked entry points, and every method they reach, are lowered to Tide; the rest stays plain C#. Errors appear only on lowered paths, with the call chain ("`Damage.Apply` → `Util.Log` → `Console.WriteLine` isn't available in match code").
- **Scope of the final version** (2026-12-01, later): "Language + Unity": all reasonable Tide in the C# front end, and usable in Unity (the analyzer and quick fixes in `com.tide.unity`, the defaults weaver, `tide unity` building the lowered C#).
- **A query is a row struct** (owner's pick over named tuples): `struct FighterRow : IRow { public Entity entity; public Body body; }`, taken as `Query<FighterRow> fighters`. See the Spelling reference.
- **Failable functions return `Result<T, E>`**; `T?` is C#'s own nullable. See the Spelling reference.
- **Data types are structs with marker interfaces**, plain names in the `Tide` namespace, no prefix: `IComponent`, `ISingleton`, `IEvent`, `IInput`, `IScene`, `IRow`. Where a name meets another (`System.ComponentModel.IComponent`), C#'s ambiguity error makes the script write `Tide.IComponent`: the owner's rule for names Tide and Unity share (`notes/unity.md`). A class implementing one is an error with a "make it a struct" fix (a class shares on copy, which no Tide value does); boxing one to its interface in lowered code is an error.
- **Everything that runs is a static method with an attribute**: `[System]`, `[On]` (event handlers), `[View]`, `[Command]`, `[Vert]`, `[Frag]`, `[Compute]`. The owner rejected a struct per system (`struct Move : ISystem { void Execute(...) }`): "i dont like having to create a struct every time, i prefer the attributes". Helpers stay plain static methods, lowered when reached. Attributes that make no sense together (`[System]` with `[On]`, a filter on a method that runs for no entity, a handler without an event parameter) are errors.
- **`[Local]`** marks local state, on a struct (a local singleton or component) or on a field (a local field of a match component or singleton).
- **Collections mean what C# says, or don't compile.** Lists can't be shared references in the match (each lives in its owner's heap; the schedule and freeing rely on one owner), so:
  - a local initialized from a field (`var items = bag.items; items.Add(x);`) is a borrow of that field, as an `Edit` name or a `mut` parameter is: same result as C#;
  - passing a list to a method that changes it is a `mut` parameter: same result;
  - a store that would make two places share one list (`a.items = b.items;`) is an error whose fix is the copy, `new List<int>(b.items)`;
  - changing a list through a copy of the struct holding it (`var s2 = s1; s2.items.Add(x);`) is an error;
  - `bags[i].parts.Add(x)` needs the spec's Open item "changing a list inside a struct element where it is", an error until that's built.
- **Denials guide.** Being refused "normal" C# is the main annoyance this design causes, so every diagnostic says what's wrong in C# terms, why Tide differs (snapshots, rollback, determinism, threads) in one sentence, and the rewrite, as an IDE quick fix (a Roslyn code fix, which can also attach to the C# compiler's own errors) with a link to a page for its ID. "Hold both hands."
- **Unity's APIs are translated**: all of `Mathf`, `Vector2/3/4`, `Vector2Int/3Int`, `Quaternion`, `Color`, Unity.Mathematics (`math`, `float2..4`, `quaternion`, `Random`). Each keeps Unity's behavior (thresholds, Euler order, constants such as `Color.yellow`'s exact value) with Tide's deterministic math underneath. A coverage test reflects over every public member: each is mapped or refused with a reason, so a new Unity version's members fail the test until decided. `UnityEngine.Random` (global state outside the match) is refused, pointing at Tide's `Random`.
- **Plain C# may call lowered code only where it behaves the same**: pure helpers yes (mapped math can differ from Tide's in the last bits there, which views don't care about); anything reaching `Spawn`, `Send`, `Destroy`, `World` or an entity is an error naming the chain; systems and handlers are never called directly; commands submit (an IL rewrite, later).
- **C# 9 is the baseline**, Unity's supported version. Unity's generated projects say `LangVersion 9.0` on 6000.6.
  - Field defaults are `[Default(20f)] public float radius;`, the value checked against the field's type (one number per component for vectors). Filters are `[With(typeof(Owner))]`.
  - Newer C# is suggested, never required: the package offers a `csc.rsp` (`-langversion:12`, pinned) once, in Tide's settings. There, `public float radius = 20;` with `public Body() { }` and `[With<Owner>]` are accepted too, and `[Default]` still is (a quick fix converts it). On C# 9, the compiler's own "feature not available" errors get quick fixes to the C# 9 spelling.
  - The defaults weaver (below) runs in both modes, so switching the language version never changes a result.
  - Docs show the C# 9 spelling first ("since its universal"), the newer one as a note.
- **IL2CPP has to work.** Everything above was run in an IL2CPP player (Experiments).
- **Steps:** 1. components, inputs, systems, handlers, events, spawning; 2. views and `Draw`; 3. shaders (definitely wanted, not optional).

## Proposed (Claude's picks)

- **Access.** `ref T` is `mut`; `in T` or a plain value is a read. A struct method is `mut` when it writes a field (C#'s default allows it; Tide's default is read-only).
- **The entity.** An `Entity entity` parameter is Tide's `this` (Entities' `IJobEntity` does the same); a static method has no `this`.
- **Handlers.** The first parameter whose type is an event (an `IEvent`, or `Spawned`, `Destroyed`, `PlayerJoined`...) is the event handled. One the body never reads is written without a name in Tide (`event(Spawned) Setup(with Main)`).
- **Spawning and sending** are statics of `Tide.Match` (`using static Tide.Match;`): `Spawn(new Body { ... }, new Ball())`, `Send(new Bounced { ... })`, `entity.Send(...)`, `entity.Destroy()`.
- **Views come in two layers**, reading the same structs:
  - MonoBehaviours: plain C#, Unity's rendering, no restrictions;
  - `[View]` methods: lowered, `Draw`/`GUI`/Tide's rendering packages, native and parallel, blended and `verified` values, recorded into Unity's pipeline by the existing `TideRender`, and runnable on Tide's own players without Unity.
  Inside a `[View]` only lowerable code is allowed (`Debug.DrawLine` → "use `Draw.Line`, or draw this from a MonoBehaviour"). `Time.deltaTime` maps to `Frame.dt` in a view and is an error pointing at the tick's `Time.dt` in match code.
- **Shaders are attribute methods with Tide's parameters.** `[Vert] static void Wave(ref RibbonVertex vertex, in Ribbon ribbon)`, `[Frag] static void Stripes(in RibbonVertex vertex, out Color color, in Ribbon ribbon, in Tint tint)`, `[Compute] static void Blur(int2 id, in BlurSettings s)`.
  - Leading parameters are fixed by the kind; the rest are bound by type from the drawing view, as in Tide: components of its entity, singletons, `Time`, textures.
  - A parameter of another struct type is the draw's per-draw values struct, passed last: `Draw.Mesh(v, i, ..., new Tint { brightness = 2 })`.
  - A draw names a shader with a source-generated handle on C# 9 (`TideShaders.Stripes`, typed by its vertex, so the C# compiler checks the match; a rename leaves call sites as compile errors with a fix), and with the method group on C# 10+ (`Draw.Mesh(v, i, Wave, Stripes)`, through `Delegate` parameters). `nameof(Stripes)` was the other C# 9 option.
  - Considered and set aside: binding fields set at each draw (`new Wave { ribbon = r }`), `[FromView]` fields, a `Singleton<T>.Value` accessor (an implicit lookup, which Tide's rules refuse helpers), and job-style shader structs with their own `Execute`, which the owner liked until systems went the attribute way.
- **Defaults weaver details** (Experiments has what was run):
  - every `initobj` of a struct with defaults (`new Body()`, `new Body { ... }`, `default(Body)`) becomes a call that zeroes and writes them, nested structs included. That's Tide's meaning of `default` for a struct (spec, Default values);
  - on C# 10+, an explicit constructor is the C# spelling, and the weaver turns `default(Body)` into a call of it, so `default` doesn't differ between modes;
  - gaps: a class field initializer `= new Body()` (the compiler emits nothing to rewrite: add the init to the class's constructors), generic `new T()`/`default(T)` (rewrite to a generic helper that applies defaults only when `T` has some, one cached check per type), arrays (zeroed by the runtime: `new Body[n]` is an error with a fill fix), reflection and precompiled DLLs (rare; zeros);
  - Unity's serializer and `JsonUtility` skip constructors: a serialized field of such a type gets an initializer from the analyzer's fix; `JsonUtility` of a struct with an explicit constructor (C# 10+ mode only) is flagged, as it throws.
- **Ordering** (the owner raised it; nothing asked yet). Tide's attributes, as C# attributes: `[Stage(Stages.Physics, 10)]`; `[Before(nameof(Move))]`, `[After(nameof(Physics.Step))]` for declarations, where `nameof` makes the C# compiler check the name exists and IDE renames follow it; `[Before(Render2D.Stages.Prepare)]` for a phase, an enum member. The analyzer resolves names to declarations and reports one that names several.

## Spelling reference (2026-12-01)

The whole mapping, Tide on the left. Rows marked (owner) are decided; the rest are Claude's picks, awaiting the owner, built so the final version covers reasonable Tide. Where Tide already follows C# (enums, `switch` statements and expressions, `for`/`foreach`/`while`, `break`/`continue`, interpolation and its formats, `out`, named and default arguments, overloads, `?:`, `??` on `T?`), the C# is the Tide and lowers unchanged.

**Files and declarations**

| Tide | C# |
|---|---|
| `namespace Combat { ... }` | `namespace Combat { ... }`. Classes are containers only: their members lower into the namespace (two with one name are an error that names both). |
| `component`, `singleton`, `event`, `input`, `scene` (owner) | `struct X : IComponent` / `ISingleton` / `IEvent` / `IInput` / `IScene` |
| `struct` | a plain struct, lowered when lowered code reaches it |
| `local singleton`, a local component, `local event` (owner) | `[Local]` on the struct |
| `local` field (owner) | `[Local]` on the field |
| a field's default | `[Default(20f)]` (owner); on C# 10+ also `= 20` with a constructor |
| `[Position]`, `[Clamp(-1, 1)]`, `[Min(0)]`, `[Channel(...)]`, `[Unordered]`, `[NativeName(...)]`, `[Linear]`, any Tide attribute | the same attribute, from `Tide` |
| `enum Voxel : byte { ... }` | the same |
| `const int MAX = 100;` | `public const int MAX = 100;` in a static class; `static readonly` for values C# can't make `const` (vectors, lists) |
| `settings { title = "Asteroids"; tickRate = 30; }` | `[assembly: Settings(title = "Asteroids", tickRate = 30)]` |
| `asset Grid2<Color> hero = "art/hero.png";` | `[Asset("art/hero.png")] public static readonly Grid2<Color> hero;` |
| `extern float Noise(...)` with `[NativeName("stb_noise")]` | `[DllImport("__Internal", EntryPoint = "stb_noise")] static extern float Noise(...)` (the library name is unused: tide links the game's C) |
| `int[8] lanes` | `[Length(8)] public int[] lanes` |
| `Grid2<int>`, `Grid3<T>` | `Grid2<int>`, `Grid3<T>` from `Tide` |
| `List<T>`, `Map<K, V>`, `Set<K>` | `List<T>`, `Dictionary<K, V>`, `HashSet<K>` (collections rules above) |
| `T?` (owner) | C#'s `T?` |

**Code**

| Tide | C# |
|---|---|
| `system`, `event(...)`, `view` (owner) | `[System]`, `[On]`, `[View]` static methods |
| `local event(Hit hit) Show(...)` | `[On, Local]` |
| `local event(verified Died died)` | `[On, Local] static void Show([Verified] Died died, ...)` |
| `async event(...)`, `async int F()` | `[On] static async TideTask F(...)`, `static async TideTask<int> F()`; `await Wait.Seconds(1)` |
| `command(string name) Rename(mut Name mine, PlayerID sender)` | `[Command] static void Rename(string name, ref Name mine, [Sender] PlayerID sender)`: the payload is the parameters that aren't components, singletons, rows, `World` or `[Sender]` |
| calling a command, `Rename("Ada")`, `entity.Rename("Ada")` | a source generator writes `TideCommands.Rename(string name)` and `entity.Rename(...)`; with `using static TideCommands;` it's `Rename("Ada")`. In Unity's plain C# the same call submits it. |
| `mut T x` / `T x` | `ref T x` / `in T x` or `T x` |
| `this` (the entity) | an `Entity entity` parameter (`LocalEntity` for local code) |
| `with X`, `without X` | `[With(typeof(X))]`, `[Without(typeof(X))]` on the method |
| `with ownership`, `without ownership` | `[WithOwnership]`, `[WithoutOwnership]` |
| `mut local Spark spark` | `[Local] ref Spark spark` |
| `[Stage(Stages.Physics, 10)]`, `[Before(X)]`, `[After(X)]` | the same attributes; a declaration is named with `nameof(X)`, a phase with its enum member |
| `query (Body body, with Fighter) fighters` (owner) | `[With(typeof(Fighter))] public struct FighterRow : IRow { public Entity entity; public Body body; }` and `Query<FighterRow> fighters`. Fields are the bindings (`entity` is the row's handle, optional); filters go on the row struct; `[Previous]` and `[Verified]` go on a field; a helper borrows with the same parameter type. |
| `foreach (var f in fighters)` | the same; `f.body`, `f.entity` |
| `parallel (var f in fighters)` | `Parallel.ForEach(fighters, f => { ... })` |
| `parallel (var i in items by 2 offset o)` | `Parallel.For(items, i => { ... }, by: 2, offset: o)`, a list's index or a grid's place |
| `indexed foreach`, `indexed parallel` | `foreach (var o in others.Indexed())`, `Parallel.ForEach(others.Indexed(), ...)` |
| `World world`, `mut World world` | `World world`, `ref World world`; `Get<T>`, `Has<T>`, `TryGet<T>(e, out var h)`, `Set<T>`, `GetPrevious<T>`... as Tide |
| `world.Edit<Health>(target, health) { ... }` | `world.Edit(target, (ref Health health) => { ... })` |
| `Spawn(...)`, `e.Add(X { })`, `e.Remove(X)`, `e.Destroy()`, `Send(...)`, `e.Send(...)` | `Spawn(...)` (`using static Tide.Match;`), `e.Add(new X { })`, `e.Remove<X>()`, `e.Destroy()`, `Send(...)`, `e.Send(...)` |
| `local Spawn(...)` | `Local.Spawn(...)` |
| `Scene.Load(...)`, `Session.Open()`, `Debug.Log(...)` and the rest of Tide's built-ins | the same names, from `Tide` (generated from tidec's own tables) |
| a function, a method, `mut` method | a static method; an instance method of the struct, `mut` when it writes the struct's fields |
| a property | a C# property with `get`/`set` |
| `Money operator +(Money a, Money b)` | `public static Money operator +(Money a, Money b)` |
| `T Max<T>(T a, T b) where T : comparable` | `static T Max<T>(T a, T b) where T : IComparable<T>` (`comparable`); Tide's `has` constraints are Open |
| `Func<int, int>`, a lambda | `Func<int, int>`, a lambda |
| a call that takes a block, `Section("Audio") { ... }`, `GUILayout.Area(anchor) { ... }` | the last argument a lambda: `Section("Audio", () => { ... })`; or, for a built-in, a scope: `using (GUILayout.Area(anchor)) { ... }`. A lambda can't use a `ref` or `in` parameter (C#'s CS1628), a scope's body can |
| `items.Sort(a, b) { return a.x < b.x; }` | `items.Sort((a, b) => a.x.CompareTo(b.x))` (before when negative) |
| `int(x)`, `Phase(n)` | `(int)x`, `(Phase)n` |
| `int Parse(string s) fails ParseError`, `fail e;` (owner) | `static Result<int, ParseError> Parse(string s)`, `return Fail(e);`; with no value, `Result<ParseError>` |
| `try F()`, `F() ?? 0`, `F()!`, `is int v`, `is ParseError why`, `is ParseError.Empty` (owner) | `F().Try()`, `F().Or(0)`, `F().OrDefault()`, `F().TryGet(out var v)`, `F().Failed(out var why)`, `F().Is(ParseError.Empty)` |
| `[Vert]`, `[Frag]`, `[Compute]` (owner) | as in Proposed, with `TideShaders.X` handles from the source generator on C# 9 |
| `#if TIDE_0_3_OR_NEWER` | the same: C#'s preprocessor, with Tide's symbols defined |

**Types and Unity's own**

- Tide's C# API uses Unity.Mathematics' types where Tide has the same (`float2..4`, `int2..4`, `bool2..4`, `quaternion`, `float2x2..float4x4`), whose names and formulas Tide follows already. `UnityEngine.Vector2/3/4`, `Vector2Int/3Int`, `Quaternion` and `Matrix4x4` convert to them implicitly, as Unity.Mathematics does. `Color` and `Rect` are `UnityEngine`'s.
- A game can compute with either. Unity.Mathematics' `math` lowers to Tide's `Math`, one to one. `Mathf` and `Vector*` members lower with Unity's behavior (the helpers listed under Prototype). Each one is mapped or refused with a reason; the coverage test enforces that.
- **Rolls**: Tide's rolls on the type (`Random.NextInt(6)`, Decided in the spec) can't sit beside the generator's instance methods on one C# struct. In Tide code, UnityEngine's static `Random` is them: `Random.Range(1, 7)` is `Random.NextInt(1, 7)` (both leave the max out), `Random.Range(0f, 1f)` is `Random.NextFloat(0, 1)` (Unity's may give the max), `value`, `onUnitSphere` and `rotation` the matching rolls. Its state outside the match never comes into it: the run's own generator does, the same on every machine. A sequence of the game's is a `Tide.Random` value. Claude's pick.
- Where Unity's behavior and Tide's forgiving math differ on bad values (`math.normalize` of zero is NaN in Unity.Mathematics, zero in Tide), Tide's wins. NaN in the simulation is a bug (AGENTS.md, Determinism).
- Refused, each with its fix: `class` data, statics that change, `try`/`catch`/`throw`, `lock`, `goto`, `do ... while` (Tide has none yet), local functions, LINQ, reflection, `System.Math` (double math through .NET: use `math` or `Mathf`), `UnityEngine.Time` in match code (`Time.dt` is the tick's), `this` as a whole struct value.

## Open

- **Where lowering runs in Unity**, picked for the build: the analyzer, inside Unity's compile, both reports (the IDE and the Console see the same errors) and, only there (Unity's compile passes its own additional file; an IDE's doesn't), writes each assembly's Tide into `Library/Tide/csharp/`, which `tide unity` builds with the project's `.tide` files. The alternative is an editor script after compilation with Roslyn shipped in the package.
- **C# and `.tide` together**: a project can have both. C# reaches Tide declarations through the C# `tide unity` already generates for them, and the lowering names them as they are.
- Not in the final version, each still written in `.tide` beside the C#: generics' Tide-only constraints (`V has float3 normal`, `V { }` of a type parameter), `mut` query bindings of local fields, audio declarations, build code, JSON, the server's store, local workers, shards, mods (`virtual`/`override`), dev tools.
- Godot: its C# could use the same front end; GDScript's dynamic typing doesn't fit a language that specializes everything at compile time (typed GDScript only, not planned).

## Experiments (2026-12-01, Unity 6000.6.0f1)

All in a scratch project, batch mode with `-nographics`; nothing kept.

- **An asmdef whose `defineConstraints` are never defined** makes Unity skip its files: no dll, absent from `CompilationPipeline.GetAssemblies`, and `Assembly-CSharp` using a type from it fails with CS0246. Editing a file in it still requests a compile and reloads the domain in batch mode (about 1.6 s), so it saves the compile, not the reload; the normal editor wasn't measured (on a hidden desktop it stopped after one update, likely a dialog). The Rider and Visual Studio packages list an empty project for it (no sources, no references) in the `.sln`, and `AssetPostprocessor.OnGeneratedCSProject` can add its files. This was for whole files of Tide-only C#, the model not taken.
- **`-langversion:latest` in a `csc.rsp` next to an asmdef** works under Mono and IL2CPP, and the generated `.csproj` follows it: field initializers with `public Body() { }` (`new()` and initializers 20, `default` and arrays 0), generic `new T()` and `Activator.CreateInstance` running the constructor (20), C# 11 generic attributes read back by reflection, C# 12 collection expressions. Features the runtime lacks are compile errors, not silent: `ref` fields (CS9064), static abstract interface members (CS8919), `record`/`init` (CS0518, no `IsExternalInit`). Unity's serializer skips the constructor (a serialized field gets 0), and `JsonUtility.FromJson` of a struct with an explicit constructor throws `NullReferenceException`.
- **The defaults weaver** (an `ILPostProcessor`, Mono.Cecil from `com.unity.nuget.mono-cecil` 1.11.6) rewrote `initobj` of structs with `[Default]` fields. Results were identical in the Mono editor and a Windows IL2CPP player: `new()`, initializers, `default`, a value passed as an argument and a nested struct's field got their defaults; arrays, a class field initializer and generic `new T()` stayed 0. Its assembly must be named `Unity.*.CodeGen`, or it doesn't get `Unity.CompilationPipeline.Common` (Mirror names its weaver so for the same reason). Burst's post-processor runs after it, so Burst code would see woven code too.

## The lowering (`compiler/csharp/`)

.NET projects beside tidec. The engine's build needs no .NET; CTest's `tide_csharp` runs their tests where a .NET 8 SDK is installed (`compiler/tests/csharp_test.cmake`).

- `Lowering/` (`Tide.CSharp`, netstandard2.0, Roslyn 4.8, so it runs inside Unity's compile): `Lowerer.Lower(Compilation)` gives the Tide text, the diagnostics (`TCS0xxx`, at C# locations) and `Sources`, the C# each Tide line came from (`SourceOf(line)`), so what tidec says of the lowered file is said at the C# line. Split by what it lowers:
  - `Lowerer.cs`: output by Tide namespace (a C# namespace is one; classes are only containers, so two members of one name in a namespace are TCS0019), and what's reached;
  - `Lowerer.Declarations.cs`: marked structs as components, singletons, events, inputs and scenes, their fields (`[Default]`, C# 10 initializers, `[Length]` arrays, Tide's own attributes copied), methods (`mut` when they write the struct's fields), properties (auto-properties are fields), operators; enums, constants, assets, settings. Equals/GetHashCode overrides C# asks for beside `==` are left out;
  - `Lowerer.Code.cs`: systems, handlers (`[Local]`, `[Verified]`, `async`), views, commands (payload and bindings; a missing `[Sender]` is TCS0036), shaders, functions and C functions (`[DllImport]`'s EntryPoint as `[NativeName]`); what Tide hands code (components, singletons, the input, `Time`/`Session`/`Devices`, `World`, `Query<Row>` as `query (...)` from the row struct's fields and filters); generics (`IComparable<T>` is `comparable`); which locals change (`mut var`) and which parameters code writes that Tide hands read-only;
  - `Lowerer.Statements.cs`: statements (`switch`, loops, `indexed foreach` from `.Indexed()`), calls with a lambda block (`world.Edit`, `Sort` with C#'s comparison as Tide's bool, `Parallel.ForEach`/`For`, any function or built-in whose last parameter is an `Action`), `using (Scope)` blocks, results' statements (`try F();`, `F()!;`), and the collections rules (TCS0400 a borrowed list pointed elsewhere, TCS0401 changing a list through a struct's copy, TCS0402 two places sharing one list), Funcs kept in match code (TCS0404);
  - `Lowerer.Expressions.cs`: names (a borrowed local is its place, an `Entity` parameter is `this`, constants and enums reached and qualified across namespaces), calls, values made (`new List<T>()` is `[]`, a copy constructor the copy), casts as `int(x)`, interpolation, switch expressions, `is` patterns, typed lambdas (`(float x) => ...`), `await`; floats keep a fraction (`1e9f` is `1000000000.0`);
  - `Lowerer.Library.cs`: .NET's text, lists, maps, sets, nullables and `CompareTo`, each method Tide has mapped and the rest refused by name; results (`Try`, `Or`, `OrDefault`, `TryGet`, `Failed`, `Is`); `Local.Spawn`, `Remove<T>()`, generated commands and shader handles;
  - `Lowerer.Unity.cs`: UnityEngine's vectors, `Quaternion`, `Color` constants (Unity's values), `Mathf` (Unity's behavior through helpers written once into the output: `UnityVector2Normalized`, `UnityMathfSign`, `UnityMathfClamp`, `UnityMathfLerp`, `UnityMathfInverseLerp`, `UnityMathfMoveTowards`, `UnityMathfRepeat`, `UnityMathfApproximately`, vector `==` within 1e-5), `Time.deltaTime` as `Frame.dt` in local code; Unity.Mathematics' `math` one to one, each name checked against the generated `Tide.Math`, and only the quaternion and matrix statics Tide has;
  - `Lowerer.Types.cs`: C#'s types as Tide's.
- `Lowering/Generator.cs`: an incremental source generator in the same assembly (so Unity's compile and tide-cs both run it): `TideCommands` per namespace (each command's call, and on an entity) and `TideShaders` (typed handles). The calls go through `Tide.Commands.Submit`, whose `Sink` the Unity integration sets. Inside the class declaring a command, C# finds the method itself first: call `TideCommands.Rename(...)` there.
- `CodeFixes/` (`Tide.CSharp.CodeFixes`, with the workspace API, which IDEs load and compilers don't need): a private field made public, a class made a struct, a method made static, a command given `[Sender] PlayerID sender`, a shared list copied, C#'s ambiguous name (CS0104) given a using alias for Tide's or Unity's, a struct field's initializer on C# 9 (CS8773) made `[Default(...)]`.
- `Api/`, `UnityStubs/`, `MathematicsStubs/`: the package's `Runtime/Api/` compiled outside Unity (as C# 11, which its own `csc.rsp` says in Unity, for `[With<T>]`), against stand-ins for UnityEngine and Unity.Mathematics.
- `Cli/` (`tide-cs`): `tide-cs <file.cs or folder>... [-o out.tide] [--expect file [--update]] [--tidec <tidec>] [--expect-errors]`, `--tests <folder>`, `--fixes <folder>`. It compiles as Unity does (C# 9 unless a `csc.rsp` beside the sources says `-langversion:`), runs the generator, then lowers; with `--tidec`, the output must compile with no warning, and tidec's lines are mapped back to C#.

Tests (`tests/`, each folder one; `tests/examples/` and `tests/pending/` apart):

- `first-game` (Unity's Vector2: its C matches `docs/examples/first-game.tide`'s but for `UnityVector2Normalized` and Unity's colors), `language` (most of the reference), `more` (ordering phases, C functions, local entities, indexed loops, out and named arguments, blocks, `Sanitize`, scene fields, namespaces), `commands`, `modern` (C# 12: initializers, `[With<T>]`): each lowers to its `.tide.expected`, which tidec compiles with no warning;
- `errors`, `collections`: each line's expected diagnostic, and no other;
- `fixes`: every quick fix, applied in turn, gives `Mistakes.fixed.cs`;
- `examples/<name>`: docs examples written in C#, whose generated C is the original's but for differences the C# asks for; `pending/<name>`: ones waiting on a gap, with its `GAPS.md`.

## The generated API

Built 2026-12-01 (Claude). Every built-in of Tide's as C#, so game C# has all of Tide to call, with each built-in's doc as its `/// <summary>`.

- **`tidec --csharp-api <out.cs>`** (`compiler/src/csharp_api.c`) writes `unity/com.tide.unity/Runtime/Api/Tide.Builtins.g.cs`, which compiles into `Tide.Api` beside the hand-written `Tide.cs` (marker interfaces, attributes, `Entity`, `PlayerID`, `Match`). It takes no source files: it checks a small program of its own (one that uses `Time.seed` and `Time.maxRewind`, which a game that doesn't is checked without) with `web.tide`, `storage.tide` and `draw.tide` compiled in, and writes what that program has. Bodies are `=> throw null;`: the lowering reads signatures only.
- **What's written, and from where** (namespace `Tide`, external types written `global::` in full):
  - `SettingsAttribute`, for `[assembly: Settings(...)]`: a field per setting of `settings_list` (an enum setting's type from its default's prefix, `Prediction`; `startScene` a `System.Type`).
  - The checker's declarations (`add_builtins`, `add_device_records`): 14 enums; components `Owner`, `Transform` (its fields, and its `position` property), `Visibility`; singletons `Time` (all six fields), `Session`; 11 events (`Spawned`, `Destroyed`, `PlayerJoined`, `PlayerLeft`, `Connected`, `Disconnected`, `Forgotten`, `Shown`, `Hidden`, and the store's `Loaded`, `Listed`); structs `Random`, `ViewTime`, `Audience`, `VisibilityGroup`, `Vertex`, `Vertex3`, `Shape`, `GUITheme`, `GUIControl`, `Sound`, `Effect`, `Instance`; the devices (`Devices`, `Keyboard` with every key, `Mouse`, `Gamepad`, `Dpad`, `Touchscreen`, `Touch`, `Pointer`, `Button`); Tide's own code's `WebRequest` (with its methods), `WebResponse`, `StorageKeys` and `Gradient`'s functions. Local ones have `[Local]`; a field's default is said in its doc (`Color.white`), as C# 9 has no initializers on these.
  - The types (`types.c`'s tables): `Texture`, `DepthTexture`, `Cubemap`, `DepthCubemap`, `TextureArray`, `DepthTextureArray`, `Texture3D`, `RenderTarget`, `Clip`, `Font`, `Resident`, `LocalEntity`, `DrawList`, and of the forms with `<>`, `Asset<T>`, `Grid2<T>`, `Grid3<T>`, `GPUList<T>`, `Mesh<V>`, `SkinnedMesh<V>` and `SkinnedMesh<V, T>`.
  - The functions and constants (`builtins.c`, through `builtin_each_signature`, `builtin_each_componentwise` and `builtin_each_member`): each owner (`Math`, `Draw`, `GUI`, `GUILayout`, `Screen`, `Cursor`, `Frame`, `Debug`, `Audio`, `Shards`, `File`, `Directory`, `Path`, `Storage`, `Web`, `Application`) a static class with every overload; Math's component-wise functions for `float`, `float2..4`, `double`, `double2..4`, the ints where they take ints, and `Color` (whose `t` stays a float); every `Draw` call also an instance method of `RenderTarget` (`target.Circle(...)`); `Random`'s as the generator's instance methods; `Color`'s, `Rect`'s and `string`'s as extension methods (`ColorExtensions`, `RectExtensions`, `StringExtensions`), only those C# (as .NET Standard 2.1, Unity's) and Unity lack; constants as `static readonly`.
  - The calls the checker takes by name, which no table of tidec's lists, are written in `csharp_api.c` (`hand_members`), with docs from the language server's forms (`compiler/lsp/analysis.c`): `Session`'s operations and `room`/`invite`, `Disconnected.message`, `Scene`, `Wait`, `Visibility`'s and `Audience`'s calls, `Storage`'s match calls, `Json`, `Application.Quit`, `Clipboard.Copy`, `Web.Request` and `WebRequest.Send`, `World` (with `EditBlock<T>` for `Edit`'s block), the grids', textures', cubes', arrays', volumes' and targets' constructors and members, `Mesh<V>.Decode`, `Asset<T>.Value`, `LocalEntity`, `Random(seed)`, `List<T>.Resize` and the fills (`Draw.Rect(rect, radius, fill)`). One table both tools read is the follow-up: until then a call added to the checker by name has to be added here too, and the test can't catch one left out.
- **How Tide's kinds map**: types as under Types and Unity's own (`float2..4`, `int2..4`, `bool2..4`, `double2..4`, `quaternion` and the matrices from `Unity.Mathematics`, `Color` and `Rect` from `UnityEngine`, `List`, `Map`, `Set` as `List`, `Dictionary`, `HashSet`, `Func` as `System.Func`, `T?` as C#'s, `T[N]` as `T[]` with its length in the doc, `UnityEngine.Mesh`/`Material`/`AudioClip` as Unity's). Tide's `Rect` is Unity's: x, y, width, height, from the top left in the GUI, with position, size and center read from them and `Contains` the same, left and top edges in. A `mut` parameter is `ref`, `out` is `out`, a block after the call is a last `System.Action` parameter (`GUILayout.Vertical(() => { ... })`, `Draw.Blend(Blend.Add, () => { ... })`), and a `List<T>` parameter of any element makes the method generic, `where T : struct` (`Draw.Instanced<T>`). An awaited call (its C function ends in `_begin`: `Web.Fetch`, `Storage.Flush`, and the hand-written `Wait`'s, `Storage.Load`'s and `List`'s) gives a `TideTask` or `TideTask<T>`, an awaitable with nothing behind it. A default C# writes as a constant (a number, `true`, `""`) is the parameter's; another (`Font.Regular`, "the texture's") is `= default`, and the doc says what leaving it out means. Keywords as names get `@`.
- **Overloads C# can't tell apart** (the same types, `ref` and `out` counting as one) keep the first; the file ends with a list of what isn't declared and why.
- **Not declared**: statics of types C# or Unity.Mathematics owns, which C# can't add to (`quaternion.AxisAngle`, `Euler`, `LookRotation`, `FromToRotation`, `float4x4.TRS` and the rest, `double4x4`'s, the matrices' `identity`, `double.PI`, `Color.none`, `string.FromBytes`): Unity.Mathematics has its own of most by the same names, but not `FromToRotation`; `int.TryParse` and its kin, C#'s own; `Draw.SkinnedMesh`, whose parameters the checker resolves itself; `Samples`, an audio declaration's (audio declarations stay in `.tide`); shaders' own (`Pixel`, `PlacedVertex`, `Invocation`, `GPU.Run`, `Draw.Blit`, draws naming a vert or a frag), step 3; `Task<T>`/`LocalTask<T>` handles (async is Open); the animation and humanoid types (`Skeleton`, `Pose`, `HumanoidRig`, `RetargetMap`...), `SkinnedMesh`'s and render targets' typed `Read<T>`, a target's `samples:`, `Color.rgb`; and `Entity`'s other calls (`Add`, `Remove`, `SetParent`, `Snap`), which belong in `Tide.cs`'s `Entity`.
- **`Tide.cs`** lost what the generated file declares now: `Owner`, `Time`, `Session`, `Spawned`, `Destroyed`, `PlayerJoined`, `Keyboard`, `Devices`, `Draw`, and `Key`, which is Tide's `Button`.
- **Stand-ins**: `compiler/csharp/MathematicsStubs/` (assembly `Unity.Mathematics`, referenced by `Tide.Api.csproj` and copied beside `tide-cs`, which loads it): the vectors, matrices, `quaternion` and `math`'s common functions with Unity.Mathematics' signatures and conversions (implicit `float2..4` to and from `Vector2..4`, `quaternion` with `Quaternion`, `float4x4` with `Matrix4x4`; none for `Vector2Int`/`Vector3Int`, as Unity.Mathematics has none), generated once by a script and kept as source. `UnityStubs` gained `Vector3`, `Vector4`, `Vector2Int`, `Vector3Int`, `Quaternion`, `Matrix4x4`, `Rect`, `Mesh`, `Material`, `AudioClip`.
- **In Unity**: `Tide.Api.asmdef` references `Unity.Mathematics`. `com.tide.unity`'s `package.json` doesn't depend on `com.unity.mathematics` yet (URP projects have it through the render pipeline). With `using Tide; using UnityEngine;`, names both have are C#'s ambiguity error, as decided: `Time`, `Random`, `Debug`, `Screen`, `Cursor`, `GUI`, `GUILayout`, `Application`, `Texture`, `Font`, `Cubemap`, `Texture3D`, `Transform`, `Touch`, `Gradient`. `first-game`'s `in Time time` is one in Unity, not under the stand-ins.
- **Test**: `tidec_csharp_api` (`compiler/tests/csharp_api.cmake`) writes the file again and fails, naming the command that rewrites it, when the checked-in one differs. Validated: `dotnet build compiler/csharp/Cli -c Release` with no warning, `first-game` and `errors` unchanged, and a scratch game using `await Wait.Seconds`, `Web.Fetch`, `world.Edit` with a lambda, grids, `Draw` with blocks, fills and gradients, `GUILayout` with `ref` and `out`, `RenderTarget`, `Json.Read` and `Scene.Load` compiled as C# (its lowering then refused `float3`, which the lowering doesn't map yet).
- **Since** (the lead, same day): `TideTask` and `TideTask<T>` are the hand-written language file's, with their async builder, so `async TideTask` methods compile; `com.tide.unity` depends on `com.unity.mathematics` 1.3.2; every call that takes a block also has an overload returning `Tide.Scope`, for `using (GUILayout.Vertical()) { ... }`, whose body can change `ref` parameters as a lambda's can't, and which covers blocks after parameters a call can leave out.
- **Picks awaiting the lead or the owner**: calls that fail (`File.ReadAllText`, `Grid2<T>.FromBytes`, `Mesh<V>.Decode`, `WebRequest.Send`) return their value, as `Result<T, E>` isn't declared; `Random`'s instance methods, not the static rolls on the type (`Random.NextInt(6)`), as one C# struct can't have both; `Scene.Load(new Arena(), ...)` and `Session.Start(new Arena())` taking a scene value, generic over its type; `Json.Read<T>` for structs only (`T?` of an unconstrained `T` isn't C# 9's); `World.Edit(target, (ref Health h) => ...)` through `EditBlock<T>`.
