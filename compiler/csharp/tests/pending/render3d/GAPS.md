# render3d: gaps

The C# compiles against Render3D's declarations (`tide.txt`, `tide-cs --tide`) but for one line. With that line and
the filter below written by hand into the lowered Tide, the generated C is the original's but for the degrees (3) and
the order Tide numbers components in (a spawn's fields: the lowering declares them after the code).

1. **A configured shader stage has no C#** (the C# API and `tidec --csharp-data`): a frag or vert with a `Func`
   parameter is a value Tide makes with an initializer, `Render3D.Lit { surface = Striped }`, and keeps in a field
   (`Material.shader`, `local Lit shader`). Neither the type nor the field is in the data structs.
   - `Render3DShowcase.cs:102`: `material.shader = new Render3D.Lit { surface = Striped };`
   - C#: `error CS1061: 'Material' does not contain a definition for 'shader'`; `error CS0234: The type or namespace name
     'Lit' does not exist in the namespace 'Tide.Game.Render3D'`
   - Tide: `material.shader = Render3D.Lit { surface = Striped };`. A spelling to pick: a struct of each configured
     frag or vert in the data C# (`public partial struct Lit { public SurfaceFunction surface; }`, its `Func` parameters
     as fields, delegates where one has a `mut` parameter, as `tidec --csharp-data` writes for fields already), which the
     lowering writes as Tide's initializer.

2. **No C# for a filter on a local component**: `with local Sun` (as render2d's 2).
   - `Render3DShowcase.cs:107`: `[View, Before(Render3D.Stages.Prepare), With(typeof(Sun))] static void ConfigureSun([Local] ref Render3D.DirectionalLight light, in Controls controls)`
   - tidec: `'DirectionalLight' is local and 'Sun' belongs to the match, and no entity has both`.
   - Tide: `view ConfigureSun(mut local Render3D.DirectionalLight light, with local Sun, Controls controls)`

3. **Degrees** (the lowering): `30deg` has no C#; `math.radians(30)` lowers to `Math.Radians(30.0)`, a call in the C
   (`tide_radians_f(45.0f)`) where Tide's literal is a constant (`0.785398185f`). The same value; another C.
   - `Render3DShowcase.cs:64, 81, 162`: `math.radians(30)`, `math.radians(25)`, `verticalFov = math.radians(45)`
   - Tide: `30deg`. The fix: `math.radians(<constant>)` and `<constant> * Mathf.Deg2Rad` lowered as `<constant>deg`.
