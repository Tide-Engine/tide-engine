// Mistakes a Unity developer would make. A line ending in an expect comment must get that diagnostic.

using Tide;
using UnityEngine;

public struct Health : IComponent
{
    [Default(100)] public float value;
    [Default(true)] public float max; // expect: TCS0007
    float secret; // expect: TCS0004
    [Default(1f, 2f, 3f)] public Vector2 spot; // expect: TCS0006
}

public class Enemy : IComponent { } // expect: TCS0008

[Local] public struct Spark : IComponent { public int count; } // expect: TCS0037

public struct Hit : IEvent
{
    public int damage;
}

public struct Stats
{
    public float speed;
    public Stats(float speed) => this.speed = speed; // expect: TCS0003
}

public static class Mistakes
{
    [System, With(typeof(Hit))] // expect: TCS0014
    static void Heal(ref Health health) => health.value += 1;

    [System, View]
    static void Both(in Health health) { } // expect: TCS0010

    [On]
    static void NoEvent(ref Health health) { } // expect: TCS0013

    [System]
    static void TakesAStruct(ref Stats stats) { } // expect: TCS0017

    [System]
    static void ChangesItsCopy(Health health)
    {
        health.value = 0; // expect: TCS0015
    }

    [System]
    static void ReadsIn(in Health health)
    {
        var stats = new Stats(health.value); // expect: TCS0109
    }

    [System]
    static void UsesDotNet(in Health health)
    {
        System.Console.WriteLine(health.value); // expect: TCS0200
    }

    [System]
    static void KeepsAFunc(ref Health health)
    {
        System.Func<float, float> half = x => x / 2; // expect: TCS0404
        health.value = half(health.value);
    }

    [Command]
    static void Quiet(int level) { } // expect: TCS0036

    [With(typeof(Health))]
    static float Helper(float x) => x; // expect: TCS0009
}

public class Behaviour
{
    [System]
    void NotStatic(ref Health health) { } // expect: TCS0011
}
