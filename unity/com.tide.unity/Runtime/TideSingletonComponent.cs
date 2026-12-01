using System.Collections.Generic;
using UnityEngine;

namespace Tide.Unity
{
    // One of the game's local singletons as a component of a scene's (the package generates one for each:
    // Tide.Authoring.Settings for `local singleton Settings`, or [Local] on an ISingleton of the game's C#), which a
    // designer sets in the Inspector with no code. The runner writes its values into the singleton, the whole of it as
    // TideRunner.Set does (what Unity can't author, and a Texture or an entity field left empty, stay as the singleton has
    // them), when the game starts and as the component comes later (its scene loading, the component enabled or added),
    // before that frame's views. In Play its fields are the singleton's values this frame, as an entity's components show
    // theirs, and an edit in the Inspector writes them again, from what it shows. Taking it away or disabling it leaves
    // the singleton as it is.
    //
    // More than one for a singleton: the one in the active scene is written, the first come where none is in it, and a
    // warning names the rest. Each shows the live values.
    [Icon(TideIcon.Component)]
    public abstract class TideSingletonComponent : MonoBehaviour
    {
        // Its Tide singleton's name, as the schema has it: "Settings"
        public abstract string TideName { get; }

        // The singleton's value this frame: `values` its bytes in the frame's view packet, laid out as the schema says
        protected internal abstract unsafe void ReadLive(byte* values, TidePacket packet, TideRunner runner);

        // Its authored fields into the singleton's value at `into`, which holds what the local state has now (its text
        // and containers left as they are, TideLocalWriter.Keep): each field Unity authors
        protected internal abstract unsafe void WriteValue(byte* into, TideLocalWriter writer);

        // The bytes of the value it lays out, which the running build's has to be
        protected internal abstract uint ValueSize { get; }

        // Its Unity textures and objects, handed to Tide as a component's local fields' are (TideAssets)
        protected internal virtual void WriteAssets(TideAssets assets)
        {
        }

        // Writes its values into the singleton now, as an edit in the Inspector in Play does (for a script that changed its
        // fields): false where nothing was written, saying why the first time (no game running, none of its singleton)
        public bool Write()
        {
            var runner = TideRunner.Current;
            return runner != null && runner.WriteSingletonComponentNow(this);
        }

        internal int AssetsRun = -1;
        internal bool Applied; // Its coming was taken: written, or left out for another of its singleton
        internal bool Edited;  // Changed in the Inspector in Play: written again before the next frame
        internal bool Chosen;  // The one of its singleton that's written, which hands Tide its textures each frame
        internal int Order;    // When it came, among those of the game's start
        internal int Type = -1;              // Its singleton's type in the schema...
        internal TideSchema TypeOf;          // ...of this one

        static readonly List<TideSingletonComponent> present = new List<TideSingletonComponent>();
        static int arrivals;

        // Those enabled now, in the order they came
        internal static List<TideSingletonComponent> Present => present;

        // Moves as one comes or goes (what's read of the match follows it)
        internal static int Version { get; private set; }

        // Something came, or was edited, since the runner last looked
        internal static bool Pending;

        protected virtual void OnEnable()
        {
            Applied = Edited = Chosen = false;
            Order = arrivals++;
            present.Add(this);
            Version++;
            Pending = true;
        }

        protected virtual void OnDisable()
        {
            present.Remove(this);
            Chosen = false;
            Version++;
        }

#if UNITY_EDITOR
        // An edit in the Inspector while the game runs: what it shows is written again
        protected virtual void OnValidate()
        {
            if (!Application.isPlaying || !Applied || !isActiveAndEnabled) return;
            Edited = true;
            Pending = true;
        }
#endif

        // A game starting (a runner's) takes every one present as come: the chosen ones are written before its first frame
        internal static void StartOver()
        {
            foreach (var component in present)
            {
                component.Applied = component.Edited = component.Chosen = false;
                component.Type = -1;
            }
            Pending = present.Count > 0;
        }

        // Play entered without a domain reload starts over
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
        static void Forget()
        {
            present.Clear();
            arrivals = 0;
            Pending = false;
            Version++;
        }
    }
}
