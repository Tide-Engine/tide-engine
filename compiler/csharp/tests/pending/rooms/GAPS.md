# rooms: gaps

`docs/examples/rooms.tide`. With the gaps below worked around in a scratch copy (`[Absolute]` declared, the string default and `[Local]` on the scene dropped from the C# and from a copy of the example alike), the C# lowers, tidec takes it with no warning, and the generated C is that copy's except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value). `Session.Start(new Arena())` gives the same C as `Session.Start(Arena)`.

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Rooms.cs:16-17)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`

## `[Default]` can't give a string

- C#: `[Default("Not in a match")] public string message;` (Rooms.cs:45)
- Happened: `error CS1503: Argument 1: cannot convert from 'string' to 'float'` (DefaultAttribute takes float, int, bool and float[] only)
- Should lower to: `string message = "Not in a match";`

## The C# API has no `[Absolute]`

- C#: `[Absolute, Clamp(-3, 3)] public float2 target;` and `[Absolute] public bool steering;` (Rooms.cs:51-52)
- Happened: `error CS0246: The type or namespace name 'AbsoluteAttribute' could not be found`
- Should lower to: `[Absolute, Clamp(-3, 3)] float2 target;` and `[Absolute] bool steering;`
