# stencil: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `Stencil.cs:13-14`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

With `[Local]` taken off the scene and `local` put back on the lowered `scene Main` (a scratch copy), tidec takes it
and the generated C is the example's but for `Color.clear` as Unity's value (`(tide_color){0, 0, 0, 0}`, the same as
`TIDE_COLOR_CLEAR`) and the view's source line (the helpers `Wall` and `Pipes` are written after the view that
reaches them).
