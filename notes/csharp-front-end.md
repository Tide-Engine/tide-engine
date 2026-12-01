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
- **Defaults weaver details** (Experiments has what was run; built in com.tide.unity since, with the class field and generic gaps closed: The defaults weaver, at the end):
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
| a call that takes a block, `Section("Audio") { ... }`, `GUILayout.Area(anchor) { ... }` | the last argument a lambda: `Section("Audio", () => { ... })` |
| `items.Sort(a, b) { return a.x < b.x; }` | `items.Sort((a, b) => a.x.CompareTo(b.x))` (before when negative) |
| `int(x)`, `Phase(n)` | `(int)x`, `(Phase)n` |
| `int Parse(string s) fails ParseError`, `fail e;` (owner) | `static Result<int, ParseError> Parse(string s)`, `return Fail(e);`; with no value, `Result<ParseError>` |
| `try F()`, `F() ?? 0`, `F()!`, `is int v`, `is ParseError why`, `is ParseError.Empty` (owner) | `F().Try()`, `F().Or(0)`, `F().OrDefault()`, `F().TryGet(out var v)`, `F().Failed(out var why)`, `F().Is(ParseError.Empty)` |
| `[Vert]`, `[Frag]`, `[Compute]` (owner) | as in Proposed, with `TideShaders.X` handles from the source generator on C# 9 |
| `#if TIDE_0_3_OR_NEWER` | the same: C#'s preprocessor, with Tide's symbols defined |

**Types and Unity's own**

