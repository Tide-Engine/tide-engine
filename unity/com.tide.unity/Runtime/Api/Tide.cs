// Tide as C#: what game code compiles against. The lowering reads these declarations; nothing runs their bodies.

using System;
using UnityEngine;

namespace Tide
{
    // What a struct is to Tide.
    public interface IComponent { }
    public interface ISingleton { }
    public interface IEvent { }
    public interface IInput { }
    public interface IScene { }

    // What a static method is to Tide.
    [AttributeUsage(AttributeTargets.Method)] public sealed class SystemAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class OnAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class ViewAttribute : Attribute { }

    // Entity filters of a system, handler or view.
    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct, AllowMultiple = true)]
    public sealed class WithAttribute : Attribute
    {
        public WithAttribute(Type component) { }
    }

    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct, AllowMultiple = true)]
    public sealed class WithoutAttribute : Attribute
    {
        public WithoutAttribute(Type component) { }
    }

    // A field's default: the value it has wherever a value is made without setting it.
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class DefaultAttribute : Attribute
    {
        public DefaultAttribute(float value) { }
        public DefaultAttribute(int value) { }
        public DefaultAttribute(bool value) { }
        public DefaultAttribute(params float[] components) { }
    }

    [AttributeUsage(AttributeTargets.Field)] public sealed class PositionAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Struct | AttributeTargets.Field | AttributeTargets.Method | AttributeTargets.Parameter)] public sealed class LocalAttribute : Attribute { }

    public struct Entity : IEquatable<Entity>
    {
        readonly ulong id;

        Entity(ulong id) => this.id = id;

        public void Destroy() { }
        public void Send<T>(T value) where T : struct, IEvent { }

        public static bool operator ==(Entity a, Entity b) => a.id == b.id;
        public static bool operator !=(Entity a, Entity b) => a.id != b.id;
        public bool Equals(Entity other) => id == other.id;
        public override bool Equals(object other) => other is Entity e && e.id == id;
        public override int GetHashCode() => id.GetHashCode();
    }

    public struct PlayerID : IEquatable<PlayerID>
    {
        readonly uint value;

        PlayerID(uint value) => this.value = value;

        public static bool operator ==(PlayerID a, PlayerID b) => a.value == b.value;
        public static bool operator !=(PlayerID a, PlayerID b) => a.value != b.value;
        public bool Equals(PlayerID other) => value == other.value;
        public override bool Equals(object other) => other is PlayerID p && p.value == value;
        public override int GetHashCode() => (int)value;
    }

    // Built-in components, singletons and events.
    public struct Owner : IComponent { public PlayerID player; }
    public struct Time : ISingleton { public float dt; }
    public struct Session : ISingleton { public PlayerID player; }
    public struct Spawned : IEvent { }
    public struct Destroyed : IEvent { }
    public struct PlayerJoined : IEvent { public PlayerID player; }

    public struct Key
    {
        public bool pressed;
        public bool down;
        public bool up;
    }

    public struct Keyboard
    {
        public Key a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x, y, z;
        public Key space, enter, escape, leftArrow, rightArrow, upArrow, downArrow;
    }

    public struct Devices
    {
        public Keyboard keyboard;
    }

    // What match code does to the world: `using static Tide.Match;`.
    public static class Match
    {
        public static Entity Spawn<T1>(T1 a) where T1 : struct, IComponent => default;
        public static Entity Spawn<T1, T2>(T1 a, T2 b) where T1 : struct, IComponent where T2 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3>(T1 a, T2 b, T3 c)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent => default;
        public static void Send<T>(T value) where T : struct, IEvent { }
    }

    public static class Draw
    {
        public static void Clear(Color color) { }
        public static void Circle(Vector2 center, float radius, Color color) { }
        public static void SetCamera(Vector2 center, float height) { }
    }
}
