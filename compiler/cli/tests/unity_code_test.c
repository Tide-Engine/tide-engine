// The game's C# for Unity (unity_code.h): the Sample's Packages/com.tide.game, which tide unity wrote from its
// schema.json there and the outline of its declarations (tests/unity_sample/outline.json: the Sample's
// Library/Tide/outline.json cut to Bounce.tide's types, copied again when their docs change), is what it writes
// again, and a component's script GUID is its name's.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sys.h"
#include "tide_test.h"
#include "unity_code.h"

// Whether two files hold one text, whichever line endings a checkout gave them.
static bool same_text(const char *a_path, const char *b_path)
{
    size_t a_size = 0, b_size = 0;
    char *a = sys_read_file(a_path, &a_size), *b = sys_read_file(b_path, &b_size);
    bool same = a && b;
    size_t i = 0, k = 0;
    while (same && (i < a_size || k < b_size)) {
        if (i < a_size && a[i] == '\r') i++;
        else if (k < b_size && b[k] == '\r') k++;
        else if (i < a_size && k < b_size && a[i] == b[k]) i++, k++;
        else same = false;
    }
    if (!same) printf("    %s differs from %s\n", a_path, b_path);
    free(a);
    free(b);
    return same;
}

TIDE_TEST(unity_code_writes_the_samples_package)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], from[1024], to[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_code_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(from, sizeof from, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(from, &size);
    TIDE_REQUIRE(schema != NULL);
    size_t outline_size = 0;
    char *outline = sys_read_file(TIDE_UNITY_SAMPLE_OUTLINE, &outline_size);
    TIDE_REQUIRE(outline != NULL);
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, NULL, 0));
    free(schema);
    static const char *const files[] = {
        "TideGame.cs", "TideGame.cs.meta", "TideGameData.cs", "TideGameData.cs.meta", "components.json", "Components/Ball.cs", "Components/Ball.cs.meta",
        "Components/Owner.cs", "Components/Spinner.cs", "Components/Spark.cs", "Components/Flame.cs", "Components/Tuning.cs",
        "Components/Tuning.cs.meta", "Components/Notes.cs",
    };
    bool all_same = true;
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        snprintf(from, sizeof from, "%s/%s", TIDE_UNITY_SAMPLE_PACKAGE, files[i]);
        snprintf(to, sizeof to, "%s/%s", dir, files[i]);
        const bool one = same_text(from, to);
        TIDE_CHECK(one);
        all_same = all_same && one;
    }
    if (!all_same) {
        printf("    If the Sample's Bounce.tide changed, tide unity (the Sample's Unity tests) writes its package again; copy\n"
               "    its Library/Tide/outline.json, cut to Bounce.tide's types with their file as Tide/Bounce.tide, to\n"
               "    %s\n"
               "    What this tide writes of the package is in %s\n", TIDE_UNITY_SAMPLE_OUTLINE, dir);
        free(outline);
        return; // Left there to compare
    }
    // A stale component's script goes
    snprintf(to, sizeof to, "%s/Components/Gone.cs", dir);
    TIDE_REQUIRE(sys_write_text(to, "// A component the game no longer has\n"));
    snprintf(from, sizeof from, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    schema = sys_read_file(from, &size);
    TIDE_REQUIRE(schema != NULL);
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, NULL, 0));
    free(schema);
    free(outline);
    TIDE_CHECK(!sys_exists(to));
    sys_remove_tree(dir);
}

