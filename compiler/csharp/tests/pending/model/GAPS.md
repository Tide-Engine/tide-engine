# model: gaps

Shaders are step 3, so most of this is expected; listed so step 3 has the cases. The C# doesn't compile, so the
lowering's own refusals (if any) aren't known yet.

1. **`[Local]` on a scene is refused** (the lowering): `[Local] public struct Main : IScene { }` (TCS0002).
   Tide: `local scene Main { }`

2. **`Instance` has no `Normal`** (the C# API).
   - `Model.cs:45`: `float3 normal = instance.Normal(corner.normal);`
   - C#: `error CS1061: 'Instance' does not contain a definition for 'Normal'`
   - Tide: `float3 normal = instance.Normal(corner.normal);`

3. **`Color * float` doesn't compile** (the UnityEngine stand-in: Unity's `Color` has `operator *(Color, float)`).
   - `Model.cs:47`: `color = corner.color * (0.25f + 0.75f * ...);`
   - C#: `error CS0019: Operator '*' cannot be applied to operands of type 'Color' and 'float'`
   - Tide: `color = corner.color * (0.25 + 0.75 * ...);`

4. **No draw of a `Mesh<V>` with a frag** (the C# API; shaders' draws are step 3).
   - `Model.cs:61`: `Draw.Mesh(Art.rocket, float4x4.TRS(...), TideShaders.Lit);`
   - C#: `error CS1503` on all three arguments (the only `Draw.Mesh`es take lists and a texture).
   - Tide: `Draw.Mesh(rocket, float4x4.TRS(float3(0, 1.2, 0), turned, float3(0.85)), Lit);`

5. **`Mesh<V>` has no `vertices` or `indices`** (the C# API).
   - `Model.cs:67`: `Art.rocket.vertices.Count`, `Art.rocket.indices.Count`
   - C#: `error CS1061: 'Mesh<Corner>' does not contain a definition for 'vertices'` (and `indices`)
   - Tide: `rocket.vertices.count`, `rocket.indices.count`

6. **The asset isn't found from tide-cs's temporary folder** (as in `assets`): `art/rocket.glb` is relative to the
   game's files. Expected once the rest compiles.
