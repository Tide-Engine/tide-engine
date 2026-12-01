using System;
using System.Collections.Generic;
using Tide;

// C# 12 (this folder's csc.rsp): defaults said by field initializers with a parameterless constructor, which the
// weaver makes `default` call, so `default(T)` means what `new T()` does, as in C# 9 with [Default]
namespace Tide.Sample.Defaults.Modern
{
    public struct Ship
    {
        public float speed = 4;
        public Inner inner;
        [Default(3)] public int lives;
        [Default(1, 2)] public UnityEngine.Vector2 heading;
        [Default(8)] public int given;

        public Ship()
        {
            given = 1; // A value the constructor gives wins over its [Default]
        }

        public Ship(float speed)
        {
            this.speed = speed;
        }
    }

    public struct Plane
    {
        public float speed = 4;

        public Plane()
        {
        }
    }

    // A generic one: its constructor's own `initobj` of a field of its type parameter gives that type's defaults
    public struct Slot<T>
    {
        public int count = 2;
        public T value;

        public Slot()
        {
        }
    }

    public static class ModernCheck
    {
        static T Make<T>() where T : struct => new T();

        static T Default<T>() => default;

        public static List<string> Run()
        {
            var failed = new List<string>();
            var made = new Ship();
            DefaultsCheck.Is(failed, "C# 12: new Ship().speed", made.speed, 4f);
            DefaultsCheck.Is(failed, "C# 12: new Ship().inner.hp", made.inner.hp, 5f);
            DefaultsCheck.Is(failed, "C# 12: new Ship().lives ([Default] beside a constructor)", made.lives, 3);
            DefaultsCheck.Is(failed, "C# 12: new Ship().heading", made.heading, new UnityEngine.Vector2(1, 2));
            DefaultsCheck.Is(failed, "C# 12: new Ship().given (the constructor's)", made.given, 1);
            var defaulted = default(Ship);
            DefaultsCheck.Is(failed, "C# 12: default(Ship).speed", defaulted.speed, 4f);
            DefaultsCheck.Is(failed, "C# 12: default(Ship).inner.hp", defaulted.inner.hp, 5f);
            DefaultsCheck.Is(failed, "C# 12: default(Ship).lives", defaulted.lives, 3);
            DefaultsCheck.Is(failed, "C# 12: default(Ship).given", defaulted.given, 1);
            var argued = new Ship(6f);
            DefaultsCheck.Is(failed, "C# 12: new Ship(6).speed", argued.speed, 6f);
            DefaultsCheck.Is(failed, "C# 12: new Ship(6).lives", argued.lives, 3);
            DefaultsCheck.Is(failed, "C# 12: new Ship(6).given", argued.given, 8);
            DefaultsCheck.Is(failed, "C# 12: default(Plane).speed", default(Plane).speed, 4f);
            DefaultsCheck.Is(failed, "C# 12: Make<Plane>()", Make<Plane>().speed, 4f);
            DefaultsCheck.Is(failed, "C# 12: Default<Ship>()", Default<Ship>().lives, 3);
            DefaultsCheck.Is(failed, "C# 12: Activator.CreateInstance<Ship>()", Activator.CreateInstance<Ship>().speed, 4f);
            DefaultsCheck.Is(failed, "C# 12: another assembly's Body", default(Body).radius, 20f);
            DefaultsCheck.Is(failed, "C# 12: another assembly's private [Default]", default(Secretive).Secret, 9);
            DefaultsCheck.Is(failed, "C# 12: default(Slot<Body>).count", default(Slot<Body>).count, 2);
            DefaultsCheck.Is(failed, "C# 12: default(Slot<Body>).value.radius", default(Slot<Body>).value.radius, 20f);
            DefaultsCheck.Is(failed, "C# 12: Default<Slot<Body>>().value.lives", Default<Slot<Body>>().value.lives, 3);
            DefaultsCheck.Is(failed, "C# 12: an array's element (zero)", (new Ship[1])[0].speed, 0f);
            return failed;
        }
    }
}
