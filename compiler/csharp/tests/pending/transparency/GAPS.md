# transparency: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `Transparency.cs:13-14`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **C# 9 can't say a list's default** (the C# API): `[Default]` takes numbers and bools only, so `Glass.pane` and
   `Glass.faces` are C# 10 field initializers with `public Glass() { }`, and the folder has a `csc.rsp` for C# 12.
   - Tide: `List<Vertex3> pane = [ Vertex3 { ... }, ... ];`, `List<int> faces = [0, 1, 2, 0, 2, 3];`
   - In C# 9 there's no spelling at all for these.

With `[Local]` taken off the scene and `local` put back on the lowered `scene Main` (a scratch copy), tidec takes it
and the generated C is the example's but for `Color.white` as Unity's value and the views' source lines.
