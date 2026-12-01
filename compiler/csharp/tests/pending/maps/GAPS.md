# maps: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `Maps.cs:14-15`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **C# 9 can't say a text's default** (the C# API): `[Default]` has no `string` constructor, so `selected` and
   `result` are C# 10 field initializers with `public Board() { }`, and the folder has a `csc.rsp` for C# 12.
   - Tide: `string selected = "Amber";`
   - The C# 9 spelling should be `[Default("Amber")] public string selected;`.

With `[Local]` taken off the scene and `local` put back on the lowered `scene Main` (a scratch copy), tidec takes it
and the generated C is the example's but for `Color.white` as Unity's value and the view's source line.

Not a gap, but C# and Tide differ here: `board.scores[board.selected] += 1;` adds a missing key in Tide (the
example's point) and throws `KeyNotFoundException` in C#. Plain C# reading the same code would mean something else.
Likewise `$"Tags: {board.tagged}"` prints the set's keys in Tide and the type's name in C#.
