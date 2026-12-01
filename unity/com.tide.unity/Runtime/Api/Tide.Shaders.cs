// Tide's GPU code as C#, beside the generated built-ins: what a shader's `this` is, draws that name a vert or a frag
// (`Draw.Mesh(v, i, TideShaders.Wave, TideShaders.Stripes)`), and the audio thread's block. The lowering reads these
// declarations; nothing runs their bodies.

using System;
using System.Collections.Generic;
using Unity.Mathematics;
using Color = UnityEngine.Color;

namespace Tide
{
    // What a shader's `this` is, taken as its parameter: a frag's pixel, a vert's vertex as the engine places it, a
    // compute shader's invocation. `[Frag] static void Mirror(in Corner c, out Color color, in Pixel pixel)` reads
    // `pixel.world`, Tide's `this.world`.
    public struct Pixel
    {
        public float2 position;
        public float depth;
        public float3 world;
        public bool front;

        public float Ddx(float value) => throw null;
        public float Ddy(float value) => throw null;
        public float Fwidth(float value) => throw null;
    }

    public struct PlacedVertex
    {
        public float4 clip;
    }

    public struct Invocation
    {
        public int index;
        public int3 at;
        public int3 local;
        public int3 group;
        public int3 count;
    }

    // [Audio]: a function the audio thread runs, `audio Sine(mut Samples samples, ...)`.
    [AttributeUsage(AttributeTargets.Method)] public sealed class AudioAttribute : Attribute { }

    // The block an audio declaration fills: `samples.values[i]`.
    public struct Samples
    {
        public float[] values;
    }

    // An audio declaration's knobs, called as Tide calls it: `TideAudio.Sine(new Note { ... })` is `Sine(Note { ... })`.
    public struct AudioEffect<TKnobs> where TKnobs : struct
    {
        public static implicit operator Effect(AudioEffect<TKnobs> effect) => throw null;
    }

    // Field attributes Tide has: an input's field in absolute terms, a field views don't blend.
    [AttributeUsage(AttributeTargets.Field)] public sealed class AbsoluteAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class SnapAttribute : Attribute { }

    // ---- Draws that name a vert or a frag: a game's own vertices, a mesh asset, instances, a blit ----
    // Each form also takes the draw's values last, a struct of the game's (Tide's per-draw values struct).

