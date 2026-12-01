# grids: gaps

A grid's default has no C# 9 spelling (`[Default]` takes numbers), so this is written for C# 12 (`csc.rsp`), with a field initializer and a constructor; that part lowers (`Grid2<int>(SIZE, SIZE)`, the same C). With stand-ins for the gaps, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value). `(int2)ember` lowers to `int2(ember)`, `(float2)at` to `float2(at)`.

1. **`[Absolute]`** (C# API lacks it)
   - C#: `[Absolute, Clamp(0, 39)] public int x;` (Grids.cs:36-37)
   - Got: `CS0246: The type or namespace name 'AbsoluteAttribute' could not be found`
   - Tide: `[Absolute, Clamp(0, 39)] int x;`

2. **A parallel loop over a grid's places** (C# API lacks it)
   - C#: `Parallel.For(heat.cells, at => { ... });` (Grids.cs:72)
   - Got: `CS0411: The type arguments for method 'Parallel.For<T>(List<T>, Action<int>, int, int)' cannot be inferred`: `Parallel.For` takes a list only, though the spelling reference says "a list's index or a grid's place"
   - Tide: `parallel (var at in heat.cells) { ... }`

3. **A parallel loop's body can't use the system's `ref` binding** (the spelling can't be written: C# refuses it)
   - C#: the same loop, whose body reads and writes `heat.cells`, `heat` being `ref Heat heat`
   - Got (with a stand-in `For(Grid2<T>, Action<int2>)`): `CS1628: Cannot use ref, out, or in parameter 'heat' inside an anonymous method, lambda expression, query expression, or local function`, six times
   - Tide: `parallel (var at in heat.cells) { var sum = heat.cells[at] * 4 + ...; heat.cells[at] = ...; }`
   - Needs a spelling without a lambda, as `using` scopes are for blocks, e.g. `foreach (var at in Parallel.Over(heat.cells))` or `foreach (var at in heat.cells.Parallel())`. The same stops `Parallel.ForEach(rows, r => ...)` and `Parallel.For(list, ...)` in any system whose loop uses a `ref` or `in` parameter, which most do.

4. **A grid's places in a foreach** (C# API lacks it)
   - C#: `foreach (var at in heat.cells)` (Grids.cs:90)
   - Got: `CS1579: foreach statement cannot operate on variables of type 'Grid2<int>' because 'Grid2<int>' does not contain a public instance or extension definition for 'GetEnumerator'`
   - Tide: `foreach (var at in heat.cells)`, `at` an `int2`. With a stand-in `GetEnumerator` giving `int2`, the lowering writes exactly that.
