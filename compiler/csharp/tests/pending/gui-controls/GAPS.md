# gui-controls: gaps

`docs/examples/gui-controls.tide`. With the gaps below worked around in a scratch copy (the string default and `[Local]` on the scene dropped from the C# and from a copy of the example alike), the C# lowers, tidec takes it with no warning, and the generated C is that copy's except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value). `using (GUI.Disabled(...))` inside `using (GUILayout.Horizontal())` lowers to the example's nested blocks.

## `[Default]` can't give a string

- C#: `[Default("Tide")] public string name;` (GuiControls.cs:13)
- Happened: `error CS1503: Argument 1: cannot convert from 'string' to 'float'` (DefaultAttribute takes float, int, bool and float[] only)
- Should lower to: `string name = "Tide";`

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (GuiControls.cs:21-22)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
