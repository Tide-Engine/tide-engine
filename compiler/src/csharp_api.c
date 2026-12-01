#include "csharp_api.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "builtins.h"
#include "csharp_data.h"
#include "lexer.h"
#include "types.h"

// ---------------------------------------------------------------------------
// What's written: types, each with its members, in the order they're first named

typedef struct cs_type {
    const char *name;  // As C# names it: "Math", "Grid2<T>", "StringExtensions"
    const char *head;  // "public static class Math"; a delegate's whole declaration, which ends in ';'
    const char *attrs; // "[Local]", or NULL
    const char *doc;
    bool statics;      // A static class: every member is static
    sb body;
    VEC(const char *) keys; // Each method's signature as C# tells overloads apart, so a second one is left out
    bool documented;        // The last member has a doc
} cs_type;

#define CS_TYPES 256
static cs_type cs_types[CS_TYPES];
static int cs_type_count;
static sb not_declared; // Comment lines: what of Tide's isn't declared, and why

static cs_type *find_type(const char *name)
{
    for (int i = 0; i < cs_type_count; i++) {
        if (strcmp(cs_types[i].name, name) == 0) return &cs_types[i];
    }
    return NULL;
}

static cs_type *declare(const char *name, const char *head, const char *doc)
{
    cs_type *t = find_type(name);
    if (t) return t;
    if (cs_type_count == CS_TYPES) {
        fprintf(stderr, "tidec: too many C# types (raise CS_TYPES in csharp_api.c)\n");
        exit(1);
    }
    t = &cs_types[cs_type_count++];
    t->name = name;
    t->head = head;
    t->doc = doc;
    t->statics = strstr(head, " static class ") != NULL;
    return t;
}

static const char *joined(const char *a, const char *b)
{
    sb out = {0};
    sb_printf(&out, "%s%s", a, b);
    return out.data;
}

static void note(const char *fmt, ...)
{
    char line[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    sb said = {0};
    sb_printf(&said, "    // %s\n", line);
    if (not_declared.data && strstr(not_declared.data, said.data)) return; // Once, for all its versions
    sb_put(&not_declared, said.data);
}

static bool starts_with(const str s, const char *prefix)
{
    const size_t n = strlen(prefix);
    return (size_t)s.len >= n && memcmp(s.ptr, prefix, n) == 0;
}

// ---------------------------------------------------------------------------
// Docs: `code` becomes <c>code</c>, wrapped at 120 columns

static void put_doc(sb *out, const char *indent, const char *doc)
{
    if (!doc || !*doc) return;
    size_t ticks = 0;
    for (const char *p = doc; *p; p++) ticks += *p == '`';
    sb text = {0};
    bool code = false;
    for (const char *p = doc; *p; p++) {
        if (*p == '`' && ticks % 2 == 0) {
            sb_put(&text, code ? "</c>" : "<c>");
            code = !code;
        } else if (*p == '&') sb_put(&text, "&amp;");
        else if (*p == '<') sb_put(&text, "&lt;");
        else if (*p == '>') sb_put(&text, "&gt;");
        else if (*p == '\n') sb_put(&text, " ");
        else sb_putn(&text, p, 1);
    }
    const size_t width = 120 - strlen(indent) - 4;
    sb_printf(out, "%s/// <summary>\n", indent);
    const char *p = text.data;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        size_t n = strlen(p);
        if (n > width) {
            size_t cut = width;
            while (cut > 0 && p[cut] != ' ') cut--;
            if (cut == 0) { // One word longer than a line
                cut = width;
                while (p[cut] && p[cut] != ' ') cut++;
            }
            n = cut;
        }
        sb_printf(out, "%s/// %.*s\n", indent, (int)n, p);
        p += n;
    }
    sb_printf(out, "%s/// </summary>\n", indent);
}

// ---------------------------------------------------------------------------
// Types: Tide's as C# names them (notes/csharp-front-end.md, Types and Unity's own)

// Tide's types that are Unity.Mathematics' too, by the same names
static const char *const math_types[] = {
    "float2", "float3", "float4", "int2", "int3", "int4", "bool2", "bool3", "bool4", "double2", "double3", "double4",
    "quaternion", "float2x2", "float3x3", "float4x4", "double2x2", "double3x3", "double4x4",
};

static bool is_math_type(const char *t, const size_t n)
{
    for (size_t i = 0; i < sizeof math_types / sizeof math_types[0]; i++) {
        if (strlen(math_types[i]) == n && memcmp(math_types[i], t, n) == 0) return true;
    }
    return false;
}

static bool is_word(const char *t, const size_t n, const char *word)
{
    return strlen(word) == n && memcmp(t, word, n) == 0;
}

static void put_cs_type(sb *out, const char *t, size_t n)
{
    while (n && t[0] == ' ') {
        t++;
        n--;
    }
    while (n && t[n - 1] == ' ') n--;
    if (n && t[n - 1] == '?') { // T?: C#'s own
        put_cs_type(out, t, n - 1);
        sb_put(out, "?");
        return;
    }
    if (n && t[n - 1] == ']') { // float[512]: an array, its length a Tide matter
        size_t open = n - 1;
        while (open && t[open] != '[') open--;
        put_cs_type(out, t, open);
        sb_put(out, "[]");
        return;
    }
    const char *lt = memchr(t, '<', n);
    if (lt && t[n - 1] == '>') {
        const size_t base = (size_t)(lt - t);
        static const char *const containers[][2] = {
            {"List", "global::System.Collections.Generic.List"}, {"Map", "global::System.Collections.Generic.Dictionary"},
            {"Set", "global::System.Collections.Generic.HashSet"}, {"Func", "global::System.Func"},
            {"Task", "TideTask"}, {"LocalTask", "TideTask"},
        };
        bool mapped = false;
        for (size_t i = 0; i < sizeof containers / sizeof containers[0] && !mapped; i++) {
            if (is_word(t, base, containers[i][0])) {
                sb_put(out, containers[i][1]);
                mapped = true;
            }
        }
        if (!mapped) sb_putn(out, t, base);
        sb_put(out, "<");
        int depth = 0;
        size_t start = base + 1;
        for (size_t i = base + 1; i < n - 1; i++) {
            if (t[i] == '<') depth++;
            else if (t[i] == '>') depth--;
            else if (t[i] == ',' && depth == 0) {
                put_cs_type(out, t + start, i - start);
                sb_put(out, ", ");
                start = i + 1;
            }
        }
        put_cs_type(out, t + start, n - 1 - start);
        sb_put(out, ">");
        return;
    }
    if (is_word(t, n, "nothing")) sb_put(out, "void");
    else if (is_math_type(t, n)) sb_printf(out, "global::Unity.Mathematics.%.*s", (int)n, t);
    else if (is_word(t, n, "Color") || is_word(t, n, "Rect")) sb_printf(out, "global::UnityEngine.%.*s", (int)n, t);
    else if (n > 12 && memcmp(t, "UnityEngine.", 12) == 0) sb_printf(out, "global::%.*s", (int)n, t);
    else if (is_word(t, n, "Action")) sb_put(out, "global::System.Action");
    else sb_putn(out, t, n);
}

static const char *cs_type_of(const char *tide)
{
    sb out = {0};
    put_cs_type(&out, tide, strlen(tide));
    return out.data ? out.data : "";
}

static const char *cs_name(const char *name)
{
    static const char *const keywords[] = {
        "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const",
        "continue", "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern",
        "false", "finally", "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface",
        "internal", "is", "lock", "long", "namespace", "new", "null", "object", "operator", "out", "override", "params",
        "private", "protected", "public", "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof",
        "stackalloc", "static", "string", "struct", "switch", "this", "throw", "true", "try", "typeof", "uint", "ulong",
        "unchecked", "unsafe", "ushort", "using", "virtual", "void", "volatile", "while",
    };
    for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
        if (strcmp(keywords[i], name) == 0) return joined("@", name);
    }
    return name;
}

// ---------------------------------------------------------------------------
// Members

typedef struct cs_param {
    const char *type;  // C#'s
    const char *name;
    const char *mode;  // "", "ref ", "out " or "this "
    const char *value; // Its default as C# writes it, or NULL
} cs_param;

// A blank line before a member with a doc, and after one: members without, like a keyboard's keys, go together
static void separate(cs_type *t, const char *doc)
{
    const bool documented = doc && *doc;
    if (t->body.len && (documented || t->documented)) sb_put(&t->body, "\n");
    t->documented = documented;
}

// A method, unless one C# can't tell from it is there: overloads differ by their parameters' types, and `ref` and
// `out` count as one.
static void add_method(cs_type *t, const char *doc, const bool is_static, const char *result, const char *name,
                       const char *generics, const char *constraints, const cs_param *params, const int count)
{
    sb key = {0};
    sb_printf(&key, "%s%s(", name, generics);
    for (int i = 0; i < count; i++) {
        const bool by_ref = strcmp(params[i].mode, "ref ") == 0 || strcmp(params[i].mode, "out ") == 0;
        sb_printf(&key, "%s%s%s", i ? ", " : "", by_ref ? "ref " : "", params[i].type);
    }
    sb_put(&key, ")");
    for (int i = 0; i < t->keys.count; i++) {
        if (strcmp(t->keys.items[i], key.data) == 0) {
            note("%s.%s: another version is the same in C#", t->name, key.data);
            return;
        }
    }
    vec_push(t->keys, key.data);
    separate(t, doc);
    put_doc(&t->body, "        ", doc);
    sb_printf(&t->body, "        public %s%s %s%s(", is_static || t->statics ? "static " : "", result, cs_name(name), generics);
    for (int i = 0; i < count; i++) {
        sb_printf(&t->body, "%s%s%s %s", i ? ", " : "", params[i].mode, params[i].type, cs_name(params[i].name));
        if (params[i].value) sb_printf(&t->body, " = %s", params[i].value);
    }
    sb_printf(&t->body, ")%s => throw null;\n", constraints);
}

static void add_field(cs_type *t, const char *doc, const char *type, const char *name)
{
    separate(t, doc);
    put_doc(&t->body, "        ", doc);
    sb_printf(&t->body, "        public %s %s;\n", type, cs_name(name));
}

static void add_static_value(cs_type *t, const char *doc, const char *type, const char *name)
{
    separate(t, doc);
    put_doc(&t->body, "        ", doc);
    sb_printf(&t->body, "        public static readonly %s %s;\n", type, cs_name(name));
}

// C# as it's written, a line at a time, indented as a member
static void add_code(cs_type *t, const char *doc, const char *code)
{
    separate(t, doc);
    put_doc(&t->body, "        ", doc);
    for (const char *p = code; *p;) {
        const char *end = strchr(p, '\n');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        sb_printf(&t->body, "        %.*s\n", (int)n, p);
        p = end ? end + 1 : p + n;
    }
}

// ---------------------------------------------------------------------------
// Docs for what tidec makes with none: the checker's declarations, the types, the owners

