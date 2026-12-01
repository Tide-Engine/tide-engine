# systems: gaps

1. **`Entity` has no `Snap`** (the C# API).
   - `Systems.cs:52`: `entity.Snap();`
   - C#: `error CS1061: 'Entity' does not contain a definition for 'Snap'`
   - Tide: `this.Snap();`

With that line taken out (a scratch copy), everything else lowers, tidec takes it, and the generated C is the
example's but for `Color.white` written as Unity's value (`(tide_color){1, 1, 1, 1}`, the same color as
`TIDE_COLOR_WHITE`), the declarations' source lines, and the snap itself.

Awkward, not a gap: the view calls the command as `TideCommands.SetRunning(...)`. With `using static TideCommands;`
the plain `SetRunning(!demo.running)` in the class that declares the command resolves to the command's own method,
which wants the `ref Demo` (CS7036).
