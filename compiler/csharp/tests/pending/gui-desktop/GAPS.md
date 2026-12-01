# gui-desktop: gaps

`docs/examples/gui-desktop.tide`. Past the first two gaps the lowering refuses every `Rect` field, so this was checked with a scratch build of tide-cs that maps them (`receiver.x`, as `Color.r` is), the string default dropped and `!desk.content.valid` replaced in the C# and in a copy of the example alike, and `lights` a `List<Color>` in both. Then the C# lowers, tidec takes it with no warning, and the generated C is that copy's except:

- `Color.white` and `Color.clear`, Unity's values written as `(tide_color){1, 1, 1, 1}` and `(tide_color){0, 0, 0, 0}` where the example has `TIDE_COLOR_WHITE` and `TIDE_COLOR_CLEAR` (the same values);
- `Genie` is emitted after `DrawBent`, the order the lowering reaches functions in.

The class is `DesktopDemo`, as C# can't name a method `Desktop` inside a class `Desktop` (CS0542), and the view must be named `Desktop` to match.

## `Rect`'s fields aren't mapped

- C#: `var appRect = new Rect(dock.x + 14, dock.y + 8, 40, 40);` (GuiDesktop.cs:141), and `window.x`, `slot.width`, `window.height` throughout (`Genie`, the view)
- Happened: `error TCS0200: `Rect.x` isn't mapped to Tide: write it with `math` (Unity.Mathematics), Tide's API, or a helper of your own` (and `Rect.y`, `Rect.width`, `Rect.height`), 30 times
- Should lower to: `Rect(dock.x + 14, dock.y + 8, 40, 40)`: Tide's `Rect` is Unity's, so `x`, `y`, `width` and `height` lower as written (and `position`, `size`, `center`, `xMin`... where Tide has them)

## A local array of fixed length has no C# spelling

- C#: `var lights = new[] { new Color(1, 0.37f, 0.34f), new Color(1, 0.74f, 0.18f), new Color(0.16f, 0.79f, 0.25f) };` (GuiDesktop.cs:51)
- Happened: `error TCS0134: A Tide array is a field with its length in its type (`[Length(8)] public int[] lanes`); for a list of any length, `new List<T> { ... }``
- Should lower to: `Color[3] lights = [Color(1, 0.37, 0.34), Color(1, 0.74, 0.18), Color(0.16, 0.79, 0.25)];`: an array whose length C# knows where it's made (`new[] { a, b, c }`, `new Color[3]`) is Tide's `T[n]`. A `List<Color>` gives other C (a heap list per frame).

## `[Default]` can't give a string

- C#: `[Default("Tide demo")] public string title;` (GuiDesktop.cs:26)
- Happened: `error CS1503: Argument 1: cannot convert from 'string' to 'float'`
- Should lower to: `string title = "Tide demo";`

## `RenderTarget` has no `valid`

- C#: `if (!desk.content.valid) desk.content = new RenderTarget(WIDTH, HEIGHT);` (GuiDesktop.cs:129)
- Happened: `error CS1061: 'RenderTarget' does not contain a definition for 'valid'`
- Should lower to: `if (!desk.content.valid) desk.content = RenderTarget(WIDTH, HEIGHT);`