static const struct {
    const char *name; // "Time", or a member's "Time.dt"
    const char *doc;
} docs[] = {
    {"SettingsAttribute", "The engine's settings for the game, as Tide's `settings { ... }` has them: "
                          "`[assembly: Settings(title = \"Asteroids\", tickRate = 30)]`."},
    {"Time", "The match's clock: a singleton every system and view can take. It's the tick's, the same on every machine; "
             "a view's own frame time is `Frame.dt`."},
    {"Time.dt", "The length of a tick in seconds: the same every tick."},
    {"Time.tick", "The tick the match is at, counting from 0."},
    {"Time.t", "The seconds since the match started: `tick * dt`. Views see it blended between ticks, so it moves every "
               "frame. A float gets coarser as it grows: what has to be exact counts in `tick`."},
    {"Time.tickRate", "The ticks in a second: 1 / `dt` to the nearest whole number."},
    {"Time.maxRewind", "The `maxRewind` setting: how far back, in seconds, historical physics queries may look."},
    {"Time.seed", "The match's seed, from 0 to 2147483647: the machine that starts the match picks it, so no two matches "
                  "go the same, and every player has it with the world."},
    {"ViewTime", "Which tick a view's world shows, and how far it's blended towards the next."},
    {"Random", "A random number generator's state, 8 bytes that live where the game puts them: a field of a component, "
               "of a singleton or of local state, or a local. Each `Next` call steps it, and its numbers are the same on "
               "every machine. `Random.NextInt(6)` on the type, with no generator of the game's, rolls the match's or "
               "the frame's dice: that form isn't declared here, as a C# struct can't have a static and an instance "
               "method that take the same."},
    {"Random.state", "All there is to the generator: copy it to keep where a sequence is, and set it to go on from there. "
                     "0 is one nothing seeded yet."},
    {"Owner", "Ties an entity to a player: its input is that player's, and `[With(typeof(Owner))]` systems run for it."},
    {"Owner.player", "The player the entity belongs to."},
    {"Transform", "Where an entity is, which way it faces and how big it is, against its parent's (or the world's): the "
                  "engine's hierarchy reads and writes it."},
    {"Audience", "A set of players permitted to receive state. `All` and `None` are values; `Only(player)` and "
                 "`From(players)` select players."},
    {"VisibilityGroup", "A shared visibility audience handle. `Visibility.Set(group, audience)` updates every member; "
                        "groups don't own entities or their lifetime."},
    {"Visibility", "An entity's visibility policy. Its group supplies a shared audience; a scene root's group restricts "
                   "all entities in that scene."},
    {"Prediction", "How clients keep up with the match: the `prediction` setting."},
    {"IOError", "Why a file, storage or web call failed."},
    {"Anchor", "A place of a box: where `GUILayout.Area` goes, and the place of its box a text's position is, as "
               "Unity's TextAnchor."},
    {"Vertex", "A corner of what `Draw.Mesh` draws in 2D."},
    {"Vertex3", "A corner of a 3D mesh."},
    {"Shape", "What `Draw.Shape` draws: a box or an ellipse, turned, filled, outlined and softened."},
    {"Shape.center", "Its middle, in the units the 2D draws are in: the world's under a camera, pixels on the screen."},
    {"Shape.size", "Its width and height. A shape with none draws nothing."},
    {"Shape.rotation", "How far it's turned about its center, in radians, from +x towards +y."},
    {"Shape.radius", "Its corners' radius, up to half its smaller side: that much makes a pill, or a circle of a square."},
    {"Shape.ellipse", "Whether it's the ellipse that fits `size`, rather than a box."},
    {"Shape.color", "Its fill: at its top, when `color2` is another."},
    {"Shape.color2", "Its fill at its bottom, for a fill that goes from `color` at its top to this one. `Color.none`, its "
                     "default, is one color all over."},
    {"Shape.outline", "How wide its outline is, inside its edge. 0 is none."},
    {"Shape.outlineColor", "Its outline's color."},
    {"Shape.soft", "How far its edge fades: outwards above 0 (a glow, a shadow), inwards under 0."},
    {"GUITheme", "How the GUI's own widgets look: `GUI.SetTheme(theme)`, or `GUI.Theme(theme, () => { ... })` around some."},
    {"GUITheme.text", "Text, and a slider's thumb."},
    {"GUITheme.panel", "An area's background."},
    {"GUITheme.control", "A button, a toggle's box, a slider's rail and a color field's frame."},
    {"GUITheme.hot", "A button, a toggle's box or a slider's rail with the pointer on it."},
    {"GUITheme.pressed", "A button while it's held down."},
    {"GUITheme.field", "A field to type into."},
    {"GUITheme.fieldHot", "A field with the pointer on it."},
    {"GUITheme.accent", "The outline of the widget that has the focus, a toggle's check and a slider's filled part."},
    {"GUITheme.radius", "How round the widgets' corners are, in pixels. 0, its default, is square corners."},
    {"GUIControl", "What `GUI.Control` says of a widget a view draws itself."},
    {"GUIControl.hovered", "Whether the pointer is on it, with nothing of the GUI's over it."},
    {"GUIControl.pressed", "Whether the pointer holds it: from a press on it until it lets go, wherever it goes meanwhile."},
    {"GUIControl.focused", "Whether the keyboard and the gamepad are on it."},
    {"GUIControl.clicked", "Whether it was clicked this frame: a press on it let go on it, or Enter, Space or the "
                           "gamepad's south button while it had the focus."},
    {"GUIControl.down", "This frame's pointer press belongs to this control."},
    {"GUIControl.up", "This control's pointer was released this frame, even outside its rect."},
    {"GUIControl.cancelled", "Its held gesture was aborted: the control became disabled, covered by a modal or taken by "
                             "touch scrolling."},
    {"GUIControl.position", "The pointer's position in GUI pixels from the top left, including while held outside the rect."},
    {"Sound", "A sound source a local field keeps, which the frame names to the mixer while `playing`."},
    {"Samples", "The block an `audio` declaration reads and writes: 256 stereo frames, left then right, at 48 kHz."},
    {"Effect", "An `audio` declaration with the knobs it was given, which a Sound's `effect` and a bus take."},
    {"Filter", "How a texture is read between its pixels."},
    {"Blend", "How what's drawn goes over what's there: `Draw.Blend`."},
    {"Depth", "What a 3D mesh does with depth: `Draw.Depth`."},
    {"Cull", "Which side of a 3D mesh's triangles isn't drawn: `Draw.Cull`."},
    {"Wrap", "What a uv past a texture's edges reads."},
    {"Format", "What a render target's image holds."},
    {"StencilTest", "The test a draw passes to draw at a pixel: its number against the stored one (`Draw.Stencil`)."},
    {"StencilOp", "What becomes of the stored stencil number where a draw draws."},
    {"WorkerPriority", "Which queued local worker call a free thread takes first."},
    {"SessionState", "Where this machine is in joining a match."},
    {"DisconnectReason", "Why this machine left a match."},
    {"Session", "This machine's part in a match: a local singleton views and local handlers read. Its calls (`Open`, "
                "`Join`, `Kick`...) are a view's and a local handler's, and the functions they call."},
    {"Session.state", "Whether this machine is offline, joining or in a match."},
    {"Session.player", "This machine's player."},
    {"Session.ping", "The network round trip to the machine that runs the match, in milliseconds."},
    {"Session.server", "Whether this machine runs the match."},
    {"Session.open", "Whether others can join the match this machine runs."},
    {"Connected", "This machine is in a match: a local event."},
    {"Disconnected", "This machine left a match, or was sent out of it: a local event."},
    {"Spawned", "Sent to each entity as it's spawned, and to a scene's entity as the scene loads."},
    {"Destroyed", "Sent to each entity as it's destroyed."},
    {"PlayerJoined", "Sent to the world as a player joins the match."},
    {"PlayerLeft", "Sent to the world as a player leaves the match."},
    {"Forgotten", "Sent to a match entity (or the match) whose local fields are going, for local handlers to let go of "
                  "what they hold."},
    {"Shown", "Sent as an entity becomes visible to this machine."},
    {"Hidden", "Sent as an entity stops being visible to this machine."},
    {"Button", "A key's or a button's state, each tick."},
    {"Button.pressed", "True while the button is held: down at any point since the last tick, so a quick tap is never "
                       "missed."},
    {"Button.down", "True on the tick the button went down."},
    {"Button.up", "True on the tick the button went up."},
    {"Keyboard.text", "What was typed since the last frame, as text: it follows the keyboard's layout, and what's pasted "
                      "comes through it too. Views read it, and the functions they call: it's never in the input."},
    {"Devices", "This machine's devices, or in match code the input's: what an input's `Sample`, views and systems that "
                "take `in Devices devices` read."},
    {"Instance", "A frag's or vert's parameter: how the mesh was drawn."},
    {"LocalEntity", "An entity of the local world, which only local code can hold."},
    {"Texture", "A local reference to pixels: an asset's, a render target's color image, or a grid of colors."},
    {"DepthTexture", "A local reference to a render target's depth, which a frag or vert reads."},
    {"Cubemap", "Six images a frag or vert reads by a direction: an asset's, or one drawn into."},
    {"TextureArray", "Layers of images a frag or vert reads by a uv and a layer."},
    {"Texture3D", "A volume of this machine's, sampled continuously on all three axes."},
    {"DepthTextureArray", "A TextureArray's depth, each layer's, which a frag or vert reads."},
    {"RenderTarget", "A local drawing destination: `RenderTarget(width, height)`, or `Draw.window` for the window. Every "
                     "`Draw` call is a target's too, drawing into it: `target.Circle(...)`."},
    {"Clip", "A sound of the game's pack, this machine's to play."},
    {"Font", "A font text is drawn in, this machine's: `Font.Regular`, `Font.Bold`, an asset's, or a decoded one."},
    {"Resident", "A C library's state the world keeps as pages: a match singleton's field, which only C reads."},
    {"DepthCubemap", "A cube of depth's six faces, which a frag or vert reads by a direction."},
    {"DrawList", "The frame's draw list, `Draw.list`, which only an extern function takes."},
    {"Asset<T>", "A named model asset's identity, resolved without ownership on `Value`."},
    {"Grid2<T>", "A grid of cells in 2D, its size fixed or open on each axis: `cells[x, y]`, `cells.size`. A grid of colors "
                 "or floats is a texture too."},
    {"Grid3<T>", "A grid of cells in 3D: `cells[x, y, z]`, `cells.size`."},
    {"GPUList<T>", "A list that lives on the GPU, this machine's."},
    {"Mesh<V>", "A static mesh: its vertices, of a struct with a position, and its triangles."},
    {"SkinnedMesh<V>", "An animated model's mesh, posed by its skeleton."},
    {"SkinnedMesh<V, T>", "An animated model's mesh, with the struct that says which animations and bones it has."},
    {"Skeleton<T>", "A contracted model's skeleton: `bones` is the contract's struct, its `Bone` fields the bones it "
                    "names."},
    {"Skeleton", "A model's bones and their hierarchy: `bones`, and lookup by name."},
    {"Bones", "A skeleton's bones, found by name or index. A model's own named ones are a contract's fields "
              "(`SkinnedMesh<V, T>`)."},
    {"Bone", "A bone of a skeleton, which a pose reaches without looking up its name: `pose[head]`."},
    {"Animation", "A clip: sampled into a Pose, as the same on every machine."},
    {"AnimationCatalog", "Clips, found by name or index: a model's `animations`, or an asset of a file's. A model's own "
                         "named ones are a contract's fields (`SkinnedMesh<V, T>`)."},
    {"Pose", "Every bone's transform: sampled from clips, blended, edited by bone, and drawn with a model."},
    {"BoneTransform", "A bone's transform against its parent's."},
    {"BlendShape", "One of a model's blend shapes."},
    {"BlendShapes", "A model's blend shapes, found by name or index."},
    {"Playback", "What sampling a clip does past its end: hold its last pose (`Clamp`, the default) or wrap (`Loop`)."},
    {"HumanoidBone", "A humanoid role, by Unity's HumanBodyBones names and order."},
    {"HumanoidBoneStatus", "How a humanoid role was assigned."},
    {"RetargetError", "Why a RetargetMap couldn't be prepared."},
    {"HumanoidRig", "A humanoid calibration profile: a reference pose and which bone each role is."},
    {"RetargetMap", "A prepared humanoid transfer from one skeleton to another, with its settings."},
    {"TideShaders", "Tide's own verts and frags, to hand a draw. A namespace that declares shaders has a TideShaders of "
                    "its own, which C# finds first there: name these `Tide.TideShaders.BakedSkin`."},
    {"World", "What a system, view or handler that takes `World world` reads any entity's components through, by handle; "
              "with `ref World world` it changes them too."},
    {"EditBlock<T>", "The block `world.Edit` runs: the component itself, as a `ref` parameter."},
    {"Math", "Tide's math, the same on every machine: component by component on numbers, vectors and colors, and "
             "vector, quaternion and matrix functions."},
    {"Draw", "The frame's drawing, in views: shapes, text, meshes and sprites, and the settings the draws after them have."},
    {"GUI", "Widgets at a rect, in views."},
    {"GUILayout", "Widgets laid out one after another, in views."},
    {"Screen", "The window, in views: its size in pixels, from the top left, with y down."},
    {"Cursor", "The mouse's cursor."},
    {"Frame", "This machine's frame, in local code."},
    {"Debug", "Output for whoever runs the game, which changes nothing in the match."},
    {"Audio", "Sound, in local code."},
    {"Shards", "What a sharded game's code can ask about the border between shards."},
    {"File", "This machine's files, in local code."},
    {"Directory", "This machine's folders, in local code."},
    {"Path", "Paths, without touching storage."},
    {"Storage", "The server's store, from match code, and this machine's storage from local code."},
    {"Web", "HTTP, from local code."},
    {"Application", "The program itself."},
    {"Wait", "What async code waits for, after `await`."},
    {"Scene", "Loading and unloading scenes, at the end of the tick."},
    {"Json", "JSON, the same on every machine."},
    {"Clipboard", "This machine's clipboard."},
    {"Gradient", "Fills that go from one color to others across a shape: `Draw.Rect(rect, radius, Gradient.Vertical(top, "
                 "bottom))`."},
    {"StringExtensions", "What Tide's text has that C#'s string doesn't."},
    {"RectExtensions", "What Tide's Rect has that Unity's doesn't."},
    {"ColorExtensions", "What Tide's Color has that Unity's doesn't."},
    {"ListExtensions", "What Tide's List<T> has that C#'s doesn't."},
};

static const char *doc_of(const char *name, const char *member)
{
    sb key = {0};
    sb_printf(&key, member ? "%s.%s" : "%s", name, member);
    for (size_t i = 0; i < sizeof docs / sizeof docs[0]; i++) {
        if (strcmp(docs[i].name, key.data) == 0) return docs[i].doc;
    }
    return NULL;
}

static cs_type *static_class(const char *name)
{
    cs_type *t = find_type(name);
    return t ? t : declare(name, joined("public static partial class ", name), doc_of(name, NULL)); // partial: the C# spelling adds its own forms (Tide.Language.cs)
}

// ---------------------------------------------------------------------------
// The calls the checker takes by name, which no table of tidec's lists: their forms, as the language server
// shows them (compiler/lsp/analysis.c), in C#

