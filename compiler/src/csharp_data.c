// The C# of a game's Tide types for game C# and scripts (csharp_data.h).

#include "csharp_data.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void csharp_put(const csharp_out *o, const char *s)
{
    o->put(o->user, s, strlen(s));
}

static void putf(const csharp_out *o, const char *format, ...) __attribute__((format(printf, 2, 3)));

static void putf(const csharp_out *o, const char *format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (n < 0) return;
    if ((size_t)n < sizeof line) {
        o->put(o->user, line, (size_t)n);
        return;
    }
    char *long_line = malloc((size_t)n + 1);
    if (!long_line) abort();
    va_start(args, format);
    vsnprintf(long_line, (size_t)n + 1, format, args);
    va_end(args);
    o->put(o->user, long_line, (size_t)n);
    free(long_line);
}

// Text into a malloc'd string, for the type's C#
typedef struct text {
    char *s;
    size_t n, capacity;
} text;

static void text_put(void *user, const char *s, const size_t n)
{
    text *t = user;
    if (t->n + n + 1 > t->capacity) {
        t->capacity = (t->n + n + 1) * 2;
        t->s = realloc(t->s, t->capacity);
        if (!t->s) abort();
    }
    memcpy(t->s + t->n, s, n);
    t->n += n;
    t->s[t->n] = '\0';
}

static char *copy(const char *s)
{
    const size_t n = strlen(s);
    char *c = malloc(n + 1);
    if (!c) abort();
    memcpy(c, s, n + 1);
    return c;
}

// ---------------------------------------------------------------------------
// Types

static const struct {
    const char *tide, *api;
} prims[] = {
    {"bool", "bool"}, {"byte", "byte"}, {"int", "int"}, {"char", "char"}, {"long", "long"}, {"float", "float"},
    {"double", "double"}, {"PlayerID", "global::Tide.PlayerID"}, {"float2", "global::Unity.Mathematics.float2"},
    {"float3", "global::Unity.Mathematics.float3"}, {"float4", "global::Unity.Mathematics.float4"},
    {"int2", "global::Unity.Mathematics.int2"}, {"int3", "global::Unity.Mathematics.int3"},
    {"quaternion", "global::Unity.Mathematics.quaternion"}, {"Color", "global::UnityEngine.Color"},
    {"Rect", "global::UnityEngine.Rect"}, {"float4x4", "global::Unity.Mathematics.float4x4"},
};

const char *csharp_data_prim(const char *tide, const size_t n)
{
    for (size_t i = 0; i < sizeof prims / sizeof prims[0]; i++) {
        if (strlen(prims[i].tide) == n && strncmp(prims[i].tide, tide, n) == 0) return prims[i].api;
    }
    return NULL;
}

// A type's C#, and whether it's an array (which an array can't hold here)
static char *type_of(const char *s, size_t n, csharp_named named, void *user, int *length, bool *array);

// A generic's arguments, `count` of them at most, split at its commas outside brackets: how many there are (one more
// than `count` where there are more), each one's C# in `args` (NULL for one C# has none of).
static int args_of(const char *s, const size_t n, char **args, const int count, csharp_named named, void *user)
{
    int found = 0, depth = 0;
    size_t start = 0;
    for (size_t i = 0; i <= n; i++) {
        const char c = i < n ? s[i] : ',';
        if (c == '<' || c == '[') depth++;
        else if (c == '>' || c == ']') depth--;
        else if (c == ',' && depth == 0) {
            if (found == count) return found + 1;
            int length = 0;
            bool array = false;
            args[found++] = type_of(s + start, i - start, named, user, &length, &array);
            start = i + 1;
        }
    }
    return found;
}

