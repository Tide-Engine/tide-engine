# render2d: gaps

The C# compiles against Render2D's declarations (`tide.txt`, `tide-cs --tide`) and lowers; tidec refuses two lines of
the Tide written. With both written by hand into the lowered file, the generated C is the original's but for a float
written `0.1f` for `0.10f` (the same value).

1. **An asset's own attributes aren't written** (the lowering, `Lowerer.Declarations.cs`, `Asset`): `[Raw]` is lost.
   - `Render2DGarden.cs:26`: `[Raw, Asset("assets/render2d/floor-normal.png")] public static readonly Texture floorNormal;`
   - Lowered: `asset Texture floorNormal = "...";`, then tidec: `a [Raw] Texture field takes a [Raw] Texture asset, field
     or grid, not a color texture` at `material.normalMap = floorNormal;`
   - Tide: `[Raw] asset Texture floorNormal = "assets/render2d/floor-normal.png";` (the fix: `PassedAttributes(field)`
     before `asset`, as fields and parameters have; `[LOD]`, `[Parts]`, `[BlendShapes]`, `[Name]`, `[Retarget]` too).

2. **No C# for a filter on a local component** (the lowering, `Filters`): `with local MovingLight`.
   - `Render2DGarden.cs:112`: `[View, Before(Render2D.Stages.Prepare), With(typeof(MovingLight))] static void MoveLamp([Local] ref Transform transform, in Controls controls)`
   - Lowered: `view MoveLamp(mut local Transform transform, Controls controls, with MovingLight)`; tidec: `'Transform' is
     local and 'MovingLight' belongs to the match, and no entity has both`.
   - Tide: `view MoveLamp(local mut Transform transform, with local MovingLight, Controls controls)`. A spelling to pick:
     `[With(typeof(MovingLight), Local = true)]`, or `[WithLocal(typeof(MovingLight))]`.

3. **Degrees**: `37deg` is written `math.radians(37)` (C# has no degree literal), lowered `Math.Radians(37)`. Here the
   C came out the same; in render3d a `verticalFov = math.radians(45)` didn't (render3d's 3).