static const struct {
    const char *owner;
    const char *doc;
    const char *code;
} hand_members[] = {
    {"Wait", "Waits for the match's ticks: the task goes on `ticks` ticks later, in the task pass at the end of the tick. "
             "Match code only.",
     "public static TideTask Ticks(int ticks) => throw null;"},
    {"Wait", "Waits for this machine's frames: the task goes on `frames` frames later, at the end of the frame. Local "
             "code only.",
     "public static TideTask Frames(int frames) => throw null;"},
    {"Wait", "Waits for `seconds`: in the match, the nearest whole number of ticks, the same on every machine; in local "
             "code, this machine's time, frame by frame.",
     "public static TideTask Seconds(float seconds) => throw null;"},

    {"Scene", "Loads a scene and returns its entity. Optional root components are present before its `Spawned` "
              "handlers run at the end of the tick.",
     "public static Entity Load<TScene>(TScene scene) where TScene : struct, IScene => throw null;"},
    {"Scene", NULL,
     "public static Entity Load<TScene, T1>(TScene scene, T1 a) where TScene : struct, IScene where T1 : struct, IComponent => throw null;"},
    {"Scene", NULL,
     "public static Entity Load<TScene, T1, T2>(TScene scene, T1 a, T2 b)\n"
     "    where TScene : struct, IScene where T1 : struct, IComponent where T2 : struct, IComponent => throw null;"},
    {"Scene", "Unloads every scene loaded in this world, then loads this one and returns its entity, at the end of the "
              "tick. Entities in no scene stay.",
     "public static Entity Switch<TScene>(TScene scene) where TScene : struct, IScene => throw null;"},
    {"Scene", NULL,
     "public static Entity Switch<TScene, T1>(TScene scene, T1 a) where TScene : struct, IScene where T1 : struct, IComponent => throw null;"},
    {"Scene", NULL,
     "public static Entity Switch<TScene, T1, T2>(TScene scene, T1 a, T2 b)\n"
     "    where TScene : struct, IScene where T1 : struct, IComponent where T2 : struct, IComponent => throw null;"},
    {"Scene", "Unloads a scene at the end of the tick, destroying every entity in it.",
     "public static void Unload(Entity scene) => throw null;"},
    {"Scene", "Whether this machine has prepared the scene.",
     "public static bool IsPrepared<TScene>(TScene scene) where TScene : struct, IScene => throw null;"},
    {"Scene", "Whether the server has acknowledged a player's readiness for the scene.",
     "public static bool IsPrepared<TScene>(TScene scene, PlayerID player) where TScene : struct, IScene => throw null;"},

    {"Session", "The code of the room the match is in, which others join with: views and local handlers read it.",
     "public string room;"},
    {"Session", "What others open to join the match: a link on the web, the code elsewhere.", "public string invite;"},
    {"Session", "Starts a match on this machine, in `Main`: it runs the server, and no one else joins until it's opened. "
                "It leaves the match it's in first.",
     "public static void Start() => throw null;"},
    {"Session", "Starts a match on this machine, in `scene`.",
     "public static void Start<TScene>(TScene scene) where TScene : struct, IScene => throw null;"},
    {"Session", "Lets others join the match this machine runs: in a room, whose code is `Session.room`, and on `port` too, "
                "except on the web.",
     "public static void Open(int port = 7777) => throw null;"},
    {"Session", "No one else joins the match this machine runs from now on; the players in it stay.",
     "public static void Close() => throw null;"},
    {"Session", "Sends a player on another machine out of the match this machine runs. They get `Disconnected` with "
                "`Kicked` and `message`, and `PlayerLeft` follows.",
     "public static void Kick(PlayerID player, string message = \"\") => throw null;"},
    {"Session", "Sends every player on another machine out of the match this machine runs, with `message`.",
     "public static void KickAll(string message = \"\") => throw null;"},
    {"Session", "Kicks a player of the match this machine runs and keeps them out for the rest of it.",
     "public static void Ban(PlayerID player, string message = \"\") => throw null;"},
    {"Session", "Lifts `Session.Ban`: the player can join the match again, as the same player, while it's open.",
     "public static void Unban(PlayerID player) => throw null;"},
    {"Session", "Joins the match in the room with `code`, its host's `Session.room`. It leaves the match it's in first.",
     "public static void Join(string code) => throw null;"},
    {"Session", "Joins the match at `address`, like \"192.168.1.5\", on `port`. It leaves the match it's in first.",
     "public static void Connect(string address, int port = 7777) => throw null;"},
    {"Session", "Leaves the match: `Disconnected` follows, and views stop seeing it.",
     "public static void Leave() => throw null;"},
    {"Session", "Ends the match this machine runs, for everyone: every player goes offline with `Ended`.",
     "public static void End() => throw null;"},
    {"Session", "Sees an area of a sharded world wherever this machine's player is: this machine follows the shards "
                "owning it. It holds until `Session.Unwatch`.",
     "public static void Watch(global::Unity.Mathematics.float3 center, global::Unity.Mathematics.float3 size) => throw null;"},
    {"Session", NULL,
     "public static void Watch(global::Unity.Mathematics.float2 center, global::Unity.Mathematics.float2 size) => throw null;"},
    {"Session", "Stops watching the area `Session.Watch` asked for.", "public static void Unwatch() => throw null;"},
    {"Disconnected", "A kick's or a ban's message.", "public string message;"},

    {"Audience", "Every player.", "public static readonly Audience All;"},
    {"Audience", "No player.", "public static readonly Audience None;"},
    {"Audience", "An audience containing this player.", "public static Audience Only(PlayerID player) => throw null;"},
    {"Audience", "An audience containing the listed players; duplicate players count once.",
     "public static Audience From(global::System.Collections.Generic.List<PlayerID> players) => throw null;"},
    {"Audience", "Adds a player to this writable audience value.", "public void Add(PlayerID player) => throw null;"},
    {"Audience", "Removes a player from this writable audience value.", "public void Remove(PlayerID player) => throw null;"},
    {"Audience", "Whether this audience includes the player.", "public bool Contains(PlayerID player) => throw null;"},
    {"Visibility", "Creates a match-owned shared audience. Group changes are made by match code.",
     "public static VisibilityGroup CreateGroup(Audience audience) => throw null;"},
    {"Visibility", "Changes the shared group's audience for every member.",
     "public static void Set(VisibilityGroup group, Audience audience) => throw null;"},
    {"Visibility", "Releases the shared group. Stale group handles remain restricted rather than becoming public.",
     "public static void DestroyGroup(VisibilityGroup group) => throw null;"},
    {"Visibility", "Restricts whole component T's audience further than the entity and scene permit.",
     "public void Set<T>(Audience audience) where T : struct, IComponent => throw null;"},
    {"Visibility", "Restricts component T to the live audience of a shared group, within the entity and scene limits.",
     "public void Set<T>(VisibilityGroup group) where T : struct, IComponent => throw null;"},
    {"Visibility", "Removes the component override so its audience follows the entity again.",
     "public void Reset<T>() where T : struct, IComponent => throw null;"},

    {"Storage", "Asks the machine that runs the match to keep the bytes under the key, replacing what it kept there. "
                "The file is written at the tick's end.",
     "public static void Save(string key, global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"Storage", "Asks for what the machine that runs the match keeps under the key: awaited in a match task, its bytes "
                "(failing with `IOError.NotFound` where nothing is kept); otherwise a `Loaded` event in a later tick.",
     "public static TideTask<global::System.Collections.Generic.List<byte>> Load(string key) => throw null;"},
    {"Storage", "Asks for what is kept under the key, answered by a `Loaded` event to the entity in a later tick.",
     "public static void Load(string key, Entity entity) => throw null;"},
    {"Storage", "Asks the machine that runs the match to forget what it keeps under the key.",
     "public static void Delete(string key) => throw null;"},
    {"Storage", "Asks for the keys that start with the prefix: awaited in a match task, a `StorageKeys`; otherwise a "
                "`Listed` event in a later tick.",
     "public static TideTask<StorageKeys> List(string prefix) => throw null;"},
    {"Storage", "Asks for the keys that start with the prefix and come after `after`, the last key of the answer before.",
     "public static TideTask<StorageKeys> List(string prefix, string after) => throw null;"},
    {"Storage", "Asks for the keys that start with the prefix, answered by a `Listed` event to the entity.",
     "public static void List(string prefix, Entity entity) => throw null;"},
    {"Storage", NULL, "public static void List(string prefix, string after, Entity entity) => throw null;"},

    {"Json", "Reads JSON as a `T`: nothing when the text isn't JSON, or a value doesn't fit its field. The same on every "
             "machine, so the match can read what a command brought.",
     "public static T? Read<T>(string json) where T : struct => throw null;"},
    {"Json", NULL, "public static T? Read<T>(global::System.Collections.Generic.List<byte> json) where T : struct => throw null;"},
    {"Json", "The value as JSON, with no spaces. `Json.Read<T>` of the text gives the value back.",
     "public static string Write<T>(T value) => throw null;"},
    {"Application", "Ends the program after this frame, as closing its window does. Views, local handlers and the "
                    "functions they call; the match can't quit.",
     "public static void Quit() => throw null;"},
    {"Clipboard", "Puts `text` on this machine's clipboard, after the frame: up to 255 bytes for now.",
     "public static void Copy(string text) => throw null;"},
    {"Web", "A request to build and send: `await Web.Request(url).SetMethod(\"POST\").SetBody(bytes).Send()`.",
     "public static WebRequest Request(string url) => throw null;"},
    {"WebRequest", "Sends the request and waits for its answer, in local async code. Fails with IOError.",
     "public TideTask<WebResponse> Send() => throw null;"},
    {"LocalEntity", "Destroys the entity and its descendants at the end of the frame.", "public void Destroy() => throw null;"},
    {"LocalEntity", "Sends an event to the entity.", "public void Send<T>(T value) where T : struct, IEvent => throw null;"},
    {"Random", "A generator for a seed: the same seed, the same numbers.", "public Random(int seed) => throw null;"},
    // Tide's rolls on the type (`Random.NextInt(6)`) can't sit beside the generator's own on one C# struct: C# writes
    // them with Unity's names, which the lowering makes Tide's rolls
    {"Random", "Rolls a whole number from `min` up to, not including, `max`: Tide's `Random.NextInt(min, max)`.",
     "public static int Range(int min, int max) => throw null;"},
    {"Random", "Rolls a number from `min` to `max`: Tide's `Random.NextFloat(min, max)`.",
     "public static float Range(float min, float max) => throw null;"},
    {"Random", "Rolls a number from 0 to 1: Tide's `Random.NextFloat()`.", "public static float value => throw null;"},
    {"Random", "Rolls a direction, a float3 of length 1: Tide's `Random.NextFloat3Direction()`.",
     "public static global::Unity.Mathematics.float3 onUnitSphere => throw null;"},
    {"Random", "Rolls a rotation: Tide's `Random.NextQuaternionRotation()`.",
     "public static global::Unity.Mathematics.quaternion rotation => throw null;"},

    {"World", "Maps the entity's parent space into the world. Identity for an ordinary root.",
     "public global::Unity.Mathematics.float4x4 ParentToWorld(Entity entity) => throw null;"},
    {"World", "Reads the entity's composed world transform, including its ancestors.",
     "public global::Unity.Mathematics.float4x4 LocalToWorld(Entity entity) => throw null;"},
    {"World", "Reads the entity's parent, or the null handle for a root.", "public Entity Parent(Entity entity) => throw null;"},
    {"World", "A copy of the entity's component as it is right now, or its zero value when the entity has none. It counts "
              "as reading every entity's.",
     "public T Get<T>(Entity entity) where T : struct, IComponent => throw null;"},
    {"World", "Whether the entity has the component. It counts as reading every entity's.",
     "public bool Has<T>(Entity entity) where T : struct, IComponent => throw null;"},
    {"World", "Whether the entity has the component, and through `out`, a copy of it.",
     "public bool TryGet<T>(Entity entity, out T value) where T : struct, IComponent => throw null;"},
    {"World", "A copy of the entity's component as it was when this tick started. No system waits over it.",
     "public T GetPrevious<T>(Entity entity) where T : struct, IComponent => throw null;"},
    {"World", "Whether the entity had the component when this tick started.",
     "public bool HasPrevious<T>(Entity entity) where T : struct, IComponent => throw null;"},
    {"World", "Whether the entity had the component when this tick started, and through `out`, a copy of it as it was.",
     "public bool TryGetPrevious<T>(Entity entity, out T value) where T : struct, IComponent => throw null;"},
    {"World", "Puts the component back on the entity, right away. It needs `ref World`, counts as writing every "
              "entity's, and keeps a system on one thread.",
     "public void Set<T>(Entity entity, T value) where T : struct, IComponent => throw null;"},
    {"World", "Changes the entity's component where it is: `world.Edit(target, (ref Health health) => { ... })`. An "
              "entity that's gone, or has none, skips the block. Like `Set`, it needs `ref World`.",
     "public void Edit<T>(Entity entity, EditBlock<T> block) where T : struct, IComponent => throw null;"},

    {"ListExtensions", "Makes the list `count` elements long, in one go: new ones are the element type's zero, and with "
                       "fewer, the rest go.",
     "public static void Resize<T>(this global::System.Collections.Generic.List<T> list, int count) => throw null;"},

    {"Grid2<T>", "A grid of that size, in cells: 0 leaves an axis open.", "public Grid2(int width, int height) => throw null;"},
    {"Grid2<T>", "Its cells' places, in a foreach: `foreach (var at in grid)`.",
     "public global::System.Collections.Generic.IEnumerator<global::Unity.Mathematics.int2> GetEnumerator() => throw null;"},
    {"Texture", "A grid of colors is a texture where one goes.",
     "public static implicit operator Texture(Grid2<global::UnityEngine.Color> grid) => throw null;"},
    {"Texture", "A grid of floats is a texture where one goes.", "public static implicit operator Texture(Grid2<float> grid) => throw null;"},
    {"Instance", "A normal of the mesh as it is in the world: the instance's transform turns it, kept length 1.",
     "public global::Unity.Mathematics.float3 Normal(global::Unity.Mathematics.float3 normal) => throw null;"},
    {"Grid2<T>", "The cell at (x, y).", "public T this[int x, int y] { get => throw null; set => throw null; }"},
    {"Grid2<T>", "The cell at `at`.",
     "public T this[global::Unity.Mathematics.int2 at] { get => throw null; set => throw null; }"},
    {"Grid2<T>", "The grid's size, 0 on the axes where it's open.", "public global::Unity.Mathematics.int2 size => throw null;"},
    {"Grid2<T>", "Sets every cell back to zero, keeping the size.", "public void Clear() => throw null;"},
    {"Grid2<T>", "The grid as bytes, its size and its cells, which `FromBytes` reads back.",
     "public global::System.Collections.Generic.List<byte> ToBytes() => throw null;"},
    {"Grid2<T>", "The grid that bytes `ToBytes` wrote are. Fails with `IOError.InvalidData`.",
     "public static Grid2<T> FromBytes(global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"Grid2<T>", "Reads the grid as the texture it is, in a frag or vert: its color at `uv`. A filter or wrap left out is "
                 "the grid's own.",
     "public global::UnityEngine.Color Sample(global::Unity.Mathematics.float2 uv, Filter filter = default, Wrap wrap = default) => throw null;"},
    {"Grid3<T>", "A grid of that size, in cells: 0 leaves an axis open.",
     "public Grid3(int width, int height, int depth) => throw null;"},
    {"Grid3<T>", "The cell at (x, y, z).", "public T this[int x, int y, int z] { get => throw null; set => throw null; }"},
    {"Grid3<T>", "The cell at `at`.",
     "public T this[global::Unity.Mathematics.int3 at] { get => throw null; set => throw null; }"},
    {"Grid3<T>", "The grid's size, 0 on the axes where it's open.", "public global::Unity.Mathematics.int3 size => throw null;"},
    {"Grid3<T>", "Sets every cell back to zero, keeping the size.", "public void Clear() => throw null;"},
    {"Grid3<T>", "The grid as bytes, its size and its cells, which `FromBytes` reads back.",
     "public global::System.Collections.Generic.List<byte> ToBytes() => throw null;"},
    {"Grid3<T>", "The grid that bytes `ToBytes` wrote are. Fails with `IOError.InvalidData`.",
     "public static Grid3<T> FromBytes(global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"Mesh<V>", "Reads a static mesh from a file's bytes (a .glb, a .gltf with its buffers inside it, or an .obj), the "
                "same on every machine. Fails with `IOError.InvalidData`.",
     "public static Mesh<V> Decode(global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"Asset<T>", "The model the asset names.", "public T Value => throw null;"},
    {"Asset<T>", "A model asset is its identity where one is taken: `new MeshRenderer { mesh = cube }`.",
     "public static implicit operator Asset<T>(T model) => throw null;"},

    {"Texture", "Base-level width and height in physical pixels.", "public global::Unity.Mathematics.int2 size => throw null;"},
    {"Texture", "Samples this texture in a frag or vert, with top-left UVs from (0, 0) to (1, 1). A filter or wrap left "
                "out is the texture's own.",
     "public global::UnityEngine.Color Sample(global::Unity.Mathematics.float2 uv, Filter filter = default, Wrap wrap = default) => throw null;"},
    {"Texture", "Samples this texture in a frag, using explicit UV changes per destination pixel.",
     "public global::UnityEngine.Color SampleGrad(global::Unity.Mathematics.float2 uv, global::Unity.Mathematics.float2 dx, "
     "global::Unity.Mathematics.float2 dy, Filter filter = default, Wrap wrap = default) => throw null;"},
    {"Texture", "Reads an explicit mip level, between the two levels nearest it.",
     "public global::UnityEngine.Color SampleLevel(global::Unity.Mathematics.float2 uv, float level, Filter filter = Filter.Trilinear, Wrap wrap = default) => throw null;"},
    {"DepthTexture", "Its width and height in physical pixels.", "public global::Unity.Mathematics.int2 size => throw null;"},
    {"DepthTexture", "How far the nearest thing drawn at `uv` is, from 0 at the near plane to 1 at the far limit.",
     "public float Sample(global::Unity.Mathematics.float2 uv) => throw null;"},
    {"DepthTexture", "How much of what's stored around `uv` isn't nearer than `value`, from 0 to 1: a shadow map's test.",
     "public float Compare(global::Unity.Mathematics.float2 uv, float value) => throw null;"},
    {"Cubemap", "A cube drawn into, `size` pixels a side.", "public Cubemap(float size) => throw null;"},
    {"Cubemap", "A cube drawn into, of a format: `Format.Depth` is six faces of depth.",
     "public Cubemap(float size, Format format) => throw null;"},
    {"Cubemap", "A cube of depth's faces, for a frag to read.", "public DepthCubemap depth => throw null;"},
    {"Cubemap", "Reads this cube in a frag or vert, towards `direction` from its middle.",
     "public global::UnityEngine.Color Sample(global::Unity.Mathematics.float3 direction, Filter filter = Filter.Bilinear) => throw null;"},
    {"Cubemap", "Reads an explicit mip level, between the two levels nearest it.",
     "public global::UnityEngine.Color SampleLevel(global::Unity.Mathematics.float3 direction, float level, Filter filter = Filter.Trilinear) => throw null;"},
    {"Cubemap", "Another side for all six faces, and empty images.", "public void Resize(float size) => throw null;"},
    {"Cubemap", "Lets the cube go, its six faces with it.", "public void Dispose() => throw null;"},
    {"DepthCubemap", "How far the nearest thing drawn towards `direction` is, from 0 to 1.",
     "public float Sample(global::Unity.Mathematics.float3 direction) => throw null;"},
    {"DepthCubemap", "How much of what's stored around `direction` isn't nearer than `value`, from 0 to 1.",
     "public float Compare(global::Unity.Mathematics.float3 direction, float value) => throw null;"},
    {"TextureArray", "Layers drawn into, each `width` by `height`.",
     "public TextureArray(float width, float height, int layers) => throw null;"},
    {"TextureArray", "A layer's width and height in physical pixels.", "public global::Unity.Mathematics.int2 size => throw null;"},
    {"TextureArray", "How many layers it has.", "public int count => throw null;"},
    {"TextureArray", "Each layer's depth, for a frag to read.", "public DepthTextureArray depth => throw null;"},
    {"TextureArray", "Reads layer `layer` of this array in a frag or vert.",
     "public global::UnityEngine.Color Sample(global::Unity.Mathematics.float2 uv, int layer, Filter filter = default, Wrap wrap = default) => throw null;"},
    {"TextureArray", "Reads layer `layer` in a frag, using explicit UV changes per destination pixel.",
     "public global::UnityEngine.Color SampleGrad(global::Unity.Mathematics.float2 uv, global::Unity.Mathematics.float2 dx, "
     "global::Unity.Mathematics.float2 dy, int layer, Filter filter = default, Wrap wrap = default) => throw null;"},
    {"TextureArray", "Reads an explicit mip level of a layer.",
     "public global::UnityEngine.Color SampleLevel(global::Unity.Mathematics.float2 uv, int layer, float level, Filter filter = Filter.Trilinear, Wrap wrap = default) => throw null;"},
    {"TextureArray", "Another size for every layer, and empty images.", "public void Resize(float width, float height) => throw null;"},
    {"TextureArray", "Lets the array go, its layers and depth with it.", "public void Dispose() => throw null;"},
    {"DepthTextureArray", "How far the nearest thing drawn at `uv` is in layer `layer`, from 0 to 1.",
     "public float Sample(global::Unity.Mathematics.float2 uv, int layer) => throw null;"},
    {"DepthTextureArray", "How much of what's stored around `uv` in layer `layer` isn't nearer than `value`.",
     "public float Compare(global::Unity.Mathematics.float2 uv, int layer, float value) => throw null;"},
    {"Texture3D", "A volume of `size` cells.", "public Texture3D(global::Unity.Mathematics.int3 size) => throw null;"},
    {"Texture3D", "A volume of `size` cells, of a format.",
     "public Texture3D(global::Unity.Mathematics.int3 size, Format format) => throw null;"},
    {"Texture3D", "Reads a volume in GPU code.",
     "public global::UnityEngine.Color Sample(global::Unity.Mathematics.float3 uvw, Filter filter = default, Wrap wrap = Wrap.Clamp) => throw null;"},
    {"Texture3D", "Changes the volume size in texels, discarding contents.",
     "public void Resize(global::Unity.Mathematics.int3 size) => throw null;"},
    {"Texture3D", "Releases this volume and leaves all references empty.", "public void Dispose() => throw null;"},
    {"RenderTarget", "A target of `width` by `height` logical pixels, made at the display's scale.",
     "public RenderTarget(float width, float height) => throw null;"},
    {"RenderTarget", "A target of `width` by `height`, at `pixelsPerUnit` pixels to a unit.",
     "public RenderTarget(float width, float height, float pixelsPerUnit) => throw null;"},
    {"RenderTarget", "A target that holds what its formats say, one for each color image, four at the most.",
     "public RenderTarget(float width, float height, params Format[] formats) => throw null;"},
    {"RenderTarget", NULL, "public RenderTarget(float width, float height, float pixelsPerUnit, params Format[] formats) => throw null;"},
    {"RenderTarget", "Its first color image, as a texture.", "public Texture color => throw null;"},
    {"RenderTarget", "Its depth, for a frag to read.", "public DepthTexture depth => throw null;"},
    {"RenderTarget", "Changes the image's size, in logical pixels, and discards its contents.",
     "public void Resize(float width, float height) => throw null;"},
    {"RenderTarget", "Releases the image; repeated disposal is harmless.", "public void Dispose() => throw null;"},
    {"RenderTarget", "Awaits, in local async code, an owned copy of its first color image, a frame or more later.",
     "public TideTask<Grid2<global::UnityEngine.Color>> Read() => throw null;"},
    {"RenderTarget", "Awaits, in local async code, an owned copy of its depth, a frame or more later.",
     "public TideTask<Grid2<float>> ReadDepth() => throw null;"},

    // Skinned models and animation (spec, Skinned meshes and animation): skinned_ops.inc takes each by name
    {"SkinnedMesh<V>", "The model's corners, read-only.", "public global::System.Collections.Generic.List<V> vertices => throw null;"},
    {"SkinnedMesh<V>", "The model's triangles, three corners each, read-only.",
     "public global::System.Collections.Generic.List<int> indices => throw null;"},
    {"SkinnedMesh<V>", "The model's clips: `TryGetByName`, `TryGetAt` and `count`.", "public AnimationCatalog animations => throw null;"},
    {"SkinnedMesh<V>", "The model's bones and their hierarchy.", "public Skeleton skeleton => throw null;"},
    {"SkinnedMesh<V>", "A new Pose of the model's authored rest transforms, to sample into and edit.",
     "public Pose defaultPose => throw null;"},
    {"SkinnedMesh<V>", "The model's blend shapes, in order.", "public BlendShapes blendShapes => throw null;"},
    {"SkinnedMesh<V>", "The model with shape `i` at `weights[i]` (a missing or non-finite weight is the file's default), "
                       "baked on the CPU: the same model with new vertices.",
     "public SkinnedMesh<V> Shaped(global::System.Collections.Generic.List<float> weights) => throw null;"},
    {"SkinnedMesh<V>", "Reads a model from a self-contained GLB file's bytes, the same on every machine. Fails with "
                       "`IOError.InvalidData`.",
     "public static Result<SkinnedMesh<V>, IOError> Decode(global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"SkinnedMesh<V, T>", "The model's corners, read-only.", "public global::System.Collections.Generic.List<V> vertices => throw null;"},
    {"SkinnedMesh<V, T>", "The model's triangles, three corners each, read-only.",
     "public global::System.Collections.Generic.List<int> indices => throw null;"},
    {"SkinnedMesh<V, T>", "The clips the contract `T` names, as its `Animation` fields: `hero.animations.idle`.",
     "public T animations => throw null;"},
    {"SkinnedMesh<V, T>", "The model's bones, `skeleton.bones` the ones the contract `T` names as its `Bone` fields.",
     "public Skeleton<T> skeleton => throw null;"},
    {"SkinnedMesh<V, T>", "A new Pose of the model's authored rest transforms, to sample into and edit.",
     "public Pose defaultPose => throw null;"},
    {"SkinnedMesh<V, T>", "The model's blend shapes, in order.", "public BlendShapes blendShapes => throw null;"},
    {"SkinnedMesh<V, T>", "The model with those shape weights baked in.",
     "public SkinnedMesh<V, T> Shaped(global::System.Collections.Generic.List<float> weights) => throw null;"},
    {"SkinnedMesh<V, T>", "Reads a model from a self-contained GLB file's bytes, checked against the contract. Fails "
                          "with `IOError.InvalidData`.",
     "public static Result<SkinnedMesh<V, T>, IOError> Decode(global::System.Collections.Generic.List<byte> bytes) => throw null;"},
    {"SkinnedMesh<V, T>", "A contracted model is a plain one where one is taken.",
     "public static implicit operator SkinnedMesh<V>(SkinnedMesh<V, T> model) => throw null;"},
    {"SkinnedMesh<V, T>", NULL, "public static implicit operator Asset<SkinnedMesh<V>>(SkinnedMesh<V, T> model) => throw null;"},
    {"Skeleton<T>", "The bones the contract `T` names, as its `Bone` fields: `hero.skeleton.bones.head`.",
     "public T bones => throw null;"},
    {"Skeleton<T>", "A bone's source name; empty for a default Bone or another skeleton's.",
     "public string NameOf(Bone bone) => throw null;"},
    {"Skeleton<T>", "Finds a bone by its exact source name: false, and `default`, for none or several.",
     "public bool TryGetByName(string name, out Bone result) => throw null;"},
    {"Skeleton<T>", "A new Pose of the skeleton's rest transforms.", "public Pose RestPose() => throw null;"},
    {"Skeleton<T>", "A contracted skeleton is a plain one where one is taken.",
     "public static implicit operator Skeleton(Skeleton<T> skeleton) => throw null;"},
    {"Skeleton", "The skeleton's bones: `TryGetByName`, `TryGetAt`, `count`.", "public Bones bones => throw null;"},
    {"Skeleton", "A bone's source name; empty for a default Bone or another skeleton's.",
     "public string NameOf(Bone bone) => throw null;"},
    {"Skeleton", "Finds a bone by its exact source name: false, and `default`, for none or several.",
     "public bool TryGetByName(string name, out Bone result) => throw null;"},
    {"Skeleton", "A new Pose of the skeleton's rest transforms.", "public Pose RestPose() => throw null;"},
    {"Bones", "How many bones the skeleton has.", "public int count => throw null;"},
    {"Bones", "The bone at `index`: false, and `default`, past the end.",
     "public bool TryGetAt(int index, out Bone result) => throw null;"},
    {"Bones", "Finds a bone by its exact source name: false, and `default`, for none or several.",
     "public bool TryGetByName(string name, out Bone result) => throw null;"},
    {"Bones", "A bone's source name; empty for a default Bone or another skeleton's.",
     "public string NameOf(Bone bone) => throw null;"},
    {"Bone", "Its place in its skeleton, read-only: `pose.Models()[bone.index]`.", "public int index => throw null;"},
    {"Bone", "The same bone of the same skeleton.", "public static bool operator ==(Bone a, Bone b) => throw null;"},
    {"Bone", NULL, "public static bool operator !=(Bone a, Bone b) => throw null;"},
    {"Bone", NULL, "public override bool Equals(object other) => throw null;"},
    {"Bone", NULL, "public override int GetHashCode() => throw null;"},
    {"AnimationCatalog", "How many clips it has.", "public int count => throw null;"},
    {"AnimationCatalog", "The clip at `index`: false, and `default`, past the end.",
     "public bool TryGetAt(int index, out Animation result) => throw null;"},
    {"AnimationCatalog", "Finds a clip by its exact source name: false, and `default`, for none or several.",
     "public bool TryGetByName(string name, out Animation result) => throw null;"},
    {"Animation", "Its source name.", "public string name => throw null;"},
    {"Animation", "How long it is, in seconds.", "public float duration => throw null;"},
    {"Animation", "The skeleton it was made for, with dynamic bone lookup.", "public Skeleton skeleton => throw null;"},
    {"Animation", "A new Pose of the clip `seconds` in: `Playback.Loop` wraps the time over its duration.",
     "public Pose Sample(float seconds, Playback playback = Playback.Clamp) => throw null;"},
    {"Pose", "The skeleton it's a pose of, with dynamic bone lookup.", "public Skeleton skeleton => throw null;"},
    {"Pose", "Samples `animation` into this pose, reusing its transforms: a clip of another file binds by its bones' "
             "names.",
     "public void Sample(Animation animation, float seconds, Playback playback = Playback.Clamp) => throw null;"},
    {"Pose", "Blends this pose `weight` (0 to 1) of the way towards `other`, a pose of the same skeleton.",
     "public void Blend(Pose other, float weight) => throw null;"},
    {"Pose", "A bone's transform, against its parent's: `pose[head].rotation = ...` changes it.",
     "public ref BoneTransform this[Bone bone] => throw null;"},
    {"Pose", "A bone's accumulated model-space matrix, for sockets.",
     "public global::Unity.Mathematics.float4x4 Model(Bone bone) => throw null;"},
    {"Pose", "Every bone's `Model`, by `bone.index`, in one pass.",
     "public global::System.Collections.Generic.List<global::Unity.Mathematics.float4x4> Models() => throw null;"},
    {"Pose", "Transfers `source`'s motion onto this pose through a prepared map: false, changing nothing, where it "
             "can't.",
     "public bool Retarget(Pose source, RetargetMap mapping) => throw null;"},
    {"BlendShapes", "How many shapes the model has.", "public int count => throw null;"},
    {"BlendShapes", "The shape at `index`: false, and `default`, past the end.",
     "public bool TryGetAt(int index, out BlendShape result) => throw null;"},
    {"BlendShapes", "Finds a shape by its exact source name: false, and `default`, for none or several.",
     "public bool TryGetByName(string name, out BlendShape result) => throw null;"},
    {"BlendShape", "Its source name.", "public string name => throw null;"},
    {"BlendShape", "The file's default weight, which the model's vertices have already.", "public float weight => throw null;"},
    {"HumanoidRig", "A profile discovered from a reference pose: what it can't tell stays inspectable with `GetStatus`.",
     "public static HumanoidRig Auto(Pose referencePose) => throw null;"},
    {"HumanoidRig", "The bone a role is: setting one makes it `Manual`, `default` unmaps it.",
     "public Bone this[HumanoidBone bone] { get => throw null; set => throw null; }"},
    {"HumanoidRig", "How a role was assigned.", "public HumanoidBoneStatus GetStatus(HumanoidBone bone) => throw null;"},
    {"RetargetMap", "Prepares the transfer from an export's skeleton, calibrated by `sourceRig`, to `targetRig`'s.",
     "public static Result<RetargetMap, RetargetError> Create(Skeleton source, HumanoidRig sourceRig, HumanoidRig targetRig) => throw null;"},
    {"RetargetMap", "Bakes a clip onto the target skeleton, `sampleRate` a second, as an ordinary clip. Fails with "
                    "`IOError.InvalidData`.",
     "public Result<Animation, IOError> Bake(Animation source, Skeleton target, float sampleRate = 60) => throw null;"},
    {"RetargetMap", "Bakes every clip of a catalog onto the target skeleton, in order.",
     "public Result<AnimationCatalog, IOError> Bake(AnimationCatalog source, Skeleton target, float sampleRate = 60) => throw null;"},
};

// Draw.SkinnedMesh, whose model and Pose the checker resolves itself (no table lists it): each form for a plain model
// and a contracted one, as C# infers no generic argument through a conversion. A draw and a render target's.
static const struct {
    const char *doc;
    const char *params;
} skinned_draws[] = {
    {"Draws a SkinnedMesh at `transform`, at its authored rest.", "global::Unity.Mathematics.float4x4 transform"},
    {"Draws a SkinnedMesh at `transform`, deformed by `pose` before its vert runs.",
     "global::Unity.Mathematics.float4x4 transform, Pose pose"},
    {"Draws a SkinnedMesh at `transform`, deformed by `pose`, with a texture.",
     "global::Unity.Mathematics.float4x4 transform, Pose pose, Texture texture, Filter filter = default, Wrap wrap = default"},
    {"Draws a SkinnedMesh at `transform`, at its authored rest, with a texture.",
     "global::Unity.Mathematics.float4x4 transform, Texture texture, Filter filter = default, Wrap wrap = default"},
};

// Fills (draw.tide): Draw.Rect and Draw.Shape with a function that colors each pixel, which Gradient's functions are.
// The checker turns them into calls of Tide's own code (DRAW_FILL_RECT), so no table has them.
static const struct {
    const char *doc;
    const char *params;
} fills[] = {
    {"A rectangle at a Rect with round corners, each pixel the color `fill` gives for its place: (0, 0) at the top "
     "left, (1, 1) at the bottom right. A Gradient's functions are such functions.",
     "global::UnityEngine.Rect rect, float radius, global::System.Func<global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
    {NULL, "global::UnityEngine.Rect rect, global::Unity.Mathematics.float4 radii, "
           "global::System.Func<global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
    {"The shape, each pixel the color `fill` gives for its place.",
     "Shape shape, global::System.Func<global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
    {"A rectangle filled by a function that takes the shape's size too, in pixels.",
     "global::UnityEngine.Rect rect, float radius, global::System.Func<global::Unity.Mathematics.float2, "
     "global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
    {NULL, "global::UnityEngine.Rect rect, global::Unity.Mathematics.float4 radii, global::System.Func<global::Unity.Mathematics.float2, "
           "global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
    {"The shape filled by a function that takes its size too.",
     "Shape shape, global::System.Func<global::Unity.Mathematics.float2, global::Unity.Mathematics.float2, global::UnityEngine.Color> fill"},
};

// ---------------------------------------------------------------------------
// The built-in functions (builtins.c)

// What C#'s string (as .NET Standard 2.1, Unity's, has it) and Unity's Rect have already, by name and parameters:
// the lowering maps those, so Tide's aren't declared again
static const char *const csharp_has[] = {
    "string.Contains(string)", "string.Contains(char)", "string.StartsWith(string)", "string.StartsWith(char)",
    "string.EndsWith(string)", "string.EndsWith(char)", "string.IndexOf(string)", "string.IndexOf(char)",
    "string.Substring(int)", "string.Substring(int, int)", "string.ToUpper()", "string.ToLower()", "string.Trim()",
    "string.Replace(string, string)", "string.Replace(char, char)", "string.Split(string)", "string.Split(char)",
    "Rect.Contains(float2)",
};

static bool csharp_has_it(const builtin_signature_info *s)
{
    sb key = {0};
    sb_printf(&key, "%s.%s(", s->owner, s->name);
    for (int i = 0; i < s->argc; i++) sb_printf(&key, "%s%s", i ? ", " : "", s->params[i]);
    sb_put(&key, ")");
    for (size_t i = 0; i < sizeof csharp_has / sizeof csharp_has[0]; i++) {
        if (strcmp(csharp_has[i], key.data) == 0) return true;
    }
    return false;
}

// A default C# can write as a constant: a number, true, false or text
static const char *cs_default(const char *tide, const char *cs_type)
{
    if (!tide) return NULL;
    if (strcmp(tide, "true") == 0 || strcmp(tide, "false") == 0 || tide[0] == '"') return tide;
    const char *p = tide + (tide[0] == '-');
    if (!*p) return NULL;
    for (; *p; p++) {
        if ((*p < '0' || *p > '9') && *p != '.') return NULL;
    }
    if (strcmp(cs_type, "float") == 0 && strchr(tide, '.')) return joined(tide, "f");
    return tide;
}

// The `index`th name of "center, radius, color", or `fallback`
static const char *nth_name(const char *names, const int index, const char *fallback)
{
    const char *p = names;
    for (int i = 0; p && *p; i++) {
        const char *end = strstr(p, ", ");
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        if (i == index) {
            if (!n) return fallback;
            char *out = arena_alloc(n + 1);
            memcpy(out, p, n);
            return out;
        }
        p = end ? end + 2 : NULL;
    }
    return fallback;
}

static void on_signature(void *user, const builtin_signature_info *s)
{
    (void)user;
    const char *owner = s->owner;
    if (strcmp(owner, "Draw") == 0 && strcmp(s->name, "SkinnedMesh") == 0) return; // skinned_draws: written by hand
    for (int i = 0; i < s->argc; i++) {
        if (strcmp(s->params[i], "nothing") == 0) {
            note("%s.%s: the checker resolves its parameters itself, which no C# signature says", owner, s->name);
            return;
        }
    }
    static const char *const csharp_types[] = {"int", "long", "float", "double"};
    for (size_t i = 0; i < sizeof csharp_types / sizeof csharp_types[0]; i++) {
        if (strcmp(owner, csharp_types[i]) == 0) {
            note("%s.%s: C#'s own, which the lowering maps", owner, s->name);
            return;
        }
    }
    if (is_math_type(owner, strlen(owner))) {
        note("%s.%s: a static of Unity.Mathematics' type, which C# can't add to; Unity.Mathematics' own by that name, "
             "where it has one",
             owner, s->name);
        return;
    }
    const bool text = strcmp(owner, "string") == 0, rect = strcmp(owner, "Rect") == 0, color = strcmp(owner, "Color") == 0;
    if ((text || rect) && csharp_has_it(s)) return;

    // Its parameters, and a block after them as C#'s last argument, a lambda
    cs_param params[12];
    int count = 0;
    sb doc = {0};
    if (s->doc) sb_put(&doc, s->doc);
    bool generic = false;
    if (text || rect || color) {
        params[count++] = (cs_param){text ? "string" : rect ? "global::UnityEngine.Rect" : "global::UnityEngine.Color",
                                     text ? "text" : rect ? "rect" : "color", "this ", NULL};
    }
    for (int i = 0; i < s->argc; i++) {
        sb fallback = {0};
        sb_printf(&fallback, "p%d", i);
        cs_param p = {cs_type_of(s->params[i]), nth_name(s->param_names, i, fallback.data), "", NULL};
        if (s->out & (1u << i)) p.mode = "out ";
        else if (s->mut & (1u << i)) p.mode = "ref ";
        if (i >= s->argc - s->optional && s->defaults[i]) {
            p.value = cs_default(s->defaults[i], p.type);
            if (!p.value) {
                p.value = "default";
                sb_printf(&doc, " Left out, `%s` is %s.", p.name, s->defaults[i]);
            }
        }
        generic |= strstr(s->params[i], "<T>") != NULL;
        params[count++] = p;
    }
    // A block is written two ways: as a C# scope, `using (GUILayout.Vertical()) { ... }`, whose body can change `ref`
    // parameters, and as a last lambda, `GUILayout.Vertical(() => { ... })`, which C# can't put after parameters a
    // call can leave out.
    const int scoped = count;
    const bool lambda = s->block && !s->optional;
    if (lambda) params[count++] = (cs_param){"global::System.Action", "block", "", NULL};
    const char *result = cs_type_of(s->result);
    const size_t c_len = strlen(s->c_name);
    if (c_len > 6 && strcmp(s->c_name + c_len - 6, "_begin") == 0) { // Awaited: `await Web.Fetch(url)`
        result = strcmp(result, "void") == 0 ? "TideTask" : joined(joined("TideTask<", result), ">");
    }
    const char *generics = generic ? "<T>" : "";
    const char *constraints = generic ? " where T : struct" : "";

    cs_type *t;
    const bool generator = strcmp(owner, "Random") == 0; // A generator's own: rng.NextInt(6)
    if (text || rect || color) t = static_class(text ? "StringExtensions" : rect ? "RectExtensions" : "ColorExtensions");
    else if (generator) t = find_type("Random");
    else t = static_class(owner);
    if (!s->block || lambda) add_method(t, doc.data, !generator, result, s->name, generics, constraints, params, count);
    if (s->block && strcmp(result, "void") == 0) add_method(t, doc.data, !generator, "Scope", s->name, generics, constraints, params, scoped);
    if (strcmp(owner, "Draw") == 0) { // ...and a render target's, drawing into it: target.Circle(...)
        if (!s->block || lambda) add_method(find_type("RenderTarget"), doc.data, false, result, s->name, generics, constraints, params, count);
        if (s->block && strcmp(result, "void") == 0)
            add_method(find_type("RenderTarget"), doc.data, false, "Scope", s->name, generics, constraints, params, scoped);
    }
}

static void on_componentwise(void *user, const char *name, const int argc, const bool ints, const char *param_names,
                             const char *doc)
{
    (void)user;
    static const char *const floats[] = {"float", "float2", "float3", "float4", "double", "double2", "double3", "double4"};
    static const char *const whole[] = {"int", "int2", "int3", "int4"};
    cs_type *math = static_class("Math");
    for (int k = 0; k < (ints ? 13 : 9); k++) {
        // The floats', then the ints', then a color's: channel by channel, with a number for `t`
        const bool color = k == (ints ? 12 : 8);
        const char *type = color ? "global::UnityEngine.Color" : k < 8 ? cs_type_of(floats[k]) : cs_type_of(whole[k - 8]);
        cs_param params[3];
        for (int i = 0; i < argc; i++) {
            const char *param = nth_name(param_names, i, "x");
            params[i] = (cs_param){color && strcmp(param, "t") == 0 ? "float" : type, param, "", NULL};
        }
        add_method(math, doc, true, type, name, "", "", params, argc);
    }
}

static void on_member(void *user, const char *owner, const char *name, const char *type, const char *doc)
{
    (void)user;
    if (strcmp(owner, "Color") == 0) { // Unity's has the others
        if (strcmp(name, "none") == 0) note("Color.%s: UnityEngine.Color has no `%s`, and C# can't add a static to it", name, name);
        return;
    }
    if (is_math_type(owner, strlen(owner)) || strcmp(owner, "double") == 0) {
        note("%s.%s: a static of a type C# or Unity.Mathematics has, which C# can't add to", owner, name);
        return;
    }
    add_static_value(static_class(owner), doc, cs_type_of(type), name);
}

// ---------------------------------------------------------------------------
// The checker's declarations: Time, Owner, Transform, Session, the events, the enums, the devices, and the types in
// the Tide code it compiles in

static const char *text_of(const str s)
{
    return str_to_cstr(s);
}

static void put_expr(sb *out, const expr *e)
{
    switch (e->kind) {
    case E_INT:
    case E_FLOAT: sb_printf(out, STR_FMT, STR_ARG(e->text)); break;
    case E_BOOL: sb_put(out, e->bool_value ? "true" : "false"); break;
    case E_STRING: sb_printf(out, "\"" STR_FMT "\"", STR_ARG(e->text)); break;
    case E_NAME: sb_printf(out, STR_FMT, STR_ARG(e->name)); break;
    case E_MEMBER:
        put_expr(out, e->object);
        sb_printf(out, "." STR_FMT, STR_ARG(e->member));
        break;
    case E_CALL:
        sb_printf(out, STR_FMT "(", STR_ARG(e->name));
        for (int i = 0; i < e->args.count; i++) {
            if (i) sb_put(out, ", ");
            put_expr(out, e->args.items[i]);
        }
        sb_put(out, ")");
        break;
    default: sb_put(out, "..."); break;
    }
}

// The start of line `line` (from 1) of a file's text
static const char *line_at(const source *src, const int line)
{
    const char *p = src->text;
    for (int i = 1; i < line && p; i++) {
        p = memchr(p, '\n', src->len - (size_t)(p - src->text));
        if (p) p++;
    }
    return p;
}

// What the `//` lines just above a declaration of Tide's own code say, as one paragraph; or what one after a field
// on its line does
static const char *comment_of(const decl *owner, const loc at, const bool after)
{
    if (!owner->unit || !owner->unit->src || !owner->unit->src->text || at.line < 1) return NULL;
    const source *src = owner->unit->src;
    const char *end = src->text + src->len;
    sb out = {0};
    if (after) {
        const char *p = line_at(src, at.line);
        while (p && p < end && *p != '\n' && !(p[0] == '/' && p + 1 < end && p[1] == '/')) p++;
        if (!p || p >= end || *p == '\n') return NULL;
        p += 2;
        while (*p == ' ') p++;
        const char *stop = p;
        while (stop < end && *stop != '\n' && *stop != '\r') stop++;
        sb_putn(&out, p, (size_t)(stop - p));
        return out.data;
    }
    int first = at.line;
    for (int line = at.line - 1; line >= 1; line--) {
        const char *p = line_at(src, line);
        while (p < end && (*p == ' ' || *p == '\t')) p++;
        if (p + 1 >= end || p[0] != '/' || p[1] != '/') break;
        first = line;
    }
    for (int line = first; line < at.line; line++) {
        const char *p = line_at(src, line);
        while (*p == ' ' || *p == '\t') p++;
        p += 2;
        while (*p == ' ') p++;
        const char *stop = p;
        while (stop < end && *stop != '\n' && *stop != '\r') stop++;
        if (out.len) sb_put(&out, " ");
        sb_putn(&out, p, (size_t)(stop - p));
    }
    return out.data;
}

static const char *field_type(const field *f)
{
    return f->type_name.len ? text_of(f->type_name) : type_name(f->type);
}

static void declare_decl(const decl *d)
{
    const char *name = text_of(d->name);
    const char *doc = doc_of(name, NULL);
    if (!doc) doc = comment_of(d, d->at, false);
    const char *marker = d->kind == DECL_COMPONENT ? " : IComponent"
                       : d->kind == DECL_SINGLETON ? " : ISingleton"
                       : d->kind == DECL_EVENT     ? " : IEvent"
                                                   : "";
    sb head = {0};
    if (d->kind == DECL_ENUM) sb_printf(&head, "public enum %s%s%s", name, d->backing.len ? " : " : "", d->backing.len ? text_of(d->backing) : "");
    else sb_printf(&head, "public struct %s%s", name, marker);
    cs_type *t = declare(name, head.data, doc);
    if (d->is_local) t->attrs = "[Local]";

    for (int i = 0; i < d->members.count; i++) {
        const enum_member *m = &d->members.items[i];
        sb_printf(&t->body, "        " STR_FMT " = %lld,\n", STR_ARG(m->name), (long long)m->number);
    }
    for (int i = 0; i < d->fields.count; i++) {
        const field *f = &d->fields.items[i];
        if (f->hidden) continue;
        const char *field_name = text_of(f->name);
        sb field_doc = {0};
        const char *said = doc_of(name, field_name);
        if (!said) said = comment_of(d, f->at, true);
        if (said) sb_put(&field_doc, said);
        if (f->default_value) {
            sb_printf(&field_doc, "%sIts default is `", field_doc.len ? " " : "");
            put_expr(&field_doc, f->default_value);
            sb_put(&field_doc, "`.");
        }
        const char *type = field_type(f);
        if (strchr(type, '[')) sb_printf(&field_doc, "%sIn Tide, `%s`.", field_doc.len ? " " : "", type);
        add_field(t, field_doc.data, cs_type_of(type), field_name);
    }
    for (int i = 0; i < d->properties.count; i++) {
        const property *p = d->properties.items[i];
        if (!p->get) continue;
        separate(t, NULL);
        sb_printf(&t->body, "        public %s %s { get => throw null;%s }\n", cs_type_of(text_of(p->get->return_type_name)),
                  cs_name(text_of(p->name)), p->set ? " set => throw null;" : "");
    }
    for (int i = 0; i < d->methods.count; i++) {
        const decl *m = d->methods.items[i];
        if (m->accessor || m->generic_of || m->is_operator || m->is_interpolate) continue;
        cs_param params[16];
        int count = 0;
        for (int k = 0; k < m->params.count && count < 16; k++) {
            const param *p = &m->params.items[k];
            const char *type = cs_type_of(text_of(p->type_name));
            const char *mode = p->is_out ? "out " : p->mode == PARAM_MUT ? "ref " : "";
            params[count++] = (cs_param){type, text_of(p->name), mode,
                                         p->default_text.len ? cs_default(text_of(p->default_text), type) : NULL};
        }
        add_method(t, comment_of(m, m->at, false), false, cs_type_of(text_of(m->return_type_name)), text_of(m->name), "",
                   "", params, count);
    }
}

// A function of Tide's own code in a namespace, `Gradient.Vertical(top, bottom)`: a static of a class of its name
static void declare_function(const decl *d)
{
    cs_type *t = static_class(text_of(d->unit->ns));
    cs_param params[16];
    int count = 0;
    for (int k = 0; k < d->params.count && count < 16; k++) {
        const param *p = &d->params.items[k];
        params[count++] = (cs_param){cs_type_of(text_of(p->type_name)), text_of(p->name), p->mode == PARAM_MUT ? "ref " : "", NULL};
    }
    add_method(t, comment_of(d, d->at, false), true, cs_type_of(text_of(d->return_type_name)), text_of(d->name), "", "",
               params, count);
}

static bool add_source(program *prog, const char *path, const char *text, const size_t len)
{
    source *src = NEW(source);
    src->path = path;
    src->text = text;
    src->len = len;
    diag_add_source(src);
    token *toks = lex(src);
    return toks && parse_file(prog, src, toks, false);
}

static bool from_prelude(const decl *d)
{
    if (!d->unit || !d->unit->src || !d->unit->src->path) return false;
    const char *path = d->unit->src->path;
    return strcmp(path, WEB_PRELUDE_PATH) == 0 || strcmp(path, STORAGE_PRELUDE_PATH) == 0 || strcmp(path, DRAW_PRELUDE_PATH) == 0
        || strcmp(path, BAKED_PRELUDE_PATH) == 0;
}

// What's checked: a program that uses what the engine leaves out of a game that doesn't (Time's seed and maxRewind;
// the animation types, made where a game names them), and Tide's own code for requests, the server's store, fills
// and baked poses
static program *checked_program(void)
{
    static const char game[] =
        "scene TideCSharpApiMain { }\nsettings { startScene = TideCSharpApiMain; }\ncomponent TideCSharpApiSeeded { Random random; }\n"
        "system TideCSharpApiRewind(Time time) { Debug.Log($\"{time.maxRewind}\"); }\n"
        "struct TideCSharpApiSkinned { HumanoidRig rig; RetargetMap map; BlendShape shape; }\n";
    diag_reset();
    diag_phase(NULL);
    program *prog = program_new();
    size_t len;
    bool ok = add_source(prog, "<tide-csharp-api>", game, sizeof game - 1);
    const char *web = web_prelude(&len);
    ok = ok && add_source(prog, WEB_PRELUDE_PATH, web, len);
    const char *store = storage_prelude(STORAGE_PRELUDE_LOADED | STORAGE_PRELUDE_LISTED, &len);
    ok = ok && add_source(prog, STORAGE_PRELUDE_PATH, store, len);
    const char *fills_text = draw_prelude(&len);
    ok = ok && add_source(prog, DRAW_PRELUDE_PATH, fills_text, len);
    const char *baked = baked_prelude(&len);
    ok = ok && add_source(prog, BAKED_PRELUDE_PATH, baked, len);
    return ok && check(prog) ? prog : NULL;
}

// ---------------------------------------------------------------------------

static void declare_settings(void)
{
    cs_type *t = declare("SettingsAttribute", "public sealed class SettingsAttribute : global::System.Attribute",
                         doc_of("SettingsAttribute", NULL));
    t->attrs = "[global::System.AttributeUsage(global::System.AttributeTargets.Assembly)]";
    int count;
    const setting *settings = settings_list(&count);
    for (int i = 0; i < count; i++) {
        const setting *s = &settings[i];
        const char *type = s->kind == TY_INT ? "int" : s->kind == TY_FLOAT ? "float" : s->kind == TY_BOOL ? "bool"
                         : s->kind == TY_STRING ? "string" : "global::System.Type"; // startScene names a declaration
        if (s->kind == TY_ENUM) { // One of the engine's enums, as its default names it: Prediction.Rollback
            const char *dot = strchr(s->otherwise, '.');
            char *name = arena_alloc(dot ? (size_t)(dot - s->otherwise) + 1 : 4);
            if (dot) memcpy(name, s->otherwise, (size_t)(dot - s->otherwise));
            type = name;
        }
        sb doc = {0};
        sb_printf(&doc, "%s Without it: %s.", s->doc, s->otherwise);
        add_field(t, doc.data, type, s->name);
    }
}

static void write_type(sb *out, const cs_type *t)
{
    put_doc(out, "    ", t->doc);
    if (t->attrs) sb_printf(out, "    %s\n", t->attrs);
    const size_t head = strlen(t->head);
    if (head && t->head[head - 1] == ';') {
        sb_printf(out, "    %s\n", t->head);
        return;
    }
    sb_printf(out, "    %s\n    {\n", t->head);
    if (t->body.len) sb_put(out, t->body.data);
    sb_put(out, "    }\n");
}

bool csharp_api_write(const char *path)
{
    program *prog = checked_program();
    if (!prog) {
        fprintf(stderr, "tidec: the built-ins didn't check, so their C# can't be written\n");
        return false;
    }

    declare_settings();
    // The checker's enums, then its other declarations, the devices, and the types of Tide's own code
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < prog->decls.count; i++) {
            const decl *d = prog->decls.items[i];
            if (!d->builtin || (d->kind == DECL_ENUM) != (pass == 0)) continue;
            if (d->kind != DECL_ENUM && d->kind != DECL_COMPONENT && d->kind != DECL_SINGLETON && d->kind != DECL_EVENT
                && d->kind != DECL_STRUCT)
                continue;
            if (str_eq_c(d->name, "Samples") || starts_with(d->name, "tide_") || d->callable || d->generated_callable) continue;
            declare_decl(d);
        }
    }
    for (int i = 0; i < prog->records.count; i++) {
        const decl *d = prog->records.items[i];
        if (!d->array_of) declare_decl(d);
    }
    declare_decl(prog->instance);
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (!from_prelude(d) || starts_with(d->name, "Tide") || d->callable || d->generated_callable) continue;
        if (d->kind == DECL_STRUCT || d->kind == DECL_EVENT) declare_decl(d);
    }
    // The animation types, made where a game names them (skinned_types.inc): their visible fields here, their
    // operations by hand below. A model's own (SkinnedMesh<V>) are the generic forms'.
    for (int i = 0; i < prog->skinned_types.count; i++) {
        const decl *d = prog->skinned_types.items[i];
        if (d->skin_kind != SKIN_MESH) declare_decl(d);
    }
    declare("Skeleton<T>", "public struct Skeleton<T>", doc_of("Skeleton<T>", NULL));

    // The types (types.c), but numbers, vectors and Unity's, and Entity and PlayerID, which Tide.cs has
    type_kind kind;
    for (int i = 0; builtin_type_at(i, &kind); i++) {
        const char *name = builtin_type_at(i, &kind);
        if (strchr(name, '.') || is_math_type(name, strlen(name)) || kind <= TY_LONG || kind == TY_FLOAT
            || kind == TY_DOUBLE || kind == TY_COLOR || kind == TY_RECT || kind == TY_ENTITY || kind == TY_PLAYER)
            continue;
        declare(name, joined("public partial struct ", name), doc_of(name, NULL));
    }
    declare("DrawList", "public struct DrawList", doc_of("DrawList", NULL));
    for (int i = 0; generic_form_at(i); i++) {
        const generic_form *g = generic_form_at(i);
        if (strcmp(g->name, "List") == 0 || strcmp(g->name, "Map") == 0 || strcmp(g->name, "Set") == 0
            || strcmp(g->name, "Task") == 0 || strcmp(g->name, "LocalTask") == 0)
            continue;
        // SkinnedMesh's second is optional ("an optional ... struct"): both are declared
        const bool optional = g->arity == 2 && g->hints[1] && strstr(g->hints[1], "optional");
        for (int arity = optional ? 1 : g->arity; arity <= g->arity; arity++) {
            sb name = {0}, head = {0};
            sb_printf(&name, "%s<", g->name);
            sb wheres = {0};
            for (int k = 0; k < arity; k++) {
                const char *param = g->args[k] == GENERIC_VERTEX ? "V" : "T";
                sb_printf(&name, "%s%s", k ? ", " : "", param);
                if (g->args[k] == GENERIC_VERTEX || g->args[k] == GENERIC_CELL) sb_printf(&wheres, " where %s : struct", param);
            }
            sb_put(&name, ">");
            sb_printf(&head, "public partial struct %s%s", name.data, wheres.len ? wheres.data : "");
            declare(name.data, head.data, doc_of(name.data, NULL));
        }
    }
    declare("World", "public struct World", doc_of("World", NULL));
    declare("EditBlock<T>", "public delegate void EditBlock<T>(ref T value) where T : struct, IComponent;", doc_of("EditBlock<T>", NULL));
    // TideTask and TideTask<T> are the C# spelling's own, with their async builder (Runtime/Api/Tide.Language.cs):
    // Wait's and the other awaitable calls return them.

    // The functions and constants, Math's own first, then Tide's code's in namespaces (Gradient), then the calls the
    // checker takes by name
    builtin_each_componentwise(on_componentwise, NULL);
    builtin_each_signature(on_signature, NULL);
    builtin_each_member(on_member, NULL);
    for (size_t i = 0; i < sizeof fills / sizeof fills[0]; i++) {
        sb code = {0};
        sb_printf(&code, "public static void %s(%s) => throw null;", i < 2 || i == 3 || i == 4 ? "Rect" : "Shape", fills[i].params);
        add_code(static_class("Draw"), fills[i].doc, code.data);
        sb target = {0};
        sb_printf(&target, "public void %s(%s) => throw null;", i < 2 || i == 3 || i == 4 ? "Rect" : "Shape", fills[i].params);
        add_code(find_type("RenderTarget"), fills[i].doc, target.data);
    }
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (from_prelude(d) && d->kind == DECL_FUNCTION && d->unit->ns.len && !starts_with(d->unit->ns, "Tide")) declare_function(d);
    }
    for (size_t i = 0; i < sizeof hand_members / sizeof hand_members[0]; i++) {
        cs_type *t = find_type(hand_members[i].owner);
        if (!t) t = static_class(hand_members[i].owner);
        add_code(t, hand_members[i].doc, hand_members[i].code);
    }
    for (size_t i = 0; i < sizeof skinned_draws / sizeof skinned_draws[0]; i++) {
        for (int contracted = 0; contracted < 2; contracted++) {
            const char *model = contracted ? "SkinnedMesh<V, T> model" : "SkinnedMesh<V> model";
            const char *generics = contracted ? "<V, T>" : "<V>";
            const char *wheres = contracted ? " where V : struct where T : struct" : " where V : struct";
            sb draw = {0}, target = {0};
            sb_printf(&draw, "public static void SkinnedMesh%s(%s, %s)%s => throw null;", generics, model, skinned_draws[i].params, wheres);
            sb_printf(&target, "public void SkinnedMesh%s(%s, %s)%s => throw null;", generics, model, skinned_draws[i].params, wheres);
            add_code(static_class("Draw"), contracted ? NULL : skinned_draws[i].doc, draw.data);
            add_code(find_type("RenderTarget"), contracted ? NULL : skinned_draws[i].doc, target.data);
        }
    }
    // Tide's own verts and frags, as a draw names them: `Draw.Instanced(mesh, items, TideShaders.BakedSkin, Lit, poses)`.
    // A game's are the generated TideShaders of its namespace, which C# finds first there: `Tide.TideShaders.BakedSkin`.
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (!from_prelude(d) || d->kind != DECL_SHADER || d->is_compute || !d->params.count || starts_with(d->name, "Tide")) continue;
        cs_type *t = declare("TideShaders", "public static partial class TideShaders", doc_of("TideShaders", NULL));
        sb code = {0};
        sb_printf(&code, "public static %s<%s> %s => default;", d->is_frag ? "FragShader" : "VertShader",
                  cs_type_of(text_of(d->params.items[0].type_name)), text_of(d->name));
        add_code(t, comment_of(d, d->at, false), code.data);
    }
    note("Shaders: their own (Pixel, PlacedVertex, Invocation, GPU.Run, Draw.Blit and the draws that name a vert or a "
         "frag) wait for shaders in C#, step 3");
    note("Task<T>, LocalTask<T>: async functions' handles wait for the async design (Open); awaited calls give a TideTask");
    note("string.FromBytes: a static of C#'s string, which C# can't add to");
    note("Entity: written by hand in Tide.cs, with Match");

    sb out = {0};
    sb_put(&out, "// <auto-generated>\n"
                 "// Tide's built-ins as C#, written by `tidec --csharp-api` from the compiler's own tables. Don't edit it:\n"
                 "// run `tidec --csharp-api <this file>` again. The lowering reads these declarations; nothing runs their bodies.\n"
                 "// </auto-generated>\n\nnamespace Tide\n{\n");
    for (int i = 0; i < cs_type_count; i++) {
        if (i) sb_put(&out, "\n");
        write_type(&out, &cs_types[i]);
    }
    sb_put(&out, "\n    // Not declared here, and why:\n");
    if (not_declared.len) sb_put(&out, not_declared.data);
    sb_put(&out, "}\n");

    FILE *f = fopen(path, "wb");
    if (!f || fwrite(out.data, 1, out.len, f) != out.len || fclose(f) != 0) {
        fprintf(stderr, "tidec: can't write '%s'; check the folder exists and can be written\n", path);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// tidec --csharp-data: what the files declare, as the C# game C# outside Unity compiles against (tide-cs --tide):
// csharp_data.h's data structs and enums, as tide unity writes them into com.tide.game, and the functions, which
// Unity's C# doesn't call yet: the statics of a class of each namespace's last name (`Tide.Game.Box3D.Box3D`), or of
// the namespace's struct of that name, so `using Tide.Game.Box3D;` makes `Box3D.Raycast(...)` read as Tide writes it.

static void sb_out(void *user, const char *s, const size_t n)
{
    sb_putn(user, s, n);
}

// Declared in a file given, not by Tide (its built-ins and preludes)
static bool given(const decl *d)
{
    return !d->builtin && d->unit && d->unit->src && d->unit->src->path && d->unit->src->path[0] != '<';
}

static const char *data_kind(const decl *d)
{
    switch (d->kind) {
    case DECL_COMPONENT: return d->is_scene ? "scene" : "component";
    case DECL_SINGLETON: return "singleton";
    case DECL_EVENT: return "event";
    case DECL_INPUT: return "input";
    case DECL_STRUCT: return d->generic_of || d->callable || d->generated_callable ? NULL : "struct";
    default: return NULL;
    }
}

// Its name with its namespace, as the checker's types name it
static const char *full_name_of(const decl *d)
{
    return text_of(d->qualified.len ? d->qualified : d->name);
}

static bool named_n(const char *name, const char *tide, const size_t n)
{
    return strlen(name) == n && memcmp(name, tide, n) == 0;
}

// Whether a function's type has a `mut` parameter, which C#'s Func and Action can't say
static bool memmem_mut(const char *tide, const size_t n)
{
    for (size_t i = 0; i + 4 <= n; i++) {
        if (memcmp(tide + i, "mut ", 4) == 0 && (i == 0 || tide[i - 1] == '<' || tide[i - 1] == ' ')) return true;
    }
    return false;
}

static char *malloc_copy(const char *s)
{
    const size_t n = strlen(s);
    char *c = malloc(n + 1);
    if (!c) abort();
    memcpy(c, s, n + 1);
    return c;
}

// The C# of a type the files or Tide name (csharp_named): a type of the files' is its data struct or enum; Tide's own
// is Tide.Api's; a model, a mesh, a GPU list or a task is Tide.Api's generic of its arguments' C#
static char *data_named(void *user, const char *tide, const size_t n)
{
    const program *prog = user;
    const char *lt = memchr(tide, '<', n);
    if (lt && tide[n - 1] == '>') {
        static const char *const forms[][2] = {
            {"Mesh", "global::Tide.Mesh"}, {"SkinnedMesh", "global::Tide.SkinnedMesh"}, {"GPUList", "global::Tide.GPUList"},
            {"Asset", "global::Tide.Asset"}, {"Task", "global::Tide.TideTask"},
            {"LocalTask", "global::Tide.TideTask"},
        };
        const size_t base = (size_t)(lt - tide);
        const char *cs = NULL;
        for (size_t i = 0; i < sizeof forms / sizeof forms[0] && !cs; i++) {
            if (named_n(forms[i][0], tide, base)) cs = forms[i][1];
        }
        // A function's type: C#'s Func, or its Action where the last is `void`; none with a `mut` parameter here
        const bool function = named_n("Func", tide, base);
        const bool action = function && n >= 6 && memcmp(tide + n - 6, " void>", 6) == 0;
        if (function) cs = action ? "global::System.Action" : "global::System.Func";
        if (function && (memmem_mut(tide, n) || (action && memchr(tide, ',', n) == NULL))) {
            return action && !memmem_mut(tide, n) ? malloc_copy("global::System.Action") : NULL;
        }
        if (!cs) return NULL;
        sb out = {0};
        sb_printf(&out, "%s<", cs);
        int depth = 0;
        size_t start = base + 1;
        for (size_t i = base + 1; i < n; i++) {
            const bool end = i + 1 == n;
            if (!end && (tide[i] == '<' || tide[i] == '[')) depth++;
            else if (!end && (tide[i] == '>' || tide[i] == ']')) depth--;
            if (!end && !(tide[i] == ',' && depth == 0)) continue;
            if (end && action) break; // An Action's `void`
            int length = 0;
            char *arg = csharp_data_type(tide + start, i - start, data_named, user, &length);
            if (!arg) return NULL;
            sb_printf(&out, "%s%s", start > base + 1 ? ", " : "", arg);
            free(arg);
            start = i + 1;
        }
        sb_put(&out, ">");
        return malloc_copy(out.data);
    }
    if (n && tide[n - 1] == '?') { // T?: C#'s own
        int length = 0;
        char *inner = csharp_data_type(tide, n - 1, data_named, user, &length);
        if (!inner) return NULL;
        sb out = {0};
        sb_printf(&out, "%s?", inner);
        free(inner);
        return malloc_copy(out.data);
    }
    if (is_math_type(tide, n)) { // Unity.Mathematics' others: int4, bool2, double3, float3x3...
        sb out = {0};
        sb_printf(&out, "global::Unity.Mathematics.%.*s", (int)n, tide);
        return malloc_copy(out.data);
    }
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if ((!data_kind(d) && d->kind != DECL_ENUM) || !named_n(full_name_of(d), tide, n)) continue;
        if (given(d)) return csharp_data_full("global::Tide.Game", full_name_of(d));
        if (d->builtin) break;
        return NULL;
    }
    // Tide's own: its structs, records and enums, and its types (types.c), which Tide.Api declares by their names
    bool builtin = false;
    for (int i = 0; i < prog->decls.count && !builtin; i++) {
        const decl *d = prog->decls.items[i];
        builtin = d->builtin && named_n(full_name_of(d), tide, n);
    }
    for (int i = 0; i < prog->structs.count && !builtin; i++) {
        builtin = prog->structs.items[i]->builtin && named_n(full_name_of(prog->structs.items[i]), tide, n);
    }
    for (int i = 0; i < prog->records.count && !builtin; i++) builtin = named_n(full_name_of(prog->records.items[i]), tide, n);
    type_kind kind;
    for (int i = 0; builtin_type_at(i, &kind) && !builtin; i++) {
        const char *name = builtin_type_at(i, &kind);
        builtin = !strchr(name, '.') && named_n(name, tide, n);
    }
    builtin = builtin || named_n("World", tide, n) || named_n("DrawList", tide, n); // Tide.Api's by hand
    if (!builtin || memchr(tide, '.', n)) return NULL;
    sb out = {0};
    sb_printf(&out, "global::Tide.%.*s", (int)n, tide);
    return malloc_copy(out.data);
}

static char *data_type_of(const program *prog, const type t, int *length);

// A function's type (`Func<float2, Color>`) as C#'s Func, or its Action where it returns nothing; NULL for one with a
// `mut` parameter, which takes a delegate of its own (data_delegate)
static char *callable_cs(const program *prog, const decl *d)
{
    if (d->call_mut) return NULL;
    const int count = d->call_types.count;
    const bool action = count == 0 || d->call_types.items[count - 1].kind == TY_VOID;
    if (action && count <= 1) return malloc_copy("global::System.Action");
    sb out = {0};
    sb_put(&out, action ? "global::System.Action<" : "global::System.Func<");
    for (int i = 0; i < count - (action ? 1 : 0); i++) {
        int length = 0;
        char *cs = data_type_of(prog, d->call_types.items[i], &length);
        if (!cs) return NULL;
        sb_printf(&out, "%s%s", i ? ", " : "", cs);
        free(cs);
    }
    sb_put(&out, ">");
    return malloc_copy(out.data);
}

static char *data_type_of(const program *prog, const type t, int *length)
{
    *length = 0;
    if (t.kind == TY_STRUCT && t.decl->callable) return callable_cs(prog, t.decl);
    const char *tide = type_name(t);
    return csharp_data_type(tide, strlen(tide), data_named, (void *)prog, length);
}

// A constant's value as numbers, for a [Default]: a number, its negation, a vector's or a color's constructor of them,
// or quaternion.identity. False for anything else (a constant's name, another member: no [Default] is written).
static bool numbers_of(const expr *e, double *out, int *count, const int most)
{
    if (!e) return false;
    if (e->kind == E_INT || e->kind == E_FLOAT) {
        if (*count == most) return false;
        out[(*count)++] = e->kind == E_INT ? (double)e->int_value : e->is_degrees ? (double)e->float_value : strtod(text_of(e->text), NULL);
        return true;
    }
    if (e->kind == E_UNARY && e->op == T_MINUS) {
        const int at = *count;
        if (!numbers_of(e->lhs, out, count, most) || *count != at + 1) return false;
        out[at] = -out[at];
        return true;
    }
    if (e->kind == E_MEMBER && e->object && e->object->kind == E_NAME && str_eq_c(e->object->name, "quaternion")
        && str_eq_c(e->member, "identity") && *count + 4 <= most) {
        for (int i = 0; i < 4; i++) out[(*count)++] = i == 3;
        return true;
    }
    if (e->kind == E_CALL && (str_eq_c(e->name, "float2") || str_eq_c(e->name, "float3") || str_eq_c(e->name, "float4")
                              || str_eq_c(e->name, "Color"))) {
        for (int i = 0; i < e->args.count; i++) {
            if (!numbers_of(e->args.items[i], out, count, most)) return false;
        }
        return true;
    }
    return false;
}

// What a field's [Default(...)] says, from its declared default, as tide unity writes it from the default's bytes
// (unity_code.c, data_default): numbers, bools, vectors and colors that aren't zero; NULL for none
static const char *data_initial(const field *f)
{
    if (!f->default_value) return NULL;
    const expr *e = f->default_value;
    const type_kind kind = f->type.kind;
    if (kind == TY_BOOL) return e->kind == E_BOOL && e->bool_value ? "true" : NULL;
    double v[4];
    int count = 0;
    const int wanted = kind == TY_INT || kind == TY_BYTE || kind == TY_FLOAT ? 1 : kind == TY_FLOAT2 ? 2 : kind == TY_FLOAT3 ? 3
                     : kind == TY_FLOAT4 || kind == TY_COLOR || kind == TY_QUATERNION ? 4 : 0;
    if (!wanted || !numbers_of(e, v, &count, 4)) return NULL;
    if (count == 1 && wanted > 1) { // A splat: float3(1)
        for (int i = 1; i < wanted; i++) v[i] = v[0];
        count = wanted;
    }
    if (kind == TY_COLOR && count == 3) v[count++] = 1; // Color(r, g, b): alpha 1
    if (count != wanted) return NULL;
    bool zero = true;
    for (int i = 0; i < count; i++) zero = zero && v[i] == 0;
    if (zero) return NULL;
    sb out = {0};
    for (int i = 0; i < count; i++) {
        if (kind == TY_INT || kind == TY_BYTE) {
            sb_printf(&out, "%d", (int)v[i]);
            continue;
        }
        char number[40];
        csharp_data_float(number, sizeof number, (float)v[i]);
        sb_printf(&out, "%s%s", i ? ", " : "", number);
    }
    return out.data;
}

// Where a declaration is, as its summary names it: a package's file by its package, the others as given
static const char *data_file(const decl *d)
{
    const source *src = d->unit->src;
    if (!src->package) return src->path;
    const char *base = src->path;
    for (const char *p = src->path; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    sb out = {0};
    sb_printf(&out, "the %s package's %s", src->package, base);
    return out.data;
}

// `public delegate void Name(ref T p0, U p1);` of a function's type with a `mut` parameter, which C#'s Func can't say;
// NULL for a type C# has none of here
static const char *delegate_of(const program *prog, const decl *callable, const char *name, const char *indent)
{
    const int count = callable->call_types.count;
    int length = 0;
    const type result = count ? callable->call_types.items[count - 1] : (type){TY_VOID, NULL};
    char *returns = result.kind == TY_VOID ? malloc_copy("void") : data_type_of(prog, result, &length);
    if (!returns) return NULL;
    sb line = {0};
    sb_printf(&line, "%spublic delegate %s %s(", indent, returns, name);
    free(returns);
    for (int i = 0; i < count - 1; i++) {
        char *cs = data_type_of(prog, callable->call_types.items[i], &length);
        if (!cs) return NULL;
        sb_printf(&line, "%s%s%s p%d", i ? ", " : "", callable->call_mut & (1u << i) ? "ref " : "", cs, i);
        free(cs);
    }
    sb_put(&line, ");\n");
    return line.data;
}

static void put_data_struct(const csharp_out *o, const program *prog, const decl *d)
{
    sb nested = {0};
    const int most = d->fields.count + (d->local_part ? d->local_part->fields.count : 0);
    csharp_data_field *fields = arena_alloc(sizeof *fields * (size_t)(most + 1));
    int count = 0;
    for (int local = 0; local < 2; local++) { // The match's fields, then the local part's, as a schema has them
        const decl *part = local ? d->local_part : d;
        for (int i = 0; part && i < part->fields.count; i++) {
            const field *f = &part->fields.items[i];
            if (f->hidden || (!local && f->is_local)) continue;
            int length = 0;
            char *cs = data_type_of(prog, f->type, &length);
            if (!cs && f->type.kind == TY_STRUCT && f->type.decl->callable && f->type.decl->call_mut) {
                // A function with a `mut` parameter: a delegate of the struct's, `CoverageFunction`
                sb name = {0};
                sb_printf(&name, "%c" STR_FMT "Function", (char)(f->name.ptr[0] & ~0x20), f->name.len - 1, f->name.ptr + 1);
                const char *line = delegate_of(prog, f->type.decl, name.data, "        ");
                if (line) {
                    sb_put(&nested, line);
                    cs = malloc_copy(name.data);
                }
            }
            if (!cs) continue;
            fields[count++] = (csharp_data_field){
                .name = text_of(f->name),
                .cs = cs,
                .length = length,
                .doc = local ? NULL : outline_doc(d->unit->src, f->at, true),
                .initial = data_initial(f),
                .local = local == 1,
            };
        }
    }
    const char *kind = data_kind(d);
    const bool scene = strcmp(kind, "scene") == 0; // tide unity's summaries are of the other kinds
    const csharp_data_struct s = {
        .name = full_name_of(d),
        .kind = kind,
        .local = d->is_local,
        .doc = scene ? NULL : outline_doc(d->unit->src, d->at, false),
        .file = scene ? NULL : data_file(d),
        .fields = fields,
        .field_count = count,
        .nested = nested.data,
    };
    csharp_data_put_struct(o, &s);
    for (int i = 0; i < count; i++) free((char *)fields[i].cs);
}

static void put_data_enum(const csharp_out *o, const decl *d)
{
    const char *name = full_name_of(d);
    const char *dot = strrchr(name, '.');
    sb ns = {0}, cs = {0};
    const csharp_out to_ns = {sb_out, &ns}, to_cs = {sb_out, &cs};
    for (const char *part = name; dot && part < dot + 1;) {
        const char *next = strchr(part, '.');
        if (ns.len) csharp_put(&to_ns, ".");
        csharp_data_word(&to_ns, part, (size_t)(next - part));
        part = next + 1;
    }
    csharp_data_word(&to_cs, dot ? dot + 1 : name, strlen(dot ? dot + 1 : name));
    const int count = d->members.count;
    const char **ids = arena_alloc(sizeof *ids * (size_t)(count + 1));
    const char **docs = arena_alloc(sizeof *docs * (size_t)(count + 1));
    int *values = arena_alloc(sizeof *values * (size_t)(count + 1));
    bool any = false;
    for (int k = 0; k < count; k++) {
        const enum_member *m = &d->members.items[k];
        sb id = {0};
        const csharp_out to_id = {sb_out, &id};
        csharp_data_word(&to_id, m->name.ptr, (size_t)m->name.len);
        ids[k] = id.data;
        values[k] = (int)m->number;
        docs[k] = outline_doc(d->unit->src, m->at, true);
        any = any || docs[k];
    }
    const csharp_data_enum e = {
        .name = name,
        .ns = ns.len ? ns.data : NULL,
        .cs = cs.data,
        .doc = outline_doc(d->unit->src, d->at, false),
        .file = data_file(d),
        .count = count,
        .ids = ids,
        .values = values,
        .docs = any ? docs : NULL,
    };
    csharp_data_put_enum(o, &e);
}

// A delegate of a function's type with a `mut` parameter, which C#'s Func can't say, for parameter `p` of function `d`:
// `public delegate void BurstInitialize(ref Particle p0, ref Random p1);` into `delegates`, its name returned; NULL for
// a type C# has none of
static const char *data_delegate(const program *prog, const decl *d, const param *p, sb *delegates)
{
    sb name = {0};
    sb_printf(&name, STR_FMT "%c" STR_FMT, STR_ARG(d->name), p->name.len ? (char)(p->name.ptr[0] & ~0x20) : 'F',
              p->name.len ? p->name.len - 1 : 0, p->name.len ? p->name.ptr + 1 : "");
    const char *line = delegate_of(prog, p->type.decl, name.data, "        ");
    if (!line) return NULL;
    if (!delegates->data || !strstr(delegates->data, line)) sb_put(delegates, line);
    return name.data;
}

// A function's C# declaration, or NULL where a parameter or its result has no C# here; the delegates its parameters
// take go into `delegates`
static const char *data_function(const program *prog, const decl *d, sb *delegates)
{
    int length = 0;
    const char *result = "void";
    if (d->return_type.kind != TY_VOID) {
        result = data_type_of(prog, d->return_type, &length);
        if (!result) return NULL;
    }
    if (d->fails.kind != TY_VOID && d->fails.kind != TY_ERROR) {
        char *error = data_type_of(prog, d->fails, &length);
        if (!error) return NULL;
        sb failable = {0};
        if (strcmp(result, "void") == 0) sb_printf(&failable, "global::Tide.Result<%s>", error);
        else sb_printf(&failable, "global::Tide.Result<%s, %s>", result, error);
        free(error);
        result = failable.data;
    }
    if (d->is_async) {
        sb task = {0};
        if (strcmp(result, "void") == 0) sb_put(&task, "global::Tide.TideTask");
        else sb_printf(&task, "global::Tide.TideTask<%s>", result);
        result = task.data;
    }
    sb line = {0};
    const csharp_out to_line = {sb_out, &line};
    sb_printf(&line, "        public static %s ", result);
    csharp_data_word(&to_line, d->name.ptr, (size_t)d->name.len);
    sb_put(&line, "(");
    for (int k = 0; k < d->params.count; k++) {
        const param *p = &d->params.items[k];
        const bool delegate = p->type.kind == TY_STRUCT && p->type.decl->callable && p->type.decl->call_mut;
        const char *own = delegate ? data_delegate(prog, d, p, delegates) : NULL;
        char *cs = own ? malloc_copy(own) : delegate ? NULL : data_type_of(prog, p->type, &length);
        if (!cs) return NULL;
        sb_printf(&line, "%s%s%s ", k ? ", " : "", p->is_out ? "out " : p->mode == PARAM_MUT ? "ref " : "", cs);
        csharp_data_word(&to_line, p->name.ptr, (size_t)p->name.len);
        if (p->default_text.len) {
            const char *value = cs_default(text_of(p->default_text), cs);
            sb_printf(&line, " = %s", value ? value : "default");
        }
        free(cs);
    }
    sb_put(&line, ") => throw null;\n");
    return line.data;
}

// A namespace's functions, in its class: the statics of `Tide.Game.Box3D.Box3D` (or of the namespace's struct of its
// last name), `Tide.Game.Functions` for the global namespace's
static void put_data_functions(const csharp_out *o, const program *prog, const str ns)
{
    const char *space = ns.len ? text_of(ns) : "";
    const char *dot = strrchr(space, '.');
    const char *last = ns.len ? dot ? dot + 1 : space : "Functions";
    // A struct of the namespace's that has the class's name takes its functions as statics
    bool structure = false;
    for (int i = 0; i < prog->decls.count && !structure; i++) {
        const decl *d = prog->decls.items[i];
        structure = given(d) && data_kind(d) && str_eq(d->unit->ns, ns) && str_eq_c(d->name, last);
    }
    char *full = csharp_data_full("Tide.Game", space);
    csharp_put(o, "namespace ");
    csharp_put(o, ns.len ? full : "Tide.Game");
    free(full);
    csharp_put(o, "\n{\n");
    csharp_put(o, structure ? "    public partial struct " : "    public static partial class ");
    csharp_data_word(o, last, strlen(last));
    csharp_put(o, "\n    {\n");
    sb delegates = {0};
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (!given(d) || d->kind != DECL_FUNCTION || !str_eq(d->unit->ns, ns) || d->is_operator) continue;
        const size_t had = delegates.len;
        const char *line = data_function(prog, d, &delegates);
        if (delegates.len > had) csharp_put(o, delegates.data + had);
        if (!line) {
            csharp_put(o, "        // ");
            csharp_data_word(o, d->name.ptr, (size_t)d->name.len);
            csharp_put(o, ": a parameter or its result is of a type C# has none of here\n");
            continue;
        }
        csharp_data_summary(o, "        ", outline_doc(d->unit->src, d->at, false), NULL);
        csharp_put(o, line);
    }
    csharp_put(o, "    }\n}\n");
}

void csharp_data_print(const program *prog, sb *out)
{
    const csharp_out o = {sb_out, out};
    csharp_put(&o, "// <auto-generated>\n// What Tide files declare, as C# for game C# outside Unity: written by `tidec --csharp-data` "
                   "(csharp_data.h).\n// </auto-generated>\n#pragma warning disable\n");
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (!given(d)) continue;
        if (d->kind == DECL_ENUM) put_data_enum(&o, d);
        else if (data_kind(d)) put_data_struct(&o, prog, d);
    }
    // Each namespace's functions, in the order they're first declared
    VEC(str) spaces = {0};
    for (int i = 0; i < prog->decls.count; i++) {
        const decl *d = prog->decls.items[i];
        if (!given(d) || d->kind != DECL_FUNCTION || d->is_operator) continue;
        bool seen = false;
        for (int k = 0; k < spaces.count && !seen; k++) seen = str_eq(spaces.items[k], d->unit->ns);
        if (seen) continue;
        vec_push(spaces, d->unit->ns);
        put_data_functions(&o, prog, d->unit->ns);
    }
}