- Tide's C# API uses Unity.Mathematics' types where Tide has the same (`float2..4`, `int2..4`, `bool2..4`, `quaternion`, `float2x2..float4x4`), whose names and formulas Tide follows already. `UnityEngine.Vector2/3/4`, `Vector2Int/3Int`, `Quaternion` and `Matrix4x4` convert to them implicitly, as Unity.Mathematics does. `Color` and `Rect` are `UnityEngine`'s.
- A game can compute with either. Unity.Mathematics' `math` lowers to Tide's `Math`, one to one. `Mathf` and `Vector*` members lower with Unity's behavior (the helpers listed under Prototype). Each one is mapped or refused with a reason; the coverage test enforces that.
- Where Unity's behavior and Tide's forgiving math differ on bad values (`math.normalize` of zero is NaN in Unity.Mathematics, zero in Tide), Tide's wins. NaN in the simulation is a bug (AGENTS.md, Determinism).
- Refused, each with its fix: `class` data, statics that change, `try`/`catch`/`throw`, `lock`, `goto`, `do ... while` (Tide has none yet), local functions, LINQ, reflection, `System.Math` (double math through .NET: use `math` or `Mathf`), `UnityEngine.Random`, `UnityEngine.Time` in match code (`Time.dt` is the tick's), `this` as a whole struct value.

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

## Prototype (2026-12-01)

`compiler/csharp/`, .NET projects outside CMake and CI (the engine's build needs no .NET):

- `Api/` (assembly `Tide`, netstandard2.0, C# 9): what game C# compiles against. Marker interfaces, attributes (`System`, `On`, `View`, `With`, `Without`, `Default`, `Position`, `Local`), `Entity`, `PlayerID`, built-ins (`Owner`, `Time`, `Session`, `Spawned`, `Destroyed`, `PlayerJoined`, `Devices` with its keyboard), `Match.Spawn`/`Send`, a few `Draw` calls.
- `UnityStubs/` (assembly `UnityEngine.CoreModule`): `Vector2`, `Color` and `Mathf` with Unity's values, so lowering runs without Unity. In Unity, Unity's own are referenced instead.
- `Lowering/` (`Tide.CSharp`, netstandard2.0 so it can become an analyzer, Roslyn 4.8): `Lowerer.Lower(Compilation)` returns Tide text and diagnostics. It walks syntax with the semantic model:
  - marked structs become components, singletons, events, inputs and scenes (`Sample` kept as the input's);
  - attribute methods become systems, handlers and views;
  - plain structs and static methods are emitted only when lowered code reaches them;
  - locals written after their declaration become `mut var`;
  - an `Entity` parameter becomes `this`;
  - `new List<T>()` becomes `[]`, and `new List<T>(other)` a copy;
  - `Vector2`, `Color` and `Mathf` members are mapped. Where Unity's behavior differs from Tide's built-in, a helper in the output keeps Unity's: `UnityVector2Normalized` (zero at or below 1e-5), `UnityMathfSign` (1 for zero), `UnityMathfClamp`, `UnityMathfLerp` (t clamped). Unity's colors are written as their exact values.
- `Cli/` (`tide-cs`, net8.0): `tide-cs <file.cs or folder>... [-o out.tide] [--expect file] [--expect-errors]`. It compiles the C# as C# 9 against the two assemblies beside it; C#'s own errors come first, then the lowering's.

Tests (run by hand: `dotnet build compiler/csharp/Cli -c Release`, then from `compiler/csharp/`):

- `tide-cs tests/first-game --expect tests/first-game/first-game.tide.expected`: `FirstGame.cs` is `docs/examples/first-game.tide` written in C#. tidec compiles the output with no warning. Its generated C is the hand-written example's except exactly where the C# says something else: `Steer` calls `UnityVector2Normalized` where the example calls `Math.Normalize`, the colors are Unity's values (`Color.yellow` is `1, 0.92156863, 0.015686275`), and the simulation ID differs accordingly.
- `tide-cs tests/errors --expect-errors`: `Mistakes.cs` holds 14 mistakes, each line tagged with the diagnostic it must get, and no other line gets one. The messages print, as they're what's reviewed.

Not in the prototype: everything under Open above; ordering attributes; `[Local]` beyond the keyword; quick fixes (the IDs exist; code fixes come with the analyzer); the defaults weaver; Unity integration of any kind; vectors other than `Vector2`; struct methods beyond the input's `Sample` (a method writing its fields becomes `mut`, untested); namespaces (everything lowers into the global one); comments, which aren't carried over.

## The defaults weaver

Built 2026-12-01 in com.tide.unity, on the owner's decisions above (C# 9 baseline, `[Default]`, the weaver in both modes, IL2CPP has to work); every pick below is Claude's (Proposed). `default` of a struct is its fields' defaults in Tide (spec, Default values), and plain C# now makes values that way wherever it makes them by an instruction the weaver can see.

**Where.** `Editor/CodeGen/` (`TideDefaultsWeaver.cs`, `DefaultsWeave.cs`, `DefaultValues.cs`), assembly `Unity.Tide.CodeGen` (Editor only, Mono.Cecil from `com.unity.nuget.mono-cecil` 1.11.6, now a dependency of the package). Unity hands an `ILPostProcessor` `Unity.CompilationPipeline.Common` only in an assembly named `Unity.*.CodeGen` (Experiments). It weaves every assembly that **reaches Tide.Api**: references it, or references an assembly that does (read with Cecil, only the references, cached by file time and size; names starting `UnityEngine`, `UnityEditor`, `System`, `Microsoft`, `mscorlib`, `netstandard`, `nunit`, `Mono.` skipped). A struct with defaults is declared where Tide.Api is referenced and used wherever that assembly is, and C# needs no reference to an attribute's assembly to use the field it's on. Tide.Api itself isn't woven. An assembly it has nothing to change in is handed back untouched. In the Sample only the two test assemblies with defaults and the editor tests that use them came out changed (searched for the method's name in `Library/ScriptAssemblies`).

**What it writes.**

- **A method on each struct with defaults**: `public static void <TideDefaults>(ref T value)`, marked `[UnityEngine.Scripting.Preserve]` (or a `PreserveAttribute` of its own where the assembly doesn't reference UnityEngine, which Unity's linker honours by name). It zeroes the value, writes each `[Default]` and calls the method of each field of a struct with defaults; a generic struct's field of its type parameter goes through the holder below. Public so that another assembly calls it whatever its fields' access (a private `[Default]` field works across assemblies); C# can't name it. A struct has one when it has a `[Default]` field, a field of a struct with defaults, a field whose type depends on its type parameters, or an explicit parameterless constructor.
- **`initobj T`** (`new T()`, `new T { ... }`, `default(T)`, `default` literals, an optional parameter's `= default`, `: this()` and `this = default` in a C# 9 constructor) of such a struct becomes a call of its method. A closed generic struct (`Pair<int>`) is checked with its arguments: `Wrapper<int>` has none, `Wrapper<Body>` has Body's.
- **Generic code.** `initobj` of a type parameter (`default(T)`) calls `<TideDefaults>`1<T>.Apply(ref T)`, a holder the weaver adds to the assembly: it copies `Value`, a value made once a type in its static constructor (the type's `<TideDefaults>` run by reflection into a boxed default, or zeros, or null for a class). `Activator.CreateInstance<T>()` (C#'s `new T()`) of a type parameter or a struct with defaults calls `Create()`: `Value` for a struct, `Activator` for a class (so a class's constructor still runs). So `default(T)` costs a static field's copy whether `T` has defaults or not, and one `GetMethod` per type.
- **Classes.** Each instance constructor of a class that calls a base constructor (not `this(...)`) starts by giving its fields of structs with defaults (and of its type parameters) their defaults, and its own `[Default]` fields their values, before its field initializers and body, which win. MonoBehaviours and ScriptableObjects included: Unity runs that constructor before it deserializes, so a new component's field shows its defaults and a serialized value wins. Compiler-made classes (closures, iterators, async machines) are left alone.
- **C# 10 and later** (a struct with an explicit parameterless constructor and field initializers): its method calls that constructor, so `default(Ship)` is `new Ship()`. Nested structs come out right with no more: C# 11's auto-default writes `initobj Inner` for a field nothing assigns, which is woven as any other. A `[Default]` beside a constructor: C# 11 stores zero into a field nothing assigns at the constructor's start (seen in the IL Roslyn writes), and the weaver makes that store write the default, in every constructor of the struct that doesn't call `this(...)`; a field the constructor assigns, by an initializer or in its body, has no such store and keeps the constructor's value. So `new Ship()`, `new Ship(6)` and `default(Ship)` agree. Inside the struct's own parameterless constructor `initobj` of itself isn't rewritten, as the method calls that constructor.
- **Arrays** aren't touched: the runtime makes them zeroed, with no instruction to rewrite.

**`[Default]`'s values** (`Tide.DefaultAttribute`'s float, int, bool and `params float[]` constructors) are checked against the field's type, each refusal an error of the compile at the field's line (a field has no place in the symbols: the line declaring it is looked for in the files the symbols name, and the `.cs` files of the folder they share, as a file of data alone has no code in them): a float takes a number (a whole number given as an int must be one a float holds exactly: `[Default(16777217)]` is refused with the nearest float); a double a number; integers, chars and enums (by their underlying type) a whole number in their range; a bool true or false; `Vector2/3/4`, `Quaternion`, `Color` (3 numbers too, alpha 1, as Unity's constructor), `Vector2Int/3Int`, and Unity.Mathematics' `float2..4`, `double2..4`, `int2..4`, `uint2..4` and `quaternion` exactly their components' count, through their constructors of that many (so private fields like `Vector2Int`'s are written as Unity writes them); anything else is refused ("`Bad.text` is a string, which [Default] can't give: ..."), and so is a `[Default]` on a static field. Each of these refusals was seen in a compile, at its field's file and line.

**Tests.** `unity/Sample/Assets/Tests/Defaults/` (`Tide.Sample.Defaults`, referencing Tide.Api; `Modern/` is `Tide.Sample.DefaultsModern` with its own `csc.rsp`, `-langversion:12`; both under `UNITY_INCLUDE_TESTS`, so the Sample's players leave them out), and EditMode `DefaultsTests` (`Tide.Sample.EditorTests`, which reaches Tide.Api only through them). `DefaultsCheck.Run()` and `ModernCheck.Run()` give each value that differs, one line each:

- `new()`, an initializer, `default(Body)`, a default literal, an argument (`new Body { lives = 9 }` passed), `new Body(7)` through `: this()`;
- nested: `Body.inner`, `Outer` (no defaults of its own) and `Deep` two levels down;
- every form: float, float from an int, int, bool, byte, uint, long, double, char, enum, `Vector2/3/4`, `Quaternion`, `Color` of four and of three, `Vector2Int/3Int`, and with Unity.Mathematics (`TIDE_MATHEMATICS`, a version define) `float2/3/4`, `int2`, `quaternion`;
- generic: `new T()` with `where T : struct` and with `new()`, `default(T)`, `Activator.CreateInstance<Body>()`, a struct reached only through generic code (`OnlyGeneric`, so only reflection reaches its method), `T` with none (`int`, `Plain`, `string` null, `List<int>` made by its constructor), a generic class's `T` field, `Pair<T>` with a default of its own and a `T`, `Wrapper<T>` without, both closed and open (`default(Pair<T>)` in a generic method);
- a private `[Default]` field made in another assembly;
- classes: a field, a field initializer (its value and the defaults under it), a nested struct, the class's own `[Default]` field, constructors through `this(...)` and not, a base class's and a derived class's fields, a MonoBehaviour's field and `[Default]` field (`AddComponent`);
- C# 12: field initializers with a parameterless constructor (`new`, `default`, generic `new T()`, `default(T)`, `Activator`), `[Default]` fields and a `Vector2` beside a constructor, a value the constructor gives winning, a constructor with arguments, a generic struct whose constructor's `initobj T` gives `Body`'s defaults, another assembly's structs;
- arrays zero (pinned as the gap it is).

The EditMode tests also check values made in the test assembly itself and the newer-C# option (below).

**Runs** (Unity 6000.6.0f1, Windows, batch with `-nographics -noAudio`, BelowNormal, `TIDE_HIDDEN`):

- Mono editor: a scratch copy of the Sample with this checkout's package by `file:` (automatic Tide builds off, Unity.Mathematics added there): `DefaultsTests` 5 of 5, every case above passing. The Sample's whole EditMode run: 71 passed, 50 skipped, 3 inconclusive, 6 failed, none of them this work's: TypeBoundaryTests' three and UnsavedTests' two wait for a tide build (none runs in that scratch: no tide built from this checkout), and GraphTests' `AnInputIsEmptiedByItsXByDeleteAndFromItsMenu` lays out with no width under `-nographics` in an assembly the weaver doesn't change. No C# warning.
- **IL2CPP**: a scratch project of copies of `Runtime/Api`, `Editor/CodeGen` and `Assets/Tests/Defaults` (their define constraint taken out), a scene running both checks, a Windows IL2CPP player with managed stripping **High**, run with `-batchmode -nographics`: `DEFAULTS PASS`, every case as in the editor, `OnlyGeneric`'s method kept by its `Preserve` and run by reflection. The Sample's own player wasn't built: its build runs tide, and none is built from this checkout here. The same project's Mono editor passes too.

**Gaps.**

- **Values made where the weaver can't see**: arrays (`new Body[n]`, `Array.Resize`, a `List<Body>`'s growth), static fields with no initializer, reflection (`Activator.CreateInstance(typeof(Body))`, `FormatterServices`), `JsonUtility.FromJson` of a struct (`FromJsonOverwrite` onto a made value keeps defaults for missing keys), and generic code outside woven assemblies: the BCL's `default(T)` and generic structs (`dict.TryGetValue` of a missing key, `FirstOrDefault`, `ValueTuple<Body, int>`, `KeyValuePair`, `Nullable<Body>.GetValueOrDefault()`) give zeros. The analyzer is where these get errors with fixes (the Proposed list above has arrays).
- **Precompiled DLLs** aren't woven by Unity: a struct with defaults in one that references Tide.Api is taken as woven by the assemblies using it, so their calls of its method would throw `MissingMethodException`, and nothing checks yet. Such a DLL would have to be woven where it's built.
- **Burst**: a woven `default(T)` is a static field of a holder made by reflection, which Burst can't compile; a closed struct's call is a plain static method, which it can. Not tried.
- **Once a type**: the holder's value is made once, so a C# 12 constructor's side effects run once for generic code and every `default(T)` after copies that value. Tide's data is deterministic; a constructor that logs logs once.
- **IL2CPP and generic structs only reflection reaches**: the holder runs `Pair<X>.<TideDefaults>` by reflection; where nothing calls it for that `X` directly, IL2CPP may have no code for it. Every generic case tested also has a direct call. Not tried without `Preserve` either.
- **C# 10 exactly** has no auto-default, so a constructor there assigns every field and no `[Default]` applies beside it (C# 11 and later do); the offered version is 12.
- Compile time: each woven assembly is read and written once a compile; Bee's lines show 0 s for them in the Sample, not measured further.

**Questions for the owner** (the weaver works as described meanwhile): `[Default]` on a class's field is applied in its constructors (a completion: it's an attribute of fields, not only of structs' fields); a `[Default]` on a static field is an error rather than written in the static constructor; in C# 12 mode a field initializer or a constructor's assignment wins over a `[Default]` on the same field (the analyzer should flag both on one field); `Tide.DefaultAttribute` has no `long` or `double` constructor, so a `long` default is an int's range and a `double`'s a float's value (`[Default(2.5)]` is C#'s own error, a double given where a float is taken).

**The newer-C# offer** (Project Settings > Tide, `TideNewerCSharp`, off by default; `TideSettings.newerCSharp`): turned on, it adds two lines, a `#` comment saying where they come from and `-langversion:12`, to the `csc.rsp` of `Assets` (Unity's own assemblies) and beside each assembly definition in Assets whose assembly references Tide.Api, keeping a file's own lines and leaving alone a `csc.rsp` that sets its own `-langversion` (a warning names it); turned off, it takes those lines out of every `csc.rsp` under Assets, deleting a file (and its meta) left empty. While on, the page lists game assemblies made since without it, with a button to add it there; nothing is added otherwise. Its one sentence: "Lets the game's C# use C# 12, such as field initializers with a parameterless struct constructor and [With<Owner>], by adding -langversion:12 to a csc.rsp in Assets and beside each of the game's assembly definitions; Unity officially supports C# 9, and Tide gives values the same defaults either way." Tests: `DefaultsTests.NewerCSharpGoesInAssetsAndBesideTheGamesAssemblies` (the Sample's: Assets, the two Defaults folders, not `Assets/Tests`, whose assembly doesn't reference Tide.Api) and `NewerCSharpIsAddedBesideWhatsThereAndTakenBack` (a new file, a file with its own line kept, one with its own version left alone, added once, taken back with a file and its meta gone and the others as they were). The page itself wasn't seen (no window in agent runs).
