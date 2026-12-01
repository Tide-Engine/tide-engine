# wrap: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `Wrap.cs:14-15`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A grid can't be looped over** (the C# API: `Grid2<T>` has no `GetEnumerator`).
   - `Wrap.cs:39`: `foreach (var at in tiles.tile)`
   - C#: `error CS1579: foreach statement cannot operate on variables of type 'Grid2<Color>'`
   - Tide: `foreach (var at in tiles.tile)`, `at` an `int2` place.

3. **A grid of colors isn't a `Texture`** (the C# API: no conversion, no overload).
   - `Wrap.cs:63`: `Draw.Mesh(corners, new List<int> { ... }, tiles.tile, Filter.Point, tiles.wrap);`
   - C#: `error CS1503: Argument 3: cannot convert from 'Tide.Grid2<UnityEngine.Color>' to 'Tide.Texture'`
   - Tide: `Draw.Mesh(corners, [0, 1, 2, 0, 2, 3], tiles.tile, Filter.Point, tiles.wrap);`
   - An implicit `Grid2<Color>` (and `Grid2<float>`...) to `Texture` conversion would say what Tide says.

4. **C# 9 can't say an enum's or a grid's default** (the C# API): `[Default]` takes numbers and bools only, so
   `tile` and `wrap` are C# 10 field initializers with `public Tiles() { }`, and the folder has a `csc.rsp` for C# 12.
   - Tide: `Grid2<Color> tile = Grid2(8, 8);`, `Wrap wrap = Wrap.Repeat;`
   - (The C# 12 form lowers to `Grid2<Color>(8, 8)`, which tidec takes.)

With 1 fixed in the lowered Tide, and 2 and 3 written around in a scratch copy then put back in the lowered Tide,
tidec takes it and the generated C is the example's but for `Color.white` as Unity's value and the view's source line.
