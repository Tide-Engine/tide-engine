# shadows: gaps

With stand-ins for the gaps, the rest lowers to the example's C exactly, frags included (except `Color.white`, written as Unity's value). `quaternion.AxisAngle`, `quaternion.identity`, `quaternion.LookRotation`, `float4x4.TRS` and `float4x4.Ortho` lower to Tide's by the same names; `TideShaders.Lit` lowers to `Lit`.

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (Shadows.cs:15)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A frag's own pixel, `this`** (C# API lacks `Pixel`; the spelling reference doesn't say how a frag reads `this`)
   - C#: `[Frag] static void Lit(in Corner corner, out Color color, in Pixel pixel, ...)` reading `pixel.world` (Shadows.cs:52, :58), written as an `Entity entity` parameter is a system's `this`
   - Got: `CS0246: The type or namespace name 'Pixel' could not be found`; with a stand-in, the lowering writes `Tide.Pixel pixel` as a parameter and `pixel.world`
   - Tide: `frag Lit(Corner corner, out Color color, Instance instance, Block block, Stage stage)` reading `this.world`

3. **`Instance.Normal`** (C# API lacks it)
   - C#: `float3 normal = instance.Normal(corner.normal);` (Shadows.cs:54)
   - Got: `CS1061: 'Instance' does not contain a definition for 'Normal'`
   - Tide: `float3 normal = instance.Normal(corner.normal);`

4. **Draws of a game's own vertices, with or without a frag** (C# API lacks them)
   - C#: `stage.map.Instanced(stage.cube, stage.faces, stage.blocks);` (:142), `Draw.Instanced(stage.cube, stage.faces, stage.blocks, TideShaders.Lit);` (:148), `Draw.Mesh(stage.corner, new List<int> { 0, 1, 2, 0, 2, 3 }, TideShaders.LampDepth);` (:151)
   - Got: `CS1503`: `List<Corner>` isn't `List<Vertex3>`, `List<Block>` isn't `List<float4x4>`, a `FragShader<...>` isn't a `Texture`
   - Tide: `stage.map.Instanced(stage.cube, stage.faces, stage.blocks);`, `Draw.Instanced(stage.cube, stage.faces, stage.blocks, Lit);`, `Draw.Mesh(stage.corner, [0, 1, 2, 0, 2, 3], LampDepth);`
