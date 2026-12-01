# render3d-materials: gaps

The C# compiles against Render3D's declarations (`tide.txt`, `tide-cs --tide`) but for one statement; without it the
rest lowers, and tidec refuses only the `[Raw]` maps. The coverage callbacks (`material.coverage = (..., ref
Render3D.Coverage coverage) => ...`) compile through the delegate `tidec --csharp-data` writes for a function field
with a `mut` parameter (`Material.CoverageFunction`).

1. **A configured shader stage has no C#** (as render3d's 1): `Render3D.Lit { surface = ... }` in `Material.shader`.
   - `Render3DMaterials.cs:150`: `material.shader = new Render3D.Lit { surface = (Render3D.SurfaceInput input, ref Render3D.Surface surface) => AdjustMaps(input, ref surface, ...) };`
   - C#: `error CS1061: 'Material' does not contain a definition for 'shader'`; `error CS0234: ... 'Lit' does not exist in
     the namespace 'Tide.Game.Render3D'`

2. **An asset's own attributes aren't written** (as render2d's 1): `[Raw, Asset("assets/render3d/tiles-normal.png")]`
   lowers without `[Raw]`; tidec: `a [Raw] Texture field takes a [Raw] Texture asset, field or grid, not a color
   texture` at `material.normalMap = normals;` (and `maskMap`, `heightMap`).

3. **Degrees** (as render3d's 3): `-20deg`, `45deg` written `math.radians(-20)`, `math.radians(45)`.