static char *type_of(const char *s, size_t n, csharp_named named, void *user, int *length, bool *array)
{
    *length = 0;
    *array = false;
    const char *hash = memchr(s, '#', n);
    if (hash) n = (size_t)(hash - s);
    while (n && *s == ' ') s++, n--;
    while (n && s[n - 1] == ' ') n--;
    if (n > 2 && s[n - 1] == ']') { // An array: T[n], the last [] of T[a][b] its outer length
        size_t open = n - 1;
        while (open > 0 && s[open] != '[') open--;
        const long count = strtol(s + open + 1, NULL, 10);
        int inner = 0;
        bool nested = false;
        char *elem = type_of(s, open, named, user, &inner, &nested);
        if (!elem || nested || count <= 0 || count > 1048576) {
            free(elem);
            return NULL;
        }
        text t = {0};
        text_put(&t, elem, strlen(elem));
        text_put(&t, "[]", 2);
        free(elem);
        *length = (int)count;
        *array = true;
        return t.s;
    }
    const char *lt = memchr(s, '<', n);
    if (lt && s[n - 1] == '>') {
        const size_t name = (size_t)(lt - s);
        char *args[3] = {0};
        const int count = args_of(lt + 1, n - name - 2, args, 2, named, user);
        char *result = NULL;
        bool known = count >= 1 && count <= 2;
        for (int i = 0; i < count && i < 2; i++) known = known && args[i];
        if (known) {
            char line[1024];
            if (name == 4 && strncmp(s, "List", 4) == 0 && count == 1)
                snprintf(line, sizeof line, "global::System.Collections.Generic.List<%s>", args[0]);
            else if (name == 3 && strncmp(s, "Set", 3) == 0 && count == 1)
                snprintf(line, sizeof line, "global::System.Collections.Generic.HashSet<%s>", args[0]);
            else if (name == 3 && strncmp(s, "Map", 3) == 0 && count == 2)
                snprintf(line, sizeof line, "global::System.Collections.Generic.Dictionary<%s, %s>", args[0], args[1]);
            else if (name == 5 && (strncmp(s, "Grid2", 5) == 0 || strncmp(s, "Grid3", 5) == 0) && count == 1)
                snprintf(line, sizeof line, "global::Tide.Grid%c<%s>", s[4], args[0]);
            else
                line[0] = '\0';
            if (line[0]) result = copy(line);
        }
        for (int i = 0; i < 2; i++) free(args[i]);
        // Another of Tide's generic forms (Mesh<V>, Asset<T>...) or a generic struct's instance: the caller's
        const bool collection = (name == 4 && strncmp(s, "List", 4) == 0) || (name == 3 && strncmp(s, "Set", 3) == 0)
                             || (name == 3 && strncmp(s, "Map", 3) == 0) || (name == 5 && strncmp(s, "Grid", 4) == 0);
        return result || collection ? result : named(user, s, n);
    }
    const char *prim = csharp_data_prim(s, n);
    if (prim) return copy(prim);
    if (n == 6 && strncmp(s, "string", 6) == 0) return copy("string");
    if (n == 6 && strncmp(s, "Entity", 6) == 0) return copy("global::Tide.Entity");
    if (n == 11 && strncmp(s, "LocalEntity", 11) == 0) return copy("global::Tide.LocalEntity");
    return n ? named(user, s, n) : NULL;
}

char *csharp_data_type(const char *tide, const size_t n, csharp_named named, void *user, int *length)
{
    bool array = false;
    return type_of(tide, n, named, user, length, &array);
}

// ---------------------------------------------------------------------------
// Names and values

static const char *const keywords[] = {
    "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const", "continue",
    "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern", "false", "finally",
    "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock",
    "long", "namespace", "new", "null", "object", "operator", "out", "override", "params", "private", "protected",
    "public", "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string",
    "struct", "switch", "this", "throw", "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort",
    "using", "virtual", "void", "volatile", "while",
};

void csharp_data_word(const csharp_out *o, const char *s, const size_t n)
{
    for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
        if (strlen(keywords[i]) == n && strncmp(keywords[i], s, n) == 0) {
            o->put(o->user, "@", 1);
            break;
        }
    }
    o->put(o->user, s, n);
}

char *csharp_data_full(const char *base, const char *tide)
{
    text t = {0};
    const csharp_out o = {text_put, &t};
    csharp_put(&o, base);
    for (const char *part = tide; *part;) {
        const char *dot = strchr(part, '.');
        const size_t n = dot ? (size_t)(dot - part) : strlen(part);
        csharp_put(&o, ".");
        csharp_data_word(&o, part, n);
        part += n + (dot ? 1 : 0);
    }
    return t.s;
}

void csharp_data_float(char *buf, const size_t size, const float v)
{
    if (isnan(v)) snprintf(buf, size, "float.NaN");
    else if (isinf(v)) snprintf(buf, size, v > 0 ? "float.PositiveInfinity" : "float.NegativeInfinity");
    else snprintf(buf, size, "%.9gf", (double)v);
}

// ---------------------------------------------------------------------------
// Declarations

// Text in XML: &, < and > as entities
static void put_xml(const csharp_out *o, const char *s, const size_t n)
{
    size_t start = 0;
    for (size_t i = 0; i < n; i++) {
        const char *entity = s[i] == '&' ? "&amp;" : s[i] == '<' ? "&lt;" : s[i] == '>' ? "&gt;" : NULL;
        if (!entity) continue;
        o->put(o->user, s + start, i - start);
        csharp_put(o, entity);
        start = i + 1;
    }
    o->put(o->user, s + start, n - start);
}

