// Tide's language as C#, beside Tide.cs: queries, the World, results, tasks, parallel loops, commands and the
// attributes that say what code is. The lowering reads these declarations; nothing runs their bodies as game code.

using System;
using System.Collections;
using System.Collections.Generic;

namespace Tide
{
    // ---- What a method is ----

    [AttributeUsage(AttributeTargets.Method)] public sealed class CommandAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class VertAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class FragAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class ComputeAttribute : Attribute { }

    // The player a command came from: `[Sender] PlayerID sender`.
    [AttributeUsage(AttributeTargets.Parameter)] public sealed class SenderAttribute : Attribute { }

    // A handler's event as the server confirmed it, or a query row's binding from the confirmed world.
    [AttributeUsage(AttributeTargets.Parameter | AttributeTargets.Field)] public sealed class VerifiedAttribute : Attribute { }

    // A query row's binding as the tick started.
    [AttributeUsage(AttributeTargets.Field)] public sealed class PreviousAttribute : Attribute { }

    // Entities a view or handler runs for, by whether this machine's player owns them.
    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct)] public sealed class WithOwnershipAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct)] public sealed class WithoutOwnershipAttribute : Attribute { }

    // ---- Order ----

    [AttributeUsage(AttributeTargets.Method)]
    public sealed class StageAttribute : Attribute
    {
        public StageAttribute(object phase, int offset = 0) { }
    }

    // A declaration by `nameof(...)`, or a phase by its enum member.
    [AttributeUsage(AttributeTargets.Method, AllowMultiple = true)]
    public sealed class BeforeAttribute : Attribute
    {
        public BeforeAttribute(object what) { }
    }

    [AttributeUsage(AttributeTargets.Method, AllowMultiple = true)]
    public sealed class AfterAttribute : Attribute
    {
        public AfterAttribute(object what) { }
    }

    // ---- Fields and declarations ----

    [AttributeUsage(AttributeTargets.Field | AttributeTargets.Parameter)]
    public sealed class ClampAttribute : Attribute
    {
        public ClampAttribute(float min, float max) { }
    }

    [AttributeUsage(AttributeTargets.Field | AttributeTargets.Parameter)]
    public sealed class MinAttribute : Attribute
    {
        public MinAttribute(float min) { }
    }

    [AttributeUsage(AttributeTargets.Field | AttributeTargets.Parameter)]
    public sealed class MaxAttribute : Attribute
    {
        public MaxAttribute(float max) { }
    }

    [AttributeUsage(AttributeTargets.Field)] public sealed class RotationAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field | AttributeTargets.Parameter)] public sealed class LinearAttribute : Attribute { }

    // A fixed-size array field: `[Length(8)] public int[] lanes` is Tide's `int[8] lanes`.
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class LengthAttribute : Attribute
    {
        public LengthAttribute(int length) { }
    }

    // A command's ordering: its own channel, or none.
    [AttributeUsage(AttributeTargets.Method)]
    public sealed class ChannelAttribute : Attribute
    {
        public ChannelAttribute(object channel) { }
    }

    [AttributeUsage(AttributeTargets.Method)] public sealed class UnorderedAttribute : Attribute { }

    // An extern function's C name, when it differs: or DllImport's EntryPoint.
    [AttributeUsage(AttributeTargets.Method)]
    public sealed class NativeNameAttribute : Attribute
    {
        public NativeNameAttribute(string name) { }
    }

    // A model contract's field by its exact source name (`[Name("Right Hand")] public Bone hand;`), or an Animation
    // asset's clip in a file of several (`[Name("Root|Run")]`).
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class NameAttribute : Attribute
    {
        public NameAttribute(string name) { }
    }

    // An image asset kept as its numbers, not as colors (normal maps, masks): `[Raw, Asset("art/normal.png")]`.
    [AttributeUsage(AttributeTargets.Field)] public sealed class RawAttribute : Attribute { }

    // `asset Grid2<Color> hero = "art/hero.png";` is `[Asset("art/hero.png")] public static readonly Grid2<Color> hero;`.
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class AssetAttribute : Attribute
    {
        public AssetAttribute(string path) { }
    }

    // ---- Queries ----

    // A query's row: its fields are the bindings, `entity` the row's handle; filters go on the struct.
    public interface IRow { }

    public struct Query<TRow> : IEnumerable<TRow> where TRow : struct, IRow
    {
        // `indexed foreach`: the loop promises to be indexed.
        public Query<TRow> Indexed() => this;

        // A row by ref, `foreach (ref var f in fighters)`: in local code, what the loop writes of a row's local
        // fields is written (Tide's `mut` binding)
        public Enumerator GetEnumerator() => default;
        IEnumerator<TRow> IEnumerable<TRow>.GetEnumerator() => throw new InvalidOperationException("Queries run as Tide");
        IEnumerator IEnumerable.GetEnumerator() => throw new InvalidOperationException("Queries run as Tide");

        public struct Enumerator
        {
            readonly TRow[] row;

            Enumerator(TRow[] row) => this.row = row;

            public ref TRow Current => ref row[0];
            public bool MoveNext() => throw new InvalidOperationException("Queries run as Tide");
        }
    }

    // Something that jumps, for views: `entity.Snap()`, `board.Snap()` (a singleton), `f.since.Snap()` (one field).
    public static class Snapping
    {
        public static void Snap(this Entity entity) { }
        public static void Snap<T>(this ref T value) where T : struct { }
    }

    // An input's bool against the previous tick, in match code: `input.jump.Down()` is Tide's `input.jump.down`.
    public static class InputEdges
    {
        public static bool Down(this bool held) => false;
        public static bool Up(this bool held) => false;
    }

    public static class EntityOperations
    {
        public static void Add<T>(this Entity entity, T component) where T : struct, IComponent { }
        public static void Remove<T>(this Entity entity) where T : struct, IComponent { }
        public static void Add<T>(this LocalEntity entity, T component) where T : struct, IComponent { }
        public static void Remove<T>(this LocalEntity entity) where T : struct, IComponent { }
    }

    // `local Spawn(...)`: this machine's own entities.
    public static class Local
    {
        public static LocalEntity Spawn<T1>(T1 a) where T1 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2>(T1 a, T2 b) where T1 : struct, IComponent where T2 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3>(T1 a, T2 b, T3 c)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3, T4>(T1 a, T2 b, T3 c, T4 d)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3, T4, T5>(T1 a, T2 b, T3 c, T4 d, T5 e)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3, T4, T5, T6>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3, T4, T5, T6, T7>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent where T7 : struct, IComponent => default;
        public static LocalEntity Spawn<T1, T2, T3, T4, T5, T6, T7, T8>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent where T7 : struct, IComponent where T8 : struct, IComponent => default;
    }

    // ---- Parallel loops ----

    public static class Parallel
    {
        // `parallel (var f in fighters) { ... }`
        public static void ForEach<TRow>(Query<TRow> rows, Action<TRow> step) where TRow : struct, IRow { }

        // `parallel (var i in items by 2 offset o) { ... }`: an element's index
        public static void For<T>(List<T> items, Action<int> step, int by = 1, int offset = 0) { }

        // `parallel (var at in cells by int2(1, 2) offset int2(0, 1)) { ... }`: a cell's place
        public static void For<T>(Grid2<T> cells, Action<Unity.Mathematics.int2> step, Unity.Mathematics.int2 by = default, Unity.Mathematics.int2 offset = default) where T : struct { }
        public static void For<T>(Grid3<T> cells, Action<Unity.Mathematics.int3> step, Unity.Mathematics.int3 by = default, Unity.Mathematics.int3 offset = default) where T : struct { }
    }

    // ---- Commands and shaders: what the generated TideCommands and TideShaders hand out ----

    // Where a command called from plain C# goes. Lowered code never runs this: Tide calls the command itself.
    // The Unity integration sets `Sink` to submit to the running match.
    public static class Commands
    {
        public static Action<string, Entity?, object[]> Sink;

        public static void Submit(string command, Entity? entity, object[] values)
        {
            if (Sink == null)
                throw new InvalidOperationException($"No match to submit `{command}` to");
            Sink(command, entity, values);
        }
    }

    // A vert, a frag or a compute shader, named for a draw: `TideShaders.Stripes`.
    public struct VertShader<TVertex> { }
    public struct FragShader<TVertex> { }
    public struct ComputeShader { }

    // Tide's Color(float3 rgb, float a), which UnityEngine's Color has no constructor for: `Colors.Of(rgb, 1)`
    public static class Colors
    {
        public static UnityEngine.Color Of(Unity.Mathematics.float3 rgb, float a) => new UnityEngine.Color(rgb.x, rgb.y, rgb.z, a);
    }

    // A configured stage the source generator writes for a game's own shader with Func parameters: Tide's type of
    // the shader's name (`Lit { surface = Striped }`), which the lowering names and never declares.
    [AttributeUsage(AttributeTargets.Struct)] public sealed class ConfiguredStageAttribute : Attribute { }

    // ---- Blocks as scopes ----

    // A call that takes a block, written as a C# scope: `using (GUILayout.Area(Anchor.UpperLeft)) { ... }` is Tide's
    // `GUILayout.Area(Anchor.UpperLeft) { ... }`. A lambda can't use a `ref` parameter; a scope's body can.
    public readonly struct Scope : IDisposable
    {
        public void Dispose() { }
    }

    // ---- Results: `fails`, `try`, `??`, `is`, `!` ----

    public readonly struct Failure<E>
    {
        public readonly E error;
        public Failure(E error) => this.error = error;
    }

    public static class Results
    {
        // `fail e;` is `return Fail(e);`
        public static Failure<E> Fail<E>(E error) => new Failure<E>(error);
    }

    public readonly struct Result<T, E>
    {
        public static implicit operator Result<T, E>(T value) => default;
        public static implicit operator Result<T, E>(Failure<E> failure) => default;

        public T Try() => throw new InvalidOperationException("Results run as Tide");          // try F()
        public T Or(T fallback) => fallback;                                                   // F() ?? fallback
        public T OrDefault() => default;                                                       // F()!
        public bool TryGet(out T value) { value = default; return false; }                     // F() is T value
        public bool Failed(out E error) { error = default; return false; }                     // F() is E error
        public bool Is(E error) => false;                                                      // F() is E.Member
    }

    public readonly struct Result<E>
    {
        public static implicit operator Result<E>(Failure<E> failure) => default;

        public static Result<E> Ok => default;                                                 // return; in a function that fails

        public void Try() => throw new InvalidOperationException("Results run as Tide");       // try F();
        public void OrDefault() { }                                                            // F()!;
        public bool Succeeded() => false;
        public bool Failed(out E error) { error = default; return false; }
        public bool Is(E error) => false;
    }

    // ---- Tasks: `async` and `await` ----

    [System.Runtime.CompilerServices.AsyncMethodBuilder(typeof(TideTaskBuilder))]
    public struct TideTask
    {
        public TideTaskAwaiter GetAwaiter() => default;
    }

    [System.Runtime.CompilerServices.AsyncMethodBuilder(typeof(TideTaskBuilder<>))]
    public struct TideTask<T>
    {
        public TideTaskAwaiter<T> GetAwaiter() => default;
    }

    public struct TideTaskAwaiter : System.Runtime.CompilerServices.INotifyCompletion
    {
        public bool IsCompleted => true;
        public void GetResult() { }
        public void OnCompleted(Action continuation) { }
    }

    public struct TideTaskAwaiter<T> : System.Runtime.CompilerServices.INotifyCompletion
    {
        public bool IsCompleted => true;
        public T GetResult() => default;
        public void OnCompleted(Action continuation) { }
    }

    // What the C# compiler needs to accept `async TideTask`; Tide runs the task, never this.
    public struct TideTaskBuilder
    {
        public static TideTaskBuilder Create() => default;
        public TideTask Task => default;
        public void Start<TStateMachine>(ref TStateMachine stateMachine) where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
        public void SetStateMachine(System.Runtime.CompilerServices.IAsyncStateMachine stateMachine) { }
        public void SetResult() { }
        public void SetException(Exception exception) { }
        public void AwaitOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
            where TAwaiter : System.Runtime.CompilerServices.INotifyCompletion where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
        public void AwaitUnsafeOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
            where TAwaiter : System.Runtime.CompilerServices.ICriticalNotifyCompletion where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
    }

    public struct TideTaskBuilder<T>
    {
        public static TideTaskBuilder<T> Create() => default;
        public TideTask<T> Task => default;
        public void Start<TStateMachine>(ref TStateMachine stateMachine) where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
        public void SetStateMachine(System.Runtime.CompilerServices.IAsyncStateMachine stateMachine) { }
        public void SetResult(T result) { }
        public void SetException(Exception exception) { }
        public void AwaitOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
            where TAwaiter : System.Runtime.CompilerServices.INotifyCompletion where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
        public void AwaitUnsafeOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
            where TAwaiter : System.Runtime.CompilerServices.ICriticalNotifyCompletion where TStateMachine : System.Runtime.CompilerServices.IAsyncStateMachine { }
    }
}
