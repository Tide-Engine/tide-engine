using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using UnityEngine;

namespace Tide.Unity
{
    // Which GameObject shows an entity: the first rule whose `match` is the
    // entity's prefab (its Tide name) or a component it has. A rule naming a
    // component shows this machine's local entities that have it too.
    [Serializable]
    public sealed class TideViewRule
    {
        [Tooltip("A Tide prefab's name, or a component's (Combat.Health): the match's entities, and this machine's local entities, that have it")]
        public string match;
        public GameObject prefab;
    }

    // A Unity prefab the game spawns, by its GUID: what a player build instantiates for an entity of it, filled in
    // by the editor as the scene builds.
    [Serializable]
    public sealed class TidePrefabLink
    {
        public string guid;
        public GameObject prefab;
    }

    // Makes and lets go of the GameObjects that show entities, in place of the runner's Instantiate and Destroy (or
    // its pool): a game's own pool, say. `prefab` is the Unity prefab an entity shows through; Release gets back what
    // Make gave for it.
    public interface ITideSpawner
    {
        GameObject Make(GameObject prefab);
        void Release(GameObject prefab, GameObject made);
    }

    // Where the runner keeps a match's ticks to pause, step, show again and replay (TideRunner.timeTravel)
    public enum TideTimeTravel
    {
        Off,              // Nowhere
        Editor,           // In the editor's Play
        EditorAndPlayers, // ...and in player builds, so a tester's recording (TideRunner.Recording) comes with a bug report
    }

    // Runs the game: one Tide frame in each of Unity's, with Unity's input,
    // then shows the entities the frame's view packet has. An entity of a
    // Unity prefab or scene (made with TideEntity) shows through its own
    // GameObject: a scene's, or one of an instance of its prefab, made for its
    // prefab's root entity. Any other shows through a GameObject of the first
    // view rule that matches it, and so does each of this machine's local
    // entities that has a component a rule names (TideEntity.Local).
    [DefaultExecutionOrder(-10000)]
    [DisallowMultipleComponent]
    [Icon(TideIcon.Tide)]
    public sealed unsafe class TideRunner : MonoBehaviour
    {
        [Tooltip("As the game's command line: --host [port], --join <code>, --connect <address>, --seed <n>, --data-dir <folder>, --stats")]
        public string arguments = "";

        [Tooltip("Another relay's address; empty for Tide's")]
        public string relay = "";

        [Tooltip("Draw what the game's Tide views draw over Unity's frame, with Tide's renderer: 2D, text, 3D with the camera's depth, render targets and the game's own shaders")]
        public bool drawTide = true;

        [Tooltip("Keep the GameObject of an entity that goes, inactive, for the next entity of its prefab: reset what Unity alone keeps on it (an Animator's state, particles) in OnDisable or OnEnable")]
        public bool pool;

        [Tooltip("Keep the game running while its window isn't the one in front (Application.runInBackground), as a Tide game's own window does: a match waits for nobody, and one this machine runs would stop for every player in it")]
        public bool runInBackground = true;

        [Tooltip("Read every component of every shown entity, every singleton and every event from the match each frame, read or not. Off, the game's frame carries only what Unity reads: a component once one of it is enabled on a GameObject or a script asked for it (Read, a TideEntity's Has, TryGet and Get), a singleton once Get asked for it, an event while something hears it")]
        public bool readEverything;

        [Tooltip("The camera the game's views start with, which Draw.WorldToScreen and Tide's 3D draws go through: the main camera when none is set")]
        public Camera viewCamera;

        [Tooltip("The mixer group the game's Tide sound plays through: none for Unity's master")]
        public UnityEngine.Audio.AudioMixerGroup audioOutput;

        [Tooltip("Keep a match this machine runs to pause, step, scrub back and replay (Window > Tide > Time Travel): what went into every tick is recorded, and the worlds of the latest ticks are kept")]
        public TideTimeTravel timeTravel = TideTimeTravel.Editor;

        [Tooltip("Seconds of the latest ticks whose worlds are kept to show at once; ticks before them are made again from the recording's start")]
        [Min(0.1f)]
        public float keepSeconds = 10f;

        // Makes and lets go of the GameObjects of the prefabs entities show through, in place of Instantiate and
        // Destroy, or the pool: null for those
        public ITideSpawner Spawner { get; set; }

        public List<TideViewRule> views = new List<TideViewRule>();

        [HideInInspector] public List<TidePrefabLink> prefabs = new List<TidePrefabLink>();

        // A player's map of the Unity prefabs and scenes (unity.json), which the build put here: a web player can't
        // read files of its own
        [HideInInspector] public string map = "";

        public static TideRunner Current { get; private set; }

        // Each frame, once Unity's keyboard, mouse, gamepad and touches are read into what Tide's devices say: the
        // game's own input on top (an on-screen stick, a bot, a replay, a test), as a window's devices would say it.
        public delegate void InputEdit(ref TideEmbedInput input);
        public event InputEdit EditInput;
        TideRender render;
        TideAudio audio; // The game's sound, through Unity's (none on the web, where Tide's program plays it itself)
        public TidePacket Packet { get; } = new TidePacket();
        public TideSchema Schema { get; private set; }
        public TideEmbedStatus Status => status;
        public bool Running => embed != IntPtr.Zero;

        public TideSessionState State => (TideSessionState)status.state;

        // The room's code, where the match is in one: the same string until it changes, so a UI can read it each frame
        public string Room
        {
            get
            {
                fixed (byte* room = status.room) return roomText.Of(room, 64);
            }
        }

        // The status's text as strings, made again only as the bytes change
        struct StatusText
        {
            byte[] bytes;
            int length;
            string text;

            public string Of(byte* from, int capacity)
            {
                var n = 0;
                while (n < capacity && from[n] != 0) n++;
                if (text != null && n == length)
                {
                    var same = true;
                    for (var i = 0; i < n && same; i++) same = bytes[i] == from[i];
                    if (same) return text;
                }
                bytes ??= new byte[capacity];
                for (var i = 0; i < n; i++) bytes[i] = from[i];
                length = n;
                return text = Encoding.UTF8.GetString(from, n);
            }
        }

        StatusText roomText, messageText;

        // The game asked to quit (Application.Quit). Without a handler, play mode ends in the editor and the
        // player quits (UnityEngine.Application.Quit); with one, the handler decides, and the game runs on until
        // the runner is destroyed.
        public event Action QuitAsked;

        // A kick's or a ban's message, once this machine was kicked or banned
        public string Message
        {
            get
            {
                fixed (byte* message = status.message) return messageText.Of(message, 256);
            }
        }

        TideLibrary library;
        IntPtr embed;
        TideEmbedInput input;
        TideEmbedStatus status;
        bool cursorLocked;
        bool schemaWarned;
        bool quitHeard;

        readonly Dictionary<TideEntityId, TideEntity> shown = new Dictionary<TideEntityId, TideEntity>();
        // ...and this machine's local entities a view rule shows, whose handles are the local world's, a namespace of
        // their own (one may be a match entity's too)
        readonly Dictionary<TideEntityId, TideEntity> shownLocal = new Dictionary<TideEntityId, TideEntity>();
        readonly List<TideEntityId> gone = new List<TideEntityId>();
        TideEntity[] byRow = Array.Empty<TideEntity>();

        // Where each type's rows are: rows[type][entity] is the entity's row in that type's section, or -1, as of
        // frame rowsAt[type]
        int[][] rows = Array.Empty<int[]>();
        int[] rowsAt = Array.Empty<int>();
        bool[] rowsLocal = Array.Empty<bool>(); // Whether each type is a component's local fields
        int frames;
        int packetSerial; // Moves with each packet read, the frame's and the same frame's written again

        // What Unity reads of the match, which is all the game's frame puts in its packet (tide_embed_view_want): a bit
        // for each of the schema's types. A component is read once one of it is enabled on a GameObject (unless the
        // only ones there are disabled), a view rule names it or a script asked; a singleton once a script asked; an
        // event while something hears it;
        // Tide's Transform and UnityEngine.Source always, as the runner places and finds GameObjects by them. As many
        // words again after them say which of this machine's local entities the packet carries: those that have a
        // component a view rule names, which is all that shows one.
        ulong[] reads = Array.Empty<ulong>();     // What the embed was last told
        ulong[] readsNext = Array.Empty<ulong>(); // ...and where the next is worked out
        ulong[] sent = Array.Empty<ulong>();      // What the packet in hand was written with
        bool readsSaid;      // `reads` was said, of the build running
        bool sentAll = true; // The packet in hand has everything: nothing was said before it was written
        int sentSerial;      // Moves as what the packet in hand carries does
        bool readsStale = true;
        int enabledSeen = -1, hearingSeen = -1, singletonsSeen = -1;
        bool everythingSeen;
        bool[] asked = Array.Empty<bool>(); // The types a script asked for, read from then on...
        int[] askedAt = Array.Empty<int>(); // ...the packet each was last written again for...
        readonly HashSet<string> askedNames = new HashSet<string>(); // ...and their names, which a new build's schema keeps
        int[] ownerOf = Array.Empty<int>(); // A type of local fields: its component's or singleton's; any other, itself
        // The schema's type of each generated component and singleton class, and where each is among those bound
        readonly Dictionary<Type, int> typeOfKind = new Dictionary<Type, int>();
        readonly Dictionary<Type, int> singletonOf = new Dictionary<Type, int>();
        int shownCount; // The entities of the packet in hand that Show went through

        // Which GameObject shows an entity of the project's prefabs and scenes
        public TideUnityMap Map { get; private set; } = new TideUnityMap();
        int sourceType = -1, sourceAsset = -1, sourceNode = -1; // UnityEngine.Source in the schema, and its fields' offsets
        readonly Dictionary<string, GameObject> prefabByGuid = new Dictionary<string, GameObject>();
        // The pool: GameObjects of entities that went, inactive under poolRoot, by the prefab they're of
        readonly Dictionary<GameObject, Stack<GameObject>> pooled = new Dictionary<GameObject, Stack<GameObject>>();
        Transform poolRoot;
        int makingRow = -1;

        // Play in the editor from a scene of Tide entities with no runner of its own (a level, opened alone): one is
        // made, which runs the match with the scenes open.
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        static void RunnerForOpenScenes()
        {
            if (!Application.isEditor || FindAnyObjectByType<TideRunner>() != null || FindAnyObjectByType<TideEntity>() == null) return;
            new GameObject("Tide").AddComponent<TideRunner>();
        }

        void OnEnable()
        {
            if (Current != null && Current != this)
            {
                // One at a time, as the game's state is the process's: a scene's own, for playing from it, gives way
                // when the running match loads that scene
                if (Application.isPlaying) Destroy(this);
                else enabled = false;
                return;
            }
            Current = this;
            TideComponent.StartOver(); // What's read is this runner's to find out
            TideSingletonComponent.StartOver(); // Local singletons' components a scene has are written into this game
            refused.Clear(); // A game started again says its refused writes again
            // The match decides which of the project's scenes are loaded: this goes on whichever it unloads
            if (Application.isPlaying && transform.parent == null) DontDestroyOnLoad(gameObject);
            scenesOpen.Clear();
            scenesStarted.Clear();
            for (var i = 0; i < UnityEngine.SceneManagement.SceneManager.sceneCount; i++)
            {
                var scene = UnityEngine.SceneManagement.SceneManager.GetSceneAt(i);
                scenesOpen.Add(scene.path);
                scenesStarted.Add(scene);
            }
            openSent = false;
            sceneOf.Clear();
            sceneLoads.Clear();
            UnityEngine.SceneManagement.SceneManager.sceneLoaded += SceneLoaded;
            UnityEngine.SceneManagement.SceneManager.sceneUnloaded += SceneUnloaded;
            library = TideLibrary.Open(TideLibrary.BuildFolder);
            if (library == null)
            {
                enabled = false;
                return;
            }
            embed = Create();
            quitHeard = false;
            externals.Clear(); // Another game: its fields hold none of the last one's
            externalIds.Clear();
            objects.Clear();
            objectIds.Clear();
            assetsRun++;
            assets ??= new TideAssets(this);
            Said(); // Why it didn't start, or what its start said
            if (embed == IntPtr.Zero)
            {
                Debug.LogError("Tide: the game didn't start: see the Console for what tide said.", this);
                enabled = false;
                return;
            }
            LoadSchema();
            KeepTicks();
            if (runInBackground && Application.isPlaying) Application.runInBackground = true;
#if !UNITY_WEBGL || UNITY_EDITOR
            if (audio == null)
            {
                var speaker = new GameObject("Tide Audio");
                speaker.transform.SetParent(transform, false);
                audio = speaker.AddComponent<TideAudio>();
            }
            audio.Attach(library, embed, audioOutput);
#endif
            if (drawTide && TideRender.Supported)
            {
                render = Ensure<TideRender>(gameObject);
                render.Runner = this;
                render.Externals = ExternalOf;
                render.Objects = ObjectOf;
                render.enabled = true;
                library.RenderFormats(embed, TideRender.BlockFormats); // The pack's compressed images go as they are
            }
            else if (drawTide)
            {
                // A GPU Tide's renderer can't draw with: the 2D drawing's packet, drawn with Unity's GL
                var draw = Ensure<TideDraw>(gameObject);
                draw.Runner = this;
            }
        }

        // What the game's views drew this frame (tide_embed_draw's packet), valid until the next frame, or null.
        public byte* DrawPacket(out uint length)
        {
            length = 0;
            if (embed == IntPtr.Zero) return null;
            uint size = 0;
            var bytes = library.Draw(embed, &size);
            length = size;
            return bytes;
        }

        // The frame's 3D again, through another camera (an editor's scene view): tide_embed_render_view's commands,
        // valid until the next render, or null.
        public byte* RenderView(Matrix4x4* transform, Matrix4x4* projection, int width, int height, out uint size)
        {
            size = 0;
            if (embed == IntPtr.Zero) return null;
            uint got = 0;
            var commands = library.RenderView(embed, transform, projection, width, height, &got);
            size = got;
            return commands;
        }

