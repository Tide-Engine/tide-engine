# lists: gaps

With each gap worked around by hand, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value). `Sort((a, b) => b.CompareTo(a))` lowers to `return b < a;` where the example says `a > b`, the same order.

1. **A local scene** (lowering refuses it)
   - C#: `[Local] public struct Main : IScene { }` (Lists.cs:16)
   - Got: `TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
   - Tide: `local scene Main { }`

2. **A list field's default** (lowering refuses it; C# 9 has no other spelling)
   - C#: `[Default(5, 9, 2, 7, 12, 4, 10, 1, 8, 3, 11, 6)] public List<int> heights;` (Lists.cs:21)
   - Got: `TCS0006: `heights` is a List<int>, which takes 1 number in [Default(...)], and this gives 12`
   - Tide: `List<int> heights = [5, 9, 2, 7, 12, 4, 10, 1, 8, 3, 11, 6];`
   - On C# 12 the initializer spelling (`= new List<int> { ... };` with `public Bars() { }`) works, as `examples/scenes` shows; C# 9 has only `[Default]`, which takes numbers. `[Default]` with one number per element of a list of numbers is the natural C# 9 reading.