    public static partial class Draw
    {
        public static void Mesh<V>(List<V> vertices, List<int> indices, FragShader<V> frag) where V : struct => throw null;
        public static void Mesh<V>(List<V> vertices, List<int> indices, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;
        public static void Mesh<V>(List<V> vertices, List<int> indices, float4x4 transform, FragShader<V> frag) where V : struct => throw null;
        public static void Mesh<V>(List<V> vertices, List<int> indices, float4x4 transform, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;
        public static void Mesh<V, P>(List<V> vertices, List<int> indices, FragShader<V> frag, P values) where V : struct where P : struct => throw null;
        public static void Mesh<V, P>(List<V> vertices, List<int> indices, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where P : struct => throw null;
        public static void Mesh<V, P>(List<V> vertices, List<int> indices, float4x4 transform, FragShader<V> frag, P values) where V : struct where P : struct => throw null;
        public static void Mesh<V, P>(List<V> vertices, List<int> indices, float4x4 transform, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where P : struct => throw null;
        public static void Mesh<V>(Mesh<V> mesh, float4x4 transform, FragShader<V> frag) where V : struct => throw null;
        public static void Mesh<V>(Mesh<V> mesh, float4x4 transform, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;

        public static void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I, P>(List<V> vertices, List<int> indices, List<I> instances, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I, P>(List<V> vertices, List<int> indices, List<I> instances, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;

        // A mesh asset's instances, and a skinned model's (each item's optional `Pose pose` field animates it): a
        // baked crowd's is `Draw.Instanced(stalk, items, Tide.TideShaders.BakedSkin, Lit, poses)`.
        public static void Instanced<V, I>(Mesh<V> mesh, List<I> instances) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(Mesh<V> mesh, List<I> instances, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(Mesh<V> mesh, List<I> instances, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I, P>(Mesh<V> mesh, List<I> instances, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I, P>(Mesh<V> mesh, List<I> instances, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I>(Mesh<V> mesh, List<I> instances, Texture texture, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I, P>(Mesh<V> mesh, List<I> instances, Texture texture, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I>(SkinnedMesh<V> model, List<I> instances) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(SkinnedMesh<V> model, List<I> instances, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I>(SkinnedMesh<V> model, List<I> instances, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I, P>(SkinnedMesh<V> model, List<I> instances, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I, P>(SkinnedMesh<V> model, List<I> instances, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;
        public static void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances, Texture texture, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;
        public static void Instanced<V, I, P>(List<V> vertices, List<int> indices, List<I> instances, Texture texture, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where I : struct where P : struct => throw null;

        // A skinned model with its pose and a vert or a frag: `Draw.SkinnedMesh(hero, transform, pose, Lit)`.
        public static void SkinnedMesh<V>(SkinnedMesh<V> model, float4x4 transform, Pose pose, FragShader<V> frag) where V : struct => throw null;
        public static void SkinnedMesh<V>(SkinnedMesh<V> model, float4x4 transform, Pose pose, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;
        public static void SkinnedMesh<V, P>(SkinnedMesh<V> model, float4x4 transform, Pose pose, FragShader<V> frag, P values) where V : struct where P : struct => throw null;
        public static void SkinnedMesh<V, P>(SkinnedMesh<V> model, float4x4 transform, Pose pose, VertShader<V> vert, FragShader<V> frag, P values) where V : struct where P : struct => throw null;

        // A frag over a whole destination, reading `source`: post effects
        public static void Blit(Texture source, RenderTarget destination, FragShader<Vertex> frag) => throw null;
        public static void Blit<P>(Texture source, RenderTarget destination, FragShader<Vertex> frag, P values) where P : struct => throw null;
    }

    public partial struct RenderTarget
    {
        public void Mesh<V>(List<V> vertices, List<int> indices, FragShader<V> frag) where V : struct => throw null;
        public void Mesh<V>(List<V> vertices, List<int> indices, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;
        public void Mesh<V>(List<V> vertices, List<int> indices, float4x4 transform, FragShader<V> frag) where V : struct => throw null;
        public void Mesh<V>(List<V> vertices, List<int> indices, float4x4 transform, VertShader<V> vert, FragShader<V> frag) where V : struct => throw null;
        public void Mesh<V>(Mesh<V> mesh, float4x4 transform, FragShader<V> frag) where V : struct => throw null;
        public void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances) where V : struct where I : struct => throw null;
        public void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances, FragShader<V> frag) where V : struct where I : struct => throw null;
        public void Instanced<V, I>(List<V> vertices, List<int> indices, List<I> instances, VertShader<V> vert, FragShader<V> frag) where V : struct where I : struct => throw null;

        // Whether it's a target at all: a field's starts as none
        public bool valid => throw null;
        // A target of several colors: each, as a texture
        public Texture[] colors => throw null;
        // The window's size, with several colors: `RenderTarget.Window(Format.Rgba8, Format.Rgba16f)`
        public static RenderTarget Window(Format first, Format second, params Format[] more) => throw null;
    }

    public partial struct Mesh<V>
    {
        // A mesh asset's vertices and triangles, to read on the CPU
        public List<V> vertices => throw null;
        public List<int> indices => throw null;
    }

    public partial struct Cubemap
    {
        // Its six faces, each a target to draw into: `cube.faces[face]`
        public RenderTarget[] faces => throw null;
    }

    // ---- Parallel loops as a foreach, whose body can change `ref` parameters as a lambda's can't ----

    public static class ParallelLoops
    {
        // `foreach (var f in fighters.Parallel())` is `parallel (var f in fighters)`
        public static IEnumerable<TRow> Parallel<TRow>(this Query<TRow> rows) where TRow : struct, IRow => throw null;
        // `foreach (var i in items.Parallel(by: 2, offset: o))`: an element's index
        public static IEnumerable<int> Parallel<T>(this List<T> items, int by = 1, int offset = 0) => throw null;
        // `foreach (var at in cells.Parallel(by: new int2(1, 2)))`: a cell's place
        public static IEnumerable<int2> Parallel<T>(this Grid2<T> cells, int2 by = default, int2 offset = default) where T : struct => throw null;
        public static IEnumerable<int3> Parallel<T>(this Grid3<T> cells, int3 by = default, int3 offset = default) where T : struct => throw null;
        // `indexed foreach` over a list
        public static List<T> Indexed<T>(this List<T> items) => items;
    }
}
