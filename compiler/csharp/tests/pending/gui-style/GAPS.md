# gui-style: gaps

With each gap worked around by hand, the rest lowers to the example's C except where intended: `Color.white` as Unity's value, and literals written as C# prints them (`0.1f` where the example says `0.10`, `0.4f` for `0.40`: the same floats). `static readonly Color`/`GUITheme` lower to Tide's `const`s.

1. **A Rect's fields** (lowering refuses them)
   - C#: `Draw.WireRoundRect(new float2(rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f), new float2(rect.width + 8, rect.height + 8), ...)` (GuiStyle.cs:51-53), `new float2(middle, at.y + 20)` (:107)
   - Got: ``TCS0200: `Rect.x` isn't mapped to Tide: write it with `math` (Unity.Mathematics), Tide's API, or a helper of your own``, and the same for `y`, `width`, `height`
   - Tide: `rect.x`, `rect.y`, `rect.width`, `rect.height`, `at.y`, as written

2. **A verbatim identifier** (lowering writes Tide that tidec rejects)
   - C#: `var @base = filled ? PRIMARY : TONAL;` and `Draw.Rect(rect, 24, @base);` (GuiStyle.cs:44, :48); `base` is a C# keyword, not Tide's
   - Got: the `@` is kept, and tidec says `error: unexpected character '@'` at `var @base` (Tide line 71, C# line 44) and `Draw.Rect(rect, 24, @base)` (Tide line 75, C# line 48)
   - Tide: `var base = filled ? PRIMARY : TONAL;` and `Draw.Rect(rect, 24, base);`
