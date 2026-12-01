# prediction: gaps

With a stand-in `Tide.AbsoluteAttribute`, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value): `[Verified] in Body body` becomes `verified Body body`, `[View, WithOwnership]` `with ownership`, and the `Dictionary<PlayerID, Entity>` a `Map`.

1. **`[Absolute]`** (C# API lacks it)
   - C#: `[Absolute, Clamp(-3, 3)] public float2 target;` and `[Absolute] public bool steering;` (Prediction.cs:39-40)
   - Got: `CS0246: The type or namespace name 'AbsoluteAttribute' could not be found`
   - Tide: `[Absolute, Clamp(-3, 3)] float2 target;` and `[Absolute] bool steering;` (the lowering passes it through once declared)
