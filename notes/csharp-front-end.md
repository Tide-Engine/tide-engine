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

## In Unity (2026-12-01)

The analyzer the Open section picked, built end to end: Unity compiles a game's C#, the analyzer in com.tide.unity lowers it as it does, `tide unity` builds the Tide with the project's `.tide` files, and the game runs in the editor and in a Windows IL2CPP player. Everything here is Claude's pick (Provisional) but the analyzer itself (the owner's, through Open's "Where lowering runs in Unity"). It corrects three lines above: the Status ("nothing in the Unity package", "no CMake target, no CI job": the package ships the analyzer, and a CTest checks it's current), Open's "Where lowering runs in Unity" (built as it says) and the Prototype's "Unity integration of any kind".

**How the C# reaches tide**

1. A game's C# is an assembly definition that references `Tide.Api` (`unity/CSharpSample/Assets/Game/CSharpSample.Game.asmdef`).
2. The analyzer is `unity/com.tide.unity/Runtime/Api/Analyzer/Tide.CSharp.Analyzer.dll`, its `.meta` labelled `RoslynAnalyzer` with every platform off, in Tide.Api's asmdef folder. Unity runs it for Tide.Api and for every assembly that references Tide.Api, **directly or through another** (seen in `Library/Bee/artifacts/*/<assembly>.rsp`: Assembly-CSharp, which references the game's assembly, gets `-analyzer:` too; Tide.Runtime, Tide.Editor and Tide.Game don't).
3. The analyzer (`compiler/csharp/Analyzer/TideAnalyzer.cs`), once per compile (a compilation action):
   - does nothing for Tide.Api itself (the assembly declaring `Tide.IComponent`), nor where `Tide.IComponent` isn't referenced;
   - asks whether the assembly has Tide code, from its declared symbols (no method body bound, and no `GetSemanticModel`, which Roslyn's RS1030 refuses in an analyzer): a type implementing a marker interface, or a method with an attribute of Tide's API. Without, it says nothing (plain C# isn't lowered, Burst-style);
   - stops where C# has errors of its own (as tide-cs does), else runs `Lowerer.Lower` and reports each diagnostic as an error at its C# place with its id. Roslyn takes only ids an analyzer declares, so all of TCS0000 to TCS0999 are declared, each message the lowering's; an exception in the lowering is TCS0999 with no place. No help link yet (the pages aren't written);
   - writes only in Unity's editor compile: the compile's `/additionalfile:<assembly>.UnityAdditionalFile.txt` (Unity's, whose text is the project's folder; an IDE's compile has none: Unity's generated `.csproj` lists the analyzer and no additional file) and `UNITY_EDITOR` defined (a player build compiles the scripts again with the player's symbols; the game's Tide is the editor's, the same for every machine). Into `<project>/Library/Tide/csharp/`: `<assembly>.tide` when the lowering said nothing (with errors the last good file stays, as the editor's game keeps its last build), `<assembly>.none` for an assembly without Tide code (below), each only where its bytes change (through a `.writing` file and a move), so a tide build that rewrites com.tide.game and recompiles the game's assembly ends there.
4. tide (`compiler/cli/unity_assets.c`): `unity_assets_read` adds each `Library/Tide/csharp/*.tide`, in name order, as a source of the game's after the prefabs, scenes and packages' Unity sources, named `Library/Tide/csharp/<file>` (`UNITY_CSHARP_FOLDER`), as messages name it; `generate_sources` doesn't copy it beside the prefabs' texts. `unity_csharp_stamp` is in `game_stamp`, with `--notified` too, so a compile that changes one rebuilds within the watch's tick with nothing said by the package. `game_inputs` takes a Unity project's Assets with no `.tide` file of its own where `unity_csharp_any` finds lowered C# (a game that's all C#). `tide build`, `run` and `schedule` with `--assets` read them the same way. tidels' `add_unity_game` adds them after `Library/Tide/Unity.tide`, so a `.tide` file using a C# type has no unknown name.

**One type, not two.** A type the game's C# declares is a C# struct of the project's already, so `tide unity` writes no C# of it (`compiler/cli/unity_code.c`): `read_game` marks a type `csharp` where the outline's declaration of it (component, singleton, struct, event, command, input or scene) is in `Library/Tide/csharp/`, and for it there's no component script (one written before is swept), no `components.json` entry, no class, struct or layout in `TideGame.cs` and no `TideTypes.Register`; a field of a `.tide` type that holds one is an unknown type there (its bytes in the `Value`, a Tide literal to author), as com.tide.game can't name the project's types. What Unity's features need of such a type:

- **Live values**: `TideEntity.Get<T>`, `TryGet<T>`, `Has<T>` and `TideRunner.TryGetSingleton<T>` take the game's own struct (`entity.Get<Body>()`). `TypeOf<T>` (TideRunner.cs) finds the schema's type by the struct's name, then by its namespace and name, and `TideLayout.Plan` (Runtime/TideLayout.cs) maps its fields by name onto the schema's (`UnsafeUtility.GetFieldOffset`), nested structs too: one C# lays out as the game's C does (the first game's `Body`: 20 bytes, the same offsets) is copied whole, as a `Value` is; otherwise field by field. A field Tide hasn't, or of another size, reads as zero with a warning once; a `[Local]` field (the type's local part's) as zero, silently. Types with `[TideType]` (tide's `Value`s) read as before.
- **Authoring**: a TideEntity's own list (a type and a Tide literal of its fields), which the converter has always read and Add Tide Component offers for a component with no class of tide's. The C# sample's scene has one.
- **View rules** name its components as any (`Ball`).
- Not there for such types: `GetComponent<Body>()` (a struct is no MonoBehaviour) and the live component in the Inspector; `TideRunner.Get<S>()`, `On<E>()` and `Send(TideCommand)`, which take tide's classes, for a singleton, event or command the C# declares (`TryGetSingleton` works); local fields.

Tide's own types have both: `Tide.Owner` (Tide.Api, what game C# writes) and `Tide.Game.Owner` (com.tide.game's live component, which `GetComponent` finds). They're of other assemblies and namespaces, so nothing clashes but a script naming both namespaces, which writes the name whole, as the owner decided for names Tide and Unity share (notes/unity.md, Closing the gaps). `TideEntity.Get<Tide.Owner>()` reads by the same name.

**Tide.Api stays `autoReferenced: false`.** A game's C# is an assembly definition referencing it (and Unity.Mathematics once the API's types are its). Auto-referenced, every Assembly-CSharp would see `Tide.Time`, `Tide.Debug`, `Tide.Transform` and the rest beside UnityEngine's, so any existing script with `using Tide;` (for TideRunner) and `using UnityEngine;` would stop compiling on an ambiguous `Time.deltaTime`; and the analyzer would run for every project's Assembly-CSharp. Scripts in Assembly-CSharp still use the game's types (the game's asmdef is auto-referenced): `CSharpSmoke.cs` does. Tide.Runtime doesn't reference Tide.Api either: its code is in namespace `Tide`, where the API's names would win over `UnityEngine`'s (`Debug.Log` would be Tide's); what it needs of the API (`LocalAttribute`) it finds by name. The first game writes `Tide.Time` for that reason (`using Tide; using UnityEngine;`).

