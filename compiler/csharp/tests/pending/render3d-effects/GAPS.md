# render3d-effects: gaps

The C# compiles against Render3D's declarations (`tide.txt`, `tide-cs --tide`) but for the deform below; without it
the rest lowers and tidec takes it.

1. **A configured shader stage has no C#** (as render3d's 1): `Render3D.Deform { vertex = ... }` in `Material.vertex`.
   - `Render3DEffects.cs:119-127`: `material.vertex = null;` and
     `material.vertex = new Render3D.Deform { vertex = (Render3D.VertexInput input, ref Render3D.MeshVertex vertex) => Bend(input, ref vertex, amount) };`
   - C#: `error CS1061: 'Material' does not contain a definition for 'vertex'`; `error CS0234: ... 'Deform' does not
     exist in the namespace 'Tide.Game.Render3D'`
   - Tide: `material.vertex = Render3D.Deform { vertex = (Render3D.VertexInput input, mut Render3D.MeshVertex vertex) => Bend(input, vertex, amount) };`

2. **A model's clip names a contract** (by design: C# can't read the model's file): `RibbonParts { Animation slide; }`
   and `SkinnedMesh<Render3D.MeshVertex, RibbonParts> ribbon`, so the lowered Tide has the contract, which the original
   (`asset Render3D.SkinnedMesh3D ribbon`, names read from the file) needn't: its C differs by that struct, as crowd's.

3. **`Color(float3, float)` has no C#**: UnityEngine's `Color` has no constructor of a vector and an alpha, and C#
   can't add one. Written as `float3 tinted = ...; color = new Color(tinted.x, tinted.y, tinted.z, 1);`, another Tide
   (a local and three reads) and so another C.
   - Tide: `color = Color(float3(sample.r, sample.g, sample.b) * settings.multiplier, 1);`. A spelling to pick: a
     `ColorExtensions`-style static, `Colors.Of(rgb, 1)`, which the lowering writes as Tide's constructor.

4. **Degrees** (as render3d's 3): `45deg` written `math.radians(45)`.