void csharp_data_summary(const csharp_out *o, const char *indent, const char *doc, const char *where)
{
    if ((!doc || !*doc) && !where) return;
    if (!where && !strchr(doc, '\n')) {
        putf(o, "%s/// <summary>", indent);
        put_xml(o, doc, strlen(doc));
        csharp_put(o, "</summary>\n");
        return;
    }
    putf(o, "%s/// <summary>\n", indent);
    for (const char *line = doc; line && *line;) {
        const char *end = strchr(line, '\n');
        const size_t n = end ? (size_t)(end - line) : strlen(line);
        putf(o, "%s///%s", indent, n ? " " : "");
        put_xml(o, line, n);
        csharp_put(o, "\n");
        line = end ? end + 1 : NULL;
    }
    if (where) {
        putf(o, "%s/// <para>", indent);
        put_xml(o, where, strlen(where));
        csharp_put(o, "</para>\n");
    }
    putf(o, "%s/// </summary>\n", indent);
}

// A declaration's summary: its doc, and where it's declared ("Tide's component Box3D.Body, declared in ...")
static void put_declared(const csharp_out *o, const char *kind, const char *name, const char *doc, const char *file)
{
    if (!file) return;
    text where = {0};
    const csharp_out w = {text_put, &where};
    putf(&w, "Tide's %s %s, declared in %s.", kind, name, file);
    csharp_data_summary(o, "    ", doc, where.s);
    free(where.s);
}

// What a data struct implements, by Tide's kind of it
static const char *marker_of(const char *kind)
{
    if (strcmp(kind, "component") == 0) return "global::Tide.IComponent";
    if (strcmp(kind, "singleton") == 0) return "global::Tide.ISingleton";
    if (strcmp(kind, "event") == 0) return "global::Tide.IEvent";
    if (strcmp(kind, "input") == 0) return "global::Tide.IInput";
    if (strcmp(kind, "scene") == 0) return "global::Tide.IScene";
    return NULL;
}

void csharp_data_put_struct(const csharp_out *o, const csharp_data_struct *s)
{
    // In its Tide namespace, under Tide.Game
    const char *dot = strrchr(s->name, '.');
    const char *name = dot ? dot + 1 : s->name;
    csharp_put(o, "namespace Tide.Game");
    for (const char *part = s->name; part < name;) {
        const char *next = strchr(part, '.');
        csharp_put(o, ".");
        csharp_data_word(o, part, (size_t)(next - part));
        part = next + 1;
    }
    csharp_put(o, "\n{\n");
    put_declared(o, s->kind, s->name, s->doc, s->file);
    if (s->local) csharp_put(o, "    [global::Tide.Local]\n");
    const char *marker = marker_of(s->kind);
    csharp_put(o, "    public partial struct ");
    csharp_data_word(o, name, strlen(name));
    if (marker) putf(o, " : %s", marker);
    csharp_put(o, "\n    {\n");
    if (s->nested) csharp_put(o, s->nested);
    for (int i = 0; i < s->field_count; i++) {
        const csharp_data_field *f = &s->fields[i];
        if (!f->cs) continue;
        csharp_data_summary(o, "        ", f->doc, NULL);
        csharp_put(o, "        ");
        if (f->local) csharp_put(o, "[global::Tide.Local] ");
        if (f->length) putf(o, "[global::Tide.Length(%d)] ", f->length);
        if (f->initial) putf(o, "[global::Tide.Default(%s)] ", f->initial);
        putf(o, "public %s ", f->cs);
        csharp_data_word(o, f->name, strlen(f->name));
        csharp_put(o, ";\n");
    }
    csharp_put(o, "    }\n}\n");
}

void csharp_data_put_enum(const csharp_out *o, const csharp_data_enum *e)
{
    if (e->ns) putf(o, "namespace Tide.Game.%s\n{\n", e->ns);
    else csharp_put(o, "namespace Tide.Game\n{\n");
    put_declared(o, "enum", e->name, e->doc, e->file);
    putf(o, "    public enum %s : int\n    {\n", e->cs);
    for (int k = 0; k < e->count; k++) {
        if (!e->ids[k]) continue;
        if (e->docs) csharp_data_summary(o, "        ", e->docs[k], NULL);
        putf(o, "        %s = %d,\n", e->ids[k], e->values[k]);
    }
    csharp_put(o, "    }\n}\n");
}