        // A read back Tide's renderer asked for (TideRender's), for the game's GPU list reads: `size` bytes, or null
        // for one Unity couldn't make (tide_embed_render_read).
        public void RenderRead(uint token, byte* data, uint size)
        {
            if (embed == IntPtr.Zero) return;
            library.RenderRead(embed, token, data, size);
        }

        // What the embedded game takes (tide/embed.h), each with the values it's followed by: the first word it
        // doesn't take, or null. tide run's others (--players, --capture, --size...) are for its own window.
        public static string UnknownArguments(List<string> words)
        {
            for (var i = 1; i < words.Count; i++)
            {
                switch (words[i])
                {
                case "--stats":
                    break;
                case "--host":
                    if (i + 1 < words.Count && words[i + 1].Length > 0 && char.IsDigit(words[i + 1][0])) i++;
                    break;
                case "--join":
                case "--connect":
                case "--seed":
                case "--data-dir":
                    if (i + 1 >= words.Count) return words[i] + " with nothing after it";
                    i++;
                    break;
                default:
                    return words[i];
                }
            }
            return null;
        }

        IntPtr Create()
        {
            var words = new List<string> { "unity" };
            words.AddRange(arguments.Split((char[])null, StringSplitOptions.RemoveEmptyEntries));
            var unknown = UnknownArguments(words);
            if (unknown != null)
            {
                Debug.LogWarning($"Tide: the runner's Arguments have {unknown}, which the game doesn't take in Unity: it takes " +
                                 "--host [port], --join <code>, --connect <address>, --seed <n>, --data-dir <folder> and --stats", this);
            }
            // A phone's app's own files are where Unity says: the game's saves go beside Unity's
            if ((Application.platform == RuntimePlatform.Android || Application.platform == RuntimePlatform.IPhonePlayer)
                && !words.Contains("--data-dir"))
            {
                words.Add("--data-dir");
                words.Add(Application.persistentDataPath);
            }
            // The embed keeps what it's given (its arguments, its save folder's path): they last as long as it does
            FreeCreated();
            var strings = created;
            IntPtr Str(string s)
            {
                var bytes = Encoding.UTF8.GetBytes(s + "\0");
                var p = Marshal.AllocHGlobal(bytes.Length);
                Marshal.Copy(bytes, 0, p, bytes.Length);
                strings.Add(p);
                return p;
            }
            var argv = Marshal.AllocHGlobal(IntPtr.Size * words.Count);
            strings.Add(argv);
            {
                for (var i = 0; i < words.Count; i++) Marshal.WriteIntPtr(argv, i * IntPtr.Size, Str(words[i]));
                var desc = new TideEmbedDesc
                {
                    argc = words.Count,
                    argv = argv,
                    gameName = Str(Application.productName),
                    relay = string.IsNullOrEmpty(relay) ? IntPtr.Zero : Str(relay),
                    // A player's game is linked in by hand; the editor's embed loads each build tide makes
                    game = library.Game,
                    pack = library.Pack,
                    packSize = (UIntPtr)library.PackSize,
                    libraryDir = library.Game != IntPtr.Zero ? IntPtr.Zero : Str(TideLibrary.BuildFolder),
                };
                return library.Create(&desc);
            }
        }

        readonly List<IntPtr> created = new List<IntPtr>(); // What the last Create gave the embed, freed once it's gone

        void FreeCreated()
        {
            foreach (var p in created) Marshal.FreeHGlobal(p);
            created.Clear();
        }

        void LoadSchema()
        {
            uint size = 0;
            var bytes = library.Schema(embed, &size);
            Schema = bytes == null || size == 0 ? null : TideSchema.Parse(Encoding.UTF8.GetString(bytes, (int)size));
            schemaWarned = false;
            bound = null;
            rows = Array.Empty<int[]>(); // By the schema's types
            rowsAt = Array.Empty<int>();
            rowsLocal = Array.Empty<bool>();
            // Its types are numbered anew: nothing's said of it yet, so its packets carry everything until it is
            var types = Schema?.types.Length ?? 0;
            readsSaid = false;
            readsStale = true;
            sentAll = true;
            sentSerial++;
            asked = new bool[types];
            askedAt = new int[types];
            ownerOf = new int[types];
            for (var i = 0; i < types; i++)
            {
                ownerOf[i] = i;
                askedAt[i] = -1;
            }
            for (var i = 0; i < types; i++)
            {
                var local = Schema.types[i].local;
                if ((uint)local < (uint)types) ownerOf[local] = i;
            }
            foreach (var name in askedNames)
            {
                var type = Schema?.TypeIndex(name) ?? -1;
                if (type >= 0) asked[ownerOf[type]] = true;
            }
            LoadMap();
        }

        // What each frame reads of the schema, found once for it rather than by name each frame: which of its
        // components, singletons and events the game's C# has classes of (TideTypes), and where Tide's Transform is.
        struct LiveComponent
        {
            public int type, local; // The schema's type, and its local fields' (-1 for none)
            public uint size;
            public Type kind;
            public bool assets; // Its class hands Tide assets of Unity's (WriteAssets)
        }

        struct LiveSingleton
        {
            public int type, local;
            public uint size;
            public Type kind;
            public Func<object> make;
            public bool assets;
        }

        // Unity's own textures that Tide's local Texture fields hold: each has a number, from 1, which is all Tide
        // keeps of it (tide_embed_local_texture) and what its renderer's commands name it by, for TideRender to bind
        // the texture itself. Kept while the game runs, as a field keeps its number through hot reloads.
        readonly List<Texture> externals = new List<Texture>();
        readonly Dictionary<Texture, uint> externalIds = new Dictionary<Texture, uint>();
        TideAssets assets;
        int assetsRun; // Goes up with each game started and each schema bound: what was handed before is handed again

        Texture ExternalOf(uint id) => id >= 1 && id <= (uint)externals.Count ? externals[(int)id - 1] : null;

        // Hands Tide `texture` (null for none) for the Texture field at `offset` of the local fields `type`, the
        // entity `entity`'s for a component's: how it's sampled where a draw doesn't say is Unity's import of it.
        // False where the game has no such field, or the texture is none Tide draws (not 2D, or a side past 65,535).
        internal bool Give(int type, uint offset, TideEntityId entity, Texture texture)
        {
            if (embed == IntPtr.Zero || type < 0) return false;
            if (texture == null) return library.LocalTexture(embed, (uint)type, offset, entity.birth, entity.lineage, 0, 0, 0, 0, 0) != 0;
            if (texture.dimension != UnityEngine.Rendering.TextureDimension.Tex2D)
            {
                Debug.LogError($"Tide: {texture.name} is a {texture.dimension} texture, and a Tide Texture is a 2D image: its field is left as it was.", texture);
                return false;
            }
            if (!externalIds.TryGetValue(texture, out var id))
            {
                externals.Add(texture);
                id = (uint)externals.Count;
                externalIds[texture] = id;
            }
            // Tide's Bilinear reads no smaller images and Unity's does, so a texture that has them is read between them
            var filter = texture.filterMode == FilterMode.Point ? 0u : texture.mipmapCount > 1 ? (texture.anisoLevel > 1 ? 3u : 2u) : 1u;
            var wrap = texture.wrapMode == TextureWrapMode.Repeat ? 1u : texture.wrapMode == TextureWrapMode.Mirror ? 2u : 0u;
            return library.LocalTexture(embed, (uint)type, offset, entity.birth, entity.lineage, id, (uint)texture.width, (uint)texture.height,
                                        filter, wrap) != 0;
        }

        // ...and its meshes, materials and sounds, which Tide only hands back (Draw.UnityMesh, Audio.Play): one table
        // of them, numbered from 1, which TideRender draws from and the frame's sounds are found in
        readonly List<UnityEngine.Object> objects = new List<UnityEngine.Object>();
        readonly Dictionary<UnityEngine.Object, uint> objectIds = new Dictionary<UnityEngine.Object, uint>();
        AudioSource sounds; // What plays Unity's own clips that Tide's code asks for
        static readonly bool hidden = IsHidden();

        // How many of Unity's own clips Tide's code has asked to be played since the runner started: what a test
        // counts in a run nobody hears
        public int UnitySoundsPlayed { get; private set; }

        UnityEngine.Object ObjectOf(uint id) => id >= 1 && id <= (uint)objects.Count ? objects[(int)id - 1] : null;

        // One of Unity's objects a local field of the match's holds (its number, as the field has it), for a data struct
        // of com.tide.game's: null for none, another kind, or one Unity destroyed
        public static T UnityObject<T>(TideRunner runner, ulong id) where T : UnityEngine.Object
        {
            return runner != null && id <= uint.MaxValue ? runner.ObjectOf((uint)id) as T : null;
        }

        internal bool GiveObject(int type, uint offset, TideEntityId entity, UnityEngine.Object item)
        {
            if (embed == IntPtr.Zero || type < 0) return false;
            return library.LocalObject(embed, (uint)type, offset, entity.birth, entity.lineage, ObjectNumber(item)) != 0;
        }

        // The number Tide knows one of Unity's objects by (0 for none), given one the first time
        internal uint ObjectNumber(UnityEngine.Object item)
        {
            uint id = 0;
            if (item != null && !objectIds.TryGetValue(item, out id))
            {
                objects.Add(item);
                id = (uint)objects.Count;
                objectIds[item] = id;
            }
            return id;
        }

        // The Unity texture a local Texture field holds (the game's C's tide_texture_ref at `reference`, 48 bytes), as
        // the runner handed it over; null for one of Tide's own, or none
        public static Texture UnityTexture(TideRunner runner, byte* reference)
        {
            if (runner == null || reference == null) return null;
            var pixels = IntPtr.Size == 8 ? *(ulong*)reference : *(uint*)reference;
            var height = *(int*)(reference + IntPtr.Size + 4);
            var named = *(ulong*)(reference + 16);
            var target = *(ulong*)(reference + 24);
            if (pixels != 0 || target != 0 || height != -3) return null; // TIDE_TEXTURE_EXTERNAL
            return runner.ExternalOf((uint)(named & ((1u << 28) - 1u)));
        }

        static bool IsHidden()
        {
            var value = Environment.GetEnvironmentVariable("TIDE_HIDDEN");
            return !string.IsNullOrEmpty(value) && value != "0";
        }

        // Unity's own clips that the frame's Tide code played (Audio.Play of a UnityEngine.AudioClip), through an
        // AudioSource of the runner's: Unity's sound, at the volume asked. Silent in a run nobody watches
        // (TIDE_HIDDEN), as Tide's own sound is.
        void PlaySounds()
        {
            uint count = 0;
            var played = library.Sounds(embed, &count);
            for (uint i = 0; played != null && i < count; i++)
            {
                if (!(ObjectOf(played[i].clip) is AudioClip clip) || clip == null) continue;
                UnitySoundsPlayed++;
                if (hidden) continue;
                if (sounds == null)
                {
                    var speaker = new GameObject("Tide Sounds");
                    speaker.transform.SetParent(transform, false);
                    sounds = speaker.AddComponent<AudioSource>();
                    sounds.playOnAwake = false;
                    sounds.outputAudioMixerGroup = audioOutput;
                }
                sounds.PlayOneShot(clip, played[i].volume);
            }
        }

        static bool HandsAssets(Type kind)
        {
            var method = kind.GetMethod("WriteAssets", System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic
                                                       | System.Reflection.BindingFlags.Public);
            return method != null && method.DeclaringType != typeof(TideComponent) && method.DeclaringType != typeof(TideSingleton);
        }

        struct LiveEvent
        {
            public Type kind; // null for a type that's no event of the C#'s
            public uint size;
            public Func<object> make;
            // ...and a struct the event is heard as too (a data struct of com.tide.game's, or one the game's C# declares),
            // read from the bytes: null for none
            public Type valueKind;
            public TideTypes.ValueReader read;
        }

        TideSchema bound;   // The schema these are of...
        int boundTypes = -1; // ...and TideTypes.Version
        bool live;           // The C# is this build's: its classes lay out what the packet has
        LiveComponent[] liveComponents = Array.Empty<LiveComponent>();
        LiveSingleton[] liveSingletons = Array.Empty<LiveSingleton>();
        LiveEvent[] liveEvents = Array.Empty<LiveEvent>();
        int transformType = -1, transformPosition, transformRotation, transformScale;

