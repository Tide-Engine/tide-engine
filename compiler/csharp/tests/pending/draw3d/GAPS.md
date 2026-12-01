# draw3d: gaps

`docs/examples/draw3d.tide`. With `[Local]` dropped from the scene in a scratch copy, and the example's `local scene` made `scene` to match, the C# lowers, tidec takes it with no warning, and the generated C is the same except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value). `quaternion.Euler(float3)` (Unity.Mathematics' default order, ZXY) lowers to Tide's `quaternion.Euler` with the same C.

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Draw3D.cs:12-13)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
