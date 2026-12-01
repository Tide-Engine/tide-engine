# outputs: gaps

Shaders are step 3, so most of this is expected; listed so step 3 has the cases. The C# doesn't compile, so the
lowering's own refusals (if any) aren't known yet.

1. **`[Local]` on a scene is refused** (the lowering): `[Local] public struct Main : IScene { }` (TCS0002).
   Tide: `local scene Main { }`

2. **A frag's pixel (`this`) has no spelling** (the reference and the API).
   - `Outputs.cs:55`: `[Frag] static void Fill(..., in Block block, in Pixel pixel)`, read as `pixel.world.x`
     (a guess: the reference doesn't say how a frag reads its `this`).
   - C#: `error CS0246: The type or namespace name 'Pixel' could not be found`
   - Tide: `place = Color(this.world.x, this.world.y, this.world.z);`

3. **`Instance` has no `Normal`** (the C# API).
   - `Outputs.cs:57`: `float3 facing = instance.Normal(corner.normal);` (CS1061)
   - Tide: `float3 facing = instance.Normal(corner.normal);`

4. **`RenderTarget.Window` takes one format** (the C# API): several color images aren't declared.
   - `Outputs.cs:116`: `RenderTarget.Window(Format.Rgba8, Format.Rgba16f, Format.Rgba16f)`
   - C#: `error CS1501: No overload for method 'Window' takes 3 arguments`
   - Tide: `RenderTarget.Window(Format.Rgba8, Format.Rgba16f, Format.Rgba16f)`

5. **`RenderTarget` has no `colors`** (the C# API).
   - `Outputs.cs:117`: `stage.normals = stage.scene.colors[1];` (CS1061)
   - Tide: `stage.normals = stage.scene.colors[1];`

6. **No instanced draw of the game's own vertex with a frag** (the C# API; step 3).
   - `Outputs.cs:138`: `stage.scene.Instanced(stage.cube, stage.faces, stage.blocks, TideShaders.Fill);`
   - C#: `error CS1503` (`List<Corner>` isn't `List<Vertex3>`, `List<Block>` isn't `List<float4x4>`, a frag isn't a
     `Texture`)
   - Tide: `stage.scene.Instanced(stage.cube, stage.faces, stage.blocks, Fill);`

7. **No `Draw.Blit`** (the C# API; listed as step 3 in the generated file).
   - `Outputs.cs:151`: `Draw.Blit(stage.scene.color, Draw.window, TideShaders.Light);`
   - C#: `error CS0117: 'Draw' does not contain a definition for 'Blit'`
   - Tide: `Draw.Blit(stage.scene.color, Draw.window, Light);`
