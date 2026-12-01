# input: gaps

1. **An input's `bool` has no `down`** (no spelling in the reference, no API).
   - `Input.cs:64`: `if (pad.jump.down && hero.position.y <= 0)`
   - C#: `error CS1061: 'bool' does not contain a definition for 'down'`
   - Tide: `if (pad.jump.down && hero.position.y <= 0)`: `down` (and `up`) on an input's bool field, against the
     tick before.
   - C# 9 has no extension properties, so this needs a spelling: an extension method (`pad.jump.Down()`), or a
     generated wrapper type for an input's bool fields. Either way the reference should say.

With `pad.jump` in its place (a scratch copy), everything else lowers, tidec takes it, and the generated C is the
example's but for that test, `Color.white` as Unity's value and the declarations' source lines.