        void Bind()
        {
            if (bound == Schema && boundTypes == TideTypes.Version) return;
            bound = Schema;
            boundTypes = TideTypes.Version;
            live = Schema != null && TideTypes.Hash == Schema.Hash;
            assetsRun++; // Another layout's fields are elsewhere: what Unity holds for them is handed again
            singletons.Clear();
            typeOfKind.Clear();
            singletonOf.Clear();
            readsStale = true;
            transformType = -1;
            liveComponents = Array.Empty<LiveComponent>();
            liveSingletons = Array.Empty<LiveSingleton>();
            liveEvents = Array.Empty<LiveEvent>();
            if (Schema == null) return;
            var placed = Schema.TypeIndex("Transform");
            var t = Schema.Type(placed);
            var position = t?.Field("localPosition");
            var rotation = t?.Field("localRotation");
            var scale = t?.Field("localScale");
            if (position != null && rotation != null && scale != null && position.offset + 12 <= t.size && rotation.offset + 16 <= t.size
                && scale.offset + 12 <= t.size)
            {
                transformType = placed;
                transformPosition = (int)position.offset;
                transformRotation = (int)rotation.offset;
                transformScale = (int)scale.offset;
            }
            // Events the game's C# declares, which scripts hear as their structs: of any build, as no C# of tide's is
            // in between
            liveEvents = new LiveEvent[Schema.types.Length];
            for (var i = 0; i < Schema.types.Length; i++)
            {
                var type = Schema.types[i];
                if (type.kind == "event" && TideTypes.ValueEventOf(type.name, out var kind, out var read))
                    liveEvents[i] = new LiveEvent { valueKind = kind, size = type.size, read = read };
            }
            if (!live) return;
            var components = new List<LiveComponent>();
            foreach (var index in Schema.components)
            {
                var type = Schema.Type(index);
                var kind = TideTypes.Of(type?.name);
                if (kind == null || !typeof(TideComponent).IsAssignableFrom(kind)) continue;
                // Unity's own handed to Tide: a local part's, or a component of local entities' own (one with a placement)
                components.Add(new LiveComponent { type = index, local = type.local, size = type.size, kind = kind,
                                                   assets = (type.local >= 0 || Schema.Placed(index)) && HandsAssets(kind) });
                typeOfKind[kind] = index;
            }
            liveComponents = components.ToArray();
            var values = new List<LiveSingleton>();
            foreach (var index in Schema.singletons)
            {
                var type = Schema.Type(index);
                var kind = TideTypes.Of(type?.name);
                if (kind == null || !typeof(TideSingleton).IsAssignableFrom(kind)) continue;
                singletonOf[kind] = values.Count;
                typeOfKind[kind] = index;
                values.Add(new LiveSingleton { type = index, local = type.local, size = type.size, kind = kind, make = TideTypes.Maker(type.name),
                                               assets = type.local >= 0 && HandsAssets(kind) });
            }
            liveSingletons = values.ToArray();
            for (var i = 0; i < Schema.types.Length; i++)
            {
                var type = Schema.types[i];
                var kind = TideTypes.Of(type.name);
                if (kind == null || !typeof(TideEvent).IsAssignableFrom(kind)) continue;
                liveEvents[i].kind = kind;
                liveEvents[i].size = type.size;
                liveEvents[i].make = TideTypes.Maker(type.name);
            }
        }

        void LoadMap()
        {
            Map = !Application.isEditor && !string.IsNullOrEmpty(map) ? TideUnityMap.Parse(map) : TideUnityMap.Load(TideLibrary.BuildFolder);
            sourceType = Schema?.TypeIndex("UnityEngine.Source") ?? -1;
            var t = sourceType >= 0 ? Schema.Type(sourceType) : null;
            sourceAsset = (int?)t?.Field("asset")?.offset ?? -1;
            sourceNode = (int?)t?.Field("node")?.offset ?? -1;
            if (sourceAsset < 0 || sourceNode < 0) sourceType = -1;
        }

        // The Unity prefab of `guid`: the scene's link to it, or in the editor, the asset itself.
        GameObject PrefabOf(string guid)
        {
            if (prefabByGuid.TryGetValue(guid, out var found) && found != null) return found;
            found = null;
            foreach (var link in prefabs)
            {
                if (link != null && link.guid == guid) found = link.prefab;
            }
#if UNITY_EDITOR
            if (found == null)
            {
                var path = UnityEditor.AssetDatabase.GUIDToAssetPath(guid);
                if (!string.IsNullOrEmpty(path)) found = UnityEditor.AssetDatabase.LoadAssetAtPath<GameObject>(path);
            }
#endif
            prefabByGuid[guid] = found;
            return found;
        }

        // The packet entity's UnityEngine.Source, if it has one: a match entity's, or a local entity's of a Unity prefab
        // or scene local code spawned or loaded (local Scene.Load), which shows through its GameObject as a match one does
        bool SourceOf(int row, out int asset, out int node)
        {
            asset = node = -1;
            if (sourceType < 0) return false;
            var r = Row(sourceType, row);
            if (r < 0) return false;
            var value = Packet.Row((uint)sourceType, r, out _);
            if (value == null) return false;
            asset = *(int*)(value + sourceAsset);
            node = *(int*)(value + sourceNode);
            return true;
        }

        void OnDisable()
        {
            UnityEngine.SceneManagement.SceneManager.sceneLoaded -= SceneLoaded;
            UnityEngine.SceneManagement.SceneManager.sceneUnloaded -= SceneUnloaded;
            foreach (var byId in new[] { shown, shownLocal })
            {
                foreach (var view in byId.Values)
                {
                    if (view == null) continue;
                    if (Spawner != null && view.MadeFrom != null) Spawner.Release(view.MadeFrom, view.gameObject);
                    else if (!view.Authored) Destroy(view.gameObject);
                }
                byId.Clear();
            }
            foreach (var free in pooled.Values)
            {
                foreach (var made in free)
                {
                    if (made != null) Destroy(made);
                }
            }
            pooled.Clear();
            if (poolRoot != null) Destroy(poolRoot.gameObject);
            if (render != null) render.enabled = false; // What it made was the embed's renderer's, which starts over
            if (audio != null) audio.Detach(); // Unity's audio thread reads the embed no more
            if (embed != IntPtr.Zero) library.Destroy(embed);
            embed = IntPtr.Zero;
            FreeCreated();
            library = null;
            if (Current == this) Current = null;
        }

        // The camera Unity draws the scene with is the one the game's views start with, so Draw.WorldToScreen,
        // Tide's 3D draws and their depth agree with Unity's picture: `viewCamera`, else the main camera, perspective
        // or orthographic, its near and far planes too. With none, views start with Tide's own.
        Camera ViewCamera()
        {
            var seen = viewCamera != null ? viewCamera : Camera.main;
            if (seen == null)
            {
                library.Camera(embed, null, null);
                return null;
            }
            var t = seen.transform;
            var transform = Matrix4x4.TRS(t.position, t.rotation, Vector3.one);
            var projection = seen.projectionMatrix;
            library.Camera(embed, &transform, &projection);
            return seen;
        }

        void OnApplicationPause(bool paused)
        {
            if (embed != IntPtr.Zero) library.Background(embed, (byte)(paused ? 1 : 0));
        }

        void Update()
        {
            Frame(Time.unscaledDeltaTime);
        }

        // What the game and its host said since the last frame (tide_embed_log) into Unity's Console: the game's
        // Debug.Log lines as logs, and what went wrong on the host's side (a build that didn't load) as errors. With no
        // C# stack, which would be the runner's own.
        void Said()
        {
            if (library == null) return;
            uint size = 0;
            var records = library.Log(embed, &size);
            for (uint at = 0; records != null && at + 8 <= size;)
            {
                var kind = *(uint*)(records + at);
                var length = *(uint*)(records + at + 4);
                if (length > size - at - 8) break;
                var text = Encoding.UTF8.GetString(records + at + 8, (int)length);
                Debug.LogFormat(kind == 2 ? LogType.Error : LogType.Log, LogOption.NoStacktrace, this, "{0}", text);
                at += 8 + ((length + 3) & ~3u);
            }
        }

        // The runner's part of a frame in Unity's Profiler: the game's own frame (its session, ticks and views), its
        // drawing read for Unity's cameras, and the frame's entities shown through their GameObjects
        static readonly global::Unity.Profiling.ProfilerMarker frameMarker = new global::Unity.Profiling.ProfilerMarker("Tide.Frame");
        static readonly global::Unity.Profiling.ProfilerMarker renderMarker = new global::Unity.Profiling.ProfilerMarker("Tide.Render");
        static readonly global::Unity.Profiling.ProfilerMarker showMarker = new global::Unity.Profiling.ProfilerMarker("Tide.Show");

        // One frame of the game, `seconds` after the last: Unity's Update calls it.
        internal void Frame(float seconds)
        {
            if (embed == IntPtr.Zero) return;
            TideInputReader.Read(ref input, 1f);
            EditInput?.Invoke(ref input);
            var seen = ViewCamera();
            // The screen the views draw for: the camera's pixels where Tide's renderer draws into it
            float width = Screen.width, height = Screen.height;
            if (render != null && seen != null)
            {
                width = seen.pixelWidth;
                height = seen.pixelHeight;
            }
            if (Schema != null)
            {
                Bind();
                SendReads(); // What the frame's packet carries
                ApplySingletonComponents(); // Before the frame, so its views see them
            }
            frameMarker.Begin();
            fixed (TideEmbedInput* p = &input)
            {
                library.Frame(embed, seconds, p, width, height, 1f);
            }
            frameMarker.End();
            Said();
            if (render != null && render.enabled)
            {
                renderMarker.Begin();
                if (render.Fresh) library.RenderReset(embed); // Everything it draws with, made again
                uint drawn = 0;
                var commands = library.Render(embed, &drawn);
                render.Replay(commands, drawn, seen);
                renderMarker.End();
            }
            PlaySounds();
            fixed (TideEmbedStatus* p = &status) library.Status(embed, p);
            fixed (TideTravel* p = &travel) library.Travel(embed, p);
            if (audio != null) audio.Listen(status.microphone != 0);
            FollowCursor();
            FollowQuit();
            uint size = 0;
            var bytes = library.View(embed, &size);
            frames++;
            packetSerial++;
            written = false;
            if (!Packet.Read(bytes, size))
            {
                Show(false);
                return;
            }
            if (Schema == null || Packet.SchemaHash != Schema.Hash) LoadSchema(); // A new build of the game came in
            else TakeSent();
            if (Schema == null || Packet.SchemaHash != Schema.Hash)
            {
                if (!schemaWarned) Debug.LogWarning("Tide: the view packet isn't the schema's: the game's build and its schema disagree.", this);
                schemaWarned = true;
                Show(false);
                return;
            }
            if (Application.isEditor && (frames & 63) == 0 && Map.Stale(TideLibrary.BuildFolder)) LoadMap(); // The prefabs and scenes were built again
            Bind();
            Show(true);
        }

        void FollowQuit()
        {
            if (status.quit == 0 || quitHeard) return;
            quitHeard = true;
            if (QuitAsked != null)
            {
                QuitAsked();
                return;
            }
#if UNITY_EDITOR
            UnityEditor.EditorApplication.isPlaying = false;
#else
            Application.Quit();
#endif
        }

        void FollowCursor()
        {
            var locked = status.cursorLocked != 0;
            if (locked == cursorLocked) return;
            cursorLocked = locked;
            Cursor.lockState = locked ? CursorLockMode.Locked : CursorLockMode.None;
            Cursor.visible = !locked;
        }

        // Shows the packet's entities, making and letting go of GameObjects as they come and go.
        void Show(bool read)
        {
            using var showing = showMarker.Auto();
            foreach (var view in shown.Values)
            {
                view.Seen = false;
                view.Row = -1;
            }
            foreach (var view in shownLocal.Values)
            {
                view.Seen = false;
                view.Row = -1;
            }
            var count = read ? Packet.EntityCount : 0;
            if (byRow.Length < count) byRow = new TideEntity[Math.Max(count, byRow.Length * 2)];
            for (var i = 0; i < count; i++) byRow[i] = null;
            shownCount = count;
            FollowScenes(count);
            for (var i = 0; i < count; i++) ViewOf(i);
            // A GameObject made for an entity may hold components nothing read till now (its prefab's): the frame's
            // packet is written again with them, so they're its entity's values from its first frame
            if (read && SendReads()) Reread();
            if (Packet.EntityCount < count) return; // A packet that didn't read again: the next frame's shows
            Forget(shown);
            Forget(shownLocal);
            for (var i = 0; i < count; i++)
            {
                if (byRow[i] != null) Place(byRow[i], i);
            }
            Live(count);
            LiveSingletons(read);
            LiveSingletonComponents(read);
            if (read) Hear(count);
        }

        // Lets go of the GameObjects of the entities in `byId` the packet hasn't: gone, or a local entity no rule shows now
        void Forget(Dictionary<TideEntityId, TideEntity> byId)
        {
            gone.Clear();
            foreach (var pair in byId)
            {
                if (!pair.Value.Seen) gone.Add(pair.Key);
            }
            foreach (var id in gone)
            {
                var view = byId[id];
                byId.Remove(id);
                Release(view);
            }
        }

        int liveFrame;

        // Each shown entity's components into its GameObject's TideComponents (Packages/com.tide.game's), one made
        // where it has none, before scripts' Update reads them; one whose component the entity no longer has goes. Only
        // with components generated from the schema of the build running, whose values they lay out.
        void Live(int count)
        {
            if (count == 0 || !live) return;
            liveFrame++;
            for (var b = 0; b < liveComponents.Length; b++) LiveOf(b, count);
            // A component the entity lost: only the GameObjects holding more than the entity has are looked through.
            // One of a type the packet doesn't carry is neither written nor taken away.
            for (var i = 0; i < count; i++)
            {
                var view = byRow[i];
                if (view == null) continue;
                if (view.LiveUnreadAt != sentSerial) view.CountUnread(this, sentSerial);
                var seen = view.LiveSeenAt == liveFrame ? view.LiveSeen : 0;
                if (seen + view.LiveUnread != view.LiveCount) view.DropStale(liveFrame, this);
            }
        }

        // The packet's rows of the `b`th bound component into its entities' GameObjects' components
        void LiveOf(int b, int count)
        {
            var binding = liveComponents[b];
            var n = Packet.Rows((uint)binding.type, out var stride, out var entities, out var values);
            if (n == 0 || stride != binding.size) return;
            // Its local fields: each entity's row of its component's local section
            int[] localRows = null;
            byte* localValues = null;
            uint localStride = 0;
            var localCount = 0;
            if (binding.local >= 0)
            {
                localCount = Packet.Rows((uint)binding.local, out localStride, out _, out localValues, true);
                if (localCount > 0) localRows = RowsOf(binding.local);
            }
            for (var r = 0; r < n; r++, values += stride)
            {
                var e = entities[r];
                if (e >= (uint)count) continue;
                var view = byRow[e];
                if (view == null) continue;
                var component = view.Live(binding.kind);
                if (component == null) continue;
                byte* locals = null;
                if (localRows != null)
                {
                    var row = localRows[e];
                    if ((uint)row < (uint)localCount) locals = localValues + (long)row * localStride;
                }
                if (view.LiveSeenAt != liveFrame)
                {
                    view.LiveSeenAt = liveFrame;
                    view.LiveSeen = 0;
                }
                if (component.LiveFrame != liveFrame) view.LiveSeen++;
                component.LiveFrame = liveFrame;
                component.ReadLive(values, locals, Packet, this);
                // What its fields hold of Unity's, for Tide's views: a match entity's local part's, or a local entity's
                // component's own (all of it this machine's)
                var handed = view.Local ? binding.type : binding.local;
                if (binding.assets && handed >= 0)
                {
                    // All of it for an entity it wasn't handed to yet, then what changes
                    assets.Type = handed;
                    assets.Entity = view.Entity.Key;
                    assets.All = component.AssetsRun != assetsRun || component.AssetsOf != view.Entity.Key || component.AssetsLocal != view.Local;
                    component.AssetsRun = assetsRun;
                    component.AssetsOf = view.Entity.Key;
                    component.AssetsLocal = view.Local;
                    component.WriteAssets(assets);
                }
            }
        }

