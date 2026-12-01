# tick-rate: gaps

`docs/examples/tick-rate.tide`. With the gap below worked around in a scratch copy (a `Tide.SnapAttribute` declared beside the game), the C# lowers, tidec takes it with no warning, and its generated C is the example's except `Color.white`, which is Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value).

## The C# API has no `[Snap]`

- C#: `[Snap] public float2 stepped;` (TickRate.cs:17)
- Happened: `error CS0246: The type or namespace name 'SnapAttribute' could not be found`
- Should lower to: `[Snap] float2 stepped;` (`PassedAttributes` already copies any `Tide` attribute, so only the declaration is missing: `[AttributeUsage(AttributeTargets.Field)] public sealed class SnapAttribute : Attribute { }`)
