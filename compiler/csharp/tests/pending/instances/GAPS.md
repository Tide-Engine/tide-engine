# instances: gaps

With each gap worked around by hand, the rest lowers to the example's C exactly, the vert and frag included (except `Color.white`, written as Unity's value).

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (Instances.cs:15)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A draw of a game's own vertices, naming its shaders** (C# API lacks it)
   - C#: `Draw.Instanced(swarm.quad, swarm.faces, swarm.motes, TideShaders.Place, TideShaders.Glow);` (Instances.cs:88)
   - Got: `CS1503` for each argument: `Draw.Instanced` takes only `List<Vertex>`/`List<Vertex3>` and a texture, not `List<Corner>` and `VertShader<Corner>`/`FragShader<Corner>` handles
   - Tide: `Draw.Instanced(swarm.quad, swarm.faces, swarm.motes, Place, Glow);`
   - Wanted: overloads like `Instanced<V, T>(List<V> vertices, List<int> indices, List<T> instances, VertShader<V> vert, FragShader<V> frag)`, and one with the frag alone, the same for `Mesh` (with and without a transform) and for `RenderTarget`'s.