        // Says what's read to the embed where that changed, for the packets from here on: true where it's more than the
        // packet in hand carries.
        bool SendReads()
        {
            if (Schema == null || embed == IntPtr.Zero) return false;
            var rulesChanged = RulesChanged();
            if (!readsStale && readsSaid && !rulesChanged && enabledSeen == TideComponent.EnabledVersion && hearingSeen == TideHearing.Version
                && everythingSeen == readEverything && singletonsSeen == TideSingletonComponent.Version)
            {
                return false;
            }
            readsStale = false;
            singletonsSeen = TideSingletonComponent.Version;
            enabledSeen = TideComponent.EnabledVersion;
            hearingSeen = TideHearing.Version;
            everythingSeen = readEverything;
            var types = Schema.types.Length;
            var words = (types + 63) >> 6;
            var prefabWords = (Schema.prefabs.Length + 63) >> 6;
            var all = words * 2 + prefabWords;
            if (readsNext.Length != all) readsNext = new ulong[all];
            var next = readsNext;
            for (var i = 0; i < words; i++) next[i] = readEverything ? ulong.MaxValue : 0ul;
            for (var i = words; i < all; i++) next[i] = 0ul;
            // The local entities a view rule shows, by the component it names or the prefab they're the root of, and
            // those of a Unity prefab or scene local code spawned or loaded (UnityEngine.Source's): those alone have
            // GameObjects
            foreach (var rule in views)
            {
                if (rule == null || rule.prefab == null) continue;
                var named = Schema.TypeIndex(rule.match);
                if (named >= 0 && Schema.types[named].kind == "component") next[words + (named >> 6)] |= 1ul << (named & 63);
                var prefab = Schema.PrefabIndex(rule.match);
                if (prefab >= 0) next[words * 2 + (prefab >> 6)] |= 1ul << (prefab & 63);
            }
            if (sourceType >= 0) next[words + (sourceType >> 6)] |= 1ul << (sourceType & 63);
            if (!readEverything)
            {
                Mark(next, transformType);
                Mark(next, sourceType);
                foreach (var rule in views)
                {
                    if (rule != null && rule.prefab != null) Mark(next, Schema.TypeIndex(rule.match));
                }
                for (var i = 0; i < asked.Length; i++)
                {
                    if (asked[i]) Mark(next, i);
                }
                if (live)
                {
                    for (var b = 0; b < liveComponents.Length; b++)
                    {
                        if (TideComponent.AnyEnabled(liveComponents[b].kind)) Mark(next, liveComponents[b].type);
                    }
                    for (var i = 0; i < liveEvents.Length; i++)
                    {
                        if ((liveEvents[i].kind != null && TideHearing.Heard(liveEvents[i].kind)) ||
                            (liveEvents[i].valueKind != null && TideHearing.Heard(liveEvents[i].valueKind))) Mark(next, i);
                    }
                }
                // A local singleton's component in a scene shows its live values
                foreach (var component in TideSingletonComponent.Present) Mark(next, Schema.TypeIndex(component.TideName));
            }
            var same = readsSaid && reads.Length == all;
            for (var i = 0; same && i < all; i++) same = reads[i] == next[i];
            if (same) return false;
            readsNext = reads;
            reads = next;
            readsSaid = true;
            fixed (ulong* bits = reads) library.ViewWant(embed, bits, (uint)types, (uint)Schema.prefabs.Length);
            if (sentAll || sent.Length != all) return false;
            for (var i = 0; i < all; i++)
            {
                if ((reads[i] & ~sent[i]) != 0) return true;
            }
            return false;
        }

        // The view rules as SendReads last saw them: a rule added, taken away or changed in Play shows its local entities
        // from then on. Compared by reference, so nothing's made each frame.
        string[] rulesMatch = Array.Empty<string>();
        bool[] rulesShow = Array.Empty<bool>();

        bool RulesChanged()
        {
            var changed = rulesMatch.Length != views.Count;
            if (changed)
            {
                rulesMatch = new string[views.Count];
                rulesShow = new bool[views.Count];
            }
            for (var i = 0; i < views.Count; i++)
            {
                var rule = views[i];
                var match = rule?.match;
                var show = rule != null && rule.prefab != null;
                if (ReferenceEquals(rulesMatch[i], match) && rulesShow[i] == show) continue;
                rulesMatch[i] = match;
                rulesShow[i] = show;
                changed = true;
            }
            return changed;
        }

        void Mark(ulong[] bits, int type)
        {
            if ((uint)type < (uint)ownerOf.Length) type = ownerOf[type];
            if (type >= 0 && (type >> 6) < bits.Length) bits[type >> 6] |= 1ul << (type & 63);
        }

        // The packet just read was written with what was last said
        void TakeSent()
        {
            if (!readsSaid)
            {
                if (!sentAll) sentSerial++;
                sentAll = true;
                return;
            }
            var changed = sentAll || sent.Length != reads.Length;
            if (sent.Length != reads.Length) sent = new ulong[reads.Length];
            for (var i = 0; i < reads.Length; i++)
            {
                changed |= sent[i] != reads[i];
                sent[i] = reads[i];
            }
            sentAll = false;
            if (changed) sentSerial++;
        }

        // The frame's packet written again with what's read now, and read: its entities are where they were, and what
        // it had it has. False where the embed couldn't (the next frame's packet has what's read).
        bool Reread()
        {
            if (embed == IntPtr.Zero || library.ViewAgain(embed) == 0) return false;
            uint size = 0;
            var bytes = library.View(embed, &size);
            packetSerial++;
            if (!Packet.Read(bytes, size) || Schema == null || Packet.SchemaHash != Schema.Hash) return false;
            TakeSent();
            return true;
        }

        // Whether the packet in hand carries the schema's type `type` (a component's or singleton's own, not its local
        // fields')
        bool InPacket(int type)
        {
            return sentAll || ((type >> 6) < sent.Length && (sent[type >> 6] >> (type & 63) & 1ul) != 0);
        }

        // Whether the packet in hand carries the values of generated component `kind`: true for a class that isn't the
        // running build's
        internal bool Carries(Type kind)
        {
            return !typeOfKind.TryGetValue(kind, out var type) || InPacket(type);
        }

        // Something reads the schema's type `type`: it's read from the match from here on, and the packet in hand,
        // written again where it hadn't it, has it now. False where it couldn't be written again: the next frame's has it.
        bool Ask(int type)
        {
            if (Schema == null || (uint)type >= (uint)asked.Length) return false;
            if (written)
            {
                // A script wrote local state since the packet in hand was: what's read now has it
                written = false;
                Reread();
            }
            type = ownerOf[type];
            if (!asked[type])
            {
                asked[type] = true;
                askedNames.Add(Schema.types[type].name);
                readsStale = true;
            }
            if (InPacket(type)) return true;
            if (askedAt[type] == packetSerial) return false; // Tried for this packet
            askedAt[type] = packetSerial;
            SendReads();
            return Reread() && InPacket(type);
        }

        // Reads component `T` from the match from here on, whether or not a GameObject has one enabled: every shown
        // entity that has it gets its `T`, this frame's too. For a component the game gives entities as it runs, which
        // no prefab or scene has, and a script reads with GetComponent.
        public void Read<T>() where T : TideComponent
        {
            Read(TideTypes.NameOf(typeof(T)));
        }

        // ...or by its Tide name (Combat.Health), a component's, a singleton's or an event's. False for a name the
        // running game's schema hasn't: it's read once a build has it.
        public bool Read(string name)
        {
            if (string.IsNullOrEmpty(name)) return false;
            askedNames.Add(name);
            if (Schema == null) return false;
            Bind();
            var type = Schema.TypeIndex(name);
            if (type < 0) return false;
            type = ownerOf[type];
            var had = InPacket(type);
            if (!Ask(type) || had || !live) return true;
            for (var b = 0; b < liveComponents.Length; b++)
            {
                if (liveComponents[b].type == type) LiveOf(b, Math.Min(shownCount, Packet.EntityCount));
            }
            return true;
        }

        // Whether the packet in hand carries the type named `name` (a component, with its local fields, a singleton or
        // an event): what an editor shows without asking for it.
        public bool Reads(string name)
        {
            var type = Schema?.TypeIndex(name) ?? -1;
            return type >= 0 && InPacket(ownerOf[type]);
        }

        readonly Dictionary<Type, TideSingleton> singletons = new Dictionary<Type, TideSingleton>();

        // The match's singletons into the TideSingletons the runner keeps (Get), as its components' go into theirs
        void LiveSingletons(bool read)
        {
            if (!read || !Packet.InMatch || !live)
            {
                if (singletons.Count > 0) singletons.Clear();
                return;
            }
            for (var b = 0; b < liveSingletons.Length; b++) ReadSingleton(b);
        }

        // The `b`th bound singleton's value in the packet into the object the runner keeps of it: false where the
        // packet hasn't it
        bool ReadSingleton(int b)
        {
            var binding = liveSingletons[b];
            var values = Packet.Singleton((uint)binding.type, out var stride);
            if (values == null || stride != binding.size)
            {
                if (singletons.Count > 0) singletons.Remove(binding.kind); // Read no more
                return false;
            }
            var locals = binding.local >= 0 ? Packet.Singleton((uint)binding.local, out _, true) : null;
            if (!singletons.TryGetValue(binding.kind, out var singleton))
            {
                singleton = (TideSingleton)(binding.make != null ? binding.make() : Activator.CreateInstance(binding.kind));
                singletons[binding.kind] = singleton;
            }
            singleton.ReadLive(values, locals, Packet, this);
            if (binding.assets)
            {
                // What a script set of Unity's on it, for Tide's views
                assets.Type = binding.local;
                assets.Entity = default;
                assets.All = singleton.AssetsRun != assetsRun;
                singleton.AssetsRun = assetsRun;
                singleton.WriteAssets(assets);
            }
            return true;
        }

        // The match's singleton `T` this frame, as Tide's views see it: null outside a match. Its lists, maps, sets and
        // grids are the ones it had the frame before, filled again: copy what should outlast the frame. A singleton is
        // read from the match once this asked for it: the first time, the frame's packet is written again with it.
        // `T` is a TideSingleton of tide's C#, or a struct the game's C# declares (one with no class of tide's: its
        // value this frame, zero outside a match). A local singleton of the game's ([Local], a data struct's or the
        // game's own C#'s) is this machine's, which it has in a match or not.
        public T Get<T>()
        {
            if (typeof(T).IsValueType)
            {
                var type = TideValue<T>.Index(Schema);
                // A local singleton of the game's is there outside a match too
                if (type < 0 || !Ask(type) || (!Packet.InMatch && !TideValue<T>.WhollyLocal)) return default;
                var bytes = Packet.Singleton((uint)type, out var stride, TideValue<T>.Local);
                if (!TideValue<T>.Holds) return ReadSingletonValue(type, bytes, stride, default(T));
                // The value read before keeps its lists, maps, sets, grids and text, filled again: no garbage each frame
                if (!dataSingletons.TryGetValue(typeof(T), out var held)) dataSingletons[typeof(T)] = held = new TideKept<T>();
                var kept = (TideKept<T>)held;
                kept.Value = ReadSingletonValue(type, bytes, stride, kept.Value);
                return kept.Value;
            }
            if (singletons.TryGetValue(typeof(T), out var singleton)) return (T)(object)singleton;
            if (Schema != null) Bind();
            if (!live || !singletonOf.TryGetValue(typeof(T), out var b))
            {
                var name = TideTypes.NameOf(typeof(T)); // Read once a build this C# is of runs
                if (name != null && askedNames.Add(name)) readsStale = true;
                return default;
            }
            if (!Ask(liveSingletons[b].type) || !Packet.InMatch || !ReadSingleton(b)) return default;
            return (T)(object)singletons[typeof(T)];
        }

        // A singleton's value of `T`, its local fields ([Local]) from its local part's
        unsafe T ReadSingletonValue<T>(int type, byte* bytes, uint stride, T had)
        {
            var read = TideValue<T>.Read(Schema, bytes, stride, Packet, this, had);
            var local = TideValue<T>.LocalIndex(Schema);
            if (local >= 0) read = TideValue<T>.ReadLocal(Packet.Singleton((uint)local, out var localStride, true), localStride, Packet, this, read);
            return read;
        }

        readonly Dictionary<Type, object> dataSingletons = new Dictionary<Type, object>(); // Of TideKept<T>
        readonly Dictionary<Type, TideHearing> hearing = new Dictionary<Type, TideHearing>();
        readonly Dictionary<Type, TideHearing> hearingVerified = new Dictionary<Type, TideHearing>();

        // What hears the match's event `T` as this machine's local handlers would: each one, as soon as this machine
        // has it (as `local event(Hit hit)` does), which a correction can turn out not to have happened; or once the
        // server confirmed its tick (OnVerified, as `local event(verified Hit hit)`). Before scripts' Update, after the
        // frame's components are live. An entity's TideEntity.On hears only those sent to it. Each event heard is an
        // object of its own, a handler's to keep. `T` is a TideEvent of tide's C#, or a struct the game's C# declares,
        // heard as its value (its tick and target aren't in it).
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

