using System;
using System.Collections.Generic;
using Tide;
using UnityEngine;
using Object = UnityEngine.Object;
#if TIDE_MATHEMATICS
using Unity.Mathematics;
#endif

// What the defaults weaver (com.tide.unity's Unity.Tide.CodeGen) gives plain C#: Tide's defaults wherever C# makes a
// value. Run by the EditMode DefaultsTests and, as they are, by a Windows IL2CPP player (notes/csharp-front-end.md,
// The defaults weaver).
namespace Tide.Sample.Defaults
{
    public struct Inner
    {
        [Default(5f)] public float hp;
    }

    public enum Phase
    {
        Waiting,
        Ready,
        Playing,
    }

    public struct Body
    {
        public Vector2 velocity;
        [Default(20f)] public float radius;
        [Default(3)] public int lives;
        public Inner inner;

        // C# 9: `: this()` is `this = default`, which gives the defaults before the body runs
        public Body(float radius) : this()
        {
            this.radius = radius;
        }
    }

    // Every form a [Default] takes
    public struct Forms
    {
        [Default(1.5f)] public float single;
        [Default(20)] public float wholeFloat;
        [Default(-7)] public int integer;
        [Default(true)] public bool flag;
        [Default(200)] public byte small;
        [Default(7)] public uint unsigned;
        [Default(-3)] public long big;
        [Default(2.5f)] public double precise;
        [Default('A')] public char letter;
        [Default(2)] public Phase phase;
        [Default(1, 2)] public Vector2 v2;
        [Default(1, 2, 3)] public Vector3 v3;
        [Default(1, 2, 3, 4)] public Vector4 v4;
        [Default(0, 0, 0, 1)] public Quaternion turn;
        [Default(1, 0.5f, 0.25f, 0.75f)] public Color tint;
        [Default(1, 0, 0)] public Color red;
        [Default(3, 4)] public Vector2Int cell;
        [Default(1, 2, 3)] public Vector3Int voxel;
#if TIDE_MATHEMATICS
        [Default(1, 2)] public float2 f2;
        [Default(1, 2, 3)] public float3 f3;
        [Default(1, 2, 3, 4)] public float4 f4;
        [Default(5, 6)] public int2 i2;
        [Default(0, 0, 0, 1)] public quaternion q;
#endif
    }

    // No defaults of its own: its Body's
    public struct Outer
    {
        public Body body;
        public int plain;
    }

    public struct Deep
    {
        public Outer outer;
    }

    public struct Plain
    {
        public int x;
    }

    public struct Pair<T>
    {
        [Default(4)] public int count;
        public T value;
    }

    // Defaults only through its type argument
    public struct Wrapper<T>
    {
        public T item;
    }

    // A private [Default] field, made in another assembly (ModernCheck, the tests)
    public struct Secretive
    {
        [Default(9)] int secret;

        public int Secret => secret;
    }

    // Made only by generic code, so only reflection reaches its <TideDefaults>: a stripped player must keep it
    public struct OnlyGeneric
    {
        [Default(11)] public int value;
    }

    public class Box<T>
    {
        public T item;
    }

    public class Holds
    {
        public Body body;
        public Body initialized = new Body { lives = 7 };
        public Outer outer;
        [Default(6)] public int count;
        public int set;

        public Holds()
        {
        }

        public Holds(int set) : this()
        {
            this.set = set;
        }

        public Holds(string named)
        {
            set = named.Length;
        }
    }

    public class HoldsBase
    {
        public Body baseBody;
    }

    public class HoldsDerived : HoldsBase
    {
        public Body derivedBody;
    }

    public static class DefaultsCheck
    {
        static T Make<T>() where T : struct => new T();

        static T MakeNew<T>() where T : new() => new T();

        static T Default<T>() => default;

        static Pair<T> OpenPair<T>() => default;

        static Wrapper<T> OpenWrapper<T>() => new Wrapper<T>();

        static void Takes(Body body, List<string> failed)
        {
            Is(failed, "an argument's radius", body.radius, 20f);
            Is(failed, "an argument's lives as given", body.lives, 9);
        }

        public static void Is<T>(List<string> failed, string what, T got, T expected)
        {
            if (!EqualityComparer<T>.Default.Equals(got, expected)) failed.Add($"{what}: {got}, not {expected}");
        }

