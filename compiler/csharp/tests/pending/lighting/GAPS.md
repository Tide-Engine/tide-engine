# lighting: gaps

`docs/examples/lighting.tide`. With the draw removed, `instance.Normal(...)` replaced and the color arithmetic cut in a scratch copy, the frag and the view lower to the example's text line for line (`mut float diffuse`, `quaternion.identity`, `quaternion.AxisAngle(float3(0, 1, 0), globe.turn)`, the `GUILayout.Area` block); the generated C wasn't compared, as those cuts leave locals unused, which tidec warns about.

## No draw takes a frag (shaders, step 3)

- C#: `Draw.Mesh(globe.corners, globe.faces, float4x4.TRS(new float3(0), spin, new float3(1, globe.squash, 1)), TideShaders.Lit);` (Lighting.cs:93)
- Happened: `error CS1503: Argument 1: cannot convert from 'List<Corner>' to 'List<Tide.Vertex>'`; arguments 3 and 4 matched against `Texture` and `Filter`
- Should lower to: `Draw.Mesh(globe.corners, globe.faces, float4x4.TRS(float3(0), spin, float3(1, globe.squash, 1)), Lit);`
- Needs: `Draw.Mesh<V>(List<V> vertices, List<int> indices, float4x4 transform, FragShader<V> frag)`.

## `Instance` has no `Normal`

- C#: `float3 normal = instance.Normal(corner.normal);` (Lighting.cs:43), `instance` being `in Instance instance`
- Happened: `error CS1061: 'Instance' does not contain a definition for 'Normal'`
- Should lower to: `float3 normal = instance.Normal(corner.normal);` (the generated `Instance` has only its `transform` field; a shader's own calls wait for step 3)

## The `UnityEngine.Color` stand-in has no operators

- C#: `color = paint * (0.12f + diffuse * 0.88f) + new Color(1, 1, 1, 0) * glint;` (Lighting.cs:52)
- Happened: `error CS0019: Operator '*' cannot be applied to operands of type 'Color' and 'float'`. Unity's own `Color` has `+`, `-`, `*` (by a color and by a float) and `/`, so this compiles in Unity; `compiler/csharp/UnityStubs`' `Color` declares none.
- Should lower to: `color = paint * (0.12 + diffuse * 0.88) + Color(1, 1, 1, 0) * glint;` (a binary operator lowers as written, so only the stand-in is missing)

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Lighting.cs:14-15)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