        // ...each with what was heard of it beside it: its tick, whether it's verified, and its target, which a struct's
        // value hasn't (`On<Bounced>((bounced, heard) => ...)`)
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

        // The packet's events to what hears them: the runner's, then the entity's view's. One nothing hears isn't made.
        void Hear(int count)
        {
            var heard = Packet.HeardCount;
            if (heard == 0) return;
            for (var i = 0; i < heard; i++)
            {
                var record = Packet.Heard(i);
                if (record.Type >= (uint)liveEvents.Length) continue;
                var binding = liveEvents[record.Type];
                var verified = record.Verified;
                var view = record.HasTarget && record.TargetPlace < (uint)count ? byRow[record.TargetPlace] : null;
                var table = verified ? hearingVerified : hearing;
                var told = new TideEventInfo(record.Tick, verified, view != null ? view.gameObject : null,
                                         new TideEntityId { birth = record.TargetBirth, lineage = record.TargetLineage });
                if (binding.valueKind != null)
                {
                    // As its struct (com.tide.game's data struct, or the game's C#'s): its value, boxed once for its
                    // handlers, of any build, as no class of tide's is in between
                    var valueRunners = TideHearing.Hears(table, binding.valueKind);
                    var valueViews = view != null && view.Hears(binding.valueKind, verified);
                    var bytes = valueRunners || valueViews ? Packet.HeardValue(record, binding.size) : null;
                    if (bytes != null)
                    {
                        var value = binding.read(Schema, bytes, binding.size, Packet, this);
                        if (valueRunners) TideHearing.Tell(table, binding.valueKind, value, told, this);
                        if (valueViews && view != null) view.HearValue(binding.valueKind, value, told);
                    }
                }
                if (binding.kind == null || !live) continue;
                var runners = TideHearing.Hears(table, binding.kind);
                var views = view != null && view.Hears(binding.kind, verified);
                if (!runners && !views) continue;
                var values = Packet.HeardValue(record, binding.size);
                if (values == null) continue;
                var e = (TideEvent)(binding.make != null ? binding.make() : Activator.CreateInstance(binding.kind));
                e.Tick = told.Tick;
                e.Verified = verified;
                e.TargetEntity = told.TargetEntity;
                e.Target = told.Target;
                e.ReadLive(values, Packet, this);
                if (runners) TideHearing.Tell(verified ? hearingVerified : hearing, binding.kind, e, told, this);
                if (views && view != null) view.Hear(binding.kind, e, told);
            }
        }

        // The match entity a GameObject shows this frame, for an entity field of a command: none for null, one that shows
        // none, or one that shows a local entity, which is this machine's and no command's.
        public TideEntityId EntityOf(GameObject shown)
        {
            if (shown == null) return default;
            var view = shown.GetComponent<TideEntity>();
            return view != null && view.Runner == this && view.Row >= 0 && !view.Local ? view.Entity.Id : default;
        }

        // ...and the local entity a GameObject shows this frame (a view rule's, or a local scene's): none for null, one that
        // shows none, or one that shows a match entity
        public TideLocalEntityId LocalEntityOf(GameObject shown)
        {
            if (shown == null) return default;
            var view = shown.GetComponent<TideEntity>();
            return view != null && view.Runner == this && view.Row >= 0 && view.Local ? view.Entity.LocalId : default;
        }

        // The GameObject a match entity shows through this frame, for an entity field of a TideComponent: null for none.
        public GameObject GameObjectOf(TideEntityId entity)
        {
            return !entity.IsNull && shown.TryGetValue(entity, out var view) && view != null && view.Row >= 0 ? view.gameObject : null;
        }

        // ...and the GameObject one of this machine's local entities shows through (a view rule's, or a local scene's), by
        // its local world's handle: a LocalEntity field (a data struct's, through Tide.Runtime.CSharp's
        // GameObjectOf(LocalEntity)). Null for none, or one nothing shows.
        public GameObject GameObjectOf(TideLocalEntityId entity)
        {
            var key = new TideEntityId { birth = entity.birth, lineage = entity.lineage };
            return !entity.IsNull && shownLocal.TryGetValue(key, out var view) && view != null && view.Row >= 0 ? view.gameObject : null;
        }

        // The view of the packet's entity `row`, made or found the first time it's seen: by its UnityEngine.Source if it
        // has one, else by the view rules. A local entity by the view rules alone, among the local entities'.
        TideEntity ViewOf(int row)
        {
            if (byRow[row] != null) return byRow[row];
            var entity = Packet.Entity(row);
            var byId = entity.Local ? shownLocal : shown;
            if (byId.TryGetValue(entity.Key, out var view) && view != null && !Same(view, entity, row))
            {
                // A rollback gave the handle to another entity: the GameObject is the other one's
                byId.Remove(entity.Key);
                Release(view);
                view = null;
            }
            if (view == null)
            {
                if (makingRow == row) return null; // Its parents loop back to it
                var outer = makingRow;
                makingRow = row;
                view = Make(entity, row);
                makingRow = outer;
                if (view == null) return null;
                view.Runner = this;
                view.CollectLive();
                byId[entity.Key] = view;
            }
            view.Entity = entity;
            if (entity.Born != 0) view.Born = entity.Born;
            view.Row = row;
            view.Seen = true;
            byRow[row] = view;
            return view;
        }

        // Whether `view` shows the packet's entity `row`, the one it was made for: what it was spawned as, where both
        // are known, and its UnityEngine.Source are the same.
        bool Same(TideEntity view, TideEntityRow entity, int row)
        {
            if (view.Born != 0 && entity.Born != 0 && view.Born != entity.Born) return false;
            SourceOf(row, out var asset, out var node);
            return asset == view.SourceAsset && node == view.SourceNode;
        }

        // Lets go of an entity's GameObject: a scene's, or one in a prefab's instance, hidden till its entity's back;
        // one made from a prefab, to the spawner, the pool or destroyed.
        void Release(TideEntity view)
        {
            if (view == null) return; // Its instance went with its root's entity
            view.Row = -1;
            view.Runner = null;
            if (view.Authored)
            {
                view.gameObject.SetActive(false);
                return;
            }
            var from = view.MadeFrom;
            if (from != null && Spawner != null)
            {
                Spawner.Release(from, view.gameObject);
                return;
            }
            if (from != null && pool)
            {
                view.gameObject.SetActive(false);
                if (poolRoot == null)
                {
                    poolRoot = new GameObject("Tide pool").transform;
                    poolRoot.SetParent(transform, false);
                }
                view.transform.SetParent(poolRoot, false);
                if (!pooled.TryGetValue(from, out var free)) pooled[from] = free = new Stack<GameObject>();
                free.Push(view.gameObject);
                return;
            }
            Destroy(view.gameObject);
        }

        // A GameObject of `prefab` for an entity: the spawner's, one the pool kept, or a new one.
        GameObject MakeFrom(GameObject prefab, TideEntityRow entity)
        {
            GameObject made = null;
            if (Spawner != null) made = Spawner.Make(prefab);
            else if (pooled.TryGetValue(prefab, out var free))
            {
                while (made == null && free.Count > 0) made = free.Pop(); // One a scene's unloading took is null
                if (made != null)
                {
                    made.transform.SetParent(null, false);
                    UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(made, UnityEngine.SceneManagement.SceneManager.GetActiveScene());
                    made.SetActive(true);
                }
            }
            if (made == null) made = Instantiate(prefab);
            made.name = entity.Local ? $"{prefab.name} ({entity.LocalId})" : $"{prefab.name} ({entity.Id})";
            return made;
        }

        TideEntity Make(TideEntityRow entity, int row)
        {
            var view = MakeView(entity, row);
            if (view == null) return null;
            SourceOf(row, out view.SourceAsset, out view.SourceNode);
            view.Born = entity.Born;
            view.PlacedAt = -1;
            return view;
        }

        TideEntity MakeView(TideEntityRow entity, int row)
        {
            if (!SourceOf(row, out var asset, out var node))
            {
                var prefab = RuleFor(entity, row);
                if (prefab == null) return null;
                var made = Ensure<TideEntity>(MakeFrom(prefab, entity));
                made.Authored = false;
                made.MadeFrom = prefab;
                return made;
            }
            var a = Map.Of(asset);
            var path = a != null && (uint)node < (uint)a.nodes.Length ? a.nodes[node] : null;
            if (path == null) return null; // A build the map isn't of yet
            Transform found;
            if (a.scene)
            {
                // A scene's own GameObject, where the scene is open
                found = TideUnityMap.FindInScene(SceneOf(row, asset), path);
            }
            else if (node == 0)
            {
                // A prefab's root entity: an instance of it, with the GameObjects its other entities show through
                var prefab = PrefabOf(a.guid);
                if (prefab == null)
                {
                    Debug.LogWarning($"Tide: an entity of {a.path} came, which this build can't find: the scene links the prefabs the game spawns as it builds.", this);
                    return null;
                }
                var root = Ensure<TideEntity>(MakeFrom(prefab, entity));
                root.Authored = false;
                root.MadeFrom = prefab;
                return root;
            }
            else
            {
                // Inside an instance of its prefab: the one made for the entity of its prefab's root above it
                found = null;
                for (var at = entity; at.HasParent && at.Parent < (uint)Packet.EntityCount;)
                {
                    var up = (int)at.Parent;
                    at = Packet.Entity(up);
                    if (!SourceOf(up, out var upAsset, out var upNode) || upAsset != asset || upNode != 0) continue;
                    var instance = ViewOf(up);
                    found = instance != null ? TideUnityMap.Find(instance.transform, path) : null;
                    break;
                }
            }
            if (found == null) return null;
            var view = Ensure<TideEntity>(found.gameObject);
            view.Authored = true;
            if (!found.gameObject.activeSelf) found.gameObject.SetActive(true);
            return view;
        }

        GameObject RuleFor(TideEntityRow entity, int row)
        {
            var prefabName = entity.HasPrefab && entity.Prefab < Schema.prefabs.Length ? Schema.prefabs[entity.Prefab] : null;
            foreach (var rule in views)
            {
                if (rule.prefab == null || string.IsNullOrEmpty(rule.match)) continue;
                if (rule.match == prefabName) return rule.prefab;
                var type = Schema.TypeIndex(rule.match);
                if (type >= 0 && RowOf(type, row) >= 0) return rule.prefab; // Asked for, where a rule's new
            }
            return null;
        }

        // Tide's Transform, where the entity has one: its local placement under its parent's GameObject.
        // A GameObject of Unity's scene or prefab instance stays where it is in Unity's hierarchy: its placement is
        // Tide's under its parent entity's, through the GameObjects between them. Its parent is placed first.
        void Place(TideEntity view, int row)
        {
            if (view.PlacedAt == frames) return;
            view.PlacedAt = frames;
            var entity = view.Entity;
            var parent = entity.HasParent && entity.Parent < (uint)Packet.EntityCount ? byRow[entity.Parent] : null;
            if (parent != null) Place(parent, (int)entity.Parent);
            var under = parent != null ? parent.transform : null;
            if (!view.Authored && view.transform.parent != under) view.transform.SetParent(under, false);
            if (transformType < 0) return;
            var r = Row(transformType, row);
            if (r < 0) return;
            var value = Packet.Row((uint)transformType, r, out _);
            if (value == null) return;
            var p = (float*)(value + transformPosition);
            var q = (float*)(value + transformRotation);
            var s = (float*)(value + transformScale);
            // Tide is left-handed, y up, z forward, as Unity: the same numbers
            var at = new Vector3(p[0], p[1], p[2]);
            var turn = new Quaternion(q[0], q[1], q[2], q[3]);
            var size = new Vector3(s[0], s[1], s[2]);
            var moved = view.transform;
            if (moved.parent == under)
            {
                // Written only where it isn't there already: an entity that stays put leaves its Transform, and what
                // Unity keeps by it (static batches, physics, children), untouched
                moved.GetLocalPositionAndRotation(out var wasAt, out var wasTurned);
                if (wasAt.x != at.x || wasAt.y != at.y || wasAt.z != at.z || wasTurned.x != turn.x || wasTurned.y != turn.y
                    || wasTurned.z != turn.z || wasTurned.w != turn.w)
                {
                    moved.SetLocalPositionAndRotation(at, turn);
                }
                var wasSize = moved.localScale;
                if (wasSize.x != size.x || wasSize.y != size.y || wasSize.z != size.z) moved.localScale = size;
                return;
            }
            if (under != null)
            {
                at = under.TransformPoint(at);
                turn = under.rotation * turn;
                size = Vector3.Scale(size, under.lossyScale);
            }
            moved.SetPositionAndRotation(at, turn);
            var between = moved.parent != null ? moved.parent.lossyScale : Vector3.one;
            moved.localScale = new Vector3(Divide(size.x, between.x), Divide(size.y, between.y), Divide(size.z, between.z));
        }

