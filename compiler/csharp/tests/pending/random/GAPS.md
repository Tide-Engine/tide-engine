# random: gaps

1. **`[Local]` on a scene is refused** (the lowering).
   - `RandomExample.cs:14-15`: `[Local] public struct Main : IScene { }`
   - `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A local whose built-in struct's `mut` method is called isn't `mut var`** (the lowering).
   - `RandomExample.cs:34`: `var random = new Random(dice.seed);`, then `random.NextFloat2Direction()`,
     `random.NextFloat()`; the same at line 43 for `die.NextInt(1, 7)`.
   - Lowered to `var random = Random(dice.seed);`, which tidec refuses:
     `error: 'random' is read-only ... note: 'NextFloat2Direction' is a mut method` (mapped to `RandomExample.cs(36,13)`).
   - Tide: `mut var random = Random(dice.seed);` and `mut var die = Random(dice.seed);`
   - `Changes()` in the lowering knows the collections' changing methods and the game's own struct methods, but not
     the generated API's `mut` ones (`Random`'s rolls; likely others, such as `BakedFader.Play`).

With both fixed in the lowered Tide (a scratch copy), tidec takes it and the generated C is the example's but for
`Color.white` as Unity's value and the view's source line.
