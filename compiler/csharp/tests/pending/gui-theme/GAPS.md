# gui-theme: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `GuiTheme.cs:12-13`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **C# 9 can't say a text's default** (the C# API): `[Default]` has no `string` constructor, so `Look`'s defaults are
   C# 10 field initializers with `public Look() { }`, and the folder has a `csc.rsp` for C# 12.
   - Tide: `string name = "Player";`
   - The C# 9 spelling should be `[Default("Player")] public string name;`.

With `[Local]` taken off the scene and `local` put back on the lowered `scene Main` (a scratch copy), tidec takes it
and the generated C is the example's but for the view's source line.