        // The project's scenes the match has (their entities' roots, UnityEngine.Source's node 0 of a scene's asset): each
        // root has its own instance of its Unity scene, one open as this started that no other root has, else one loaded
        // beside the others as it comes, unloaded as it goes. A scene the match loads twice is two. Build Settings' first
        // is one, which the match loads as Main starts (tide unity's UnityEngine.Begin). This machine's local code loads
        // them too (local Scene.Load): a local root has an instance of its own the same way, its GameObjects showing its
        // local entities, and the match's roots are claimed first.
        //
        // The match's scenes are Tide's to load (owner, 2026-10-22). One loaded by hand while this runs, in the editor or
        // by the game's C#, is local: nothing of it goes to the match, and no entity shows through it. One of the match's
        // that something else unloads is loaded again, as the match still has it.
        readonly Dictionary<SceneRoot, int> sceneRoots = new Dictionary<SceneRoot, int>(); // This frame's roots, and their assets
        readonly Dictionary<SceneRoot, UnityEngine.SceneManagement.Scene> sceneOf = new Dictionary<SceneRoot, UnityEngine.SceneManagement.Scene>();
        readonly List<(SceneRoot root, string path)> sceneLoads = new List<(SceneRoot, string)>(); // Begun, for roots, in order
        readonly HashSet<UnityEngine.SceneManagement.Scene> sceneUnloads = new HashSet<UnityEngine.SceneManagement.Scene>(); // Scenes this unloads
        readonly HashSet<UnityEngine.SceneManagement.Scene> scenesStarted = new HashSet<UnityEngine.SceneManagement.Scene>(); // Open as this started
        readonly List<SceneRoot> scenesGone = new List<SceneRoot>();
        bool openSent;
        readonly List<string> scenesOpen = new List<string>(); // What the editor has open as this started, till that's sent

        // A scene's root entity, the match's or one of this machine's local entities: the two worlds' handles are
        // namespaces of their own
        readonly struct SceneRoot : IEquatable<SceneRoot>
        {
            readonly TideEntityId key;
            public readonly bool local;

            public SceneRoot(TideEntityRow entity)
            {
                key = entity.Key;
                local = entity.Local;
            }

            public bool Equals(SceneRoot other) => key == other.key && local == other.local;
            public override bool Equals(object other) => other is SceneRoot root && Equals(root);
            public override int GetHashCode() => key.GetHashCode() * 2 + (local ? 1 : 0);
            public static bool operator ==(SceneRoot a, SceneRoot b) => a.Equals(b);
            public static bool operator !=(SceneRoot a, SceneRoot b) => !a.Equals(b);
        }

        void FollowScenes(int count)
        {
            if (sourceType < 0) return;
            sceneRoots.Clear();
            for (var i = 0; i < count; i++)
            {
                if (!SourceOf(i, out var asset, out var node) || node != 0) continue;
                var a = Map.Of(asset);
                if (a != null && a.scene) sceneRoots[new SceneRoot(Packet.Entity(i))] = asset;
            }
            // What the match, or this machine's local code, had and has no more
            scenesGone.Clear();
            foreach (var pair in sceneOf)
            {
                if (!sceneRoots.ContainsKey(pair.Key)) scenesGone.Add(pair.Key);
            }
            foreach (var root in scenesGone)
            {
                Unload(sceneOf[root]);
                sceneOf.Remove(root);
            }
            // What it has that's not shown yet: the match's first, so a scene open as this started is the match's where
            // both have it
            for (var pass = 0; pass < 2; pass++)
            {
                foreach (var pair in sceneRoots)
                {
                    if (pair.Key.local != (pass == 1) || sceneOf.ContainsKey(pair.Key) || Loading(pair.Key)) continue;
                    var path = Map.Of(pair.Value).path;
                    var open = Unclaimed(path);
                    if (open.IsValid())
                    {
                        sceneOf[pair.Key] = open;
                        continue;
                    }
                    if (LoadScene(path) != null) sceneLoads.Add((pair.Key, path));
                }
            }
            OpenEditorScenes();
        }

        bool Loading(SceneRoot root)
        {
            foreach (var load in sceneLoads)
            {
                if (load.root == root) return true;
            }
            return false;
        }

        // A loaded instance of the scene at `path`, open as this started, that no root has, or none.
        UnityEngine.SceneManagement.Scene Unclaimed(string path)
        {
            foreach (var scene in scenesStarted)
            {
                if (!scene.IsValid() || !scene.isLoaded || scene.path != path || sceneUnloads.Contains(scene)) continue;
                var claimed = false;
                foreach (var had in sceneOf.Values) claimed |= had == scene;
                if (!claimed) return scene;
            }
            return default;
        }

        void Unload(UnityEngine.SceneManagement.Scene scene)
        {
            scenesStarted.Remove(scene);
            if (!scene.IsValid() || !scene.isLoaded || UnityEngine.SceneManagement.SceneManager.sceneCount <= 1) return;
            sceneUnloads.Add(scene);
            UnityEngine.SceneManagement.SceneManager.UnloadSceneAsync(scene);
        }

        // The instance of its scene that shows the scene's entity `row` of `asset`: its root's, the entity up its
        // parents that's its scene's node 0; else the first instance of it its world has. Never a scene loaded by hand.
        UnityEngine.SceneManagement.Scene SceneOf(int row, int asset)
        {
            for (var at = row; (uint)at < (uint)Packet.EntityCount;)
            {
                if (SourceOf(at, out var upAsset, out var upNode) && upAsset == asset && upNode == 0)
                {
                    return sceneOf.TryGetValue(new SceneRoot(Packet.Entity(at)), out var scene) ? scene : default;
                }
                var entity = Packet.Entity(at);
                if (!entity.HasParent) break;
                at = (int)entity.Parent;
            }
            var path = Map.Of(asset).path;
            var local = (uint)row < (uint)Packet.EntityCount && Packet.Entity(row).Local;
            foreach (var pair in sceneOf)
            {
                if (pair.Key.local == local && pair.Value.path == path) return pair.Value;
            }
            return default;
        }

        // A scene loaded: one of this runner's for a root, which it shows (or unloads, if its root's gone meanwhile).
        // Any other is local, and left alone.
        void SceneLoaded(UnityEngine.SceneManagement.Scene scene, UnityEngine.SceneManagement.LoadSceneMode mode)
        {
            for (var i = 0; i < sceneLoads.Count; i++)
            {
                if (sceneLoads[i].path != scene.path) continue;
                var root = sceneLoads[i].root;
                sceneLoads.RemoveAt(i);
                if (sceneRoots.ContainsKey(root) && !sceneOf.ContainsKey(root)) sceneOf[root] = scene;
                else Unload(scene);
                return;
            }
        }

        // A scene unloaded: one this runner unloaded, or one of the match's another unloaded, which is loaded again.
        void SceneUnloaded(UnityEngine.SceneManagement.Scene scene)
        {
            scenesStarted.Remove(scene);
            if (sceneUnloads.Remove(scene)) return;
            foreach (var pair in sceneOf)
            {
                if (pair.Value != scene) continue;
                sceneOf.Remove(pair.Key);
                break;
            }
        }

        int AssetOfScene(string path)
        {
            for (var k = 0; k < Map.assets.Length; k++)
            {
                if (Map.assets[k].scene && Map.assets[k].path == path) return k;
            }
            return -1;
        }

        static AsyncOperation LoadScene(string path)
        {
            if (string.IsNullOrEmpty(path)) return null; // The editor's untitled scene, which has no file to load again
            var additive = new UnityEngine.SceneManagement.LoadSceneParameters(UnityEngine.SceneManagement.LoadSceneMode.Additive);
#if UNITY_EDITOR
            // In Play mode, any scene of the project, in Build Settings or not
            return UnityEditor.SceneManagement.EditorSceneManager.LoadSceneAsyncInPlayMode(path, additive);
#else
            var loading = UnityEngine.SceneManagement.SceneManager.LoadSceneAsync(path, additive);
            if (loading == null) Debug.LogError($"Tide: the match loaded {path}, which isn't in this build: add it to Build Settings.");
            return loading;
#endif
        }

        // In the editor, the match has the scenes the editor has open as Play starts, of those holding Tide entities,
        // rather than Build Settings' first: UnityEngine.OpenScene, which the match takes from its first player alone, the
        // server's as it started. Sent once, as this machine runs the match.
        void OpenEditorScenes()
        {
            if (openSent || !CanSendScenes()) return;
            openSent = true;
            var first = true;
            foreach (var path in scenesOpen)
            {
                var asset = AssetOfScene(path);
                if (asset < 0) continue;
                SendScene("UnityEngine.OpenScene", asset, first); // The first: these, and no others
                first = false;
            }
            scenesOpen.Clear();
        }

        bool CanSendScenes() => Application.isEditor && embed != IntPtr.Zero && status.server != 0 && State == TideSessionState.Connected;

        // UnityEngine.OpenScene for the scene `asset` (none for -1, or where this machine can't).
        void SendScene(string command, int asset, bool only)
        {
            if (asset < 0 || !CanSendScenes()) return;
            var type = Schema.TypeIndex(command);
            var t = Schema.Type(type);
            var assetField = t?.Field("asset");
            var onlyField = t?.Field("only");
            if (assetField == null || onlyField == null) return;
            var value = new byte[Math.Max(1, (int)t.size)];
            BitConverter.GetBytes(asset).CopyTo(value, (int)assetField.offset);
            value[onlyField.offset] = (byte)(only ? 1 : 0);
            fixed (byte* bytes = value) library.Command(embed, (uint)type, 0, 0, bytes, (uint)value.Length);
        }

        static T Ensure<T>(GameObject on) where T : Component
        {
            return on.TryGetComponent<T>(out var had) ? had : on.AddComponent<T>();
        }

        static float Divide(float a, float b)
        {
            return b != 0f ? a / b : a;
        }

        // The row of the packet's entity `entity` in type `type`'s section this frame, or -1. Asking reads the type
        // from the match from then on.
        public int RowOf(int type, int entity)
        {
            Ask(type);
            return Row(type, entity);
        }

        int Row(int type, int entity)
        {
            if ((uint)entity >= (uint)Packet.EntityCount) return -1;
            var table = RowsOf(type);
            return table != null ? table[entity] : -1;
        }

        // Each of the packet's entities' row in type `type`'s section this frame, -1 for an entity without it: made
        // the first time a frame asks for the type, and null for a type the schema hasn't.
        int[] RowsOf(int type)
        {
            if (Schema == null || (uint)type >= (uint)Schema.types.Length) return null;
            var count = Packet.EntityCount;
            if (rows.Length < Schema.types.Length)
            {
                Array.Resize(ref rows, Schema.types.Length);
                Array.Resize(ref rowsAt, Schema.types.Length);
                Array.Resize(ref rowsLocal, Schema.types.Length);
                for (var i = 0; i < rowsLocal.Length; i++) rowsLocal[i] = Schema.types[i].kind == "local";
            }
            var table = rows[type];
            // Room to grow into, so entities coming one at a time don't make a table each
            if (table == null || table.Length < count) table = rows[type] = new int[Math.Max(Math.Max(count, 16), (table?.Length ?? 0) * 2)];
            if (rowsAt[type] != packetSerial)
            {
                rowsAt[type] = packetSerial;
                for (var i = 0; i < count; i++) table[i] = -1;
                var n = Packet.Rows((uint)type, out _, out var entities, out _, rowsLocal[type]);
                for (var k = 0; k < n; k++)
                {
                    var e = entities[k];
                    if (e < (uint)count) table[e] = k;
                }
            }
            return table;
        }

        // `T`'s component of the packet's entity `entity`: com.tide.game's data struct (Tide.Game.Ball), a struct the
        // game's C# declares, or a Value (TideTypeAttribute names its type).
        // `value` is what was read before (or zero), whose lists, maps, sets, grids and text are filled where they are,
        // and is left as it was without one. A data struct's local fields ([Local]) are read from its local part's row.
        internal bool Find<T>(int entity, ref T value)
        {
            var type = TideValue<T>.Index(Schema);
            if (type < 0 || !Ask(type)) return false;
            var row = Row(type, entity);
            if (row < 0) return false;
            var bytes = Packet.Row((uint)type, row, out _, TideValue<T>.Local);
            if (bytes == null) return false;
            value = TideValue<T>.Read(Schema, bytes, Schema.types[type].size, Packet, this, value);
            var local = TideValue<T>.LocalIndex(Schema);
            if (local < 0) return true;
            // Its local fields from its local part's row; none where it has none
            var localRow = Row(local, entity);
            value = TideValue<T>.ReadLocal(localRow >= 0 ? Packet.Row((uint)local, localRow, out _, true) : null, Schema.types[local].size, Packet, this, value);
            return true;
        }

        // Whether the packet's entity `entity` has `T`'s component, its value unread
        internal bool Has<T>(int entity)
        {
            var type = TideValue<T>.Index(Schema);
            return type >= 0 && Ask(type) && Row(type, entity) >= 0;
        }

        // ---------------------------------------------------------------------------------------------------------------
        // Scripts writing local state (tide_embed_local_value): a data struct's local fields, or a local singleton whole,
        // as local code writes them. The match changes through commands alone, so a value one of whose match fields
        // isn't what the match has is refused whole, and said in the Console. Tide's views see what's written in the
        // next frame (this frame's ran before scripts' Update, the runner's being first), and what reads it here from
        // then on has it (the packet is written again for the next read).

        TideLocalWriter localWriter;
        bool written; // A write since the packet in hand: the next read writes it again
        readonly Dictionary<Type, object> now = new Dictionary<Type, object>(); // Of TideKept<T>: the match's values a write is told apart from

        // What refused Sets said this Play session, each once (the owner's, 2026-12-01): by type and field for a match
        // field given another value, by type and reason for the rest. A script repeating one every frame says it once;
        // every refused call still returns false. Started over as a game starts (OnEnable) and as Play does.
        static readonly HashSet<(Type, string)> refused = new HashSet<(Type, string)>();

        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
        static void RefusedStartOver() => refused.Clear();

        // Whether a refusal of `type` for `reason` is this Play session's first, which the Console is told
        internal static bool FirstRefusal(Type type, string reason) => refused.Add((type, reason));

        // The reasons a Set is refused, which key what's said once
        internal const string NoGame = "no game", NoType = "no type", NoLocalSingleton = "no local singleton", NoSingleton = "no singleton",
                              NothingLocalToWrite = "nothing local", NotWritable = "not writable", NoMatch = "no match",
                              LocalComponent = "local component", NoComponent = "no component", NotThisFrame = "not this frame",
                              GameRefused = "game refused", NoEntity = "no entity";