        // What differs from Tide's defaults, one line each; nothing when all is as it should be
        public static List<string> Run()
        {
            var failed = new List<string>();

            var made = new Body();
            Is(failed, "new Body().radius", made.radius, 20f);
            Is(failed, "new Body().lives", made.lives, 3);
            Is(failed, "new Body().inner.hp", made.inner.hp, 5f);
            Is(failed, "new Body().velocity", made.velocity, Vector2.zero);
            var initialized = new Body { velocity = new Vector2(1, 2) };
            Is(failed, "an initializer's radius", initialized.radius, 20f);
            Is(failed, "an initializer's velocity", initialized.velocity.x, 1f);
            var defaulted = default(Body);
            Is(failed, "default(Body).radius", defaulted.radius, 20f);
            Body literal = default;
            Is(failed, "a default literal's lives", literal.lives, 3);
            Takes(new Body { lives = 9 }, failed);
            var constructed = new Body(7f);
            Is(failed, "new Body(7).radius", constructed.radius, 7f);
            Is(failed, "new Body(7).lives", constructed.lives, 3);
            Is(failed, "new Body(7).inner.hp", constructed.inner.hp, 5f);

            var forms = new Forms();
            Is(failed, "float", forms.single, 1.5f);
            Is(failed, "float from a whole number", forms.wholeFloat, 20f);
            Is(failed, "int", forms.integer, -7);
            Is(failed, "bool", forms.flag, true);
            Is(failed, "byte", forms.small, (byte)200);
            Is(failed, "uint", forms.unsigned, 7u);
            Is(failed, "long", forms.big, -3L);
            Is(failed, "double", forms.precise, 2.5);
            Is(failed, "char", forms.letter, 'A');
            Is(failed, "enum", forms.phase, Phase.Playing);
            Is(failed, "Vector2", forms.v2, new Vector2(1, 2));
            Is(failed, "Vector3", forms.v3, new Vector3(1, 2, 3));
            Is(failed, "Vector4", forms.v4, new Vector4(1, 2, 3, 4));
            Is(failed, "Quaternion", forms.turn, new Quaternion(0, 0, 0, 1));
            Is(failed, "Color", forms.tint, new Color(1, 0.5f, 0.25f, 0.75f));
            Is(failed, "Color of three", forms.red, new Color(1, 0, 0, 1));
            Is(failed, "Vector2Int", forms.cell, new Vector2Int(3, 4));
            Is(failed, "Vector3Int", forms.voxel, new Vector3Int(1, 2, 3));
#if TIDE_MATHEMATICS
            Is(failed, "float2", forms.f2, new float2(1, 2));
            Is(failed, "float3", forms.f3, new float3(1, 2, 3));
            Is(failed, "float4", forms.f4, new float4(1, 2, 3, 4));
            Is(failed, "int2", forms.i2, new int2(5, 6));
            Is(failed, "quaternion", forms.q, new quaternion(0, 0, 0, 1));
#endif

            Is(failed, "new Outer().body.radius", new Outer().body.radius, 20f);
            Is(failed, "new Outer().body.inner.hp", new Outer().body.inner.hp, 5f);
            Is(failed, "default(Deep).outer.body.lives", default(Deep).outer.body.lives, 3);

            Is(failed, "Make<Body>() (new T() of a struct)", Make<Body>().radius, 20f);
            Is(failed, "MakeNew<Body>() (new T())", MakeNew<Body>().lives, 3);
            Is(failed, "Default<Body>() (default(T))", Default<Body>().inner.hp, 5f);
            Is(failed, "Activator.CreateInstance<Body>()", Activator.CreateInstance<Body>().radius, 20f);
            Is(failed, "Make<OnlyGeneric>()", Make<OnlyGeneric>().value, 11);
            Is(failed, "Default<int>()", Default<int>(), 0);
            Is(failed, "Make<Plain>()", Make<Plain>().x, 0);
            Is(failed, "Default<string>()", Default<string>(), null);
            var list = MakeNew<List<int>>();
            Is(failed, "MakeNew<List<int>>() is a list", list != null && list.Count == 0, true);
            Is(failed, "new Box<Body>().item.radius", new Box<Body>().item.radius, 20f);
            Is(failed, "new Box<int>().item", new Box<int>().item, 0);
            Is(failed, "default(Pair<Body>).count", default(Pair<Body>).count, 4);
            Is(failed, "default(Pair<Body>).value.radius", default(Pair<Body>).value.radius, 20f);
            Is(failed, "default(Pair<int>)", default(Pair<int>).count * 10 + default(Pair<int>).value, 40);
            Is(failed, "OpenPair<Body>().value.lives", OpenPair<Body>().value.lives, 3);
            Is(failed, "OpenPair<int>().count", OpenPair<int>().count, 4);
            Is(failed, "default(Wrapper<Body>).item.radius", default(Wrapper<Body>).item.radius, 20f);
            Is(failed, "default(Wrapper<int>).item", default(Wrapper<int>).item, 0);
            Is(failed, "OpenWrapper<Body>().item.radius", OpenWrapper<Body>().item.radius, 20f);
            Is(failed, "new Secretive().Secret", new Secretive().Secret, 9);

            var holds = new Holds();
            Is(failed, "a class field's radius", holds.body.radius, 20f);
            Is(failed, "a class field's initializer's lives", holds.initialized.lives, 7);
            Is(failed, "a class field's initializer's radius", holds.initialized.radius, 20f);
            Is(failed, "a class field's Outer", holds.outer.body.inner.hp, 5f);
            Is(failed, "a class's [Default] field", holds.count, 6);
            var chained = new Holds(5);
            Is(failed, "a class made through this(...)", chained.body.radius + chained.set + chained.count, 31f);
            var named = new Holds("four");
            Is(failed, "a class made by another constructor", named.body.lives + named.set + named.count, 13);
            var derived = new HoldsDerived();
            Is(failed, "a base class's field", derived.baseBody.radius, 20f);
            Is(failed, "a derived class's field", derived.derivedBody.radius, 20f);

            var holder = new GameObject("Defaults").AddComponent<DefaultsHolder>();
            Is(failed, "a MonoBehaviour's field", holder.body.radius, 20f);
            Is(failed, "a MonoBehaviour's [Default] field", holder.count, 2);
            Object.DestroyImmediate(holder.gameObject);

            // Arrays stay zero: the runtime makes them, with no instruction to rewrite
            Is(failed, "an array's element (zero)", (new Body[2])[1].radius, 0f);
            return failed;
        }
    }
}
