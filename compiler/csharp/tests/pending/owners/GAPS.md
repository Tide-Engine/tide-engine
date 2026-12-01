# owners: gaps

`docs/examples/owners.tide`. With the gap below worked around in a scratch copy (a `Tide.AbsoluteAttribute` declared beside the game), the C# lowers, tidec takes it with no warning, and its generated C is the example's except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value).

## The C# API has no `[Absolute]`

- C#: `[Absolute, Clamp(-3, 3)] public float2 target;` and `[Absolute] public bool steering;` (Owners.cs:41-42)
- Happened: `error CS0246: The type or namespace name 'AbsoluteAttribute' could not be found`
- Should lower to: `[Absolute, Clamp(-3, 3)] float2 target;` and `[Absolute] bool steering;` (only the declaration is missing; `PassedAttributes` copies it)
