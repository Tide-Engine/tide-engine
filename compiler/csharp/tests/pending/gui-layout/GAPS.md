# gui-layout: gaps

With the gap worked around by hand, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value). `using (GUILayout.Modal(Anchor.MiddleCenter, ref menu.open))` and the other scopes lower to Tide's blocks.

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (GuiLayout.cs:20)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`
