// On C# 10 or newer, a field's default can be [Default] or an initializer, never both: which one is meant
// would be a guess.

using Tide;

public struct Body : IComponent
{
    [Default(20f)] public float radius = 10; // expect: TCS0022

    public Body() { }
}