        // The singleton `T` written: a local singleton of the game's whole (in a match or not), or a match singleton's
        // local fields ([Local]). False, saying why in the Console the first time, where nothing was written: no game
        // running, a type that's no singleton of the running build's, one with nothing local, no match for a match
        // singleton's, or a match field given another value than the match has.
        public bool Set<T>(T value)
        {
            if (!Writing<T>(out var type, this)) return false;
            var laid = Schema.types[type];
            if (TideValue<T>.WhollyLocal)
            {
                if (laid.kind != "struct" || Array.IndexOf(Schema.singletons, type) >= 0)
                {
                    if (FirstRefusal(typeof(T), NoLocalSingleton))
                    {
                        Debug.LogError($"Tide: {TideValue<T>.TideName} isn't a local singleton of the running build's, so Set<{typeof(T).Name}> wrote nothing", this);
                    }
                    return false;
                }
                if (!Writable<T>(true)) return false;
                // What the local state has now, in a match or not, so what C# has no type for stays as it is
                Ask(type);
                var current = Packet.Singleton((uint)type, out var stride);
                return WriteLocal(type, type, default, value, current != null && stride == laid.size ? current : null, true);
            }
            if (laid.kind != "singleton")
            {
                if (FirstRefusal(typeof(T), NoSingleton))
                {
                    Debug.LogError($"Tide: {TideValue<T>.TideName} isn't a singleton of the running build's (it's a {laid.kind}): an entity's component is set through its TideEntity, entity.Set<{typeof(T).Name}>(...)", this);
                }
                return false;
            }
            var local = TideValue<T>.LocalIndex(Schema);
            if (local < 0) return NothingLocal<T>(this);
            if (!Writable<T>(false)) return false;
            uint valuesStride = 0;
            var values = Ask(type) && Packet.InMatch ? Packet.Singleton((uint)type, out valuesStride) : null;
            if (values == null)
            {
                if (FirstRefusal(typeof(T), NoMatch))
                {
                    Debug.LogWarning($"Tide: Set<{typeof(T).Name}> was called with no match running, so it wrote nothing: {TideValue<T>.TideName} is the match's, with local fields beside it", this);
                }
                return false;
            }
            // Read into a value of its own, so what `value` holds (a list it read before, say) stays as it is
            var kept = Now<T>();
            kept.Value = ReadSingletonValue(type, values, valuesStride, kept.Value);
            if (MatchChanged(value, kept.Value, this)) return false;
            var bytes = Packet.Singleton((uint)local, out var localStride, true);
            return WriteLocal(type, local, default, value, bytes != null && localStride == Schema.types[local].size ? bytes : null, false);
        }

        TideKept<T> Now<T>()
        {
            if (!now.TryGetValue(typeof(T), out var held)) now[typeof(T)] = held = new TideKept<T>();
            return (TideKept<T>)held;
        }

        bool Writable<T>(bool whole)
        {
            if (TideValue<T>.Writes(whole)) return true;
            if (FirstRefusal(typeof(T), NotWritable))
            {
                Debug.LogError($"Tide: {typeof(T).Name} can't be written from a script: Set takes a data struct of com.tide.game's (Tide.Game.X), or a struct of the game's own C# that the build's schema has", this);
            }
            return false;
        }

        // ...and an entity's component `T` (TideEntity.Set): its local fields, the entity's; a local entity's whole
        internal bool SetComponent<T>(TideEntity view, int entity, TideEntityId id, in T value)
        {
            if (!Writing<T>(out var type, view)) return false;
            var laid = Schema.types[type];
            if (TideValue<T>.WhollyLocal || laid.kind != "component")
            {
                if (FirstRefusal(typeof(T), TideValue<T>.WhollyLocal ? LocalComponent : NoComponent))
                {
                    Debug.LogError(TideValue<T>.WhollyLocal
                        ? $"Tide: {TideValue<T>.TideName} is local state as a whole ([Local] on it), not a component an entity has, so Set<{typeof(T).Name}> on an entity wrote nothing: a local singleton is written by runner.Set, and a local entity's component is the component's own struct"
                        : $"Tide: {TideValue<T>.TideName} isn't a component of the running build's (it's a {laid.kind}), so Set<{typeof(T).Name}> wrote nothing", view);
                }
                return false;
            }
            if (view.Local)
            {
                // This machine's alone, all of it local: written whole, from what the local entity has now, as local code
                // sets one
                if (!Writable<T>(true)) return false;
                if (!Ask(type) || Row(type, entity) < 0)
                {
                    if (FirstRefusal(typeof(T), NotThisFrame))
                    {
                        Debug.LogError($"Tide: {view.name}'s local entity has no {TideValue<T>.TideName} this frame, so Set<{typeof(T).Name}> wrote nothing", view);
                    }
                    return false;
                }
                var row = Row(type, entity);
                var current = row >= 0 ? Packet.Row((uint)type, row, out _) : null;
                return WriteLocal(type, type, id, value, current, true);
            }
            var local = TideValue<T>.LocalIndex(Schema);
            if (local < 0) return NothingLocal<T>(view);
            if (!Writable<T>(false)) return false;
            if (!Ask(type) || Row(type, entity) < 0)
            {
                if (FirstRefusal(typeof(T), NotThisFrame))
                {
                    Debug.LogError($"Tide: {view.name}'s entity has no {TideValue<T>.TideName} this frame, so Set<{typeof(T).Name}> wrote nothing", view);
                }
                return false;
            }
            // Read into a value of its own, so what `value` holds (a list it read before, say) stays as it is
            var kept = Now<T>();
            Find(entity, ref kept.Value);
            if (MatchChanged(value, kept.Value, view)) return false;
            var localRow = Row(local, entity);
            var bytes = localRow >= 0 ? Packet.Row((uint)local, localRow, out _, true) : null;
            return WriteLocal(type, local, id, value, bytes, false);
        }

        // Whether `T` can be written now, with its schema type
        bool Writing<T>(out int type, UnityEngine.Object context)
        {
            type = -1;
            if (embed == IntPtr.Zero || Schema == null)
            {
                if (FirstRefusal(typeof(T), NoGame)) Debug.LogWarning($"Tide: Set<{typeof(T).Name}> was called with no game running, so it wrote nothing", context);
                return false;
            }
            type = TideValue<T>.Index(Schema);
            if (type < 0)
            {
                if (FirstRefusal(typeof(T), NoType)) Debug.LogError($"Tide: {typeof(T).Name} is no type of the running build's, so Set wrote nothing", context);
                return false;
            }
            return true;
        }

        static bool NothingLocal<T>(UnityEngine.Object context)
        {
            if (FirstRefusal(typeof(T), NothingLocalToWrite))
            {
                Debug.LogError($"Tide: {TideValue<T>.TideName} has no local fields, so Set<{typeof(T).Name}> has nothing to write: its fields are the match's, which change through a command (a [Command] method of the game's C#, which a script calls)", context);
            }
            return false;
        }

        // Whether one of `value`'s match fields isn't what the match has (`had`, read this frame), which refuses the
        // whole write (the owner's, 2026-12-01): said once a field
        static bool MatchChanged<T>(in T value, in T had, UnityEngine.Object context)
        {
            var changed = TideValue<T>.Changed(value, had);
            if (changed == null) return false;
            if (FirstRefusal(typeof(T), changed))
            {
                var name = TideValue<T>.TideName;
                Debug.LogError($"Tide: {name}.{changed} is the match's, which a script changes through a command, so Set<{typeof(T).Name}> wrote none of the value, its local fields included. Write a [Command] method that changes {changed}, call that, and Set a value whose match fields are as Get reads them.", context);
            }
            return true;
        }

        // `value` written into the local fields `local` (the schema's type), whose bytes now are `current` (null for
        // none), of the entity `id` (none for a singleton): all of it where `whole`, else its local fields
        bool WriteLocal<T>(int type, int local, TideEntityId id, in T value, byte* current, bool whole)
        {
            localWriter ??= new TideLocalWriter(this);
            var laid = Schema.types[local];
            var into = localWriter.Begin(current, (int)laid.size, Schema, laid);
            TideValue<T>.Write(value, into, laid.size, localWriter, whole);
            var bytes = localWriter.Bytes(out var size);
            var ok = library.LocalValue(embed, (uint)local, id.birth, id.lineage, bytes, size) != 0;
            if (!ok && FirstRefusal(typeof(T), GameRefused))
            {
                Debug.LogError($"Tide: the game took none of the {TideValue<T>.TideName} a script set: a text that isn't UTF-8, or a value of another build's", this);
            }
            for (var i = 0; ok && i < localWriter.TextureCount; i++) Give(local, localWriter.TextureOffsets[i], id, localWriter.Textures[i]);
            for (var i = 0; ok && i < localWriter.ObjectCount; i++) GiveObject(local, localWriter.ObjectOffsets[i], id, localWriter.Objects[i]);
            written |= ok;
            return ok;
        }

        // ---------------------------------------------------------------------------------------------------------------
        // Local singletons' components (TideSingletonComponent, Tide.Authoring.<Singleton>): set in a scene with no code,
        // written into the singleton as they come, read back in Play.

        readonly List<TideSingletonComponent> sameSingleton = new List<TideSingletonComponent>();

        // Those come since the last frame (the game's start, a scene loading, one enabled) are written, one a singleton:
        // the one in the active scene, else the first come, a warning naming the rest (the owner's, 2026-12-01). One
        // edited in the Inspector is written again. Before the frame, so its views see them; the first frame's, from the
        // singleton's declared defaults where no packet has it yet.
        void ApplySingletonComponents()
        {
            if (!TideSingletonComponent.Pending || embed == IntPtr.Zero || !live) return;
            TideSingletonComponent.Pending = false;
            var present = TideSingletonComponent.Present;
            for (var i = 0; i < present.Count; i++)
            {
                var c = present[i];
                if (c == null) continue;
                if (c.Applied && c.Edited)
                {
                    c.Edited = false;
                    WriteSingletonComponent(c);
                    continue;
                }
                if (c.Applied) continue;
                // Those of its singleton: which is written, of those present
                sameSingleton.Clear();
                foreach (var other in present)
                {
                    if (other != null && other.GetType() == c.GetType()) sameSingleton.Add(other);
                }
                TideSingletonComponent chosen = null;
                var active = UnityEngine.SceneManagement.SceneManager.GetActiveScene();
                foreach (var other in sameSingleton)
                {
                    if (other.gameObject.scene == active && (chosen == null || other.Order < chosen.Order)) chosen = other;
                }
                var inActive = chosen != null;
                if (!inActive)
                {
                    foreach (var other in sameSingleton)
                    {
                        if (chosen == null || other.Order < chosen.Order) chosen = other;
                    }
                }
                var write = chosen != null && !chosen.Applied;
                if (write && !WriteSingletonComponent(chosen) && frames == 0)
                {
                    TideSingletonComponent.Pending = true; // The game hadn't its local state yet: the next frame
                    continue;
                }
                foreach (var other in sameSingleton)
                {
                    other.Applied = true;
                    other.Chosen = other == chosen;
                }
                if (sameSingleton.Count > 1) WarnSameSingleton(chosen, inActive);
            }
        }

        void WarnSameSingleton(TideSingletonComponent chosen, bool inActive)
        {
            var left = new StringBuilder();
            foreach (var other in sameSingleton)
            {
                if (other == chosen) continue;
                if (left.Length > 0) left.Append(", ");
                left.Append($"{other.name} in {SceneName(other)}");
            }
            Debug.LogWarning($"Tide: {sameSingleton.Count} components set the local singleton {chosen.TideName}, and one is written: {chosen.name} in " +
                             $"{SceneName(chosen)}, {(inActive ? "the active scene's" : "the first loaded, as the active scene has none")}. Left out: {left}. " +
                             "Keep one, or put the one meant in the active scene.", chosen);
        }

        static string SceneName(Component c) => string.IsNullOrEmpty(c.gameObject.scene.name) ? "no scene" : c.gameObject.scene.name;

        // A local singleton's component's values written into the singleton, whole, as Set writes one: false, saying why the
        // first time, where nothing was
        bool WriteSingletonComponent(TideSingletonComponent c)
        {
            var type = SingletonComponentType(c);
            var laid = Schema.Type(type);
            if (laid == null)
            {
                if (FirstRefusal(c.GetType(), NoLocalSingleton))
                {
                    Debug.LogError($"Tide: {c.TideName} isn't a local singleton of the running build's laid out as {c.GetType().Name} has it, so {c.name}'s wrote nothing: tide writes com.tide.game again as it builds the game", c);
                }
                return false;
            }
            Ask(type);
            var current = Packet.Singleton((uint)type, out var stride);
            // The first frame's: the singleton as the game starts it, its declared defaults
            var defaults = current == null || stride != laid.size ? laid.DefaultBytes() : null;
            if (stride != laid.size) current = null;
            localWriter ??= new TideLocalWriter(this);
            fixed (byte* start = defaults)
            {
                var into = localWriter.Begin(current != null ? current : start, (int)laid.size, Schema, laid);
                c.WriteValue(into, localWriter);
            }
            var bytes = localWriter.Bytes(out var size);
            var ok = library.LocalValue(embed, (uint)type, 0, 0, bytes, size) != 0;
            if (!ok)
            {
                if (frames > 0 && FirstRefusal(c.GetType(), GameRefused))
                {
                    Debug.LogError($"Tide: the game took none of {c.name}'s {c.TideName}: a text that isn't UTF-8, or a value of another build's", c);
                }
                return false;
            }
            assets.Type = type;
            assets.Entity = default;
            assets.All = true;
            c.AssetsRun = assetsRun;
            c.WriteAssets(assets);
            written = true;
            return true;
        }

        // ...now, for its Write: what a script's change of its fields asks
        internal bool WriteSingletonComponentNow(TideSingletonComponent c)
        {
            if (embed == IntPtr.Zero || Schema == null) return false;
            Bind();
            return live && WriteSingletonComponent(c);
        }