// Each type has one data struct, which game C# and scripts share (TideGameData.cs: Tide.Game.Ball, its fields in Tide's
// C# API's types, Tide's marker interface, [Default]s, read by a reader TideTypes.Data registers), and Unity's side in
// Tide.Authoring (the component Add Component offers, live singletons, events, commands). A type the game's C#
// declares (its Tide from Library/Tide/csharp/, as the outline names its file) is the project's own struct: no data
// struct, but Unity's side as any. Tide's own (no declaration in the outline) are Tide.Api's. Here the Sample's Spinner
// and Trail are taken as C#'s, and Ball, which holds a Trail, as Tide's.
TIDE_TEST(unity_code_writes_one_data_struct_a_type)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_csharp_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(path, &size);
    TIDE_REQUIRE(schema != NULL);
    static const char outline[] =
        "{\"declarations\": [\n"
        "  {\"kind\": \"component\", \"name\": \"Spinner\", \"file\": \"Library/Tide/csharp/Game.tide\", \"line\": 1, \"column\": 1},\n"
        "  {\"kind\": \"struct\", \"name\": \"Trail\", \"file\": \"Library/Tide/csharp/Game.tide\", \"line\": 7, \"column\": 1},\n"
        "  {\"kind\": \"component\", \"name\": \"Ball\", \"file\": \"Tide/Bounce.tide\", \"line\": 9, \"column\": 1},\n"
        "  {\"kind\": \"singleton\", \"name\": \"Extras\", \"file\": \"Tide/Bounce.tide\", \"line\": 30, \"column\": 1},\n"
        "  {\"kind\": \"event\", \"name\": \"Bounced\", \"file\": \"Tide/Bounce.tide\", \"line\": 40, \"column\": 1},\n"
        "  {\"kind\": \"command\", \"name\": \"Say\", \"file\": \"Tide/Bounce.tide\", \"line\": 50, \"column\": 1},\n"
        "  {\"kind\": \"singleton\", \"name\": \"Plates\", \"local\": true, \"file\": \"Tide/Bounce.tide\", \"line\": 60, \"column\": 1},\n"
        "  {\"kind\": \"struct\", \"name\": \"PlateCorner\", \"file\": \"Tide/Bounce.tide\", \"line\": 65, \"column\": 1},\n"
        "  {\"kind\": \"singleton\", \"name\": \"Depths\", \"local\": true, \"file\": \"Tide/Bounce.tide\", \"line\": 70, \"column\": 1}\n"
        "]}\n";
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, NULL, 0));
    free(schema);
    // Unity's side of every component, the C#'s too
    snprintf(path, sizeof path, "%s/Components/Spinner.cs", dir);
    char *spinner = sys_read_file(path, &size);
    TIDE_CHECK(spinner && strstr(spinner, "namespace Tide.Authoring\n") && strstr(spinner, "public sealed partial class Spinner : global::Tide.Unity.TideComponent"));
    free(spinner);
    snprintf(path, sizeof path, "%s/Components/Ball.cs", dir);
    char *ball = sys_read_file(path, &size);
    TIDE_CHECK(ball && strstr(ball, "public sealed partial class Ball : global::Tide.Unity.TideComponent")
               && strstr(ball, "global::Tide.Authoring.Trail trail"));
    free(ball);
    snprintf(path, sizeof path, "%s/TideGame.cs", dir);
    char *types = sys_read_file(path, &size);
    TIDE_REQUIRE(types != NULL);
    TIDE_CHECK(strstr(types, "\"Ball\", typeof(global::Tide.Authoring.Ball)") != NULL);
    TIDE_CHECK(strstr(types, "\"Spinner\", typeof(global::Tide.Authoring.Spinner)") != NULL);
    TIDE_CHECK(strstr(types, "global::Tide.Unity.TideTypes.Data<global::Tide.Game.Ball>(\"Ball\", ") != NULL);
    // ...with what reads its local fields, from its local part (Ball local)
    const char *ball_data = strstr(types, "Data<global::Tide.Game.Ball>(");
    const char *ball_local = ball_data ? strstr(ball_data, ", global::Tide.Authoring.TideGameData.ReadLocal") : NULL;
    TIDE_CHECK(ball_local && ball_local < strchr(ball_data, '\n'));
    TIDE_CHECK(strstr(types, "Data<global::Tide.Game.Plates>(\"Plates\", ") != NULL);
    TIDE_CHECK(!strstr(types, "Data<global::Tide.Game.Spinner>") && !strstr(types, "Data<global::Tide.Game.Trail>"));
    // ...and what writes them: a local part's fields and what tells match fields apart, a local singleton whole
    const char *ball_writes = strstr(types, "TideTypes.DataWrites<global::Tide.Game.Ball>(null, global::Tide.Authoring.TideGameData.PutLocal");
    const char *ball_changed = ball_writes ? strstr(ball_writes, ", global::Tide.Authoring.TideGameData.Changed") : NULL;
    TIDE_CHECK(ball_changed && ball_changed < strchr(ball_writes, '\n'));
    const char *plates_writes = strstr(types, "TideTypes.DataWrites<global::Tide.Game.Plates>(global::Tide.Authoring.TideGameData.Put");
    const char *plates_end = plates_writes ? strstr(plates_writes, ", null, null);\n") : NULL;
    TIDE_CHECK(plates_end && plates_end < strchr(plates_writes, '\n'));
    // An enum stored as a byte (`enum Voxel : byte`) is one in C# too, so a grid's cells are its size; an int's stays one
    TIDE_CHECK(strstr(types, "    public enum Voxel : byte\n") != NULL);
    TIDE_CHECK(strstr(types, "    public enum Mood : int\n") != NULL);
    free(types);
    // The data structs: Tide's, never the C#'s
    snprintf(path, sizeof path, "%s/TideGameData.cs", dir);
    char *data = sys_read_file(path, &size);
    TIDE_REQUIRE(data != NULL);
    TIDE_CHECK(strstr(data, "    public partial struct Ball : global::Tide.IComponent\n    {\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::Unity.Mathematics.float3 velocity;\n") != NULL);
    TIDE_CHECK(strstr(data, "        [global::Tide.Default(1f, 1f, 1f, 1f)] public global::UnityEngine.Color color;\n") != NULL
               || strstr(data, "public global::UnityEngine.Color color;\n") != NULL);
    TIDE_CHECK(strstr(data, "        [global::Tide.Local] public int heard;\n") != NULL);
    TIDE_CHECK(strstr(data, "public partial struct Extras : global::Tide.ISingleton\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::Tide.Entity bonus;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public string said;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::System.Collections.Generic.HashSet<global::Tide.PlayerID> speakers;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::System.Collections.Generic.List<global::Tide.Entity> crowd;\n") != NULL);
    TIDE_CHECK(strstr(data, "public partial struct Bounced : global::Tide.IEvent\n") != NULL);
    TIDE_CHECK(strstr(data, "public partial struct Say\n") != NULL);
    // Its C# struct is the game's: no field naming it, and no struct of its
    TIDE_CHECK(!strstr(data, "struct Spinner") && !strstr(data, "struct Trail") && !strstr(data, " trail;"));
    // What reads them
    TIDE_CHECK(strstr(data, "            into.said = v->said.Read(packet, into.said);\n") != NULL);
    TIDE_CHECK(strstr(data, "            into.bonus = new global::Tide.Entity(v->bonus.birth, v->bonus.lineage);\n") != NULL);
    TIDE_CHECK(strstr(data, "            into.velocity = global::Tide.Unity.TideConvert.Bits<global::UnityEngine.Vector3, global::Unity.Mathematics.float3>(v->velocity);\n") != NULL);
    // A grid: into Tide.Api's Grid2, which the package's runtime fills
    TIDE_CHECK(strstr(data, "        public global::Tide.Grid2<byte> board;\n") != NULL);
    TIDE_CHECK(strstr(data, "            into.board = global::Tide.Unity.TideGameRead.Grid2<byte, byte>(packet, runner, v->board.handle, (e0, p0, r0) => e0, into.board);\n") != NULL);
    // Local fields, from the local part's value: Unity's own objects read back from the runner's table, a Texture
    // declared (game C# names it) and left as made
    TIDE_CHECK(strstr(data, "        [global::Tide.Local] public global::Tide.Texture mark;\n") != NULL);
    TIDE_CHECK(strstr(data, "        [global::Tide.Local] public global::UnityEngine.Mesh badge;\n") != NULL);
    const char *local = strstr(data, " ReadLocal");
    TIDE_CHECK(local && strstr(local, "            var v = (global::Tide.Authoring.BallLocal*)bytes;\n"));
    TIDE_CHECK(local && strstr(local, "            into.heard = v->heard;\n"));
    TIDE_CHECK(local && strstr(local, "            into.badge = global::Tide.Unity.TideRunner.UnityObject<global::UnityEngine.Mesh>(runner, *(ulong*)v->badge);\n"));
    // ...and a Texture as the Unity texture the runner handed it, if any
    TIDE_CHECK(local && strstr(local, "            into.mark = global::Tide.Unity.TideGameWrite.Texture(runner, v->mark);\n"));
    // What scripts write (TideEntity.Set): the local part's fields, each into its place, a Texture and Unity's objects
    // handed over by their places, and what tells the match fields apart; a struct's, whole, and its sameness
    const char *put = strstr(data, " PutLocal");
    TIDE_CHECK(put && strstr(put, "            *(int*)(into + 0) = value.heard;\n"));
    // A Texture: one of Unity's handed over, none clearing it, one of Tide's own a read gave left as it is
    TIDE_CHECK(put && strstr(put, "            global::Tide.Unity.TideGameWrite.PutTexture(writer, 8u, value.mark);\n"));
    TIDE_CHECK(put && strstr(put, "            *(ulong*)(into + 56) = writer.Object(56u, value.badge);\n"));
    const char *changed = strstr(data, " Changed");
    TIDE_CHECK(changed && strstr(changed, "            if (!(value.velocity.Equals(now.velocity))) return \"velocity\";\n"));
    const char *changed_end = changed ? strstr(changed, "return null;") : NULL;
    const char *heard = changed ? strstr(changed, "value.heard") : NULL;
    TIDE_CHECK(changed_end && (!heard || heard > changed_end)); // Match fields alone
    TIDE_CHECK(strstr(data, "(in global::Tide.Game.Plates value, byte* into, global::Tide.Unity.TideLocalWriter writer)") != NULL);
    // ...and a T?: its value and whether it has one, read as C#'s and written back
    TIDE_CHECK(strstr(data, "            into.best = (v->best[4] != 0 ? (int?)(*(int*)v->best) : null);\n") != NULL);
    TIDE_CHECK(strstr(data, "            if (value.best is int s0) { *(int*)(into + 96) = s0; (into + 96)[4] = 1; } else { for (var z0 = 0; z0 < 8; "
                            "z0++) (into + 96)[z0] = 0; }\n") != NULL);
    // A wholly local singleton: its data struct, [Local], its rendering resources in Tide.Api's types
    TIDE_CHECK(strstr(data, "    [global::Tide.Local]\n    public partial struct Plates : global::Tide.ISingleton\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::System.Collections.Generic.List<global::Tide.Game.PlateCorner> corners;\n") != NULL);
    TIDE_CHECK(strstr(data, "    [global::Tide.Local]\n    public partial struct Depths : global::Tide.ISingleton\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::Tide.RenderTarget image;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::Tide.DepthTexture depth;\n") != NULL);
    // A list of a data struct: each element read into the one read before, so its text and containers are filled
    TIDE_CHECK(strstr(data, "(e0, p0, r0, h0) => global::Tide.Authoring.TideGameData.Read") != NULL);
    free(data);
    sys_remove_tree(dir);
}
// A configured stage (a frag or vert with Func parameters, Render3D.Lit) is a data struct of its Func fields, named as
// the shader, and a field holding one is of it; a Func is C#'s, or a delegate of its struct's where it has a `mut`
// parameter; neither is read from the match. The same C# `tidec --csharp-data` writes (csharp_data.c).
TIDE_TEST(unity_code_writes_a_configured_stage)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_stage_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *sample = sys_read_file(path, &size);
    TIDE_REQUIRE(sample != NULL);
    // The Sample's types, and a package's material with a stage and its functions after them
    static const char more[] =
        ",{\"name\":\"Render3D.Surface\",\"kind\":\"struct\",\"size\":4,\"local\":-1,\"fields\":[{\"name\":\"roughness\",\"type\":\"float\","
        "\"kind\":\"float\",\"dim\":1,\"ref\":-1,\"offset\":0,\"size\":4,\"element\":0}]}"
        ",{\"name\":\"Func<Render3D.Surface, mut Render3D.Surface, void>\",\"kind\":\"struct\",\"size\":8,\"local\":-1,\"fields\":[]}"
        ",{\"name\":\"Render3D.Lit\",\"kind\":\"struct\",\"size\":8,\"local\":-1,\"fields\":[{\"name\":\"surface\",\"type\":"
        "\"Func<Render3D.Surface, mut Render3D.Surface, void>\",\"kind\":\"plain\",\"dim\":0,\"ref\":-1,\"offset\":0,\"size\":8,\"element\":0}]}"
        ",{\"name\":\"Render3D.Material\",\"kind\":\"struct\",\"size\":24,\"local\":-1,\"fields\":[{\"name\":\"shader\",\"type\":\"Render3D.Lit\","
        "\"kind\":\"plain\",\"dim\":0,\"ref\":-1,\"offset\":0,\"size\":8,\"element\":0},{\"name\":\"glow\",\"type\":\"Func<Render3D.Surface, float>\","
        "\"kind\":\"plain\",\"dim\":0,\"ref\":-1,\"offset\":8,\"size\":8,\"element\":0},{\"name\":\"tint\",\"type\":\"Func<Render3D.Surface, mut float, void>\","
        "\"kind\":\"plain\",\"dim\":0,\"ref\":-1,\"offset\":16,\"size\":8,\"element\":0}]}";
    char *end = strstr(sample, "}],\"enums\":");
    TIDE_REQUIRE(end != NULL);
    const size_t head = (size_t)(end - sample) + 1;
    char *schema = malloc(size + sizeof more);
    TIDE_REQUIRE(schema != NULL);
    memcpy(schema, sample, head);
    memcpy(schema + head, more, sizeof more - 1);
    memcpy(schema + head + sizeof more - 1, sample + head, size - head + 1);
    free(sample);
    static const char outline[] =
        "{\"declarations\": [\n"
        "  {\"kind\": \"struct\", \"name\": \"Render3D.Surface\", \"file\": \"Tide/Render.tide\", \"line\": 1, \"column\": 1},\n"
        "  {\"kind\": \"shader\", \"name\": \"Render3D.Lit\", \"file\": \"Tide/Render.tide\", \"line\": 5, \"column\": 1},\n"
        "  {\"kind\": \"struct\", \"name\": \"Render3D.Material\", \"file\": \"Tide/Render.tide\", \"line\": 9, \"column\": 1}\n"
        "]}\n";
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, NULL, 0));
    free(schema);
    snprintf(path, sizeof path, "%s/TideGameData.cs", dir);
    char *data = sys_read_file(path, &size);
    TIDE_REQUIRE(data != NULL);
    TIDE_CHECK(strstr(data, "    public partial struct Lit\n    {\n        public delegate void SurfaceFunction(global::Tide.Game.Render3D.Surface p0, "
                            "ref global::Tide.Game.Render3D.Surface p1);\n        public SurfaceFunction surface;\n    }\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::Tide.Game.Render3D.Lit shader;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public global::System.Func<global::Tide.Game.Render3D.Surface, float> glow;\n") != NULL);
    TIDE_CHECK(strstr(data, "        public delegate void TintFunction(global::Tide.Game.Render3D.Surface p0, ref float p1);\n") != NULL);
    TIDE_CHECK(strstr(data, "        public TintFunction tint;\n") != NULL);
    TIDE_CHECK(strstr(data, "Tide's shader Render3D.Lit, declared in Assets/Tide/Render.tide.") != NULL);
    TIDE_CHECK(!strstr(data, "into.surface") && !strstr(data, "into.glow") && !strstr(data, "into.tint"));
    free(data);
    sys_remove_tree(dir);
}

