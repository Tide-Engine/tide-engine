# noise: gaps

`docs/examples/noise.tide`. With the draw removed from the C# and from a copy of the example, and `[Local]` dropped from the scene (the copy's `local scene` made `scene`), the C# lowers, tidec takes it with no warning, and the generated C is that copy's exactly. The frag and `FieldAt` lower to the example's text, `mut` locals included; without a draw tidec doesn't compile the frag to WGSL, so its shader code wasn't compared.

## No draw takes a frag (shaders, step 3)

- C#: `Draw.Mesh(field.corners, field.faces, TideShaders.Shade);` (Noise.cs:85)
- Happened: `error CS1503: Argument 1: cannot convert from 'List<FieldVertex>' to 'List<Tide.Vertex>'` and `Argument 3: cannot convert from 'Tide.FragShader<FieldVertex>' to 'Tide.Texture'`
- Should lower to: `Draw.Mesh(field.corners, field.faces, Shade);`
- Needs: `Draw.Mesh<V>(List<V> vertices, List<int> indices, FragShader<V> frag)`.

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Noise.cs:13-14)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
