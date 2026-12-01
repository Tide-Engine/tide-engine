# textures: gaps

`docs/examples/textures.tide`. With the gaps below worked around in a scratch copy (a `GetEnumerator` extension for `Grid2<T>` declared beside the game, the grid's default dropped and `Draw.Mesh(corners, indices)` drawn without the grid in the C# and in a copy of the example alike, `[Local]` dropped from the scene), the C# lowers, tidec takes it with no warning, and the generated C is that copy's except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value). `(int2)Math.Floor(...)` lowers to the example's `int2(...)`.

## `[Default]` can't make a grid

- C#: `[Default(16, 16)] public Grid2<Color> pixels;` (Textures.cs:21). C# 9 has no other place for a default; `[Default]`'s numbers are a vector's parts, so this reads as "16 by 16".
- Happened: `error TCS0006: `pixels` is a Grid2<Color>, which takes 1 number in [Default(...)], and this gives 2`
- Should lower to: `Grid2<Color> pixels = Grid2(16, 16);`
- The C# 10+ spelling, `public Grid2<Color> pixels = new Grid2<Color>(16, 16);` with `public Canvas() { }`, already lowers (to `Grid2<Color> pixels = Grid2<Color>(16, 16);`, checked in a scratch game).

## A grid has no foreach in C#

- C#: `foreach (var at in canvas.pixels)` (Textures.cs:36)
- Happened: `error CS1579: foreach statement cannot operate on variables of type 'Grid2<Color>' because 'Grid2<Color>' does not contain a public instance or extension definition for 'GetEnumerator'`
- Should lower to: `foreach (var at in canvas.pixels)`, `at` an `int2`. A `GetEnumerator()` returning an enumerator of `int2` on `Grid2<T>` (and `int3` on `Grid3<T>`) is enough: the lowering writes the foreach unchanged.

## A grid of colors isn't a `Texture` in C#

- C#: `Draw.Mesh(corners, new List<int> { 0, 1, 2, 0, 2, 3 }, canvas.pixels, canvas.point ? Filter.Point : Filter.Bilinear);` (Textures.cs:59)
- Happened: `error CS1503: Argument 3: cannot convert from 'Tide.Grid2<UnityEngine.Color>' to 'Tide.Texture'`
- Should lower to: `Draw.Mesh(corners, [0, 1, 2, 0, 2, 3], canvas.pixels, canvas.point ? Filter.Point : Filter.Bilinear);` Tide takes a `Grid2<Color>` wherever a `Texture` goes; the API needs an implicit conversion from `Grid2<Color>` to `Texture` (C# can't declare one on a closed generic, so likely `Texture`'s `implicit operator Texture(Grid2<Color> grid)`).

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Textures.cs:14-15)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