// A build of the declarations alone (unity_code_add) leaves out what only code gives entities: the Sample's schema with
// Owner no component of it. Owner's script stays, and TideGame.cs writes no struct Owner beside that class, which C#
// refused (CS0261)
TIDE_TEST(unity_code_adds_no_struct_beside_a_kept_component)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_kept_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(path, &size);
    TIDE_REQUIRE(schema != NULL);
    TIDE_REQUIRE(unity_code_write(dir, schema, NULL, NULL, 0));
    // Owner, the first component listed, no component: its number written over with spaces ([   11,...)
    char *listed = strstr(schema, "\"components\":[");
    TIDE_REQUIRE(listed != NULL);
    for (char *at = listed + strlen("\"components\":["); *at >= '0' && *at <= '9'; at++) *at = ' ';
    TIDE_REQUIRE(strstr(listed, "[ ") == listed + strlen("\"components\":") && strstr(listed, ",") != NULL);
    // ...and its comma, so the list is the rest
    *strchr(listed, ',') = ' ';
    TIDE_REQUIRE(unity_code_add(dir, schema, NULL, NULL, 0));
    free(schema);
    snprintf(path, sizeof path, "%s/Components/Owner.cs", dir);
    TIDE_CHECK(sys_exists(path));
    snprintf(path, sizeof path, "%s/TideGame.cs", dir);
    char *types = sys_read_file(path, &size);
    TIDE_REQUIRE(types != NULL);
    TIDE_CHECK(!strstr(types, "partial struct Owner"));
    free(types);
    sys_remove_tree(dir);
}