**The analyzer's DLL** is built from `compiler/csharp/Analyzer/Tide.CSharp.Analyzer.csproj`, which compiles the lowering's sources in (one DLL in the package, and none of them a runtime plugin). netstandard2.0, Microsoft.CodeAnalysis.CSharp **4.3.1**: the oldest Roslyn of the package's Unity versions (6000.0 to 6000.3 compile with 4.3.1, `Editor/Data/DotNetSdkRoslyn`; 6000.5 and 6000.6 with 4.10, `Editor/Data/DotNetSdk/sdk/8.0.318/Roslyn/bincore`), as an analyzer built against a newer compiler isn't loaded by an older one. `Lowering/Tide.CSharp.csproj` keeps 4.8 for tide-cs: the lowering must compile against both. `node compiler/csharp/Analyzer/build.mjs` builds it (.NET 8 SDK), copies it into the package and writes `built-from.txt` (a SHA-256 of the analyzer's and lowering's sources, line endings as git's, and of the DLL); `--check` needs only Node and fails where either differs: CTest `tide_csharp_analyzer_fresh`. A change to the lowering or the analyzer is committed with the DLL built again. `.gitattributes` marks the DLL binary.

**Unity's build cache** answers a compile it has seen with no compiler run, so a Library/Tide made anew (deleted, or a fresh clone on a machine whose cache has the compiles) would build the game without its C#. `Editor/TideCSharp.cs`: as the editor's scripts load, and after each compile, an assembly that references Tide.Api directly and has neither its `.tide` nor its `.none` has the scripts compiled again (`RequestScriptCompilation(CleanBuildCache)`), once a session. Checked: with `Library/Tide/csharp` deleted, a batch `-quit` run compiled again (7.4 s, two domain reloads) and wrote both files.

**Errors** are Unity's compile errors: in the Console as a C# error is, with its file and line, stopping the compile. Checked by hand: a `Mistake.cs` in the game's assembly gave `Assets\Game\Mistake.cs(6,17): error TCS0013: ...` and "Scripts have compiler errors", a batch run exiting 1. tidec's own errors about lowered code name `Library/Tide/csharp/<assembly>.tide` and its line (the Console opens that file), not the C#.

**The test game, `unity/CSharpSample/`** (Unity 6000.6, built-in pipeline). A project of its own rather than a folder of the Sample's: a Unity project's game is all of its Assets, and the Sample's Bounce.tide has a `Ball` and a `Main` of its own, which the first game declares too; the Sample's suites take long. Its game is `Assets/Game/FirstGame.cs`, the C# first game (compiler/csharp/tests/first-game) with `Tide.Time` written whole; `Assets/Game.unity` (made by `CSharpSetup.Make`) has a TideRunner whose view rules show `Owner` and `Ball` entities through two sphere prefabs, and "Authored Ball", a TideEntity listing `Body { velocity = float2(10, 0), radius = 30 }` and `Ball`. `Packages/com.tide.game` is checked in as tide wrote it (only `Owner.cs` among components), as the Sample's is.

- EditMode `LoweringTests`: Unity's compile wrote `CSharpSample.Game.tide`, byte for byte `first-game.tide.expected`; only the game's assembly has a `.tide`, these tests' assembly a `.none`, Tide.Api nothing, and `TideCSharp.Unlowered()` is empty (and names the game's assembly for a folder without its file); the schema tide built has `Body` (its fields, `radius`'s default 20), `Ball` and `Controls`, and com.tide.game has no `Body`/`Ball` script, no `Controls` layout and no `Body` in `components.json`, but `Owner.cs`; a probe compiled by Unity's own `csc.dll` with the package's analyzer gives exactly one error, `TCS0013` at its line, and no DLL; the same compile writes `Probe.tide` only with a `UnityAdditionalFile.txt` given.
- PlayMode `FirstGameTests`: Setup's ball moves at 200 with radius 20 and stays in the box; this machine's player joins (radius 16, standing), D held through `EditInput` makes its velocity (250, 0) once blending has caught up, and it moves right; the authored ball has its authored values, shows through its own GameObject and moves.
- The IL2CPP player: `CSharpSetup.BuildPlayer -tideIl2cpp` and `CSharpSample.exe -batchmode -nographics -tide-smoke` (`Assets/Scripts/CSharpSmoke.cs`, in Assembly-CSharp, reading `Body` through `TideEntity.Get`): `Tide C# smoke: running True, ball (160.0, 120.0) radius 20 moved True, player mine True radius 16 velocity (250.0, 0.0): PASS`, exit 0.
- Native: `tide_cli_tests`' `unity_csharp_lowered_is_the_games` (the sources, their order, names and text, the stamp, `unity_csharp_any`) and `unity_code_writes_no_csharp_of_the_games_csharp` (the Sample's schema with Spinner and Trail declared in C#: no Spinner script, the stale one swept, Ball's `trail` not naming `Tide.Game.Trail`, TideGame.cs and components.json without them); `tidels_tests`' `lsp_unity_game_is_its_assets_with_what_tide_unity_wrote` (a `.tide` system taking the C#'s `Score` has no diagnostic); `tide_csharp_analyzer_fresh`.

To run them (Windows; a scratch tide as notes/unity.md's runs use, built from the checkout's debug and mingw-release trees): in `unity/CSharpSample`, Unity once with `-batchmode -nographics -noAudio -quit` (compiles, so the analyzer writes the Tide; `-executeMethod CSharpSetup.Make` makes the scene again), then `<tide> unity Assets -o Library/Tide --assets Assets --once`, then `-runTests -testPlatform EditMode` and `PlayMode` with `-tide-command <tide>`, and for the player `-executeMethod CSharpSetup.BuildPlayer -tideOut <folder> -tideIl2cpp -quit`. Before committing, put back `ProjectSettings/ProjectSettings.asset`'s `scriptingBackend` (the IL2CPP build sets it) and com.tide.game if another tide rewrote it.

Runs (2026-12-01, Unity 6000.6.0f1, hidden batch, `-noAudio`, BelowNormal, `TIDE_HIDDEN`): EditMode 6/6, PlayMode 3/3, the IL2CPP smoke PASS; `tide_cli_tests` unity 15/15 and `tidels_tests` unity 3/3 (debug tree); `tide_csharp_analyzer_fresh`. Not run: the Sample's suites (no Sample assembly references Tide.Api, and a `[TideType]` value reads as before), macOS/Linux, other players, a Unity 6000.0-6000.3 editor (the 4.3.1 pin is for them), an IDE's analysis (Rider or Visual Studio showing the errors: the analyzer is in the generated `.csproj`).

**Gaps**

- The lowering reports TCS0001 for any interface, record or enum declaration in an assembly that has Tide code, which Burst-style should leave alone; and it has no line map, so tidec's errors in lowered code point at the `.tide` rather than the C#.
- C# can't reach types declared in `.tide` files yet (the Open item "C# and `.tide` together"): the lowering would take com.tide.game's classes and `Value`s (`[TideType]` names them) as Tide's types, and the game's asmdef would reference Tide.Game. The other way, `.tide` using C# types, works.
- `Tide.Entity` in the API holds nothing, so an entity field of a C# component reads as zero in Unity (TideLayout warns); it needs the two words `TideEntityId` has.
- Namespaces: the lowering puts everything in the global namespace; the runtime looks a struct up by its name, then its namespace and name.
- Events, singletons and commands declared in C# have no class for `On`, `Get` and `Send`; local fields aren't read.
- The analyzer asks the compilation for its C# errors (`GetDiagnostics`), which binds the assembly a second time: not measured on a large project.
- Unity.Mathematics: once Tide.Api's types are its, com.tide.unity's package.json depends on `com.unity.mathematics`, which the C# sample's manifest then gets with it.
