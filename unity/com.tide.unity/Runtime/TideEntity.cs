using System;
using System.Collections.Generic;
using UnityEngine;

namespace Tide.Unity
{
    // A Tide component on a TideEntity: its type's Tide name (Combat.Health) and the
    // fields it sets, as a Tide literal's ("health = 10, color = Color(1, 0, 0)").
    // Fields it doesn't name keep their defaults. In a prefab instance, the fields
    // the instance sets go over its prefab's, field by field.
    [Serializable]
    public struct TideAuthoredComponent
    {
        public string type;
        public string values;
    }

    // Authors and shows a Tide entity. The runtime binding is absent until a match shows it here.
    // Makes the GameObject a Tide entity of its prefab or scene: `tide unity`
    // reads the prefabs and scenes holding these straight from their files
    // (Force Text serialization) and makes each a Tide prefab named after its
    // file, the GameObject's Transform Tide's, and its components these. Entity
    // fields name other entities as `@n`, `references[n]` being the GameObject
    // whose entity is meant.
    [DisallowMultipleComponent]
    [AddComponentMenu("Tide/Tide Entity")]
    [Icon(TideIcon.Entity)]
    public sealed class TideEntity : MonoBehaviour
    {
        public List<TideAuthoredComponent> components = new List<TideAuthoredComponent>();
        public List<GameObject> references = new List<GameObject>();

        public TideRunner Runner { get; internal set; }
        public TideEntityRow Entity { get; internal set; }
        internal int Row = -1; // Among the packet's entities, this frame; -1 once it's gone
        internal bool Seen;
        internal int PlacedAt = -1; // The frame it was last placed in
        // A GameObject of a scene, or inside a prefab's instance, that an entity of its UnityEngine.Source shows through:
        // hidden while its entity's gone, rather than destroyed, and placed where it is in Unity's hierarchy
        internal bool Authored;
        // What it was made for, which a rollback giving the handle to another entity changes: the entity's spawn
        // (0: not known), its UnityEngine.Source (-1: none), and the prefab it's an instance of (null: a scene's)
        internal uint Born;
        internal int SourceAsset = -1, SourceNode = -1;
        internal GameObject MadeFrom;

        public bool Mine => Entity.Mine;

        // Whether it shows one of this machine's local entities (a view rule's), not the match's: all of its components
        // are this machine's, which Set writes whole; no command goes to it, and no match event is sent to it. Mine is
        // false, as no player owns one.
        public bool Local => Entity.Local;

        // Whether it shows an entity of this frame's packet (false once the entity's gone)
        public bool Showing => Runner != null && Row >= 0;

        // Whether the entity has `T`'s component this frame. Asking, as TryGet and Get do, reads `T` from the match from
        // then on: the first time, the frame's packet is written again with it.
        public bool Has<T>()
        {
            return Runner != null && Row >= 0 && Runner.Has<T>(Row);
        }

        // `T`'s component of the entity this frame, or false (and `value` zero) without one. A value holding text,
        // lists, maps, sets or grids (a data struct of com.tide.game's) has the ones the last read here had, filled
        // again: reading every frame makes nothing new, and what a script keeps changes with the match, so copy what
        // should outlast the frame.
        public bool TryGet<T>(out T value)
        {
            value = default;
            if (Runner == null || Row < 0) return false;
            if (!TideValue<T>.Holds) return Runner.Find(Row, ref value);
            kept ??= new Dictionary<Type, object>();
            if (!kept.TryGetValue(typeof(T), out var held)) kept[typeof(T)] = held = new TideKept<T>();
            var last = (TideKept<T>)held;
            if (!Runner.Find(Row, ref last.Value)) return false;
            value = last.Value;
            return true;
        }

        Dictionary<Type, object> kept; // Of TideKept<T>: the last value of each type read here that holds references

        // ...or zero without one.
        public T Get<T>()
        {
            TryGet<T>(out var value);
            return value;
        }

        // Writes the entity's component `T` as local code would: its local fields ([Local]) from `value`, this machine's,
        // which Tide's views see from the next frame and Get reads from now on. Its match fields are the match's, which
        // change through commands: a value one of whose match fields isn't what the match has is refused whole, its
        // local fields too. A local entity's component (Local) is this machine's whole, and written whole. `T` is a data
        // struct of com.tide.game's (Tide.Game.Ball) or a struct of the game's own C# with [Local] fields (any struct of
        // its, for a local entity). False where nothing was written, saying why in the Console the first time this Play.
        public bool Set<T>(T value)
        {
            if (Runner == null || Row < 0)
            {
                if (TideRunner.FirstRefusal(typeof(T), TideRunner.NoEntity))
                {
                    Debug.LogError($"Tide: {name} shows no entity this frame, so Set<{typeof(T).Name}> wrote nothing", this);
                }
                return false;
            }
            return Runner.SetComponent(this, Row, Entity.Key, value);
        }

        public string Text(uint handle)
        {
            return Runner != null ? Runner.Packet.Text(handle) : string.Empty;
        }

        readonly Dictionary<Type, TideHearing> hearing = new Dictionary<Type, TideHearing>();
        readonly Dictionary<Type, TideHearing> hearingVerified = new Dictionary<Type, TideHearing>();

        // What hears the match's event `T` sent to this entity, as TideRunner.On and OnVerified hear every one: a
        // TideEvent of tide's C#, or a struct the game's C# declares.
        public void On<T>(Action<T> heard)
        {
            TideTypes.ValueEvent<T>();
            TideHearing.Listen(hearing, heard, true);
        }