// A package's unity.json (tests/unity_rules) in the C# of its components: a field of its own hidden, a component of its
// own kept from Add Component, a shape for the Scene view, and a field by the scale shown in Play divided by it. A
// unity.json with rules tide doesn't read is an error.
TIDE_TEST(unity_code_writes_a_packages_rules)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_rules_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(path, &size);
    TIDE_REQUIRE(schema != NULL);
    const unity_package rules[] = {{TIDE_UNITY_RULES_PACKAGE, "Rules"}};
    TIDE_REQUIRE(unity_code_write(dir, schema, NULL, rules, 1));
    snprintf(path, sizeof path, "%s/Components/Spinner.cs", dir);
    char *spinner = sys_read_file(path, &size);
    TIDE_REQUIRE(spinner != NULL);
    TIDE_CHECK(strstr(spinner, "    [global::UnityEngine.AddComponentMenu(\"Tide/Spinner\")]\n"
                               "    [global::UnityEngine.DisallowMultipleComponent]\n"
                               "    [global::UnityEngine.Icon(global::Tide.Unity.TideIcon.Component)]\n"
                               "    [global::Tide.Unity.TideShape(\"sphere\", \"speed\", \"\", \"\")]\n") != NULL);
    TIDE_CHECK(strstr(spinner, "        [global::UnityEngine.Tooltip(\"By the GameObject's scale, as a collider's size is\")]\n"
                               "        public float speed = 1f;\n") != NULL);
    TIDE_CHECK(strstr(spinner, "        [global::UnityEngine.HideInInspector] // Its package's own\n"
                               "        public int badge = 83;\n") != NULL);
    TIDE_CHECK(strstr(spinner, "            speed = global::Tide.Unity.TideScale.Unscale(speed, transform, global::Tide.Unity.TideScale.By.LargestScale);\n") != NULL);
    free(spinner);
    snprintf(path, sizeof path, "%s/Components/Owner.cs", dir);
    char *owner = sys_read_file(path, &size);
    TIDE_CHECK(owner && strstr(owner, "    [global::UnityEngine.AddComponentMenu(\"\")]\n") != NULL && !strstr(owner, "Tide/Owner"));
    free(owner);
    // A capsule without its height
    char bad[1024];
    snprintf(bad, sizeof bad, "%s/bad", dir);
    TIDE_REQUIRE(sys_mkdirs(bad));
    snprintf(path, sizeof path, "%s/unity.json", bad);
    TIDE_REQUIRE(sys_write_text(path, "{\"components\": {\"Spinner\": {\"shape\": {\"capsule\": \"speed\"}}}}\n"));
    const unity_package wrong[] = {{bad, "Bad"}};
    TIDE_CHECK(!unity_code_write(dir, schema, NULL, wrong, 1));
    free(schema);
    sys_remove_tree(dir);
}

static char *read_written(const char *dir, const char *file)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, file);
    size_t size = 0;
    return sys_read_file(path, &size);
}

// Whether a unity.json of `text` beside the physics fixture's game is refused
static bool refused(const char *dir, const char *schema, const char *outline, const char *text)
{
    char bad[1024], path[1024];
    snprintf(bad, sizeof bad, "%s/bad", dir);
    sys_remove_tree(bad);
    if (!sys_mkdirs(bad)) return false;
    snprintf(path, sizeof path, "%s/unity.json", bad);
    if (!sys_write_text(path, text)) return false;
    const unity_package wrong[] = {{bad, "Bad"}};
    return !unity_code_write(dir, schema, outline, wrong, 1);
}

