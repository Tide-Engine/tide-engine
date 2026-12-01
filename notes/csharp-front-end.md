# C# as a front end

Game code written in C#, lowered to Tide by Roslyn, so people coming from Unity (and later Godot's C#) don't have to learn Tide's syntax first. Tide stays the language: the C# a game writes is a spelling of it, checked by Tide's rules, compiled by tidec like any `.tide` file.

Status (2026-12-01): a design the owner agreed to piece by piece, plus a prototype in `compiler/csharp/` that lowers the C# spelling of `docs/examples/first-game.tide`. Nothing user-facing: no docs page, no CMake target, no CI job, nothing in the Unity package. Decided points are the owner's; Proposed points are Claude's picks awaiting the owner; Open points have no answer yet.

Earlier context: compiling Tide *to* C# (the simulation running in .NET) was rejected the same day (it costs the C speed, cross-runtime determinism and the WebAssembly hosting sandbox, and changes nothing users write). Visual scripting (`notes/visual-scripting.md`) answered the same worry ("the Tide language might scare some people") with graphs; this is the text answer.

## Decided (owner, 2026-12-01)

- **Burst-style.** Game C# is ordinary C# that Unity compiles. Marked entry points, and every method they reach, are lowered to Tide; the rest stays plain C#. Errors appear only on lowered paths, with the call chain ("`Damage.Apply` → `Util.Log` → `Console.WriteLine` isn't available in match code").
- **Data types are structs with marker interfaces**, plain names in the `Tide` namespace, no prefix: `IComponent`, `ISingleton`, `IEvent`, `IInput`, `ICommand`. Where a name meets another (`System.ComponentModel.IComponent`, `System.Windows.Input.ICommand`), C#'s ambiguity error makes the script write `Tide.IComponent`: the owner's rule for names Tide and Unity share (`notes/unity.md`). A class implementing one is an error with a "make it a struct" fix (a class shares on copy, which no Tide value does); boxing one to its interface in lowered code is an error.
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

## Open

- **Parallel loops.** A first idea: `Parallel.ForEach(fighters, f => { ... })` and `Parallel.ForEach(items, by: 2, offset: o, i => { ... })` from `Tide`, the lambda lowered inline into a `parallel` loop with its step rules (no closure is ever made). Unity developers know the name from `System.Threading.Tasks`; both imported is the ambiguity error. The other idea is `foreach (var f in fighters.Parallel())`.
- **Async.** A first idea: `[On] static async TideTask Countdown(RoundStarted e, ref Round round)` with `await Wait.Seconds(1)`, where `TideTask` is a task-like type (C# 7's `AsyncMethodBuilder`, so C# 9 is enough): the C# compiler checks `async`/`await` as it does for any task, and the method is lowered to Tide's `async event`. Plain C# never runs it.
- **Queries**: the parameter's type and filters (`Query<(Body body, Fighter fighter)>` with `[With(typeof(...))]` on the parameter is one idea), rows and `entity`, borrowing by helpers, `previous` and `verified` bindings.
- **The World**: `World`/`ref World` parameters, and `Edit<T>(target, ...)`'s block (a lambda with a `ref` parameter).
- **Commands**: the call. Tide's is a function call; the attribute spelling `[Command] static void Rename(string name, ref Name mine, PlayerID sender)` makes `Game.Rename(entity, "Ada")` a call from C#, which the IL rewrite turns into a submit.
- Errors as values (`fails`, `T?`, `try`), local handlers (`[On, Local]`?), `with ownership`, GUI, generics, `extern` C, inputs' `Sanitize`/`Predict`, assets, prefabs.
- **Where lowering runs**: inside Unity's compile (an analyzer, which sees exactly what Unity compiles and reports into the IDE and Console) or tide running a .NET tool. Outside Unity, a C# game would need .NET for Roslyn.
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
