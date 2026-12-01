// Rolls: in Tide code, Unity's static Random is Tide's rolls (a generator of the run's own, the same on every
// machine); a Tide Random value is a sequence of the game's.

using Tide;
using Unity.Mathematics;
using static Tide.Match;
using URandom = UnityEngine.Random;

public struct Die : IComponent
{
    public int face;
    public float spin;
    public float3 axis;
    public Tide.Random sequence;
}

public struct Main : IScene { }

public static class Dice
{
    [On, With(typeof(Main))]
    static void Setup(Spawned spawned) => Spawn(new Die { sequence = new Tide.Random(7) });

    [System]
    static void Roll(ref Die die)
    {
        die.face = URandom.Range(1, 7);
        die.spin = URandom.Range(0f, 360f) + URandom.value;
        die.axis = URandom.onUnitSphere;
        die.face += die.sequence.NextInt(2);
    }
}