// The physics packages' rules (their real unity.json files, over tests/unity_rules_physics: the schema and outline
// tide writes for a game listing box3d and box2d, cut to their components the rules name): a [Native] field is no C#
// field and isn't authored; a part's shapes, and anything whose field places it on its body, are shown in Play from
// where the body is; a mesh's lists are filled from a Mesh and drawn by their scale; a shape's points are shown in the
// GameObject's own space, and drawn as an outline; a joint's anchors and a height field are drawn; a field read back
// is shown in Play, never authored. A rule naming a component or a field the game hasn't, or points of another type,
// is an error.
TIDE_TEST(unity_code_writes_a_physics_packages_rules)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_physics_rules_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    char *schema = read_written(TIDE_UNITY_RULES_PHYSICS, "schema.json");
    char *outline = read_written(TIDE_UNITY_RULES_PHYSICS, "outline.json");
    TIDE_REQUIRE(schema && outline);
    const unity_package rules[] = {{TIDE_BOX3D_PACKAGE, "Box3D"}, {TIDE_BOX2D_PACKAGE, "Box2D"}};
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, rules, 2));
    char *body = read_written(dir, "Components/Box3D/Body.cs");
    TIDE_CHECK(body && strstr(body, "public float gravityScale = 1f;") != NULL && strstr(body, "        public long id") == NULL);
    free(body);
    char *part = read_written(dir, "Components/Box3D/Part.cs");
    TIDE_CHECK(part && strstr(part, "    [global::Tide.Unity.TidePart(\"of\")]\n") != NULL && strstr(part, "        public long box") == NULL);
    // ...and gives its body's GameObject itself, which the shapes beside it ask each frame
    TIDE_CHECK(part && strstr(part, " : global::Tide.Unity.TideComponent, global::Tide.Unity.ITidePart\n") != NULL
               && strstr(part, "        global::UnityEngine.GameObject global::Tide.Unity.ITidePart.TidePartOf => of;\n") != NULL);
    free(part);
    char *sphere = read_written(dir, "Components/Box3D/Sphere.cs");
    TIDE_CHECK(sphere && strstr(sphere, "            offset = global::Tide.Unity.TideParts.Placed(offset, this, global::Tide.Unity.TideScale.By.Scale);\n") != NULL
               && strstr(sphere, "            radius = global::Tide.Unity.TideScale.Unscale(radius, transform, global::Tide.Unity.TideScale.By.LargestScale);\n") != NULL);
    free(sphere);
    char *mesh = read_written(dir, "Components/Box3D/MeshCollider.cs");
    TIDE_CHECK(mesh && strstr(mesh, "    [global::Tide.Unity.TideMesh(\"vertices\", \"indices\", \"scale\", \"offset\")]\n") != NULL
               && strstr(mesh, "public global::System.Collections.Generic.List<global::UnityEngine.Vector3> vertices") != NULL
               && strstr(mesh, "            offset = global::Tide.Unity.TideParts.Placed(offset, this, global::Tide.Unity.TideScale.By.Scale);\n") != NULL);
    free(mesh);
    char *joint = read_written(dir, "Components/Box3D/Joint.cs");
    TIDE_CHECK(joint && strstr(joint, "        [global::System.NonSerialized, global::Tide.Unity.TideReadBack] public global::UnityEngine.Vector3 force;\n") != NULL
               && strstr(joint, "    [global::Tide.Unity.TideJoint(\"a\", \"b\", \"anchorA\", \"anchorB\", \"rotationA\", \"rotationB\")]\n") != NULL);
    free(joint);
    char *joint2 = read_written(dir, "Components/Box2D/Joint.cs");
    TIDE_CHECK(joint2 && strstr(joint2, "    [global::Tide.Unity.TideJoint(\"a\", \"b\", \"anchorA\", \"anchorB\", \"angleA\", \"angleB\")]\n") != NULL);
    free(joint2);
    char *field = read_written(dir, "Components/Box3D/HeightFieldCollider.cs");
    TIDE_CHECK(field && strstr(field, "    [global::Tide.Unity.TideTerrain(\"heights\", \"holes\", \"columns\", \"rows\", \"scale\", "
                                      "\"minimumHeight\", \"maximumHeight\")]\n") != NULL
               && strstr(field, "public global::System.Collections.Generic.List<float> heights") != NULL);
    free(field);
    char *capsule = read_written(dir, "Components/Box2D/Capsule.cs");
    TIDE_CHECK(capsule && strstr(capsule, "    [global::Tide.Unity.TideOutline(new[] { \"a\", \"b\" }, \"radius\", \"\", false, false)]\n") != NULL
               && strstr(capsule, "            a = global::Tide.Unity.TideParts.Points(a, this);\n") != NULL
               && strstr(capsule, "            radius = global::Tide.Unity.TideScale.Unscale(radius, transform, global::Tide.Unity.TideScale.By.LargestScaleXY);\n") != NULL);
    free(capsule);
    char *polygon = read_written(dir, "Components/Box2D/Polygon.cs");
    TIDE_CHECK(polygon && strstr(polygon, "    [global::Tide.Unity.TideOutline(new[] { \"points\" }, \"radius\", \"\", true, true)]\n") != NULL
               && strstr(polygon, "            points = global::Tide.Unity.TideParts.Points(points, this);\n") != NULL);
    free(polygon);
    char *chain = read_written(dir, "Components/Box2D/Chain.cs");
    TIDE_CHECK(chain && strstr(chain, "    [global::Tide.Unity.TideOutline(new[] { \"points\" }, \"\", \"loop\", false, false)]\n") != NULL);
    free(chain);
    // components.json: what the converter bakes, none of the native or read back fields (Value keeps the layout)
    char *map = read_written(dir, "components.json");
    TIDE_CHECK(map && strstr(map, "{\"name\": \"Box3D.Body\", \"guid\": ") != NULL && strstr(map, "\"id\"") == NULL
               && strstr(map, "\"box\"") == NULL && strstr(map, "\"force\"") == NULL && strstr(map, "\"vertices\"") != NULL);
    free(map);
    // Rules of a component the game hasn't (one its package had once), of a field it hasn't, and a part of no body
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box3D.BoxMade\": {\"hidden\": true}}}\n"));
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box3D.Joint\": {\"readBack\": [\"forces\"]}}}\n"));
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box3D.Part\": {\"part\": {\"of\": \"of\", \"body\": \"Box3D.Corpse\"}}}}\n"));
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box3D.MeshCollider\": {\"mesh\": {\"indices\": \"indices\"}}}}\n"));
    // Points of a number, a joint without its anchors, an outline without its points
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box2D.Polygon\": {\"points\": [\"radius\"]}}}\n"));
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box3D.Joint\": {\"joint\": {\"a\": \"a\", \"b\": \"b\"}}}}\n"));
    TIDE_CHECK(refused(dir, schema, outline, "{\"components\": {\"Box2D.Chain\": {\"outline\": {\"closed\": true}}}}\n"));
    free(schema);
    free(outline);
    sys_remove_tree(dir);
}

// A JSON string's inside: backslashes and quotes escaped
static void json_inside(char *out, const size_t size, const char *s)
{
    size_t n = 0;
    for (; *s && n + 2 < size; s++) {
        if (*s == '\\' || *s == '"') out[n++] = '\\';
        out[n++] = *s;
    }
    out[n] = '\0';
}

// Has `text` all of `wanted`, printing what it has where it hasn't
static bool holds(const char *text, const char *wanted)
{
    if (text && strstr(text, wanted)) return true;
    printf("    wanted:\n%s\n    in:\n%s\n", wanted, text ? text : "(nothing)");
    return false;
}

