# gui-control: gaps

With each gap worked around by hand, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value).

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (GuiControl.cs:12)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A Rect's fields** (lowering refuses them)
   - C#: `var center = new float2(rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f + lift);` (GuiControl.cs:42, and :43)
   - Got: ``TCS0200: `Rect.x` isn't mapped to Tide: write it with `math` (Unity.Mathematics), Tide's API, or a helper of your own``, and the same for `y`, `width`, `height`
   - Tide: `var center = float2(rect.x + rect.width * 0.5, rect.y + rect.height * 0.5 + lift);` (Tide's `Rect` is Unity's: the same four fields)