        // The schema's type of a local singleton's component, or -1 for none of the running build's laid out as it is
        int SingletonComponentType(TideSingletonComponent c)
        {
            if (c.TypeOf == Schema) return c.Type;
            c.TypeOf = Schema;
            var type = Schema.TypeIndex(c.TideName);
            var laid = Schema.Type(type);
            c.Type = laid != null && laid.kind == "struct" && Array.IndexOf(Schema.singletons, type) < 0 && laid.size == c.ValueSize ? type : -1;
            return c.Type;
        }

        // Each one present, its values this frame (Applied: the one written, or those left out, after its coming); the
        // one written hands Tide what changed of its Unity textures and objects, as an entity's components do
        void LiveSingletonComponents(bool read)
        {
            if (!read || !live) return;
            foreach (var c in TideSingletonComponent.Present)
            {
                if (c == null || !c.Applied) continue;
                var type = SingletonComponentType(c);
                if (type < 0) continue;
                var values = Packet.Singleton((uint)type, out var stride);
                if (values == null || stride != c.ValueSize) continue;
                c.ReadLive(values, Packet, this);
                if (!c.Chosen) continue;
                assets.Type = type;
                assets.Entity = default;
                assets.All = c.AssetsRun != assetsRun;
                c.AssetsRun = assetsRun;
                c.WriteAssets(assets);
            }
        }

        // A singleton's value this frame, or false outside a match.
        public bool TryGetSingleton<T>(out T value) where T : unmanaged
        {
            value = default;
            var type = TypeOf<T>.Index(Schema);
            if (type < 0 || !Ask(type)) return false;
            var bytes = Packet.Singleton((uint)type, out var stride, TypeOf<T>.Local);
            return TypeOf<T>.Read(bytes, stride, out value);
        }

        // ---------------------------------------------------------------------------------------------------------------
        // Time travel (tide/embed.h): a match this machine runs, recorded from its start, the worlds of its latest
        // ticks kept. Paused, it runs no tick, and the frames show the tick paused at or one shown again: its
        // entities, components and singletons in the packet, the GameObjects showing them and Tide's drawing. With
        // players of other machines in it, it never stops for them: it goes on behind the tick shown, and Resume shows
        // its latest again. Tick n is the world after n ticks.

        TideTravel travel;

        // Where time travel is, as of the last frame
        public TideTravel Travel => travel;

        public bool TimeTravelOn => timeTravel == TideTimeTravel.EditorAndPlayers || (timeTravel == TideTimeTravel.Editor && Application.isEditor);

        // Keeps what timeTravel and keepSeconds say from now on
        public void KeepTicks()
        {
            if (embed != IntPtr.Zero) library.TravelKeep(embed, TimeTravelOn ? Mathf.Max(0.1f, keepSeconds) : 0f);
        }

        // The match pauses at its latest tick: false when it can't (Travel.Why says why). Showing a recording, it
        // stops playing.
        public bool Pause() => TravelCall(() => library.Pause(embed, 1) != 0);

        // The match goes on from its latest tick (whatever's shown), or a recording plays from the tick shown.
        public bool Resume() => TravelCall(() => library.Pause(embed, 0) != 0);

        // Paused: one tick on, at the next frame at the latest tick; a recording's next tick.
        public bool Step() => TravelCall(() => library.Step(embed) != 0);

        // Paused or replaying: shows the world after `tick` ticks, from Travel.first to Travel.last.
        public bool ShowTick(uint tick) => TravelCall(() => library.Show(embed, tick) != 0);

        // Paused: the match goes back to the tick shown and on from there, the ticks after it gone, for the players of
        // other machines too. Which commands are in it stays as it was, so none comes twice.
        public bool ContinueFromHere() => TravelCall(() => library.Continue(embed) != 0);

        // The match's recording from its start, as bytes another machine's editor replays (Replay); null with none.
        public byte[] Recording()
        {
            if (embed == IntPtr.Zero) return null;
            uint size = 0;
            var bytes = library.Recording(embed, &size);
            if (bytes == null || size == 0) return null;
            var copy = new byte[size];
            Marshal.Copy((IntPtr)bytes, copy, 0, (int)size);
            return copy;
        }

        // ...written to a file (a .tiderec by Tide's editor window): false with nothing recorded, or the file unwritten.
        public bool SaveRecording(string path)
        {
            var bytes = Recording();
            if (bytes == null) return false;
            try
            {
                System.IO.File.WriteAllBytes(path, bytes);
                return true;
            }
            catch (Exception e)
            {
                Debug.LogError($"Tide: can't write the recording to {path}: {e.Message}", this);
                return false;
            }
        }

        // Shows a recording, from its first tick, paused: this build makes each tick again as it's shown, and checks its
        // world against the recording's (Travel.differs). The match, if any, pauses meanwhile. False, saying why in
        // Travel.Refused, for bytes that aren't a recording, one of another data layout, or a match that can't pause.
        public bool Replay(byte[] recording)
        {
            if (embed == IntPtr.Zero || recording == null || recording.Length == 0) return false;
            bool done;
            fixed (byte* p = recording) done = library.Replay(embed, p, (uint)recording.Length) != 0;
            fixed (TideTravel* t = &travel) library.Travel(embed, t);
            return done;
        }

        public bool ReplayFile(string path)
        {
            byte[] bytes;
            try
            {
                bytes = System.IO.File.ReadAllBytes(path);
            }
            catch (Exception e)
            {
                Debug.LogError($"Tide: can't read the recording {path}: {e.Message}", this);
                return false;
            }
            return Replay(bytes);
        }

        // Back to the match from a recording, paused where it was.
        public void EndReplay() => TravelCall(() =>
        {
            library.ReplayEnd(embed);
            return true;
        });

        // A time travel call, and its state read again at once
        bool TravelCall(Func<bool> call)
        {
            if (embed == IntPtr.Zero) return false;
            var done = call();
            fixed (TideTravel* p = &travel) library.Travel(embed, p);
            return done;
        }

        // Session calls, as local code's: false when one can't be asked now.
        public bool Request(TideRequest kind, string text = null, uint port = 0)
        {
            if (embed == IntPtr.Zero) return false;
            if (text == null) return library.Request(embed, (uint)kind, null, port) != 0;
            var bytes = Encoding.UTF8.GetBytes(text + "\0");
            fixed (byte* p = bytes) return library.Request(embed, (uint)kind, p, port) != 0;
        }

        // A command, as local code's Send (Tide.Game's class of it): to the entity `target` shows, as local code's
        // entity.Send, or with none to the match. False for one that isn't the running build's, outside a match, text
        // that can't be sent, or one too big for a command.
        public bool Send(TideCommand command, GameObject target = null)
        {
            if (command == null || embed == IntPtr.Zero || Schema == null) return false;
            var type = Schema.TypeIndex(command.TideName);
            if (type < 0 || Schema.types[type].kind != "command") return false;
            writer ??= new TideCommandWriter(this);
            writer.Reset();
            command.Pack(writer);
            var bytes = writer.Bytes(out var size);
            if (size < Schema.types[type].size) return false;
            if (ShowsLocal(target, command.GetType())) return false;
            var to = EntityOf(target);
            fixed (byte* p = bytes) return library.Command(embed, (uint)type, to.birth, to.lineage, p, (uint)size) != 0;
        }

        internal const string LocalTarget = "local target";

        // Whether `target` shows one of this machine's local entities, which no command goes to (a command is the
        // match's): said once a type this Play
        bool ShowsLocal(GameObject target, Type command)
        {
            if (target == null || !target.TryGetComponent<TideEntity>(out var view) || view.Runner != this || !view.Showing || !view.Local) return false;
            if (FirstRefusal(command, LocalTarget))
            {
                Debug.LogError($"Tide: {target.name} shows a local entity, which is this machine's and not the match's, so the command {command.Name} wasn't sent: send it to a match entity's GameObject, or to none (the match), and write a local entity's components with its TideEntity's Set", target);
            }
            return true;
        }

        TideCommandWriter writer; // Written again by each command sent

        // ...to a component's GameObject's entity
        public bool Send(TideCommand command, Component target)
        {
            return Send(command, target != null ? target.gameObject : null);
        }

        // A command by its Tide name (Balls.Toss) or its own (Toss, where one command has it), with its payload's values
        // in its order: what a call of the game's C# (TideCommands.Toss(...), through Tide.Commands.Submit) and any
        // script send, to the entity `target` or with none to the match. Numbers, bools, enums, text, entities
        // (Tide.Entity) and structs laid out as Tide has them (vectors, colors, PlayerID) are packed as the schema lays
        // them out; lists aren't yet. False, saying why, for what can't be sent.
        public bool SendCommand(string command, TideEntityId target, object[] values)
        {
            if (embed == IntPtr.Zero || Schema == null) return false;
            var type = CommandType(command);
            if (type < 0)
            {
                Debug.LogError($"Tide: `{command}` is no command of the running build's", this);
                return false;
            }
            var laid = Schema.types[type];
            values ??= Array.Empty<object>();
            if (values.Length != laid.fields.Length)
            {
                Debug.LogError($"Tide: `{command}` takes {laid.fields.Length} values, and {values.Length} were given", this);
                return false;
            }
            writer ??= new TideCommandWriter(this);
            writer.Reset();
            var bytes = laid.DefaultBytes() ?? new byte[laid.size];
            for (var i = 0; i < values.Length; i++)
            {
                var why = TideCommandValues.Pack(bytes, laid.fields[i], values[i], writer);
                if (why == null) continue;
                Debug.LogError($"Tide: `{command}`'s {laid.fields[i].name} {why}", this);
                return false;
            }
            writer.Raw(bytes);
            var packed = writer.Bytes(out var size);
            fixed (byte* p = packed) return library.Command(embed, (uint)type, target.birth, target.lineage, p, (uint)size) != 0;
        }

        // ...to one of this machine's local entities, which no command goes to (a command is the match's): refused, said once
        // a command this Play, and false. A match entity's handle is a TideEntityId, which this never is.
        public bool SendCommand(string command, TideLocalEntityId target, object[] values)
        {
            if (FirstRefusal(typeof(TideLocalEntityId), LocalTarget + " " + command))
            {
                Debug.LogError($"Tide: `{command}` was sent to a local entity ({target}), which is this machine's and not the match's, so it wasn't sent: send it to a match entity, or to none (the match), and write a local entity's components with its TideEntity's Set", this);
            }
            return false;
        }

        // A command's value type, by its whole name or, where one command alone has it, its last part
        int CommandType(string name)
        {
            if (string.IsNullOrEmpty(name)) return -1;
            var found = -1;
            foreach (var c in Schema.commands)
            {
                if (c.name == name) return c.type;
                if (c.name.EndsWith("." + name, StringComparison.Ordinal)) found = found < 0 ? c.type : -2;
            }
            return found >= 0 && Schema.Type(found)?.kind == "command" ? found : -1;
        }

        // A command's value as the schema lays it out: `T` is its Value (TideTypeAttribute names it). False for a type
        // that's no command of the game's, or one holding text or lists.
        public bool Send<T>(T value) where T : unmanaged
        {
            return Send(value, 0, 0);
        }

        // ...sent to an entity, as local code's entity.Send: its handlers run for that entity.
        public bool Send<T>(T value, TideEntityRow target) where T : unmanaged
        {
            if (target.Local)
            {
                if (FirstRefusal(typeof(T), LocalTarget))
                {
                    Debug.LogError($"Tide: a command ({typeof(T).Name}) goes to the match or to a match entity, and this is a local entity, this machine's: nothing was sent", this);
                }
                return false;
            }
            return Send(value, target.Birth, target.Lineage);
        }

        bool Send<T>(T value, ulong birth, ulong lineage) where T : unmanaged
        {
            if (embed == IntPtr.Zero || Schema == null) return false;
            var type = TypeOf<T>.Index(Schema);
            if (type < 0) return false;
            return library.Command(embed, (uint)type, birth, lineage, &value, (uint)sizeof(T)) != 0;
        }

        // What `T` is to the schema: a Value of tide's C# (TideTypeAttribute names its type, laid out as the game's C
        // is), or a struct of the game's own C# (one it declares, by its name, or its namespace's and name, as the
        // lowering names it), read field by field where C# lays it out otherwise (TideLayout)
        static class TypeOf<T> where T : unmanaged
        {
            static TideSchema seen;
            static int index = -1;
            static int[] copies; // TideLayout's, for a struct of the game's own; null: read whole
            public static readonly bool Local;
            static readonly string Name, Qualified;
            static readonly bool Own;

            static TypeOf()
            {
                var attribute = (TideTypeAttribute)Attribute.GetCustomAttribute(typeof(T), typeof(TideTypeAttribute));
                Name = attribute?.Name ?? typeof(T).Name;
                Local = attribute?.Local ?? false;
                Own = attribute == null;
                Qualified = typeof(T).Namespace != null ? typeof(T).Namespace + "." + typeof(T).Name : typeof(T).Name;
            }

            public static int Index(TideSchema schema)
            {
                if (schema == null) return -1;
                if (schema != seen)
                {
                    seen = schema;
                    var i = schema.TypeIndex(Name);
                    if (i < 0 && Own) i = schema.TypeIndex(Qualified);
                    index = Local && i >= 0 ? schema.types[i].local : i;
                    copies = Own && index >= 0 ? TideLayout.Plan(typeof(T), schema, index) : null;
                }
                return index;
            }

            // The schema's value of the type, `stride` bytes, as `T`: false for none, or a Value of another size
            public static bool Read(byte* bytes, uint stride, out T value)
            {
                value = default;
                if (bytes == null) return false;
                if (copies == null)
                {
                    if (stride != (uint)sizeof(T)) return false;
                    value = *(T*)bytes;
                    return true;
                }
                T read = default;
                TideLayout.Copy(copies, bytes, stride, (byte*)&read);
                value = read;
                return true;
            }
        }
    }
}