// The Tide doc comments and where each type is declared, from the outline, in the C#'s XML docs (Rider's and Visual
// Studio's hovers): a component's, its fields' (its local ones' too), a struct's, an event's, an enum's and its
// members', with XML's characters escaped; a package's type named by its package's folder; tide's own (Library/Tide)
// with none.
TIDE_TEST(unity_code_writes_tides_docs_and_where_each_type_is)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char project[1024], dir[1024], package[1024], library[1024], escaped_package[1200], escaped_library[1200];
    snprintf(project, sizeof project, "%s/tide_unity_docs_test", base);
    snprintf(dir, sizeof dir, "%s/Packages/com.tide.game", project);
    snprintf(package, sizeof package, "%s/packages/box3d", base);
    snprintf(library, sizeof library, "Library/Tide/Unity.tide"); // As tide unity names its own
    sys_remove_tree(project);
    TIDE_REQUIRE(sys_mkdirs(dir));
    char *schema = read_written(TIDE_UNITY_NAMES, "schema.json");
    TIDE_REQUIRE(schema != NULL);
    char body[1200];
    snprintf(body, sizeof body, "%s/body.tide", package);
    json_inside(escaped_package, sizeof escaped_package, body);
    json_inside(escaped_library, sizeof escaped_library, library);
    char outline[8192];
    snprintf(outline, sizeof outline,
             "{\"declarations\": [\n"
             "  {\"kind\": \"struct\", \"name\": \"Trail\", \"file\": \"Tide/combat.tide\", \"line\": 2, \"column\": 8, \"fields\": "
             "[{\"name\": \"length\", \"type\": \"float\", \"line\": 2, \"doc\": \"In metres\"}]},\n"
             "  {\"kind\": \"component\", \"name\": \"Combat.Health\", \"file\": \"Tide/combat.tide\", \"line\": 6, \"column\": 11, "
             "\"doc\": \"Health & armor, <b>not</b> shields\\nTwo lines\", \"fields\": [{\"name\": \"hp\", \"type\": \"int\", \"line\": 8, "
             "\"doc\": \"Hit points\"}, {\"name\": \"armor\", \"type\": \"float\", \"line\": 9}, {\"name\": \"trail\", \"type\": \"Trail\", \"line\": 10}, "
             "{\"name\": \"heard\", \"type\": \"int\", \"line\": 11, \"local\": true, \"doc\": \"Times this machine heard it\"}]},\n"
             "  {\"kind\": \"event\", \"name\": \"Hit\", \"file\": \"Tide/combat.tide\", \"line\": 14, \"column\": 7, \"fields\": "
             "[{\"name\": \"damage\", \"type\": \"int\", \"line\": 14}]},\n"
             "  {\"kind\": \"component\", \"name\": \"Box3D.Body\", \"file\": \"%s\", \"line\": 3, \"column\": 11, \"doc\": \"A body\"},\n"
             "  {\"kind\": \"singleton\", \"name\": \"UnityEngine.LoadedScenes\", \"file\": \"%s\", \"line\": 3, \"column\": 11, "
             "\"doc\": \"tide's own\", \"fields\": [{\"name\": \"opener\", \"type\": \"int\", \"line\": 3, \"doc\": \"tide's own\"}]},\n"
             "  {\"kind\": \"enum\", \"name\": \"Mode\", \"file\": \"Tide/combat.tide\", \"line\": 16, \"column\": 6, \"doc\": \"How it feels\", "
             "\"members\": [\"Calm\", \"Angry\"], \"memberDocs\": [\"\", \"Shouting\"]}\n"
             "]}\n",
             escaped_package, escaped_library);
    const unity_package packages[] = {{package, "Box3D"}};
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, packages, 1));
    char *health = read_written(dir, "Components/Combat/Health.cs");
    TIDE_CHECK(holds(health, "    // Tide's component Combat.Health: its fields as authored outside Play, its entity's values in Play (TideComponent)\n"
                             "    /// <summary>\n"
                             "    /// Health &amp; armor, &lt;b&gt;not&lt;/b&gt; shields\n"
                             "    /// Two lines\n"
                             "    /// <para>Tide's component Combat.Health, declared in Assets/Tide/combat.tide.</para>\n"
                             "    /// </summary>\n"
                             "    [global::UnityEngine.AddComponentMenu(\"Tide/Combat/Health\")]\n"));
    TIDE_CHECK(holds(health, "        /// <summary>Hit points</summary>\n        public int hp;\n        public float armor;\n"));
    TIDE_CHECK(holds(health, "        /// <summary>Times this machine heard it</summary>\n        [global::System.NonSerialized] public int heard;\n"));
    free(health);
    char *body_cs = read_written(dir, "Components/Box3D/Body.cs");
    TIDE_CHECK(holds(body_cs, "    /// <summary>\n    /// A body\n    /// <para>Tide's component Box3D.Body, declared in the Box3D package's body.tide.</para>\n"
                              "    /// </summary>\n"));
    free(body_cs);
    char *types = read_written(dir, "TideGame.cs");
    TIDE_CHECK(holds(types, "    // Tide's struct Trail, as Unity code has it\n"
                            "    /// <summary>\n    /// <para>Tide's struct Trail, declared in Assets/Tide/combat.tide.</para>\n    /// </summary>\n"
                            "    [global::System.Serializable]\n"));
    TIDE_CHECK(holds(types, "        /// <summary>In metres</summary>\n        public float length;\n"));
    TIDE_CHECK(holds(types, "    /// <para>Tide's event Hit, declared in Assets/Tide/combat.tide.</para>\n"));
    TIDE_CHECK(holds(types, "    /// <summary>\n    /// How it feels\n    /// <para>Tide's enum Mode, declared in Assets/Tide/combat.tide.</para>\n"
                            "    /// </summary>\n    public enum Mode : int\n    {\n        Calm = 0,\n"
                            "        /// <summary>Shouting</summary>\n        Angry = 1,\n"));
    TIDE_CHECK(types && !strstr(types, "tide's own")); // Library/Tide's declarations are tide's, with none
    // Written again from the same, nothing changes
    char *before = read_written(dir, "Components/Combat/Health.cs");
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, packages, 1));
    char *after = read_written(dir, "Components/Combat/Health.cs");
    TIDE_CHECK(before && after && strcmp(before, after) == 0);
    free(before);
    free(after);
    free(types);
    free(schema);
    sys_remove_tree(project);
}

// `text` with each `from` replaced by `to`. malloc'd.
static char *replaced(const char *text, const char *from, const char *to)
{
    const size_t a = strlen(from), b = strlen(to);
    size_t count = 0;
    for (const char *p = strstr(text, from); p; p = strstr(p + a, from)) count++;
    char *out = malloc(strlen(text) + count * (b + 1) + 1);
    if (!out) abort();
    char *o = out;
    for (const char *p = text;;) {
        const char *at = strstr(p, from);
        if (!at) {
            strcpy(o, p);
            break;
        }
        memcpy(o, p, (size_t)(at - p));
        o += at - p;
        memcpy(o, to, b);
        o += b;
        p = at + a;
    }
    return out;
}

// What became of the C# names the last C# had (Library/Tide/renamed.json): a field renamed in its place, a local
// field, a struct renamed (its fields the same), an enum's member, with where each new one is declared; a field
// whose type changed too is removed. Renamed again, the record follows it on; a name back again goes from it. A build
// of the declarations alone records no removals.
TIDE_TEST(unity_code_records_what_became_of_names)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char project[1024], dir[1024], record[1024];
    snprintf(project, sizeof project, "%s/tide_unity_record_test", base);
    snprintf(dir, sizeof dir, "%s/Packages/com.tide.game", project);
    snprintf(record, sizeof record, "%s/renamed.json", project);
    sys_remove_tree(project);
    TIDE_REQUIRE(sys_mkdirs(dir));
    char *v0 = read_written(TIDE_UNITY_NAMES, "schema.json");
    TIDE_REQUIRE(v0 != NULL);
    char *a = replaced(v0, "{\"name\": \"hp\"", "{\"name\": \"health\"");
    char *b = replaced(a, "\"Trail\"", "\"Streak\"");
    char *c = replaced(b, "\"Angry\"", "\"Shouting\"");
    char *d = replaced(c, "{\"name\": \"heard\"", "{\"name\": \"times\"");
    char *v1 = replaced(d, "{\"name\": \"score\", \"type\": \"int\"", "{\"name\": \"total\", \"type\": \"float\"");
    static const char outline[] =
        "{\"declarations\": [\n"
        "  {\"kind\": \"struct\", \"name\": \"Streak\", \"file\": \"Tide/combat.tide\", \"line\": 2, \"column\": 8},\n"
        "  {\"kind\": \"component\", \"name\": \"Combat.Health\", \"file\": \"Tide/combat.tide\", \"line\": 6, \"column\": 11, \"fields\": "
        "[{\"name\": \"health\", \"type\": \"int\", \"line\": 8}, {\"name\": \"vitality\", \"type\": \"int\", \"line\": 8}, "
        "{\"name\": \"times\", \"type\": \"int\", \"line\": 11, \"local\": true}]},\n"
        "  {\"kind\": \"enum\", \"name\": \"Mode\", \"file\": \"Tide/combat.tide\", \"line\": 16, \"column\": 6}\n"
        "]}\n";
    TIDE_REQUIRE(unity_code_record(record, v0, v1, outline, dir, NULL, 0, true));
    char *text = read_written(project, "renamed.json");
    TIDE_CHECK(holds(text, "{\"was\": \"Combat.Health.hp\", \"now\": \"Combat.Health.health\", \"file\": \"Assets/Tide/combat.tide\", \"line\": 8}"));
    TIDE_CHECK(holds(text, "{\"was\": \"Combat.Health.heard\", \"now\": \"Combat.Health.times\", \"file\": \"Assets/Tide/combat.tide\", \"line\": 11}"));
    TIDE_CHECK(holds(text, "{\"was\": \"Trail\", \"now\": \"Streak\", \"file\": \"Assets/Tide/combat.tide\", \"line\": 2}"));
    TIDE_CHECK(holds(text, "{\"was\": \"Mode.Angry\", \"now\": \"Mode.Shouting\", \"file\": \"Assets/Tide/combat.tide\", \"line\": 16}"));
    TIDE_CHECK(holds(text, "{\"was\": \"Extras.score\", \"removed\": true}"));
    TIDE_CHECK(text && !strstr(text, "\"was\": \"Combat.Health\"") && !strstr(text, "armor"));
    free(text);
    // Renamed again: the first rename's new name is the newest
    char *v2 = replaced(v1, "{\"name\": \"health\"", "{\"name\": \"vitality\"");
    TIDE_REQUIRE(unity_code_record(record, v1, v2, outline, dir, NULL, 0, true));
    text = read_written(project, "renamed.json");
    TIDE_CHECK(holds(text, "{\"was\": \"Combat.Health.hp\", \"now\": \"Combat.Health.vitality\""));
    TIDE_CHECK(holds(text, "{\"was\": \"Combat.Health.health\", \"now\": \"Combat.Health.vitality\""));
    free(text);
    // Back to its first name: nothing to explain of it
    TIDE_REQUIRE(unity_code_record(record, v2, v0, outline, dir, NULL, 0, true));
    text = read_written(project, "renamed.json");
    TIDE_CHECK(text && !strstr(text, "\"was\": \"Combat.Health.hp\"") && !strstr(text, "\"was\": \"Extras.score\""));
    free(text);
    // A build of the declarations alone: no removals
    sys_remove(record);
    TIDE_REQUIRE(unity_code_record(record, v0, v1, outline, dir, NULL, 0, false));
    text = read_written(project, "renamed.json");
    TIDE_CHECK(text && strstr(text, "Combat.Health.hp") && !strstr(text, "removed"));
    free(text);
    free(a);
    free(b);
    free(c);
    free(d);
    free(v0);
    free(v1);
    free(v2);
    sys_remove_tree(project);
}

