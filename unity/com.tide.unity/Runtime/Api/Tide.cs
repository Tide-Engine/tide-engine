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

        // A local component's filter: `[With(typeof(Sun), Local = true)]` is `with local Sun`
        public bool Local;
    }

    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct, AllowMultiple = true)]
    public sealed class WithoutAttribute : Attribute
    {
        public WithoutAttribute(Type component) { }

        public bool Local;
    }

    // A field's default: the value it has wherever a value is made without setting it.
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class DefaultAttribute : Attribute
    {
        public DefaultAttribute(float value) { }
        public DefaultAttribute(int value) { }
        public DefaultAttribute(bool value) { }
        public DefaultAttribute(params float[] components) { }
        public DefaultAttribute(string value) { }
        // An enum's member: `[Default(Wrap.Repeat)]`
        public DefaultAttribute(object member) { }
        // A list's elements: `[Default(new[] { 0, 1, 2 })]`
        public DefaultAttribute(int[] items) { }
        public DefaultAttribute(string[] items) { }
    }

    [AttributeUsage(AttributeTargets.Field)] public sealed class PositionAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Struct | AttributeTargets.Field | AttributeTargets.Method | AttributeTargets.Parameter)] public sealed class LocalAttribute : Attribute { }

    // An entity: laid out as the game's C# and Unity's package have it (two words, the runtime's TideEntityId), so an
    // entity field of a component reads as it is in Unity. Both zero is none.
    public struct Entity : IEquatable<Entity>
    {
        public readonly ulong birth;
        public readonly ulong lineage;

        public Entity(ulong birth, ulong lineage)
        {
            this.birth = birth;
            this.lineage = lineage;
        }

        public void Destroy() { }
        public void Send<T>(T value) where T : struct, IEvent { }

        public static bool operator ==(Entity a, Entity b) => a.birth == b.birth && a.lineage == b.lineage;
        public static bool operator !=(Entity a, Entity b) => !(a == b);
        public bool Equals(Entity other) => this == other;
        public override bool Equals(object other) => other is Entity e && this == e;
        public override int GetHashCode() => unchecked(birth.GetHashCode() * 397 ^ lineage.GetHashCode());
    }

    // An entity of this machine's local world, laid out as Entity is: the local world's handles are a namespace of their
    // own, so one is never an Entity. A script finds the GameObject showing one (a view rule's) by
    // TideRunner.GameObjectOf. Both zero is none.
    public partial struct LocalEntity : IEquatable<LocalEntity>
    {
        public readonly ulong birth;
        public readonly ulong lineage;

        public LocalEntity(ulong birth, ulong lineage)
        {
            this.birth = birth;
            this.lineage = lineage;
        }

        public static bool operator ==(LocalEntity a, LocalEntity b) => a.birth == b.birth && a.lineage == b.lineage;
        public static bool operator !=(LocalEntity a, LocalEntity b) => !(a == b);
        public bool Equals(LocalEntity other) => this == other;
        public override bool Equals(object other) => other is LocalEntity e && this == e;
        public override int GetHashCode() => unchecked(birth.GetHashCode() * 397 ^ lineage.GetHashCode());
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

    // What match code does to the world: `using static Tide.Match;`.
    public static class Match
    {
        public static Entity Spawn<T1>(T1 a) where T1 : struct, IComponent => default;
        public static Entity Spawn<T1, T2>(T1 a, T2 b) where T1 : struct, IComponent where T2 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3>(T1 a, T2 b, T3 c)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3, T4>(T1 a, T2 b, T3 c, T4 d)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3, T4, T5>(T1 a, T2 b, T3 c, T4 d, T5 e)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3, T4, T5, T6>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3, T4, T5, T6, T7>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent where T7 : struct, IComponent => default;
        public static Entity Spawn<T1, T2, T3, T4, T5, T6, T7, T8>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h)
            where T1 : struct, IComponent where T2 : struct, IComponent where T3 : struct, IComponent where T4 : struct, IComponent where T5 : struct, IComponent where T6 : struct, IComponent where T7 : struct, IComponent where T8 : struct, IComponent => default;
        public static void Send<T>(T value) where T : struct, IEvent { }
    }
}
