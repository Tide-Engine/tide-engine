# skybox: gaps

With stand-ins for the gaps, the rest lowers to the example's C exactly, frags included (except `Color.black`, written as Unity's value). `[Asset("art/sky_??.png")] public static readonly Cubemap sky;` lowers to the `asset` and frags read it as `sky`; `using (into.Cull(Cull.Front)) using (into.Depth(Depth.None)) { ... }` lowers to nested blocks, which give the same C as the example's `into.Cull(Cull.Front), into.Depth(Depth.None) { ... }`.

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (Skybox.cs:16)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A frag's own pixel, `this`** (C# API lacks `Pixel`; the spelling reference doesn't say how a frag reads `this`)
   - C#: `[Frag] static void Mirror(in Corner corner, out Color color, in Pixel pixel, in Room room)` reading `pixel.world` (Skybox.cs:72-74)
   - Got: `CS0246: The type or namespace name 'Pixel' could not be found`
   - Tide: `frag Mirror(Corner corner, out Color color, Room room)` reading `this.world`

3. **`Instance.Normal`** (C# API lacks it)
   - C#: `float3 normal = instance.Normal(corner.normal);` (Skybox.cs:63)
   - Got: `CS1061: 'Instance' does not contain a definition for 'Normal'`
   - Tide: `float3 normal = instance.Normal(corner.normal);`

4. **A cubemap's faces as targets** (C# API lacks it)
   - C#: `var into = room.around.faces[face];` (Skybox.cs:141)
   - Got: `CS1061: 'Cubemap' does not contain a definition for 'faces'`
   - Tide: `var into = room.around.faces[face];` (a `RenderTarget`)

5. **Draws of a game's own vertices, naming a frag** (C# API lacks them)
   - C#: `into.Mesh(room.ball, room.faces, all, TideShaders.Sky);`, `into.Instanced(room.ball, room.faces, room.moons, TideShaders.Painted);` (:148, :150), `Draw.Mesh(room.ball, room.faces, float4x4.TRS(...), TideShaders.Sky);`, `Draw.Instanced(room.ball, room.faces, room.moons, TideShaders.Painted);`, `Draw.Mesh(..., TideShaders.Mirror);` (:170-173)
   - Got: `CS1503`: `List<Corner>` isn't `List<Vertex>`/`List<Vertex3>`, a `FragShader<Corner>` isn't a `Texture`
   - Tide: `into.Mesh(room.ball, room.faces, all, Sky);` and the rest with the frag's name