static int occurrences(const char *text, const char *part)
{
    int n = 0;
    for (const char *at = text ? strstr(text, part) : NULL; at; at = strstr(at + 1, part)) n++;
    return n;
}

// The Sample's Spark, a component its local entities have (the schema's placement of it, "of" its component): one data
// struct and one class of it, the placement nothing of the package's, and a Put, which a script's TideEntity.Set writes
// a local entity's Spark with whole; a LocalEntity field (Sparks.first) read and written as its two words. And a
// namespace's folder of components keeps the .meta Unity gave the folder, where a folder with none of the game's
// components left loses its.
TIDE_TEST(unity_code_writes_a_local_entitys_component_whole)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_placement_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(path, &size);
    TIDE_REQUIRE(schema != NULL);
    TIDE_REQUIRE(strstr(schema, "{\"name\":\"Spark\",\"kind\":\"placement\"") != NULL);
    // Spinner in a namespace of its own, whose folder Unity gives a .meta
    char *named = strstr(schema, "{\"name\":\"Spinner\",\"kind\":\"component\"");
    TIDE_REQUIRE(named != NULL);
    const size_t at = (size_t)(named - schema) + strlen("{\"name\":\"");
    char *moved = malloc(size + 8);
    TIDE_REQUIRE(moved != NULL);
    memcpy(moved, schema, at);
    memcpy(moved + at, "Ns.", 3);
    memcpy(moved + at + 3, schema + at, size - at + 1);
    free(schema);
    static const char outline[] =
        "{\"declarations\": [\n"
        "  {\"kind\": \"component\", \"name\": \"Spark\", \"file\": \"Tide/Bounce.tide\", \"line\": 1, \"column\": 1},\n"
        "  {\"kind\": \"singleton\", \"name\": \"Sparks\", \"local\": true, \"file\": \"Tide/Bounce.tide\", \"line\": 9, \"column\": 1}\n"
        "]}\n";
    TIDE_REQUIRE(unity_code_write(dir, moved, outline, NULL, 0));
    snprintf(path, sizeof path, "%s/TideGameData.cs", dir);
    char *data = sys_read_file(path, &size);
    TIDE_REQUIRE(data != NULL);
    TIDE_CHECK(occurrences(data, "public partial struct Spark : global::Tide.IComponent") == 1);
    TIDE_CHECK(strstr(data, "Put") && strstr(data, "(in global::Tide.Game.Spark value, byte* into, global::Tide.Unity.TideLocalWriter writer)"));
    TIDE_CHECK(strstr(data, "into.first = new global::Tide.LocalEntity(v->first.birth, v->first.lineage);") != NULL);
    TIDE_CHECK(strstr(data, "*(global::Tide.Unity.TideLocalEntityId*)(into + 0) = new global::Tide.Unity.TideLocalEntityId { birth = "
                            "value.first.birth, lineage = value.first.lineage };") != NULL);
    free(data);
    snprintf(path, sizeof path, "%s/TideGame.cs", dir);
    char *types = sys_read_file(path, &size);
    TIDE_REQUIRE(types != NULL);
    TIDE_CHECK(strstr(types, "TideTypes.DataWrites<global::Tide.Game.Spark>(global::Tide.Authoring.TideGameData.Put") != NULL);
    TIDE_CHECK(!strstr(types, "placement") && !strstr(types, "Spark_"));
    TIDE_CHECK(occurrences(types, "partial struct Transform") == 1); // Transform's placement isn't a second
    TIDE_CHECK(!strstr(types, "partial struct Sparks")); // A local singleton's Unity side is a component (below)
    free(types);
    // Spark's Texture is one of Unity's, which its inspector sets and Tide is handed by its place in Spark itself
    snprintf(path, sizeof path, "%s/Components/Spark.cs", dir);
    char *spark = sys_read_file(path, &size);
    TIDE_REQUIRE(spark != NULL);
    TIDE_CHECK(strstr(spark, "public global::UnityEngine.Texture image;") != NULL);
    TIDE_CHECK(strstr(spark, "assets.Texture(24u, image, ref tideGiven_image);") != NULL);
    TIDE_CHECK(!strstr(spark, "public string image"));
    free(spark);
    snprintf(path, sizeof path, "%s/components.json", dir);
    char *map = sys_read_file(path, &size);
    TIDE_REQUIRE(map != NULL);
    TIDE_CHECK(!strstr(map, "\"name\": \"image\"") && !strstr(map, "Sparks")); // Neither authored in a TideEntity
    free(map);
    // Sparks' LocalEntity is the local world's handle in its layout, which finds the GameObject showing a local entity
    snprintf(path, sizeof path, "%s/Components/Sparks.cs", dir);
    char *sparks = sys_read_file(path, &size);
    TIDE_REQUIRE(sparks != NULL);
    TIDE_CHECK(strstr(sparks, "public sealed partial class Sparks : global::Tide.Unity.TideSingletonComponent") != NULL);
    TIDE_CHECK(strstr(sparks, "[global::System.Runtime.InteropServices.FieldOffset(0)] public global::Tide.Unity.TideLocalEntityId first;") != NULL);
    TIDE_CHECK(strstr(sparks, "first = runner.GameObjectOf(v.first);") != NULL);
    TIDE_CHECK(strstr(sparks, "if (first != null) *(global::Tide.Unity.TideLocalEntityId*)(into + 0) = writer.LocalEntity(first);") != NULL);
    free(sparks);
    // The folders' metas: Ns holds Spinner, Gone holds nothing of the game's
    snprintf(path, sizeof path, "%s/Components/Ns/Spinner.cs", dir);
    TIDE_REQUIRE(sys_exists(path));
    char ns_meta[1024], gone_meta[1024];
    snprintf(ns_meta, sizeof ns_meta, "%s/Components/Ns.meta", dir);
    snprintf(gone_meta, sizeof gone_meta, "%s/Components/Gone.meta", dir);
    TIDE_REQUIRE(sys_write_text(ns_meta, "fileFormatVersion: 2\nguid: 0123456789abcdef0123456789abcdef\n"));
    TIDE_REQUIRE(sys_write_text(gone_meta, "fileFormatVersion: 2\nguid: fedcba9876543210fedcba9876543210\n"));
    TIDE_REQUIRE(unity_code_write(dir, moved, outline, NULL, 0));
    TIDE_CHECK(sys_exists(ns_meta));
    TIDE_CHECK(!sys_exists(gone_meta));
    free(moved);
    sys_remove_tree(dir);
}