        public void OnVerified<T>(Action<T> heard)
        {
            TideTypes.ValueEvent<T>();
            TideHearing.Listen(hearingVerified, heard, true);
        }

        public void Off<T>(Action<T> heard)
        {
            TideHearing.Listen(hearing, heard, false);
        }

        public void OffVerified<T>(Action<T> heard)
        {
            TideHearing.Listen(hearingVerified, heard, false);
        }

        // ...each with what was heard of it beside it (TideRunner.On's)
        public void On<T>(Action<T, TideEventInfo> heard)
        {
            TideTypes.ValueEvent<T>();
            TideHearing.Listen(hearing, heard, true);
        }

        public void OnVerified<T>(Action<T, TideEventInfo> heard)
        {
            TideTypes.ValueEvent<T>();
            TideHearing.Listen(hearingVerified, heard, true);
        }

        public void Off<T>(Action<T, TideEventInfo> heard)
        {
            TideHearing.Listen(hearing, heard, false);
        }

        public void OffVerified<T>(Action<T, TideEventInfo> heard)
        {
            TideHearing.Listen(hearingVerified, heard, false);
        }

        void OnDestroy()
        {
            TideHearing.Forget(hearing);
            TideHearing.Forget(hearingVerified);
        }

        // Whether anything here hears events of `kind`, as predicted or once verified
        internal bool Hears(Type kind, bool verified)
        {
            return TideHearing.Hears(verified ? hearingVerified : hearing, kind);
        }

        internal void Hear(Type kind, TideEvent e, in TideEventInfo told)
        {
            TideHearing.Tell(e.Verified ? hearingVerified : hearing, kind, e, told, this);
        }

        // An event as its struct (a data struct of com.tide.game's, or the game's own C#'s)
        internal void HearValue(Type kind, object value, in TideEventInfo told)
        {
            TideHearing.Tell(told.Verified ? hearingVerified : hearing, kind, value, told, this);
        }

        // The GameObject's Tide components, which the runner writes its entity's values into each frame: found once as
        // it starts showing an entity, then kept, so no frame looks through the GameObject for them.
        TideComponent[] live = Array.Empty<TideComponent>();
        Type[] liveKinds = Array.Empty<Type>();
        internal int LiveCount;
        internal int LiveSeen;     // How many of them the entity had in frame LiveSeenAt
        internal int LiveSeenAt = -1;
        // How many of them are of types the packet doesn't carry (nothing enabled reads them, and no script asked), as
        // of the runner's LiveUnreadAt'th set of what's read: those stay as they are, the entity's or not
        internal int LiveUnread;
        internal int LiveUnreadAt = -1;
        // Its component that makes the entity a part of another's body, if it has one: where its shapes are is asked of
        // it each frame (TideParts)
        internal ITidePart Part;
        static readonly List<TideComponent> found = new List<TideComponent>();

        // Finds the Tide components the GameObject has now: those authored on it, or left by the entity it showed last.
        internal void CollectLive()
        {
            LiveCount = 0;
            Part = null;
            GetComponents(found);
            foreach (var component in found) AddLive(component, component.GetType());
            found.Clear();
        }

        void AddLive(TideComponent component, Type kind)
        {
            if (LiveCount == live.Length)
            {
                Array.Resize(ref live, Math.Max(4, LiveCount * 2));
                Array.Resize(ref liveKinds, live.Length);
            }
            live[LiveCount] = component;
            liveKinds[LiveCount] = kind;
            LiveCount++;
            LiveUnreadAt = -1;
            component.Beside = this;
            if (component is ITidePart part) Part = part;
        }

        // Takes `live[i]` out of what's kept
        void Forget(int i)
        {
            if (ReferenceEquals(live[i], Part)) Part = null;
            live[i] = live[LiveCount - 1];
            liveKinds[i] = liveKinds[LiveCount - 1];
            live[--LiveCount] = null;
            LiveUnreadAt = -1;
        }

        // Counts the components of types the packet doesn't carry, for the runner's `serial`th set of what's read
        internal void CountUnread(TideRunner runner, int serial)
        {
            LiveUnread = 0;
            for (var i = 0; i < LiveCount; i++)
            {
                if (!runner.Carries(liveKinds[i])) LiveUnread++;
            }
            LiveUnreadAt = serial;
        }

        // Its component of `kind`, added where it has none.
        internal TideComponent Live(Type kind)
        {
            for (var i = 0; i < LiveCount; i++)
            {
                if (liveKinds[i] != kind) continue;
                if (live[i] != null) return live[i];
                // Something else destroyed it: forgotten, and added again
                Forget(i);
                break;
            }
            // One a script added since is taken as it is: a GameObject has one of each
            var added = (TideComponent)(TryGetComponent(kind, out var had) ? had : gameObject.AddComponent(kind));
            if (added != null) AddLive(added, kind);
            return added;
        }

        // Destroys the components the entity didn't have in frame `frame`: it lost them, or never had what was authored.
        // One of a type the packet doesn't carry stays: whether the entity has it isn't known.
        internal void DropStale(int frame, TideRunner runner)
        {
            for (var i = LiveCount - 1; i >= 0; i--)
            {
                if (live[i] != null && (live[i].LiveFrame == frame || !runner.Carries(liveKinds[i]))) continue;
                if (live[i] != null) Destroy(live[i]);
                Forget(i);
            }
        }
    }
}
