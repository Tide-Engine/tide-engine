# text: gaps

With each gap worked around by hand, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value).

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (Text.cs:13)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A string field's default** (C# API lacks it)
   - C#: `[Default("Tide\nfits text to pixels")] public string words;` (Text.cs:19)
   - Got: `CS1503: Argument 1: cannot convert from 'string' to 'float'`: `DefaultAttribute` has no string constructor
   - Tide: `string words = "Tide\nfits text to pixels";`