// The Sample's Tuning, a local singleton: its Unity side is a component of its own (Components/Tuning.cs, its GUID its
// name's), which a scene holds with no code: its fields as a component's, their declared defaults (the schema's for a
// local singleton), a Texture as one of Unity's handed over by WriteAssets, what Unity can't author (an int4) left out;
// WriteValue puts each authored field into its layout (a struct in place, by its PutLocal), ReadLive shows the live
// values. TideGame.cs has no struct of it, and components.json no entry: no entity has it.
TIDE_TEST(unity_code_writes_a_local_singletons_component)
{
    const char *base = sys_env("TEMP") ? sys_env("TEMP") : sys_env("TMPDIR") ? sys_env("TMPDIR") : "/tmp";
    char dir[1024], path[1024];
    snprintf(dir, sizeof dir, "%s/tide_unity_singleton_test", base);
    sys_remove_tree(dir);
    TIDE_REQUIRE(sys_mkdirs(dir));
    snprintf(path, sizeof path, "%s/schema.json", TIDE_UNITY_SAMPLE_PACKAGE);
    size_t size = 0;
    char *schema = sys_read_file(path, &size);
    TIDE_REQUIRE(schema != NULL);
    TIDE_REQUIRE(strstr(schema, "{\"name\":\"Tuning\",\"kind\":\"struct\",\"size\":136,\"local\":-1,\"defaults\":\"") != NULL);
    char *outline = sys_read_file(TIDE_UNITY_SAMPLE_OUTLINE, &size);
    TIDE_REQUIRE(outline != NULL);
    TIDE_REQUIRE(unity_code_write(dir, schema, outline, NULL, 0));
    snprintf(path, sizeof path, "%s/Components/Tuning.cs", dir);
    char *tuning = sys_read_file(path, &size);
    TIDE_REQUIRE(tuning != NULL);
    TIDE_CHECK(strstr(tuning, "[global::UnityEngine.AddComponentMenu(\"Tide/Tuning\")]") != NULL);
    TIDE_CHECK(strstr(tuning, "public sealed partial class Tuning : global::Tide.Unity.TideSingletonComponent") != NULL);
    TIDE_CHECK(strstr(tuning, "public float speed = 2f;") && strstr(tuning, "public string greeting = \"hi\";"));
    TIDE_CHECK(strstr(tuning, "public global::UnityEngine.Color tint = new global::UnityEngine.Color(1f, 1f, 1f, 1f);") != NULL);
    TIDE_CHECK(strstr(tuning, "public global::UnityEngine.Texture badge;") != NULL);
    TIDE_CHECK(!strstr(tuning, " kept;") && !strstr(tuning, "kept ="));
    TIDE_CHECK(strstr(tuning, "*(float*)(into + 0) = speed;") != NULL);
    TIDE_CHECK(strstr(tuning, "*(global::Tide.Unity.TideText*)(into + 8) = writer.Text(greeting);") != NULL);
    TIDE_CHECK(strstr(tuning, "*(global::Tide.Unity.TideList*)(into + 16) = writer.List(steps);") != NULL);
    TIDE_CHECK(strstr(tuning, "pin.PutLocal((into + 40), writer);") != NULL);
    TIDE_CHECK(strstr(tuning, "assets.Texture(56u, badge, ref tideGiven_badge);") != NULL);
    TIDE_CHECK(strstr(tuning, "speed = v.speed;") && strstr(tuning, "greeting = v.greeting.Read(packet, greeting);"));
    TIDE_CHECK(strstr(tuning, "protected override uint ValueSize => 136u;") != NULL);
    free(tuning);
    char guid[33], meta[128];
    unity_code_guid("Tuning", guid);
    snprintf(meta, sizeof meta, "fileFormatVersion: 2\nguid: %s\n", guid);
    snprintf(path, sizeof path, "%s/Components/Tuning.cs.meta", dir);
    char *written = sys_read_file(path, &size);
    TIDE_CHECK(written && strcmp(written, meta) == 0);
    free(written);
    snprintf(path, sizeof path, "%s/TideGame.cs", dir);
    char *types = sys_read_file(path, &size);
    TIDE_REQUIRE(types != NULL);
    TIDE_CHECK(!strstr(types, "partial struct Tuning") && !strstr(types, "partial struct Notes"));
    TIDE_CHECK(strstr(types, "public unsafe void PutLocal(byte* into, global::Tide.Unity.TideLocalWriter writer)") != NULL); // Pin's
    free(types);
    snprintf(path, sizeof path, "%s/components.json", dir);
    char *map = sys_read_file(path, &size);
    TIDE_CHECK(map && !strstr(map, "\"Tuning\""));
    free(map);
    free(outline);
    free(schema);
    sys_remove_tree(dir);
}

TIDE_TEST(unity_code_guid_is_the_names)
{
    char a[33], b[33];
    unity_code_guid("Ball", a);
    unity_code_guid("Ball", b);
    TIDE_CHECK(strcmp(a, b) == 0 && strlen(a) == 32);
    TIDE_CHECK(strcmp(a, "ce03b43f744b7347571b2cbb98249f29") == 0); // The Sample's Ball, which its prefabs name
    unity_code_guid("Spinner", b);
    TIDE_CHECK(strcmp(a, b) != 0);
}
