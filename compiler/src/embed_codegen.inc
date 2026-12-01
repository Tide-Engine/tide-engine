// What a game gives tide/embed.h (codegen_options.embed, tidec --embed):
// tide_game_embed (tide/embed_game.h), in the .c alone, so a game built for
// another program is the same game, by its hash, as one built otherwise.

// What another language reads a field as, where the layout says plain.
// Whether a local field of this type is one another program gives a value: a Texture (its image), or one of that
// program's own objects (UnityEngine.Mesh, UnityEngine.Material, UnityEngine.AudioClip).
static bool embed_given(const type t)
{
    return t.kind == TY_TEXTURE || t.kind == TY_UNITY_MESH || t.kind == TY_UNITY_MATERIAL || t.kind == TY_UNITY_CLIP;
}

static int embed_field_kind(const type t)
{
    switch (t.kind) {
    case TY_STRING: return 1; // TIDE_EMBED_TEXT
    case TY_LIST: return 2;   // TIDE_EMBED_LIST
    case TY_MAP:
    case TY_SET: return 3;    // TIDE_EMBED_MAP
    case TY_GRID: return 4;   // TIDE_EMBED_GRID
    case TY_ENTITY:
    case TY_LOCAL_ENTITY: return 5; // TIDE_EMBED_ENTITY
    default: return 0;
    }
}

// A list whose elements hold nothing in a heap: bytes another program's command can give as they are.
static bool embed_list_plain(const decl *list)
{
    return !type_has_text(list_elem(list));
}

// A value of `t` at `lvalue` (C) made the packet's: its text, lists, maps, sets and grids, wherever they are in it,
// the packet's handles of them (each list, map, set and grid packed by the packers below, which do the same for what
// they hold). `out` is the packet being written.
static void embed_fix_value(sb *o, const type t, const char *lvalue, const char *indent)
{
    if (!type_has_text(t)) return;
    switch (t.kind) {
    case TY_STRING:
        sb_printf(o, "%s{\n%s    const tide_str s = tide_text_view(%s);\n%s    %s.at = s.bytes > 0 ? tide_packet_text(out, s.ptr, (uint32_t)s.bytes) : 0u;\n%s}\n",
                  indent, indent, lvalue, indent, lvalue, indent);
        break;
    case TY_LIST:
        sb_printf(o, "%s%s.at = tide_embed_list%d(%s, out);\n", indent, lvalue, t.decl->index, lvalue);
        break;
    case TY_MAP:
    case TY_SET:
        // A map's value keeps lists and counts: the packet's handle is its first word, the rest zero
        sb_printf(o, "%s{\n%s    const uint32_t h = tide_embed_map%d(%s, out);\n%s    memset(&%s, 0, sizeof %s);\n"
                     "%s    memcpy(&%s, &h, sizeof h);\n%s}\n",
                  indent, indent, t.decl->index, lvalue, indent, lvalue, lvalue, indent, lvalue, indent);
        break;
    case TY_GRID:
        sb_printf(o, "%s%s.at = tide_embed_%s(%s, out);\n", indent, lvalue, grid_shape_name(t.decl), lvalue);
        break;
    case TY_STRUCT:
        sb_printf(o, "%stide_embed_fix_%s(&%s, out);\n", indent, type_cname(t.decl), lvalue);
        break;
    case TY_ARRAY: { // Each element, as a field of its type would be
        sb inner = {0}, element = {0};
        sb_printf(&inner, "%s    ", indent);
        sb_printf(&element, "%s.at[tide_e%d]", lvalue, (int)strlen(indent));
        sb_printf(o, "%sfor (int32_t tide_e%d = 0; tide_e%d < %d; tide_e%d++) {\n", indent, (int)strlen(indent),
                  (int)strlen(indent), t.decl->array_length, (int)strlen(indent));
        embed_fix_value(o, t.decl->fields.items[0].type, element.data, inner.data);
        sb_printf(o, "%s}\n", indent);
        break;
    }
    default:
        // An array or what else keeps text: zeroed, as the packet can't say it
        sb_printf(o, "%smemset(&%s, 0, sizeof %s);\n", indent, lvalue, lvalue);
        break;
    }
}

// Turns `d`'s heap fields in `v` (a pointer to its value, as C) into the packet's handles for them.
static void gen_embed_fix(gen *g, const decl *d)
{
    sb *o = &g->c;
    path_list paths = {0};
    text_paths(d, "", &paths);
    if (!paths.count) return;
    const char *name = type_cname(d);
    sb_printf(o, "TIDE_HELPER void tide_embed_fix_%s(%s *v, tide_packet *out)\n{\n    (void)out;\n", name, name);
    for (int i = 0; i < paths.count; i++) {
        const heap_path *hp = &paths.items[i];
        const type t = hp->list ? (type){TY_LIST, (decl *)hp->list}
                     : hp->map ? (type){hp->map->is_set ? TY_SET : TY_MAP, (decl *)hp->map}
                     : hp->grid ? (type){TY_GRID, (decl *)hp->grid}
                     : hp->array ? (type){TY_ARRAY, (decl *)hp->array}
                     : (type){TY_STRING, NULL};
        sb lvalue = {0};
        sb_printf(&lvalue, "v->%s", hp->path);
        embed_fix_value(o, t, lvalue.data, "    ");
    }
    sb_put(o, "}\n\n");
}

static bool embed_has_fix(const decl *d)
{
    path_list paths = {0};
    text_paths(d, "", &paths);
    return paths.count > 0;
}

// The packers: each list, map, set and grid type's value into the packet's STRINGS, as tide/embed_game.h lays it out,
// what it holds made the packet's too (embed_fix_value): what a field of it holds there, 0 for empty. Their memory is
// the scratch area's, under the caller's mark.
static void gen_embed_packers(gen *g)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    sb_put(o, "// Lists, maps, sets and grids into a view packet's STRINGS (tide/embed_game.h)\n");
    for (int i = 0; i < prog->lists.count; i++) {
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_list%d(tide_list l, tide_packet *out);\n", prog->lists.items[i]->index);
    }
    for (int i = 0; i < prog->maps.count; i++) {
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_map%d(tide_map m, tide_packet *out);\n", prog->maps.items[i]->index);
    }
    for (int i = 0; i < prog->grids.count; i++) {
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_%s(tide_grid g, tide_packet *out);\n", grid_shape_name(prog->grids.items[i]));
    }
    // ...and the fixes of the types they hold, the layout's, the events' and the commands'
    layout_decls fixed = {0};
    for (int i = 0; i < types.count; i++) vec_push(fixed, types.items[i]);
    for (int i = 0; i < prog->events.count; i++) vec_push(fixed, prog->events.items[i]);
    for (int i = 0; i < fixed.count; i++) {
        if (!embed_has_fix(fixed.items[i])) continue;
        bool seen = false;
        for (int k = 0; k < i; k++) seen |= fixed.items[k] == fixed.items[i];
        if (seen) continue;
        sb_printf(o, "TIDE_HELPER void tide_embed_fix_%s(%s *v, tide_packet *out);\n", type_cname(fixed.items[i]),
                  type_cname(fixed.items[i]));
    }
    sb_put(o, "\n");
    for (int i = 0; i < fixed.count; i++) {
        bool seen = false;
        for (int k = 0; k < i; k++) seen |= fixed.items[k] == fixed.items[i];
        if (!seen) gen_embed_fix(g, fixed.items[i]);
    }
    // A list: its elements side by side
    for (int i = 0; i < prog->lists.count; i++) {
        const decl *list = prog->lists.items[i];
        const type element = list_elem(list);
        const char *c = elem_ctype(element);
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_list%d(tide_list l, tide_packet *out)\n{\n", list->index);
        if (!type_has_text(element)) {
            sb_printf(o, "    return tide_packet_list(out, l, (uint32_t)sizeof(%s));\n}\n\n", c);
            continue;
        }
        sb_printf(o, "    const int32_t count = tide_list_count(l);\n"
                     "    if (count <= 0 || (uint64_t)count * sizeof(%s) > UINT32_MAX / 4u) return 0u;\n"
                     "    uint8_t *items = tide_scratch_memory((size_t)count * sizeof(%s));\n"
                     "    for (int32_t i = 0; i < count; i++) {\n"
                     "        %s e;\n        const void *at = tide_list_at(l, i, (uint32_t)sizeof e);\n"
                     "        if (at) memcpy(&e, at, sizeof e);\n        else memset(&e, 0, sizeof e);\n",
                  c, c, c);
        embed_fix_value(o, element, "e", "        ");
        sb_printf(o, "        memcpy(items + (size_t)i * sizeof e, &e, sizeof e);\n    }\n"
                     "    return tide_packet_text(out, items, (uint32_t)((size_t)count * sizeof(%s)));\n}\n\n", c);
    }
    // A map: its count, 0, its keys side by side (to 8 bytes), then its values side by side, in insertion order; a set
    // its keys alone
    for (int i = 0; i < prog->maps.count; i++) {
        const decl *m = prog->maps.items[i];
        const bool set = m->is_set;
        const type key = m->fields.items[0].type;
        const type value = set ? (type){TY_VOID, NULL} : m->fields.items[1].type;
        const char *kc = elem_ctype(key), *vc = set ? "uint8_t" : elem_ctype(value);
        sb values = {0}, kept = {0};
        if (set) {
            sb_put(&values, "0u");
            sb_put(&kept, "0u");
        } else {
            sb_printf(&values, "(uint64_t)count * sizeof(%s)", vc);
            sb_printf(&kept, "(uint64_t)n * sizeof(%s)", vc);
        }
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_map%d(tide_map m, tide_packet *out)\n{\n"
                     "    const int32_t count = tide_map_count(m);\n    if (count <= 0) return 0u;\n"
                     "    const uint64_t keys = ((uint64_t)count * sizeof(%s) + 7u) & ~7ull;\n"
                     "    const uint64_t values = %s;\n"
                     "    if (8u + keys + values > UINT32_MAX / 4u) return 0u;\n"
                     "    uint8_t *blob = tide_scratch_memory((size_t)(8u + keys + values));\n"
                     "    memset(blob, 0, (size_t)(8u + keys + values));\n"
                     "    int64_t order = 0;\n    int32_t next = 0, n = 0;\n"
                     "    for (int32_t i; n < count && (i = tide_map_next(m, &tide_map%d_kind, &order, &next)) >= 0; n++) {\n"
                     "        const tide_map%d_entry *entry = tide_map_entry(m, i, &tide_map%d_kind);\n"
                     "        %s k = entry->%s;\n",
                  m->index, kc, values.data, m->index, m->index, m->index, kc, field_cname(&m->fields.items[0]));
        embed_fix_value(o, key, "k", "        ");
        sb_put(o, "        memcpy(blob + 8u + (size_t)n * sizeof k, &k, sizeof k);\n");
        if (!set) {
            sb_printf(o, "        %s v = entry->%s;\n", vc, field_cname(&m->fields.items[1]));
            embed_fix_value(o, value, "v", "        ");
            sb_put(o, "        memcpy(blob + 8u + keys + (size_t)n * sizeof v, &v, sizeof v);\n");
        }
        sb_printf(o, "    }\n    const uint32_t head[2] = {(uint32_t)n, 0u};\n    memcpy(blob, head, sizeof head);\n"
                     "    return tide_packet_text(out, blob, (uint32_t)(8u + keys + %s));\n}\n\n",
                  kept.data);
    }
    // A grid: its cells' size, dimensions, chunk shifts and size (0 where open), and each chunk it has: its position,
    // then its cells (to 8 bytes)
    for (int i = 0; i < prog->grids.count; i++) {
        const decl *grid = prog->grids.items[i];
        const char *shape = grid_shape_name(grid);
        sb_printf(o, "TIDE_HELPER uint32_t tide_embed_%s(tide_grid g, tide_packet *out)\n{\n", shape);
        if (type_has_text(grid->fields.items[0].type)) {
            sb_put(o, "    (void)g;\n    (void)out;\n    return 0u; // Cells that hold text: not in the packet\n}\n\n");
            continue;
        }
        sb_printf(o, "    const tide_grid_shape *s = &%s;\n    const tide_grid_dir *d = tide_grid_dir_of(g);\n"
                     "    if (!d) return 0u;\n"
                     "    const uint32_t cells = tide_grid_chunk_bytes(s), each = 16u + ((cells + 7u) & ~7u);\n"
                     "    const uint64_t size = 48u + (uint64_t)d->records * each;\n"
                     "    if (size > UINT32_MAX / 4u) return 0u;\n"
                     "    uint8_t *blob = tide_scratch_memory((size_t)size);\n    memset(blob, 0, (size_t)size);\n"
                     "    const int32_t head[12] = {(int32_t)s->dims, (int32_t)s->cell, (int32_t)s->shift[0], (int32_t)s->shift[1],\n"
                     "                              (int32_t)s->shift[2], d->size[0], d->size[1], d->size[2], (int32_t)d->records, 0, 0, 0};\n"
                     "    memcpy(blob, head, sizeof head);\n"
                     "    const tide_heap *heap = tide_heap_read(tide_handle_where(g.at));\n"
                     "    const tide_grid_record *records = tide_grid_records(d);\n"
                     "    for (uint32_t r = 0; r < d->records; r++) {\n"
                     "        uint8_t *at = blob + 48u + (size_t)r * each;\n"
                     "        memcpy(at, records[r].chunk, sizeof records[r].chunk);\n"
                     "        memcpy(at + 16u, tide_grid_chunk_at(heap, records[r].block), cells);\n    }\n"
                     "    return tide_packet_text(out, blob, (uint32_t)size);\n}\n\n",
                  shape);
    }
}

// Whether any of the match's archetypes keeps component `c`.
static bool embed_component_kept(const gen *g, const int c)
{
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (!arch_local(g, a) && arch_stores(g, a, c)) return true;
    }
    return false;
}

// Component `c`'s local placement, which this machine's local entities keep it as (the checker's component_placement:
// a component of its own in the layout, of the same value), where any local archetype keeps it: its index among the
// components, or -1
static int embed_placement(const gen *g, const int c)
{
    const decl *d = g->prog->components.items[c];
    if (d->placement_of || !d->local_placement) return -1;
    const int p = d->local_placement->index;
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (arch_local(g, a) && arch_stores(g, a, p)) return p;
    }
    return -1;
}

// Whether the packet carries component `c`: the match's entities keep it, or this machine's local entities do
static bool embed_component_carried(const gen *g, const int c)
{
    return embed_component_kept(g, c) || embed_placement(g, c) >= 0;
}

// Whether the schema lists component `c` as one: every match component the game declares, whether or not an
// entity has it yet, as an editor can give it to one (a Unity prefab's TideEntity), which then has it; and one only
// local entities have
static bool embed_component_listed(const gen *g, const int c)
{
    const decl *d = g->prog->components.items[c];
    return embed_component_carried(g, c) || (!d->is_local && !d->builtin && !d->placement_of && d->unit);
}

// Whether the packet may carry local archetype `a`'s entities: it keeps a component's local placement, which another
// program shows local entities by (tide_packet.shown_local, by the component's own type)
static bool embed_local_archetype(const gen *g, const int a)
{
    if (!arch_local(g, a)) return false;
    for (int c = 0; c < g->prog->components.count; c++) {
        const decl *d = g->prog->components.items[c];
        if (d->placement_of && arch_stores(g, a, c)) return true;
    }
    return false;
}

// Whether the packet shows any local entity: the game's local archetypes keep a placed component
static bool embed_any_local(const gen *g)
{
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (embed_local_archetype(g, a)) return true;
    }
    return false;
}

// The test of whether the packet shows local archetype `a`'s entities, as C: any of its placed components the other
// program shows local entities by. With `row`, the row `i`'s, its sparse components where it has them; else the
// archetype's, for any row (a sparse one counting as had)
static void embed_local_shown(gen *g, sb *o, const int a, const bool row)
{
    const program *prog = g->prog;
    const layout_decls types = layout_types(prog);
    int said = 0;
    for (int c = 0; c < prog->components.count; c++) {
        const decl *d = prog->components.items[c];
        if (!d->placement_of || !arch_stores(g, a, c)) continue;
        const int type = layout_index(&types, d->placement_of);
        if (type < 0) continue;
        if (row && comp_sparse(g, c)) {
            sb_printf(o, "%s(%s && tide_packet_shows_local(out, %du))", said++ ? " || " : "", presence_cell(g, "l", a, c, "i", false), type);
        } else {
            sb_printf(o, "%stide_packet_shows_local(out, %du)", said++ ? " || " : "", type);
        }
    }
    if (!said) sb_put(o, "false");
}

// This machine's local entities the other program shows (tide_packet.shown_local) into the packet's entities, after
// the match's: each flagged local, with its own place map (tide_packet_local_place). Its parents once they all have
// their places. `indent` the code's.
static void gen_embed_local_entities(gen *g, const char *indent)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    if (!embed_any_local(g)) return;
    sb_printf(o, "%s// This machine's local entities the other program shows: theirs is the local world's namespace\n"
                 "%sconst uint32_t local_from = n;\n%s(void)local_from;\n", indent, indent, indent);
    for (int a = 0; a < prog->archetypes.count; a++) {
        if (!embed_local_archetype(g, a)) continue;
        bool sparse = false;
        for (int c = 0; c < prog->components.count; c++) {
            sparse |= prog->components.items[c]->placement_of && arch_stores(g, a, c) && comp_sparse(g, c);
        }
        sb_printf(o, "%sif (tide_lshow%d) {\n%s    for (uint32_t i = 0; i < l->%s.count; i++) {\n", indent, a, indent, arch_name(g, a));
        sb_printf(o, "%s        if (tide_row_gone(%s)) continue;\n", indent, arch_cell(g, "l", a, 0, "tide_entity", "i", false));
        sb_printf(o, "%s        const tide_entity e = *%s;\n", indent, arch_cell(g, "l", a, 0, "tide_entity", "i", false));
        // Shown by a component it has, or by the prefab it's the root of (the prefab is said either way, for the
        // other program's rules to go by)
        if (local_prefab_roots(g)) sb_printf(o, "%s        const uint32_t prefab = tide_prefab_of(l, e);\n", indent);
        sb_printf(o, "%s        if (!(", indent);
        if (sparse) embed_local_shown(g, o, a, true);
        else sb_printf(o, "tide_lcomp%d", a);
        if (local_prefab_roots(g)) sb_put(o, " || tide_packet_shows_local_prefab(out, prefab)");
        sb_put(o, ")) continue;\n");
        sb_printf(o, "%s        const uint32_t row[8] = {(uint32_t)e.birth, (uint32_t)(e.birth >> 32), (uint32_t)e.lineage, (uint32_t)(e.lineage >> 32),\n"
                     "%s                                 TIDE_PACKET_LOCAL_ENTITY, %s, TIDE_PACKET_NONE, tide_entity_born(&l->entities, e)};\n"
                     "%s        memcpy(tide_packet_grow(out, TIDE_PACKET_ENTITY, false), row, sizeof row);\n"
                     "%s        tide_packet_local_place(out, e, n);\n%s        n++;\n%s    }\n%s}\n",
                  indent, indent, local_prefab_roots(g) ? "prefab" : "TIDE_PACKET_NONE", indent, indent, indent, indent, indent);
    }
    if (prog->hierarchy[1]) { // Parents, of the local world's, now every shown one has its place
        sb_printf(o, "%sfor (uint32_t k = local_from; k < n; k++) {\n"
                     "%s    uint32_t row[8];\n%s    uint8_t *at = out->bytes + TIDE_PACKET_HEADER + (size_t)k * TIDE_PACKET_ENTITY;\n"
                     "%s    memcpy(row, at, sizeof row);\n"
                     "%s    const tide_entity parent = tide_local_parent_of(l, (tide_entity){(uint64_t)row[0] | (uint64_t)row[1] << 32, (uint64_t)row[2] | (uint64_t)row[3] << 32});\n"
                     "%s    row[6] = tide_packet_find_local(out, parent);\n%s    memcpy(at, row, sizeof row);\n%s}\n",
                  indent, indent, indent, indent, indent, indent, indent, indent);
    }
}

// Whether each local archetype's entities are shown, for gen_embed_local_entities and gen_embed_local_rows: by a
// component of theirs (tide_lcomp), or, where local code makes prefabs, any of them may be by its prefab
static void gen_embed_local_shows(gen *g, const char *indent)
{
    sb *o = &g->c;
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (!embed_local_archetype(g, a)) continue;
        sb_printf(o, "%sconst bool tide_lcomp%d = ", indent, a);
        embed_local_shown(g, o, a, false);
        sb_printf(o, ";\n%sconst bool tide_lshow%d = tide_lcomp%d%s;\n%s(void)tide_lcomp%d;\n%s(void)tide_lshow%d;\n", indent, a, a,
                  local_prefab_roots(g) ? " || out->shown_local_prefabs != NULL" : "", indent, a, indent, a);
    }
}

// For each row of a shown local entity with placement `p` (a component's on local entities): `body`, with `e` the
// entity, `place` its place among the packet's, and TIDE_EMBED_ROW its value
static void gen_embed_local_rows(gen *g, const int p, const char *body)
{
    sb *o = &g->c;
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (!embed_local_archetype(g, a) || !arch_stores(g, a, p)) continue;
        sb_printf(o, "        if (tide_lshow%d) for (uint32_t i = 0; i < l->%s.count; i++) {\n", a, arch_name(g, a));
        sb_printf(o, "            if (tide_row_gone(%s)) continue;\n", arch_cell(g, "l", a, 0, "tide_entity", "i", false));
        if (comp_sparse(g, p)) sb_printf(o, "            if (!%s) continue;\n", presence_cell(g, "l", a, p, "i", false));
        sb_printf(o, "            const tide_entity e = *%s;\n"
                     "            const uint32_t place = tide_packet_find_local(out, e);\n"
                     "            if (place == TIDE_PACKET_NONE) continue; // Not shown\n",
                  arch_cell(g, "l", a, 0, "tide_entity", "i", false));
        sb_printf(o, "#define TIDE_EMBED_ROW tide_row_%s(&l->%s, %s, %d, i)\n", type_cname(g->prog->components.items[p]), arch_name(g, a),
                  arch_columns(g, a), arch_column(g, a, p));
        sb_put(o, body);
        sb_put(o, "#undef TIDE_EMBED_ROW\n        }\n");
    }
}

// For each of the match's rows that have component `c`: `body`, with `e` the
// entity and `i` the row of archetype `a`.
// In a sharded game, for each world the frame draws (tide_frame_shards), with
// `w`, `previous` and `alpha` that world's, what it draws of its rows
static void gen_embed_worlds_begin(gen *g)
{
    if (!sharded(g)) return;
    sb_put(&g->c, "        for (int32_t tide_k = -1; tide_k < (int32_t)tide_view_more_count; tide_k++) {\n"
                  "        const tide_view_worlds *tide_v = tide_view_of(tide_k);\n"
                  "        if (!tide_v->current) continue;\n"
                  "        tide_view_switch(tide_k, (tide_local *)(uintptr_t)l);\n"
                  "        const tide_world *w = tide_v->current;\n        const tide_world *previous = tide_v->previous;\n"
                  "        const float alpha = tide_k < 0 ? home_alpha : tide_v->alpha;\n"
                  "        (void)previous;\n        (void)alpha;\n");
}

static void gen_embed_worlds_end(gen *g)
{
    if (sharded(g)) sb_put(&g->c, "        }\n        tide_view_switch(-1, (tide_local *)(uintptr_t)l);\n");
}

static void gen_embed_rows(gen *g, const int c, const char *body)
{
    sb *o = &g->c;
    gen_embed_worlds_begin(g);
    for (int a = 0; a < g->prog->archetypes.count; a++) {
        if (arch_local(g, a) || !arch_stores(g, a, c)) continue;
        sb_printf(o, "        for (uint32_t i = 0; i < w->%s.count; i++) {\n", arch_name(g, a));
        sb_printf(o, "            if (tide_row_gone(%s)) continue; // A hole (tide_table_remove)\n", arch_cell(g, "w", a, 0, "tide_entity", "i", false));
        if (comp_sparse(g, c)) sb_printf(o, "            if (!%s) continue;\n", presence_cell(g, "w", a, c, "i", false));
        sb_printf(o, "            const tide_entity e = *%s;\n            (void)e;\n", arch_cell(g, "w", a, 0, "tide_entity", "i", false));
        if (sharded(g)) sb_put(o, "            if (tide_view_hides(w, e)) continue; // Another world drawn has it\n");
        sb_printf(o, "#define TIDE_EMBED_ROW tide_row_%s(&w->%s, %s, %d, i)\n", type_cname(g->prog->components.items[c]),
                  arch_name(g, a), arch_columns(g, a), arch_column(g, a, c));
        sb_put(o, body);
        sb_put(o, "#undef TIDE_EMBED_ROW\n        }\n");
    }
    gen_embed_worlds_end(g);
}

// The match's events tidec --embed taps (add_embed_taps in compile.c): those with a tap among their local handlers.
// The schema numbers them after the commands, in the game's order.
static bool embed_tapped(const decl *event)
{
    for (int i = 0; i < event->listeners.count; i++) {
        if (event->listeners.items[i]->embed_tap) return true;
    }
    return false;
}

static int embed_event_count(const program *prog)
{
    int n = 0;
    for (int i = 0; i < prog->events.count; i++) n += embed_tapped(prog->events.items[i]);
    return n;
}

static int embed_event_type(const program *prog, const layout_decls *types, const decl *event)
{
    int n = types->count + prog->command_types.count;
    for (int i = 0; i < prog->events.count; i++) {
        if (prog->events.items[i] == event) return n;
        n += embed_tapped(prog->events.items[i]);
    }
    return -1;
}

// What the taps call as they hear an event (gen_heard), before the frame's views: its record, kept until the next
// packet takes it, with its text and containers copied out of the heap it was heard with into the store's STRINGS. The
// packet takes those first, before anything of its own, so their handles are the packet's as they are.
static void gen_embed_heard(gen *g)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    sb_put(o, "#include \"tide/embed_game.h\"\n\n");
    gen_embed_packers(g);
    if (!embed_event_count(prog)) return;
    const layout_decls types = layout_types(prog);
    sb_put(o, "// The match's events this machine heard since the last view packet, as its local handlers would, for another\n"
              "// program (tide/embed.h): the packet's EVENTS records, and in its text what their heap fields held\n"
              "static tide_packet tide_embed_heard_store;\nstatic uint32_t tide_embed_heard_count;\n"
              "// A packet took them: they go as the next is heard or the next frame's packet is written, and till then\n"
              "// the same packet written again (tide_packet.again) carries them again\n"
              "static bool tide_embed_heard_taken;\n"
              "// Which events the other program hears (the last packet's tide_packet.wanted): the rest aren't kept\n"
              "static const uint64_t *tide_embed_heard_wanted;\nstatic uint32_t tide_embed_heard_wanted_types;\n\n"
              "static void tide_embed_heard_drop(void)\n{\n"
              "    tide_embed_heard_store.size = 0;\n    tide_embed_heard_store.text_size = 0;\n"
              "    tide_embed_heard_store.entry_count = 0;\n    tide_embed_heard_count = 0;\n"
              "    tide_embed_heard_taken = false;\n}\n\n"
              "TIDE_HELPER bool tide_embed_heard_wants(const uint32_t type)\n{\n"
              "    return !tide_embed_heard_wanted || type >= tide_embed_heard_wanted_types\n"
              "        || (tide_embed_heard_wanted[type >> 6] >> (type & 63u) & 1u) != 0;\n}\n\n");
    for (int i = 0; i < prog->events.count; i++) {
        const decl *d = prog->events.items[i];
        if (!embed_tapped(d)) continue;
        const char *name = type_cname(d);
        const bool fix = embed_has_fix(d);
        sb_printf(o, "TIDE_HELPER void tide_embed_heard_%s(const %s *value, const bool verified, const tide_entity target, "
                     "const uint32_t tick)\n{\n"
                     "    if (tide_embed_heard_taken) tide_embed_heard_drop(); // The last packet had what was heard before\n"
                     "    if (!tide_embed_heard_wants(%du)) return;\n    %s v = *value;\n",
                  name, name, embed_event_type(prog, &types, d), name);
        if (fix) {
            sb_printf(o, "    const uint64_t mark = tide_scratch_mark();\n    tide_embed_fix_%s(&v, &tide_embed_heard_store);\n"
                         "    tide_scratch_reset(mark);\n", name);
        }
        sb_printf(o, "    const uint32_t value_bytes = ((uint32_t)sizeof v + 7u) & ~7u;\n"
                     "    const uint32_t head[10] = {TIDE_PACKET_EVENT + value_bytes, %du, verified ? 2u : 1u, tick, (uint32_t)target.birth, (uint32_t)(target.birth >> 32),\n"
                     "                              (uint32_t)target.lineage, (uint32_t)(target.lineage >> 32), TIDE_PACKET_NONE, 0u};\n"
                     "    uint8_t *at = tide_packet_grow(&tide_embed_heard_store, TIDE_PACKET_EVENT + value_bytes, true);\n"
                     "    memcpy(at, head, sizeof head);\n    memcpy(at + TIDE_PACKET_EVENT, &v, sizeof v);\n"
                     "    tide_embed_heard_count++;\n}\n\n",
                  embed_event_type(prog, &types, d));
    }
    sb_put(o, "// The store's STRINGS into a packet that has none yet: its handles, entry for entry, are the packet's\n"
              "static void tide_embed_heard_strings(tide_packet *out)\n{\n"
              "    for (uint32_t i = 0; i < tide_embed_heard_store.entry_count; i++) {\n"
              "        const uint32_t *entry = tide_embed_heard_store.entries + (size_t)i * 2u;\n"
              "        tide_packet_text(out, tide_embed_heard_store.text + entry[0], entry[1]);\n    }\n}\n\n"
              "// The records, each with where its entity is among the packet's while it's the same one\n"
              "static void tide_embed_heard_write(tide_packet *out)\n{\n"
              "    if (!tide_embed_heard_count) return;\n"
              "    const uint32_t size = tide_embed_heard_store.size;\n"
              "    const uint32_t section[6] = {TIDE_PACKET_EVENTS, 0u, tide_embed_heard_count, 0u, size, 0u};\n"
              "    uint8_t *records = tide_packet_grow(out, TIDE_PACKET_SECTION + size, true);\n"
              "    memcpy(records, section, sizeof section);\n    out->sections++;\n    records += TIDE_PACKET_SECTION;\n"
              "    memcpy(records, tide_embed_heard_store.bytes, size);\n"
              "    for (uint32_t at = 0; at + TIDE_PACKET_EVENT <= size;) {\n"
              "        uint32_t head[10];\n        memcpy(head, records + at, sizeof head);\n"
              "        const tide_entity target = {(uint64_t)head[4] | (uint64_t)head[5] << 32, (uint64_t)head[6] | (uint64_t)head[7] << 32};\n"
              "        head[8] = tide_packet_find_entity(out, target);\n"
              "        memcpy(records + at, head, sizeof head);\n"
              "        at += head[0] ? head[0] : size;\n    }\n"
              "    tide_embed_heard_taken = true;\n}\n\n");
}

// Whether the game has local singletons another program reads
static bool embed_any_local_singleton(const program *prog)
{
    const layout_decls types = layout_types(prog);
    for (int i = 0; i < prog->singletons.count; i++) {
        if (layout_index(&types, prog->singletons.items[i]) >= 0 && prog->singletons.items[i]->is_local) return true;
    }
    return false;
}

// This machine's local singletons into the view packet, as they are, for the other program to read as any singleton (a
// SINGLETON section of the local singleton's type), at `indent`.
static void gen_packet_local_singletons(gen *g, const char *indent)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        if (layout_index(&types, d) < 0 || !d->is_local) continue;
        const char *name = type_cname(d);
        sb_printf(o, "%sif (tide_packet_wants(out, %du)) { // %s, this machine's\n%s    %s value = l->%s;\n", indent, layout_index(&types, d),
                  name, indent, name, name);
        if (embed_has_fix(d)) sb_printf(o, "%s    tide_embed_fix_%s(&value, out);\n", indent, name);
        sb_printf(o, "%s    memcpy(tide_packet_section(out, TIDE_PACKET_SINGLETON, %du, 1, (uint32_t)sizeof value, NULL), &value, sizeof value);\n%s}\n",
                  indent, layout_index(&types, d), indent);
    }
}

// Each component's section: its rows and values, the match's (`match`, blended as views see them) and then the shown
// local entities' (as they are, the local placement's rows of it under the component's own type); then a match
// component's local fields. Without `match`, outside a match: the local entities' alone.
static void gen_embed_component_sections(gen *g, const bool match, const bool locals)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    for (int c = 0; c < prog->components.count; c++) {
        const decl *d = prog->components.items[c];
        const bool kept = match && embed_component_kept(g, c);
        const int placed = locals ? embed_placement(g, c) : -1;
        if (!kept && placed < 0) continue;
        const char *name = type_cname(d);
        // Only what the other program reads (tide_packet.wanted): the rest costs this test
        sb_printf(o, "    if (tide_packet_wants(out, %du)) { // %s\n        uint32_t count = 0;\n", layout_index(&types, d), name);
        if (kept) gen_embed_rows(g, c, "            count++;\n");
        if (placed >= 0) gen_embed_local_rows(g, placed, "            (void)place;\n            count++;\n");
        sb_printf(o, "        uint32_t *rows;\n"
                     "        uint8_t *values = tide_packet_section(out, TIDE_PACKET_COMPONENT, %du, count, (uint32_t)sizeof(%s), &rows);\n"
                     "        uint32_t k = 0;\n", layout_index(&types, d), name);
        if (kept) {
            sb body = {0};
            sb_printf(&body, "            %s value = TIDE_EMBED_ROW;\n", name);
            if (!d->is_local && decl_blends(d)) {
                sb_printf(&body, "            %s before_value;\n"
                                 "            const %s *before = previous ? tide_prev_%s(previous, w, e, &before_value) : NULL;\n",
                          name, name, name);
                if (blend_reads_heap(d)) sb_printf(&body, "            tide_blend_owned_%s(&value, before, alpha, previous, w);\n", name);
                else sb_printf(&body, "            tide_blend_%s(&value, before, alpha);\n", name);
            }
            if (embed_has_fix(d)) sb_printf(&body, "            tide_embed_fix_%s(&value, out);\n", name);
            sb_printf(&body, "            rows[k] = tide_packet_find_entity(out, e);\n"
                             "            memcpy(values + (size_t)k * sizeof value, &value, sizeof value);\n            k++;\n");
            gen_embed_rows(g, c, body.data);
        }
        if (placed >= 0) { // This machine's, as they are: the local world isn't blended
            sb local_rows = {0};
            sb_printf(&local_rows, "            %s value = TIDE_EMBED_ROW;\n", name);
            if (embed_has_fix(d)) sb_printf(&local_rows, "            tide_embed_fix_%s(&value, out);\n", name);
            sb_put(&local_rows, "            rows[k] = place;\n"
                                "            memcpy(values + (size_t)k * sizeof value, &value, sizeof value);\n            k++;\n");
            gen_embed_local_rows(g, placed, local_rows.data);
        }
        sb_put(o, "        (void)rows;\n        (void)values;\n        (void)k;\n    }\n");
        if (kept && d->local_part) {
            const decl *part = d->local_part;
            const char *part_name = type_cname(part);
            sb_printf(o, "    if (tide_packet_wants(out, %du)) { // %s's local fields\n        uint32_t count = 0;\n",
                      layout_index(&types, d), name);
            gen_embed_rows(g, c, "            count++;\n");
            sb_printf(o, "        uint32_t *rows;\n"
                         "        uint8_t *values = tide_packet_section(out, TIDE_PACKET_COMPONENT_LOCAL, %du, count, (uint32_t)sizeof(%s), &rows);\n"
                         "        uint32_t k = 0;\n", layout_index(&types, part), part_name);
            sb local_body = {0};
            sb_printf(&local_body, "            %s value = tide_get_%s_local(l, e);\n", part_name, name);
            if (embed_has_fix(part)) sb_printf(&local_body, "            tide_embed_fix_%s(&value, out);\n", part_name);
            sb_put(&local_body, "            rows[k] = tide_packet_find_entity(out, e);\n"
                                "            memcpy(values + (size_t)k * sizeof value, &value, sizeof value);\n            k++;\n");
            gen_embed_rows(g, c, local_body.data);
            sb_put(o, "    }\n");
        }
    }
}

// The view packet: what views see this frame (tide/embed_game.h says its bytes), as function `fn`. With `heard_wanted`,
// the events this machine heard since the last one (tidec --embed's taps); a dev build's inspector has none
static void gen_packet_view(gen *g, const char *fn, const bool heard_wanted)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    // A dev build's inspector's (tide_inspect_match) is made small, not fast: it runs while someone looks at the
    // inspector, and optimizing a big game's for speed was a second of its plumbing's compile
    sb_printf(o, "%sstatic void %s(const void *world, const void *previous_world, float alpha, const void *local_state,\n"
              "                            uint32_t verified_tick, tide_packet *out)\n{\n"
              "    const tide_world *w = world;\n    const tide_world *previous = previous_world;\n"
              "    const tide_local *l = local_state;\n    (void)previous;\n    (void)l;\n"
              "    tide_packet_begin(out);\n", strncmp(fn, "tide_inspect", 12) == 0 ? "__attribute__((cold, minsize)) " : "", fn);
    const bool heard = heard_wanted && embed_event_count(prog) > 0;
    if (heard) {
        sb_put(o, "    tide_embed_heard_wanted = out->wanted;\n    tide_embed_heard_wanted_types = out->wanted_types;\n"
                  "    if (tide_embed_heard_taken && !out->again) tide_embed_heard_drop(); // The last packet's\n");
    }
    const bool inspector = strncmp(fn, "tide_inspect", 12) == 0;
    // This machine's local entities a dev build's inspector has in its local packet (tide_inspect_local)
    const bool locals = !inspector && embed_any_local(g);
    sb_printf(o, "    if (!w) {\n%s        uint32_t n = 0;\n", heard ? "        tide_embed_heard_drop(); // Nothing's heard outside a match\n" : "");
    // This machine's local entities and singletons outside a match too, as local state is there before one starts and
    // after it ends (views run on it): the other program shows and reads them, and writes them from what they hold
    if (!inspector && (locals || embed_any_local_singleton(prog))) {
        sb_put(o, "        if (l) {\n");
        if (world_heap(prog, true)) sb_put(o, "            tide_text_use(NULL, (tide_heaps *)(uintptr_t)&l->heap);\n");
        sb_put(o, "            const uint64_t mark = tide_scratch_mark();\n");
        if (locals) {
            gen_embed_local_shows(g, "            ");
            gen_embed_local_entities(g, "            ");
            gen_embed_component_sections(g, false, true);
        }
        gen_packet_local_singletons(g, "            ");
        sb_put(o, "            tide_scratch_reset(mark);\n        }\n");
    }
    sb_printf(o, "        tide_packet_end(out, 0x%016llXull, false, 0, verified_tick, 1.0f, n);\n        return;\n    }\n",
              (unsigned long long)g->game_hash);
    sb_put(o, "    if (!(alpha >= 0.0f && alpha <= 1.0f)) alpha = 1.0f;\n");
    if (heard) sb_put(o, "    tide_embed_heard_strings(out); // First, so the heard events' handles are the packet's\n");
    if (world_heap(prog, false) || world_heap(prog, true)) {
        sb_printf(o, "    tide_text_use(%s, %s);\n", world_heap(prog, false) ? "(tide_heaps *)(uintptr_t)&w->heap" : "NULL",
                  world_heap(prog, true) ? "(tide_heaps *)(uintptr_t)&l->heap" : "NULL");
    }
    sb_put(o, "    const uint64_t mark = tide_scratch_mark();\n");
    if (sharded(g)) { // Every world the frame drew: the host gave the others again (tide_frame_shards)
        sb_put(o, "    const float home_alpha = alpha;\n"
                  "    tide_view_home = (tide_view_worlds){.current = w, .previous = previous, .alpha = alpha};\n"
                  "");
    }
    sb_put(o, "    uint32_t n = 0;\n");
    const int owner = prog->owner ? prog->owner->index : -1;
    if (owner >= 0) {
        sb_printf(o, "    const tide_player_id me = l->%s.%s;\n    (void)me;\n", type_cname(prog->session),
                  field_cname(&prog->session->fields.items[1]));
    }
    // Every entity of the match, with its owner's flags
    gen_embed_worlds_begin(g);
    for (int a = 0; a < prog->archetypes.count; a++) {
        if (arch_local(g, a)) continue;
        sb_printf(o, "    for (uint32_t i = 0; i < w->%s.count; i++) {\n", arch_name(g, a));
        sb_printf(o, "        if (tide_row_gone(%s)) continue; // A hole (tide_table_remove)\n", arch_cell(g, "w", a, 0, "tide_entity", "i", false));
        sb_printf(o, "        const tide_entity e = *%s;\n        uint32_t flags = 0;\n", arch_cell(g, "w", a, 0, "tide_entity", "i", false));
        if (sharded(g)) sb_put(o, "        if (tide_view_hides(w, e)) continue; // Another world drawn has it\n");
        if (owner >= 0 && arch_stores(g, a, owner)) {
            if (comp_sparse(g, owner)) sb_printf(o, "        if (%s) {\n", presence_cell(g, "w", a, owner, "i", false));
            else sb_put(o, "        {\n");
            sb_printf(o, "            const %s o = tide_row_%s(&w->%s, %s, %d, i);\n", type_cname(prog->owner), type_cname(prog->owner),
                      arch_name(g, a), arch_columns(g, a), arch_column(g, a, owner));
            sb_printf(o, "            if (!tide_player_is_null(o.%s)) flags |= 2u;\n"
                         "            if (!tide_player_is_null(o.%s) && tide_player_equal(o.%s, me)) flags |= 1u;\n        }\n",
                      field_cname(&prog->owner->fields.items[0]), field_cname(&prog->owner->fields.items[0]),
                      field_cname(&prog->owner->fields.items[0]));
        }
        // ...and what it was spawned as, which tells another program's object for it from one for another entity a
        // rollback gave its handle
        sb_put(o, "        const uint32_t row[8] = {(uint32_t)e.birth, (uint32_t)(e.birth >> 32), (uint32_t)e.lineage, (uint32_t)(e.lineage >> 32), flags, TIDE_PACKET_NONE, TIDE_PACKET_NONE,\n"
                  "                                 tide_entity_born(&w->entities, e)};\n"
                  "        memcpy(tide_packet_grow(out, TIDE_PACKET_ENTITY, false), row, sizeof row);\n"
                  "        tide_packet_entity_place(out, e, n);\n        n++;\n    }\n");
    }
    gen_embed_worlds_end(g);
    // Parents, now every entity has its place
    if (prog->hierarchy[0]) {
        // In a sharded game, as the world that owns each has it (tide_view_parent_of)
        sb_printf(o, "    for (uint32_t k = 0; k < n; k++) {\n"
                     "        uint32_t row[8];\n        uint8_t *at = out->bytes + TIDE_PACKET_HEADER + (size_t)k * TIDE_PACKET_ENTITY;\n"
                     "        memcpy(row, at, sizeof row);\n"
                     "        const tide_entity parent = tide_%sparent_of(w, (tide_entity){(uint64_t)row[0] | (uint64_t)row[1] << 32, (uint64_t)row[2] | (uint64_t)row[3] << 32});\n"
                     "        row[6] = tide_packet_find_entity(out, parent);\n        memcpy(at, row, sizeof row);\n    }\n",
                  sharded(g) ? "view_" : "");
    }
    // ...then this machine's local entities the other program shows, after them
    if (locals) {
        gen_embed_local_shows(g, "    ");
        gen_embed_local_entities(g, "    ");
    }
    // Each component's rows and values, the match's blended as views see them and the local entities' as they are; then
    // its local fields
    gen_embed_component_sections(g, true, locals);
    // The match's singletons, blended, and their local fields; and this machine's local singletons, as they are, for
    // the other program to read as any singleton (a SINGLETON section of the local singleton's type). A dev build's
    // inspector has them in its local packet instead (tide_inspect_local).
    if (!inspector) gen_packet_local_singletons(g, "    ");
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        if (layout_index(&types, d) < 0 || d->is_local) continue;
        const char *name = type_cname(d);
        sb_printf(o, "    if (tide_packet_wants(out, %du)) { // %s\n        %s value = w->%s;\n", layout_index(&types, d), name, name, name);
        if (decl_blends(d)) {
            if (blend_reads_heap(d)) sb_printf(o, "        tide_blend_owned_%s(&value, previous ? &previous->%s : NULL, alpha, previous, w);\n", name, name);
            else sb_printf(o, "        tide_blend_%s(&value, previous ? &previous->%s : NULL, alpha);\n", name, name);
        }
        if (embed_has_fix(d)) sb_printf(o, "        tide_embed_fix_%s(&value, out);\n", name);
        sb_printf(o, "        memcpy(tide_packet_section(out, TIDE_PACKET_SINGLETON, %du, 1, (uint32_t)sizeof value, NULL), &value, sizeof value);\n    }\n",
                  layout_index(&types, d));
        if (d->local_part && layout_index(&types, d->local_part) >= 0) {
            const char *part_name = type_cname(d->local_part);
            sb_printf(o, "    if (tide_packet_wants(out, %du)) { // %s's local fields\n        %s value = l->%s_local;\n",
                      layout_index(&types, d), name, part_name, name);
            if (embed_has_fix(d->local_part)) sb_printf(o, "        tide_embed_fix_%s(&value, out);\n", part_name);
            sb_printf(o, "        memcpy(tide_packet_section(out, TIDE_PACKET_SINGLETON_LOCAL, %du, 1, (uint32_t)sizeof value, NULL), &value, sizeof value);\n    }\n",
                      layout_index(&types, d->local_part));
        }
    }
    // What this machine heard since the last packet
    if (heard) sb_put(o, "    tide_embed_heard_write(out);\n");
    // The other worlds were for this packet alone, as for a frame
    if (sharded(g)) sb_put(o, "    tide_view_more_count = 0u;\n    tide_view_home = (tide_view_worlds){0};\n    tide_view_drop_grids();\n");
    sb_printf(o, "    tide_scratch_reset(mark);\n"
                 "    tide_packet_end(out, 0x%016llXull, true, (uint32_t)w->Time.tick, verified_tick, alpha, n);\n}\n\n",
              (unsigned long long)g->game_hash);
}

// ---------------------------------------------------------------------------
// Local state another program writes (tide_embed_game.write_local, tide_embed_local_value): a local part's value, or a
// wholly local singleton's, as the view packet has one, its text and containers in what follows it (as a command's:
// a u32 count, its {offset, length} entries, their bytes), each a handle of its entry's place + 1, 0 for empty, and
// TIDE_EMBED_KEEP for one the other program leaves as it is. Everything is checked as it's read; what's made is the
// scratch area's until the whole value is, and then goes into the local state field by field.

// Whether a field of type `t` keeps what it has, whatever another program gives: a rendering resource, a sound, a
// font, C's resident state, a mesh or a model, a function, and Tide's own structs (Random, Sound...), which no other
// program says. Inside a list, a map or a grid such a value is zero. Unity's objects are numbers, given as any value.
static bool embed_kept(const type t)
{
    switch (t.kind) {
    case TY_TEXTURE:
    case TY_DEPTH_TEXTURE:
    case TY_CUBEMAP:
    case TY_TEXTURE_ARRAY:
    case TY_DEPTH_TEXTURE_ARRAY:
    case TY_RENDER_TARGET:
    case TY_CLIP:
    case TY_RESIDENT:
    case TY_FONT:
    case TY_GPU_LIST:
    case TY_TEXTURE3D:
    case TY_DEPTH_CUBEMAP:
    case TY_MESH:
    case TY_DRAW_LIST:
    case TY_ACTION:
        return true;
    case TY_STRUCT:
        return t.decl->builtin && !t.decl->optional_of;
    default:
        return false;
    }
}

// Whether a value of `t` given by another program needs more than its bytes: text and containers made of what
// follows it, a bool or a char made one of its values, a kept field zeroed
static bool embed_needs_make(const type t)
{
    if (embed_kept(t)) return true;
    switch (t.kind) {
    case TY_BOOL:
    case TY_CHAR:
    case TY_STRING:
    case TY_LIST:
    case TY_MAP:
    case TY_SET:
    case TY_GRID:
        return true;
    case TY_ARRAY:
        return embed_needs_make(t.decl->fields.items[0].type);
    case TY_STRUCT:
        for (int i = 0; i < t.decl->fields.count; i++) {
            if (embed_needs_make(t.decl->fields.items[i].type)) return true;
        }
        return false;
    default:
        return false;
    }
}

// ...and whether one goes into the local state other than by its bytes: it holds text, containers or kept fields
static bool embed_needs_put(const type t)
{
    if (embed_kept(t)) return true;
    switch (t.kind) {
    case TY_STRING:
    case TY_LIST:
    case TY_MAP:
    case TY_SET:
    case TY_GRID:
        return true;
    case TY_ARRAY:
        return embed_needs_put(t.decl->fields.items[0].type);
    case TY_STRUCT:
        for (int i = 0; i < t.decl->fields.count; i++) {
            if (embed_needs_put(t.decl->fields.items[i].type)) return true;
        }
        return false;
    default:
        return false;
    }
}

// What a value given can reach: its structs (by value, in lists, maps and grids) and its containers
typedef struct embed_reach {
    decl_list structs, lists, maps, grids;
} embed_reach;

static bool embed_reached(const decl_list *list, const decl *d)
{
    for (int i = 0; i < list->count; i++) {
        if (list->items[i] == d) return true;
    }
    return false;
}

static void embed_reach_type(embed_reach *r, const type t)
{
    if (embed_kept(t)) return;
    decl_list *into = t.kind == TY_STRUCT ? &r->structs : t.kind == TY_LIST ? &r->lists
                    : t.kind == TY_MAP || t.kind == TY_SET ? &r->maps : t.kind == TY_GRID ? &r->grids : NULL;
    if (t.kind == TY_ARRAY) {
        embed_reach_type(r, t.decl->fields.items[0].type);
        return;
    }
    if (!into || embed_reached(into, t.decl)) return;
    vec_push(*into, t.decl);
    for (int i = 0; i < t.decl->fields.count; i++) embed_reach_type(r, t.decl->fields.items[i].type);
}

// A value of `t` at `lv` (C, an lvalue) made what it says: its handles the scratch area's text and containers, its
// bools and chars values of theirs, kept fields zero. Sets `ok` false for what isn't what it says.
static void embed_make_value(sb *o, const type t, const char *lv, const char *from, const char *indent, const int depth)
{
    if (!embed_needs_make(t)) return;
    if (embed_kept(t)) {
        sb_printf(o, "%smemset(&%s, 0, sizeof %s);\n", indent, lv, lv);
        return;
    }
    switch (t.kind) {
    case TY_BOOL: sb_printf(o, "%stide_embed_said_bool(&%s);\n", indent, lv); return;
    case TY_CHAR: sb_printf(o, "%stide_embed_said_char(&%s);\n", indent, lv); return;
    case TY_STRING:
        sb_printf(o, "%s{\n%s    tide_str s = {0};\n%s    ok = ok && tide_embed_said_text(%s, (uint32_t)%s.at, &s);\n"
                     "%s    %s = ok && s.bytes > 0 ? tide_text_temp(s) : (tide_text){0};\n%s}\n",
                  indent, indent, indent, from, lv, indent, lv, indent);
        return;
    case TY_LIST: sb_printf(o, "%sok = ok && tide_embed_unlist%d(&%s, %s);\n", indent, t.decl->index, lv, from); return;
    case TY_MAP:
    case TY_SET: sb_printf(o, "%sok = ok && tide_embed_unmap%d(&%s, %s);\n", indent, t.decl->index, lv, from); return;
    case TY_GRID: sb_printf(o, "%sok = ok && tide_embed_un_%s(&%s, %s);\n", indent, grid_shape_name(t.decl), lv, from); return;
    case TY_STRUCT: sb_printf(o, "%sok = ok && tide_embed_make_%s(&%s, %s);\n", indent, type_cname(t.decl), lv, from); return;
    case TY_ARRAY: {
        sb inner = {0}, element = {0};
        sb_printf(&inner, "%s    ", indent);
        sb_printf(&element, "%s.at[tide_a%d]", lv, depth);
        sb_printf(o, "%sfor (int32_t tide_a%d = 0; ok && tide_a%d < %d; tide_a%d++) {\n", indent, depth, depth, t.decl->array_length, depth);
        embed_make_value(o, t.decl->fields.items[0].type, element.data, from, inner.data, depth + 1);
        sb_printf(o, "%s}\n", indent);
        return;
    }
    default: return;
    }
}

// The made value `made` of `t` into the local state's `cell` (C lvalues), `said` what was given: a kept field stays
// as it is, and so does text or a container given as TIDE_EMBED_KEEP; text and containers are the local state's own
// copies, as an assignment makes them; the rest is the made value's bytes.
static void embed_put_value(sb *o, const type t, const char *cell, const char *made, const char *said, const char *indent,
                            const int depth)
{
    if (embed_kept(t)) return;
    if (!embed_needs_put(t)) {
        sb_printf(o, "%s%s = %s;\n", indent, cell, made);
        return;
    }
    switch (t.kind) {
    case TY_STRING:
        sb_printf(o, "%sif ((uint32_t)%s.at != TIDE_EMBED_KEEP) tide_text_set(&%s, tide_text_view(%s), TIDE_IN_LOCAL);\n", indent, said,
                  cell, made);
        return;
    case TY_LIST:
        sb_printf(o, "%sif ((uint32_t)%s.at != TIDE_EMBED_KEEP) tide_list%d_assign(&%s, %s, TIDE_IN_LOCAL);\n", indent, said,
                  t.decl->index, cell, made);
        return;
    case TY_MAP:
    case TY_SET:
        sb_printf(o, "%sif (tide_embed_said_map(&%s) != TIDE_EMBED_KEEP) tide_map%d_assign(&%s, %s, TIDE_IN_LOCAL);\n", indent, said,
                  t.decl->index, cell, made);
        return;
    case TY_GRID:
        sb_printf(o, "%sif ((uint32_t)%s.at != TIDE_EMBED_KEEP) tide_grid_set(&%s, %s, &%s, TIDE_IN_LOCAL);\n", indent, said, cell, made,
                  grid_shape_name(t.decl));
        return;
    case TY_STRUCT:
        sb_printf(o, "%stide_embed_put_%s(&%s, &%s, &%s);\n", indent, type_cname(t.decl), cell, made, said);
        return;
    case TY_ARRAY: {
        sb inner = {0}, c = {0}, m = {0}, s = {0};
        sb_printf(&inner, "%s    ", indent);
        sb_printf(&c, "%s.at[tide_p%d]", cell, depth);
        sb_printf(&m, "%s.at[tide_p%d]", made, depth);
        sb_printf(&s, "%s.at[tide_p%d]", said, depth);
        sb_printf(o, "%sfor (int32_t tide_p%d = 0; tide_p%d < %d; tide_p%d++) {\n", indent, depth, depth, t.decl->array_length, depth);
        embed_put_value(o, t.decl->fields.items[0].type, c.data, m.data, s.data, inner.data, depth + 1);
        sb_printf(o, "%s}\n", indent);
        return;
    }
    default: return;
    }
}

// Whether the local part or local singleton `d` is one another program writes: one of the layout's
static bool embed_writable(const layout_decls *types, const decl *d)
{
    return layout_index(types, d) >= 0;
}

static void gen_embed_writes(gen *g)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    decl_list writable = {0};
    for (int i = 0; i < prog->local_parts.count; i++) {
        const decl *part = prog->local_parts.items[i];
        if (part->part_of && !part->part_of->builtin && embed_writable(&types, part)) vec_push(writable, part);
    }
    // Tide's own local singletons (Session...) are Tide's to write
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        if (d->is_local && !d->part_of && !d->builtin && embed_writable(&types, d)) vec_push(writable, d);
    }
    // ...and the game's components local entities have, whole, by the component's own type (Tide's own, Transform's,
    // are Tide's, as their local parts are)
    for (int c = 0; c < prog->components.count; c++) {
        const decl *d = prog->components.items[c];
        if (embed_placement(g, c) >= 0 && !d->builtin && embed_writable(&types, d)) vec_push(writable, d);
    }
    // Each writable type is made and put as a struct is, by its fields
    embed_reach r = {0};
    for (int i = 0; i < writable.count; i++) {
        if (!embed_reached(&r.structs, writable.items[i])) vec_push(r.structs, writable.items[i]);
        for (int k = 0; k < writable.items[i]->fields.count; k++) embed_reach_type(&r, writable.items[i]->fields.items[k].type);
    }
    sb_put(o, "// Local state another program writes (tide_embed_game.write_local): what follows a value, and what's made of it\n"
              "#define TIDE_EMBED_KEEP 0xFFFFFFFFu\n\n"
              "typedef struct tide_embed_said {\n    const uint8_t *tail;\n    uint32_t size;\n} tide_embed_said;\n\n"
              "// Entry `handle`'s bytes: none for 0 or TIDE_EMBED_KEEP, false for one that isn't there whole\n"
              "TIDE_HELPER bool tide_embed_said_bytes(const tide_embed_said *said, const uint32_t handle, const uint8_t **bytes, uint32_t *length)\n{\n"
              "    *bytes = NULL;\n    *length = 0;\n    if (!handle || handle == TIDE_EMBED_KEEP) return true;\n"
              "    uint32_t count;\n    if (said->size < sizeof count) return false;\n    memcpy(&count, said->tail, sizeof count);\n"
              "    if (handle > count || 4u + (uint64_t)count * 8u > said->size) return false;\n"
              "    uint32_t entry[2];\n    memcpy(entry, said->tail + 4u + (size_t)(handle - 1u) * 8u, sizeof entry);\n"
              "    const uint64_t start = 4u + (uint64_t)count * 8u + entry[0];\n"
              "    if (start + entry[1] > said->size || entry[1] > (uint32_t)INT32_MAX) return false;\n"
              "    *bytes = said->tail + start;\n    *length = entry[1];\n    return true;\n}\n\n"
              "// ...as text: false for text that isn't UTF-8\n"
              "TIDE_HELPER bool tide_embed_said_text(const tide_embed_said *said, const uint32_t handle, tide_str *out)\n{\n"
              "    const uint8_t *bytes;\n    uint32_t length;\n    *out = (tide_str){0};\n"
              "    if (!tide_embed_said_bytes(said, handle, &bytes, &length)) return false;\n    if (!length) return true;\n"
              "    const char *text = (const char *)bytes;\n    if (!tide_utf8_valid(text, (int32_t)length)) return false;\n"
              "    *out = (tide_str){text, (int32_t)length, tide_utf8_chars(text, (int32_t)length)};\n    return true;\n}\n\n"
              "// A map's or set's handle, in its first word\n"
              "TIDE_HELPER uint32_t tide_embed_said_map(const tide_map *m)\n{\n    uint32_t handle;\n    memcpy(&handle, m, sizeof handle);\n"
              "    return handle;\n}\n\n"
              "// A bool's byte other than 0 or 1, and a char that's no character, are their zero\n"
              "TIDE_HELPER void tide_embed_said_bool(void *b)\n{\n    uint8_t v;\n    memcpy(&v, b, 1);\n    if (v > 1u) memset(b, 0, 1);\n}\n\n"
              "TIDE_HELPER void tide_embed_said_char(int32_t *c)\n{\n"
              "    if (*c < 0 || *c > 0x10FFFF || (*c >= 0xD800 && *c <= 0xDFFF)) *c = 0;\n}\n\n");
    // What makes each struct, list, map and grid reached, declared first, as they call each other
    for (int i = 0; i < r.structs.count; i++) {
        const decl *d = r.structs.items[i];
        const char *name = type_cname(d);
        const type t = {TY_STRUCT, (decl *)d};
        if (embed_needs_make(t)) sb_printf(o, "TIDE_HELPER bool tide_embed_make_%s(%s *v, const tide_embed_said *said);\n", name, name);
        if (embed_needs_put(t)) sb_printf(o, "TIDE_HELPER void tide_embed_put_%s(%s *cell, const %s *made, const %s *said);\n", name, name, name, name);
    }
    for (int i = 0; i < r.lists.count; i++) {
        sb_printf(o, "TIDE_HELPER bool tide_embed_unlist%d(tide_list *l, const tide_embed_said *said);\n", r.lists.items[i]->index);
    }
    for (int i = 0; i < r.maps.count; i++) {
        sb_printf(o, "TIDE_HELPER bool tide_embed_unmap%d(tide_map *m, const tide_embed_said *said);\n", r.maps.items[i]->index);
    }
    for (int i = 0; i < r.grids.count; i++) {
        sb_printf(o, "TIDE_HELPER bool tide_embed_un_%s(tide_grid *g, const tide_embed_said *said);\n", grid_shape_name(r.grids.items[i]));
    }
    sb_put(o, "\n");
    for (int i = 0; i < r.structs.count; i++) {
        const decl *d = r.structs.items[i];
        const char *name = type_cname(d);
        const type t = {TY_STRUCT, (decl *)d};
        if (embed_needs_make(t)) {
            sb_printf(o, "TIDE_HELPER bool tide_embed_make_%s(%s *v, const tide_embed_said *said)\n{\n    bool ok = true;\n    (void)said;\n",
                      name, name);
            for (int k = 0; k < d->fields.count; k++) {
                sb lv = {0};
                sb_printf(&lv, "v->%s", field_cname(&d->fields.items[k]));
                embed_make_value(o, d->fields.items[k].type, lv.data, "said", "    ", 0);
            }
            sb_put(o, "    return ok;\n}\n\n");
        }
        if (embed_needs_put(t)) {
            sb_printf(o, "TIDE_HELPER void tide_embed_put_%s(%s *cell, const %s *made, const %s *said)\n{\n"
                         "    (void)cell;\n    (void)made;\n    (void)said;\n", name, name,
                      name, name);
            for (int k = 0; k < d->fields.count; k++) {
                const char *f = field_cname(&d->fields.items[k]);
                sb c = {0}, m = {0}, s = {0};
                sb_printf(&c, "cell->%s", f);
                sb_printf(&m, "made->%s", f);
                sb_printf(&s, "said->%s", f);
                embed_put_value(o, d->fields.items[k].type, c.data, m.data, s.data, "    ", 0);
            }
            sb_put(o, "}\n\n");
        }
    }
    // A list: its elements side by side, each made what it says
    for (int i = 0; i < r.lists.count; i++) {
        const decl *list = r.lists.items[i];
        const type element = list_elem(list);
        const char *c = elem_ctype(element);
        sb_printf(o, "TIDE_HELPER bool tide_embed_unlist%d(tide_list *l, const tide_embed_said *said)\n{\n"
                     "    const uint32_t handle = (uint32_t)l->at;\n    *l = (tide_list){0};\n"
                     "    const uint8_t *bytes;\n    uint32_t length;\n"
                     "    if (!tide_embed_said_bytes(said, handle, &bytes, &length) || length %% sizeof(%s)) return false;\n"
                     "    if (!length) return true;\n"
                     "    *l = tide_list_from(bytes, (int32_t)(length / sizeof(%s)), (uint32_t)sizeof(%s));\n",
                  list->index, c, c, c);
        if (embed_needs_make(element)) {
            sb_printf(o, "    tide_list_prepare(l, sizeof(%s), TIDE_IN_SCRATCH);\n    bool ok = true;\n"
                         "    for (int32_t i = 0; ok && i < tide_list_count(*l); i++) {\n"
                         "        %s *e = tide_list_at_mut(*l, i, sizeof(%s));\n        if (!e) return false;\n",
                      c, c, c);
            embed_make_value(o, element, "(*e)", "said", "        ", 0);
            sb_put(o, "    }\n    return ok;\n}\n\n");
        } else {
            sb_put(o, "    return true;\n}\n\n");
        }
    }
    // A map: its count, 0, its keys side by side (to 8 bytes), then its values side by side, each added in order; a
    // set its keys alone
    for (int i = 0; i < r.maps.count; i++) {
        const decl *m = r.maps.items[i];
        const bool set = m->is_set;
        const type key = m->fields.items[0].type;
        const type value = set ? (type){TY_VOID, NULL} : m->fields.items[1].type;
        const char *kc = elem_ctype(key), *vc = set ? "uint8_t" : elem_ctype(value);
        sb_printf(o, "TIDE_HELPER bool tide_embed_unmap%d(tide_map *m, const tide_embed_said *said)\n{\n"
                     "    const uint32_t handle = tide_embed_said_map(m);\n    memset(m, 0, sizeof *m);\n"
                     "    const uint8_t *bytes;\n    uint32_t length;\n"
                     "    if (!tide_embed_said_bytes(said, handle, &bytes, &length)) return false;\n"
                     "    if (!length) return true;\n    if (length < 8u) return false;\n"
                     "    uint32_t count;\n    memcpy(&count, bytes, sizeof count);\n"
                     "    const uint64_t keys = ((uint64_t)count * sizeof(%s) + 7u) & ~7ull;\n"
                     "    if (8u + keys + %s%s%s > length) return false;\n    bool ok = true;\n"
                     "    for (uint32_t i = 0; ok && i < count; i++) {\n"
                     "        %s k;\n        memcpy(&k, bytes + 8u + (size_t)i * sizeof k, sizeof k);\n",
                  m->index, kc, set ? "0u" : "(uint64_t)count * sizeof(", set ? "" : vc, set ? "" : ")", kc);
        embed_make_value(o, key, "k", "said", "        ", 0);
        const char *karg = key.kind == TY_STRING ? "tide_text_view(k)" : "k";
        if (set) {
            sb_printf(o, "        if (ok) (void)tide_map%d_add(m, %s, TIDE_IN_SCRATCH);\n", m->index, karg);
        } else {
            sb_printf(o, "        %s v;\n        memcpy(&v, bytes + 8u + keys + (size_t)i * sizeof v, sizeof v);\n", vc);
            embed_make_value(o, value, "v", "said", "        ", 0);
            sb_printf(o, "        if (ok) tide_map%d_set(m, %s, %s, TIDE_IN_SCRATCH);\n", m->index, karg,
                      value.kind == TY_STRING ? "tide_text_view(v)" : "v");
        }
        sb_put(o, "    }\n    return ok;\n}\n\n");
    }
    // A grid: as the view packet has one (its header, then each chunk: its place and its cells, to 8 bytes), in
    // chunks of any size: copied whole where they're the grid's own, else cell by cell
    for (int i = 0; i < r.grids.count; i++) {
        const decl *grid = r.grids.items[i];
        const char *shape = grid_shape_name(grid);
        const type cell = grid->fields.items[0].type;
        sb_printf(o, "TIDE_HELPER bool tide_embed_un_%s(tide_grid *g, const tide_embed_said *said)\n{\n"
                     "    const uint32_t handle = (uint32_t)g->at;\n    *g = (tide_grid){0};\n"
                     "    const uint8_t *bytes;\n    uint32_t length;\n"
                     "    if (!tide_embed_said_bytes(said, handle, &bytes, &length)) return false;\n    if (!length) return true;\n",
                  shape);
        if (type_has_text(cell) || embed_kept(cell)) {
            sb_put(o, "    return false; // Cells that hold text or this machine's resources: no other program gives one\n}\n\n");
            continue;
        }
        sb_printf(o, "    const tide_grid_shape *s = &%s;\n    int32_t head[12];\n    if (length < sizeof head) return false;\n"
                     "    memcpy(head, bytes, sizeof head);\n"
                     "    if ((uint32_t)head[0] != s->dims || (uint32_t)head[1] != s->cell) return false;\n"
                     "    for (int a = 0; a < 3; a++) {\n        if (head[2 + a] < 0 || head[2 + a] > 12 || head[5 + a] < 0) return false;\n    }\n"
                     "    if (head[2] + head[3] + head[4] > 24 || (s->dims == 2 && (head[4] != 0 || head[7] != 0)) || head[8] < 0) return false;\n"
                     "    const uint32_t cells = 1u << (head[2] + head[3] + head[4]);\n"
                     "    const uint64_t each = 16u + (((uint64_t)cells * s->cell + 7u) & ~7ull);\n"
                     "    if (48u + (uint64_t)head[8] * each > length) return false;\n"
                     "    *g = tide_grid_new(s->dims, head[5], head[6], head[7]);\n"
                     "    const bool same = (uint32_t)head[2] == s->shift[0] && (uint32_t)head[3] == s->shift[1] && (uint32_t)head[4] == s->shift[2];\n"
                     "    for (int32_t r = 0; r < head[8]; r++) {\n"
                     "        const uint8_t *chunk = bytes + 48u + (size_t)r * each, *from = chunk + 16u;\n"
                     "        int32_t place[3];\n        memcpy(place, chunk, sizeof place);\n"
                     "        int64_t origin[3];\n        bool inside = true;\n"
                     "        for (int a = 0; a < 3; a++) {\n"
                     "            origin[a] = (int64_t)place[a] * ((int64_t)1 << head[2 + a]);\n"
                     "            inside = inside && origin[a] >= INT32_MIN && origin[a] + ((int64_t)1 << head[2 + a]) - 1 <= INT32_MAX;\n        }\n"
                     "        bool any = false;\n"
                     "        for (uint64_t b = 0; b < (uint64_t)cells * s->cell && !any; b++) any = from[b] != 0;\n"
                     "        if (!inside || !any) continue; // A chunk of zeros is none\n"
                     "        if (same) {\n"
                     "            uint8_t *to = tide_grid_poke(g, (int32_t)origin[0], (int32_t)origin[1], (int32_t)origin[2], s, true, TIDE_IN_SCRATCH);\n"
                     "            if (!to) continue; // Outside the grid\n"
                     "            memcpy(to, from, (size_t)cells * s->cell);\n",
                  shape);
        if (embed_needs_make(cell)) {
            const char *cc = c_type(cell);
            sb_printf(o, "            bool ok = true;\n            for (uint32_t c = 0; c < cells; c++) {\n"
                         "                %s *e = (%s *)(void *)(to + (size_t)c * s->cell);\n", cc, cc);
            embed_make_value(o, cell, "(*e)", "said", "                ", 0);
            sb_put(o, "            }\n            (void)ok;\n");
        }
        sb_put(o, "            continue;\n        }\n"
                  "        for (uint32_t c = 0; c < cells; c++) {\n"
                  "            const uint8_t *one = from + (size_t)c * s->cell;\n            bool set = false;\n"
                  "            for (uint32_t b = 0; b < s->cell && !set; b++) set = one[b] != 0;\n            if (!set) continue;\n"
                  "            const uint32_t mx = (1u << head[2]) - 1u, my = (1u << head[3]) - 1u;\n"
                  "            const int32_t x = (int32_t)(origin[0] + (c & mx)), y = (int32_t)(origin[1] + (c >> head[2] & my));\n"
                  "            const int32_t z = (int32_t)(origin[2] + (c >> (head[2] + head[3])));\n"
                  "            uint8_t *to = tide_grid_poke(g, x, y, z, s, true, TIDE_IN_SCRATCH);\n"
                  "            if (!to) continue;\n            memcpy(to, one, s->cell);\n");
        if (embed_needs_make(cell)) {
            const char *cc = c_type(cell);
            sb_printf(o, "            bool ok = true;\n            %s *e = (%s *)(void *)to;\n", cc, cc);
            embed_make_value(o, cell, "(*e)", "said", "            ", 0);
            sb_put(o, "            (void)ok;\n");
        }
        sb_put(o, "        }\n    }\n    return true;\n}\n\n");
    }

    // The writer: each local part and local singleton by the schema's type
    sb_put(o, "static bool tide_embed_write_local(void *local_state, int32_t type, uint64_t birth, uint64_t lineage, const void *value,\n"
              "                                   uint32_t size)\n{\n"
              "    tide_local *l = local_state;\n    const tide_entity e = {birth, lineage};\n"
              "    (void)l;\n    (void)e;\n    (void)value;\n    (void)size;\n");
    if (!writable.count) {
        sb_put(o, "    (void)type;\n    return false;\n}\n\n");
        return;
    }
    sb_put(o, "    if (!l || !value) return false;\n"
              "    // The local world's heaps for what's made there, and the scratch area for what's made on the way, as they were\n"
              "    tide_heaps *const was[2] = {tide_world_heaps[TIDE_IN_MATCH], tide_world_heaps[TIDE_IN_LOCAL]};\n");
    sb_printf(o, "    tide_text_use(was[0], %s);\n", world_heap(prog, true) ? "&l->heap" : "was[1]");
    sb_put(o, "    const uint64_t mark = tide_scratch_mark();\n    bool ok = false;\n    switch (type) {\n");
    for (int i = 0; i < writable.count; i++) {
        const decl *d = writable.items[i];
        const char *name = type_cname(d);
        const type t = {TY_STRUCT, (decl *)d};
        const bool component = d->part_of && d->kind == DECL_COMPONENT;
        const bool placed = !d->part_of && d->kind == DECL_COMPONENT; // A local entity's component, all of it local
        sb_printf(o, "    case %d: { // " STR_FMT "%s\n", layout_index(&types, d), STR_ARG(d->part_of ? d->part_of->qualified : d->qualified),
                  d->part_of ? "'s local fields" : placed ? ", of a local entity" : ", this machine's");
        sb_printf(o, "        if (size < sizeof(%s)%s) break;\n        %s said;\n        memcpy(&said, value, sizeof said);\n"
                     "        const tide_embed_said from = {(const uint8_t *)value + sizeof said, size - (uint32_t)sizeof said};\n"
                     "        (void)from;\n        %s made = said;\n",
                  name, component || placed ? " || (!birth && !lineage)" : "", name, name);
        if (embed_needs_make(t)) sb_printf(o, "        ok = tide_embed_make_%s(&made, &from);\n        if (!ok) break;\n", name);
        else sb_put(o, "        ok = true;\n");
        sb cell = {0};
        if (placed) {
            // Its row's value, put back once it's made: a local entity that's gone, or hasn't it, writes nothing
            const char *placement = type_cname(d->local_placement);
            sb_printf(o, "        %s held;\n        if (!tide_load_%s(l, e, &held)) {\n            ok = false;\n            break;\n        }\n"
                         "        %s *cell = &held;\n",
                      name, placement, name);
        } else if (component) {
            const char *table = fields_table(d), *columns = fields_columns(d);
            sb_printf(o, "        uint32_t row = tide_attached_find(&l->%s, %s, e);\n"
                         "        if (row == TIDE_ATTACHED_NONE) row = tide_attach_%s(l, e, 0u);\n"
                         "        %s *cell = tide_attached_cell(&l->%s, %s, row);\n",
                      table, columns, name, name, table, columns);
        } else if (d->part_of) {
            sb_printf(o, "        %s *cell = &l->%s_local;\n", name, type_cname(d->part_of));
        } else {
            sb_printf(o, "        %s *cell = &l->%s;\n", name, name);
        }
        sb_put(&cell, "(*cell)");
        embed_put_value(o, t, cell.data, "made", "said", "        ", 0);
        if (placed) sb_printf(o, "        (void)tide_store_%s(l, e, &held);\n", type_cname(d->local_placement));
        sb_put(o, "        break;\n    }\n");
    }
    sb_put(o, "    default:\n        break;\n    }\n    tide_scratch_reset(mark);\n    tide_text_use(was[0], was[1]);\n    return ok;\n}\n\n");
}

static void gen_embed(gen *g)
{
    const program *prog = g->prog;
    sb *o = &g->c;
    const layout_decls types = layout_types(prog);
    sb_put(o, "// For another program (tide/embed.h): the view packet, commands and scenes by name\n\n");
    gen_packet_view(g, "tide_embed_view", true);

    // Commands and the events another program hears: their values' layout, after the layout's types; and sending a
    // command as local code does
    layout_decls extras = {0};
    for (int k = 0; k < prog->command_types.count; k++) vec_push(extras, prog->command_types.items[k]);
    for (int k = 0; k < prog->events.count; k++) {
        if (embed_tapped(prog->events.items[k])) vec_push(extras, prog->events.items[k]);
    }
    for (int k = 0; k < extras.count; k++) {
        const decl *d = extras.items[k];
        const char *name = type_cname(d);
        if (!d->fields.count) continue;
        sb_printf(o, "static const tide_layout_field tide_embed_command_fields%d[] = {\n", k);
        for (int i = 0; i < d->fields.count; i++) {
            const field *f = &d->fields.items[i];
            const type t = f->type;
            const int dim = type_dim(t) > 0 ? type_dim(t) : t.kind == TY_LONG ? 1 : 0;
            sb_printf(o, "    {\"" STR_FMT "\", \"%s\", %s, %d, %d, offsetof(%s, %s), sizeof(((%s *)0)->%s), 0, false},\n", STR_ARG(f->name),
                      layout_field_name(t), layout_kind(t), dim, t.kind == TY_STRUCT ? layout_index(&types, t.decl) : -1, name,
                      field_cname(f), name, field_cname(f));
        }
        sb_put(o, "};\n\n");
    }
    if (extras.count) {
        sb_put(o, "static const tide_layout_type tide_embed_extra_types[] = {\n");
        for (int k = 0; k < extras.count; k++) {
            const decl *d = extras.items[k];
            const type t = {TY_STRUCT, (decl *)d};
            if (d->fields.count) {
                sb_printf(o, "    {\"%s\", sizeof(%s), false, %d, tide_embed_command_fields%d, NULL},\n", layout_name(t), type_cname(d),
                          d->fields.count, k);
            } else {
                sb_printf(o, "    {\"%s\", sizeof(%s), false, 0, NULL, NULL},\n", layout_name(t), type_cname(d));
            }
        }
        sb_put(o, "};\n\n");
    }
    // A command's text and lists come after its value, as the packet's STRINGS has them (a count, its {offset, length}
    // entries, then their bytes), each field holding its entry's place + 1, 0 for empty
    bool any_text = false;
    for (int k = 0; k < prog->command_types.count; k++) any_text |= decl_has_text(prog->command_types.items[k]);
    if (any_text) {
        sb_put(o, "// Entry `handle` of a command's tail: its bytes, or false where the tail doesn't have it whole\n"
                  "TIDE_HELPER bool tide_embed_tail(const uint8_t *tail, const uint32_t size, const uint32_t handle, const uint8_t **bytes,\n"
                  "                            uint32_t *length)\n{\n"
                  "    *bytes = NULL;\n    *length = 0;\n    if (!handle) return true;\n"
                  "    uint32_t count;\n    if (size < sizeof count) return false;\n    memcpy(&count, tail, sizeof count);\n"
                  "    if (handle > count || 4u + (uint64_t)count * 8u > size) return false;\n"
                  "    uint32_t entry[2];\n    memcpy(entry, tail + 4u + (size_t)(handle - 1u) * 8u, sizeof entry);\n"
                  "    const uint64_t start = 4u + (uint64_t)count * 8u + entry[0];\n"
                  "    if (start + entry[1] > size || entry[1] > (uint32_t)INT32_MAX) return false;\n"
                  "    *bytes = tail + start;\n    *length = entry[1];\n    return true;\n}\n\n"
                  "// A command's text field, its entry made the scratch area's text: false for one that isn't there or isn't UTF-8\n"
                  "TIDE_HELPER bool tide_embed_command_text(const uint8_t *tail, const uint32_t size, tide_text *field)\n{\n"
                  "    const uint8_t *bytes;\n    uint32_t length;\n"
                  "    if (field->at > UINT32_MAX || !tide_embed_tail(tail, size, (uint32_t)field->at, &bytes, &length)) return false;\n"
                  "    *field = (tide_text){0};\n    if (!length) return true;\n"
                  "    const char *text = (const char *)bytes;\n"
                  "    if (!tide_utf8_valid(text, (int32_t)length)) return false;\n"
                  "    *field = tide_text_temp((tide_str){text, (int32_t)length, tide_utf8_chars(text, (int32_t)length)});\n"
                  "    return true;\n}\n\n"
                  "// ...and a list field of `element`-byte elements side by side\n"
                  "TIDE_HELPER bool tide_embed_command_list(const uint8_t *tail, const uint32_t size, tide_list *field, const uint32_t element)\n{\n"
                  "    const uint8_t *bytes;\n    uint32_t length;\n"
                  "    if (field->at > UINT32_MAX || !tide_embed_tail(tail, size, (uint32_t)field->at, &bytes, &length) || length % element) return false;\n"
                  "    *field = length ? tide_list_from(bytes, (int32_t)(length / element), element) : (tide_list){0};\n"
                  "    return true;\n}\n\n");
    }
    sb_put(o, "static bool tide_embed_command(void *local_state, int32_t type, uint64_t target_birth, uint64_t target_lineage,\n"
              "                               const void *value, uint32_t size)\n{\n"
              "    tide_local *l = local_state;\n    const tide_entity target = {target_birth, target_lineage};\n"
              "    (void)l;\n    (void)target;\n    (void)value;\n    (void)size;\n    switch (type) {\n");
    for (int k = 0; k < prog->command_types.count; k++) {
        const decl *d = prog->command_types.items[k];
        const char *name = type_cname(d);
        sb_printf(o, "    case %d: { // " STR_FMT "\n", types.count + k, STR_ARG(d->qualified));
        if (decl_has_text(d)) {
            sb_printf(o, "        if (size < sizeof(%s)) return false;\n        %s v;\n        memcpy(&v, value, sizeof v);\n"
                         "        const uint8_t *tail = (const uint8_t *)value + sizeof v;\n"
                         "        const uint32_t tail_size = size - (uint32_t)sizeof v;\n        (void)tail;\n        (void)tail_size;\n"
                         "        const uint64_t mark = tide_scratch_mark();\n        bool ok = true;\n", name, name);
            path_list paths = {0};
            text_paths(d, "", &paths);
            for (int i = 0; i < paths.count; i++) {
                const heap_path *hp = &paths.items[i];
                if (hp->list && embed_list_plain(hp->list)) {
                    sb_printf(o, "        ok = ok && tide_embed_command_list(tail, tail_size, &v.%s, (uint32_t)sizeof(%s));\n", hp->path,
                              elem_ctype(list_elem(hp->list)));
                } else if (hp->array && hp->array->fields.items[0].type.kind == TY_STRING) { // Each element's text
                    sb_printf(o, "        for (int32_t e = 0; e < %d; e++) ok = ok && tide_embed_command_text(tail, tail_size, &v.%s.at[e]);\n",
                              hp->array->array_length, hp->path);
                } else if (hp->array) {
                    // An array of what another program's bytes can't hold: empty
                    sb_printf(o, "        memset(&v.%s, 0, sizeof v.%s);\n", hp->path, hp->path);
                } else if (hp->list || hp->map || hp->grid) {
                    // What another program's bytes can't hold: empty
                    sb_printf(o, "        ok = ok && !v.%s.at;\n        memset(&v.%s, 0, sizeof v.%s);\n", hp->path, hp->path, hp->path);
                } else {
                    sb_printf(o, "        ok = ok && tide_embed_command_text(tail, tail_size, &v.%s);\n", hp->path);
                }
            }
            // What local code's Send would refuse as too big for a command ends the program; this says false
            sb_put(o, "        if (ok) {\n            uint32_t room = TIDE_COMMAND_BYTES;\n");
            gen_command_rooms(g, o, d, "v", "            ");
            sb_printf(o, "            uint8_t *bytes = malloc(room);\n            if (!bytes) tide_out_of_memory();\n"
                         "            const uint32_t written = tide_write_command_%s(target, v, bytes, room);\n"
                         "            ok = written && tide_game_check_command(bytes, written, NULL);\n            free(bytes);\n        }\n"
                         "        if (ok) tide_local_send_%s(l, target, v);\n        tide_scratch_reset(mark);\n        return ok;\n    }\n",
                      name, name);
            continue;
        }
        sb_printf(o, "        if (size != sizeof(%s)) return false;\n        %s v;\n        memcpy(&v, value, sizeof v);\n"
                     "        tide_local_send_%s(l, target, v);\n        return true;\n    }\n",
                  name, name, name);
    }
    sb_put(o, "    default:\n        return false;\n    }\n}\n\n");

    // Scenes a match can start in, by name
    sb_put(o, "static bool tide_embed_start(void *start, const char *scene)\n{\n"
              "    tide_start *s = start;\n    memset(s, 0, sizeof *s);\n    s->scene = -1;\n    if (!scene) return true;\n");
    for (int i = 0; i < prog->start_scenes.count; i++) {
        const decl *d = prog->start_scenes.items[i];
        const type t = {TY_COMPONENT, (decl *)d};
        sb_printf(o, "    if (strcmp(scene, \"%s\") == 0) {\n        s->scene = %d;\n", layout_name(t), i);
        path_list paths = {0};
        text_paths(d, "", &paths);
        if (paths.count) sb_put(o, "        const uint64_t mark = tide_scratch_mark();\n");
        sb_printf(o, "        s->value.%s = ", type_cname(d));
        gen_value(g, o, d, NULL, 0);
        sb_put(o, ";\n");
        for (int k = 0; k < paths.count; k++) {
            sb_printf(o, "        memset(&s->value.%s.%s, 0, sizeof s->value.%s.%s);\n", type_cname(d), paths.items[k].path,
                      type_cname(d), paths.items[k].path);
        }
        if (paths.count) sb_put(o, "        tide_scratch_reset(mark);\n");
        sb_put(o, "        return true;\n    }\n");
    }
    sb_put(o, "    return false;\n}\n\n");

    // Each match component's declared defaults, which an editor shows for a field nothing sets
    sb_put(o, "static bool tide_embed_defaults(int32_t type, void *out, uint32_t size)\n{\n"
              "    (void)out;\n    (void)size;\n    switch (type) {\n");
    for (int c = 0; c < prog->components.count; c++) {
        const decl *d = prog->components.items[c];
        if (!embed_component_listed(g, c)) continue;
        const char *name = type_cname(d);
        sb_printf(o, "    case %d: { // " STR_FMT "\n        if (size != sizeof(%s)) return false;\n", layout_index(&types, d),
                  STR_ARG(d->qualified), name);
        path_list paths = {0};
        text_paths(d, "", &paths);
        if (paths.count) sb_put(o, "        const uint64_t mark = tide_scratch_mark();\n");
        sb_printf(o, "        %s v = ", name);
        gen_value(g, o, d, NULL, 0);
        sb_put(o, ";\n");
        for (int k = 0; k < paths.count; k++) sb_printf(o, "        memset(&v.%s, 0, sizeof v.%s);\n", paths.items[k].path, paths.items[k].path);
        if (paths.count) sb_put(o, "        tide_scratch_reset(mark);\n");
        sb_put(o, "        memcpy(out, &v, sizeof v);\n        return true;\n    }\n");
    }
    // ...and each local singleton's of the game's, which another program's component of it is authored from
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        if (layout_index(&types, d) < 0 || !d->is_local || d->builtin || d->part_of) continue;
        const char *name = type_cname(d);
        sb_printf(o, "    case %d: { // " STR_FMT "\n        if (size != sizeof(%s)) return false;\n", layout_index(&types, d),
                  STR_ARG(d->qualified), name);
        path_list paths = {0};
        text_paths(d, "", &paths);
        if (paths.count) sb_put(o, "        const uint64_t mark = tide_scratch_mark();\n");
        sb_printf(o, "        %s v = ", name);
        gen_value(g, o, d, NULL, 0);
        sb_put(o, ";\n");
        for (int k = 0; k < paths.count; k++) sb_printf(o, "        memset(&v.%s, 0, sizeof v.%s);\n", paths.items[k].path, paths.items[k].path);
        if (paths.count) sb_put(o, "        tide_scratch_reset(mark);\n");
        sb_put(o, "        memcpy(out, &v, sizeof v);\n        return true;\n    }\n");
    }
    // ...and each command's, which another program's makes start at
    for (int k = 0; k < prog->command_types.count; k++) {
        const decl *d = prog->command_types.items[k];
        const char *name = type_cname(d);
        sb_printf(o, "    case %d: { // " STR_FMT "\n        if (size != sizeof(%s)) return false;\n", types.count + k,
                  STR_ARG(d->qualified), name);
        path_list paths = {0};
        text_paths(d, "", &paths);
        if (paths.count) sb_put(o, "        const uint64_t mark = tide_scratch_mark();\n");
        sb_printf(o, "        %s v = ", name);
        gen_value(g, o, d, NULL, 0);
        sb_put(o, ";\n");
        for (int i = 0; i < paths.count; i++) sb_printf(o, "        memset(&v.%s, 0, sizeof v.%s);\n", paths.items[i].path, paths.items[i].path);
        if (paths.count) sb_put(o, "        tide_scratch_reset(mark);\n");
        sb_put(o, "        memcpy(out, &v, sizeof v);\n        return true;\n    }\n");
    }
    sb_put(o, "    default:\n        return false;\n    }\n}\n\n");

    // The local fields another program gives a value (tide_embed_local_texture, tide_embed_local_object): a Texture,
    // or one of that program's own objects, of a component's or a singleton's own local fields, by its place and
    // size. The match holds none of these, so there's nothing of its here, and one inside a struct or a list is the
    // game's own to fill.
    sb_put(o, "static bool tide_embed_set_local(void *local_state, int32_t type, uint32_t offset, uint64_t birth, uint64_t lineage,\n"
              "                                 const void *value, uint32_t size)\n{\n"
              "    tide_local *l = local_state;\n    const tide_entity e = {birth, lineage};\n"
              "    (void)l;\n    (void)e;\n    (void)offset;\n    (void)value;\n"
              "    (void)size;\n    switch (type) {\n");
    for (int i = 0; i < prog->local_parts.count; i++) {
        const decl *part = prog->local_parts.items[i];
        const int index = layout_index(&types, part);
        int textures = 0;
        for (int k = 0; k < part->fields.count; k++) textures += embed_given(part->fields.items[k].type);
        if (index < 0 || !textures || !part->part_of) continue;
        const char *name = type_cname(part);
        sb_printf(o, "    case %d: { // " STR_FMT "'s local fields\n        if (", index, STR_ARG(part->part_of->qualified));
        for (int k = 0, said = 0; k < part->fields.count; k++) {
            const field *f = &part->fields.items[k];
            if (!embed_given(f->type)) continue;
            sb_printf(o, "%s(offset != offsetof(%s, %s) || size != sizeof(((%s *)0)->%s))", said++ ? " && " : "", name, field_cname(f),
                      name, field_cname(f));
        }
        sb_put(o, ") return false;\n");
        if (part->kind == DECL_COMPONENT) {
            // Into the entity's row where it is, made with its declared defaults where it has none (what it was born
            // as isn't known here: 0, which the row keeps until the frame's sweep lets it go with its entity)
            const char *table = fields_table(part), *columns = fields_columns(part);
            sb_printf(o, "        if (!birth && !lineage) return false;\n"
                         "        uint32_t row = tide_attached_find(&l->%s, %s, e);\n"
                         "        if (row == TIDE_ATTACHED_NONE) row = tide_attach_%s(l, e, 0u);\n"
                         "        memcpy((uint8_t *)tide_attached_cell(&l->%s, %s, row) + offset, value, size);\n",
                      table, columns, name, table, columns);
        } else {
            sb_printf(o, "        memcpy((uint8_t *)&l->%s_local + offset, value, size);\n", type_cname(part->part_of));
        }
        sb_put(o, "        return true;\n    }\n");
    }
    // ...and a component's of a local entity, by the component's own type: its row's value, put back with the field
    for (int c = 0; c < prog->components.count; c++) {
        const decl *d = prog->components.items[c];
        const int index = layout_index(&types, d);
        int given = 0;
        for (int k = 0; k < d->fields.count; k++) given += embed_given(d->fields.items[k].type);
        if (embed_placement(g, c) < 0 || d->builtin || index < 0 || !given) continue;
        const char *name = type_cname(d), *placement = type_cname(d->local_placement);
        sb_printf(o, "    case %d: { // " STR_FMT ", of a local entity\n        if ((!birth && !lineage) || (", index, STR_ARG(d->qualified));
        for (int k = 0, said = 0; k < d->fields.count; k++) {
            const field *f = &d->fields.items[k];
            if (!embed_given(f->type)) continue;
            sb_printf(o, "%s(offset != offsetof(%s, %s) || size != sizeof(((%s *)0)->%s))", said++ ? " && " : "", name, field_cname(f),
                      name, field_cname(f));
        }
        sb_printf(o, ")) return false;\n        %s held;\n        if (!tide_load_%s(l, e, &held)) return false;\n"
                     "        memcpy((uint8_t *)&held + offset, value, size);\n        return tide_store_%s(l, e, &held);\n    }\n",
                  name, placement, placement);
    }
    // ...and a local singleton's of the game's own, which a script hands its texture whole (TideRunner.Set)
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        const int index = layout_index(&types, d);
        int given = 0;
        for (int k = 0; k < d->fields.count; k++) given += embed_given(d->fields.items[k].type);
        if (!d->is_local || d->part_of || d->builtin || index < 0 || !given) continue;
        const char *name = type_cname(d);
        sb_printf(o, "    case %d: { // " STR_FMT ", this machine's\n        if (birth || lineage || (", index, STR_ARG(d->qualified));
        for (int k = 0, said = 0; k < d->fields.count; k++) {
            const field *f = &d->fields.items[k];
            if (!embed_given(f->type)) continue;
            sb_printf(o, "%s(offset != offsetof(%s, %s) || size != sizeof(((%s *)0)->%s))", said++ ? " && " : "", name, field_cname(f),
                      name, field_cname(f));
        }
        sb_printf(o, ")) return false;\n        memcpy((uint8_t *)&l->%s + offset, value, size);\n        return true;\n    }\n", name);
    }
    sb_put(o, "    default:\n        return false;\n    }\n}\n\n");
    gen_embed_writes(g);

    // The tables
    int components = 0;
    for (int c = 0; c < prog->components.count; c++) components += embed_component_listed(g, c);
    if (components) {
        sb_put(o, "static const int32_t tide_embed_components[] = {");
        for (int c = 0; c < prog->components.count; c++) {
            if (embed_component_listed(g, c)) sb_printf(o, "%d, ", layout_index(&types, prog->components.items[c]));
        }
        sb_put(o, "};\nstatic const int32_t tide_embed_component_locals[] = {");
        for (int c = 0; c < prog->components.count; c++) {
            const decl *d = prog->components.items[c];
            if (embed_component_listed(g, c)) sb_printf(o, "%d, ", d->local_part ? layout_index(&types, d->local_part) : -1);
        }
        sb_put(o, "};\nstatic const bool tide_embed_component_scenes[] = {");
        for (int c = 0; c < prog->components.count; c++) {
            if (embed_component_listed(g, c)) sb_put(o, prog->components.items[c]->is_scene ? "true, " : "false, ");
        }
        sb_put(o, "};\n");
    }
    int singletons = 0;
    for (int i = 0; i < prog->singletons.count; i++) {
        const decl *d = prog->singletons.items[i];
        singletons += !d->is_local && layout_index(&types, d) >= 0;
    }
    if (singletons) {
        sb_put(o, "static const int32_t tide_embed_singletons[] = {");
        for (int i = 0; i < prog->singletons.count; i++) {
            const decl *d = prog->singletons.items[i];
            if (!d->is_local && layout_index(&types, d) >= 0) sb_printf(o, "%d, ", layout_index(&types, d));
        }
        sb_put(o, "};\nstatic const int32_t tide_embed_singleton_locals[] = {");
        for (int i = 0; i < prog->singletons.count; i++) {
            const decl *d = prog->singletons.items[i];
            if (!d->is_local && layout_index(&types, d) >= 0) {
                sb_printf(o, "%d, ", d->local_part ? layout_index(&types, d->local_part) : -1);
            }
        }
        sb_put(o, "};\n");
    }
    if (prog->command_types.count) {
        sb_put(o, "static const tide_embed_named tide_embed_commands[] = {\n");
        for (int k = 0; k < prog->command_types.count; k++) {
            const type t = {TY_STRUCT, (decl *)prog->command_types.items[k]};
            sb_printf(o, "    {\"%s\", %d},\n", layout_name(t), types.count + k);
        }
        sb_put(o, "};\n");
    }
    const int events = embed_event_count(prog);
    if (events) {
        sb_put(o, "static const tide_embed_named tide_embed_events[] = {\n");
        for (int k = 0; k < prog->events.count; k++) {
            const decl *d = prog->events.items[k];
            if (!embed_tapped(d)) continue;
            const type t = {TY_STRUCT, (decl *)d};
            sb_printf(o, "    {\"%s\", %d},\n", layout_name(t), embed_event_type(prog, &types, d));
        }
        sb_put(o, "};\n");
    }
    if (prog->start_scenes.count) {
        sb_put(o, "static const char *const tide_embed_scenes[] = {");
        for (int i = 0; i < prog->start_scenes.count; i++) {
            const type t = {TY_COMPONENT, (decl *)prog->start_scenes.items[i]};
            sb_printf(o, "\"%s\", ", layout_name(t));
        }
        sb_put(o, "};\n");
    }
    // The components local entities have: each one's local placement, and the component it places
    int placements = 0;
    for (int c = 0; c < prog->components.count; c++) placements += embed_placement(g, c) >= 0;
    if (placements) {
        sb_put(o, "static const int32_t tide_embed_placements[] = {");
        for (int c = 0; c < prog->components.count; c++) {
            const int p = embed_placement(g, c);
            if (p >= 0) sb_printf(o, "%d, ", layout_index(&types, prog->components.items[p]));
        }
        sb_put(o, "};\nstatic const int32_t tide_embed_placement_of[] = {");
        for (int c = 0; c < prog->components.count; c++) {
            if (embed_placement(g, c) >= 0) sb_printf(o, "%d, ", layout_index(&types, prog->components.items[c]));
        }
        sb_put(o, "};\n");
    }
    int prefabs = 0;
    for (int i = 0; i < prog->decls.count; i++) prefabs += prog->decls.items[i]->kind == DECL_PREFAB;
    if (prefabs) {
        sb_put(o, "static const char *const tide_embed_prefabs[] = {");
        for (int i = 0; i < prog->decls.count; i++) {
            const decl *d = prog->decls.items[i];
            if (d->kind == DECL_PREFAB) sb_printf(o, "\"" STR_FMT "\", ", STR_ARG(d->qualified));
        }
        sb_put(o, "};\n");
    }
    // The layout's types', then the commands' and events' after them, by the schema's numbers
    layout_decls described = {0};
    for (int i = 0; i < types.count; i++) vec_push(described, types.items[i]);
    for (int i = 0; i < extras.count; i++) vec_push(described, extras.items[i]);
    int fields = 0;
    for (int i = 0; i < described.count; i++) {
        for (int k = 0; k < described.items[i]->fields.count; k++) fields += embed_field_kind(described.items[i]->fields.items[k].type) != 0;
    }
    if (fields) {
        sb_put(o, "static const tide_embed_field tide_embed_fields[] = {\n");
        for (int i = 0; i < described.count; i++) {
            const decl *d = described.items[i];
            for (int k = 0; k < d->fields.count; k++) {
                const field *f = &d->fields.items[k];
                const int kind = embed_field_kind(f->type);
                if (!kind) continue;
                if (kind == 2) {
                    // The element's size, as the packet has the elements (their heap fields its handles)
                    const type element = list_elem(f->type.decl);
                    sb_printf(o, "    {%d, \"" STR_FMT "\", 2, (uint32_t)sizeof(%s), ", i, STR_ARG(f->name), elem_ctype(element));
                    sb_printf(o, "%d},\n", element.kind == TY_STRUCT ? layout_index(&types, element.decl) : -1);
                } else {
                    sb_printf(o, "    {%d, \"" STR_FMT "\", %d, 0u, -1},\n", i, STR_ARG(f->name), kind);
                }
            }
        }
        sb_put(o, "};\n");
    }
    sb_put(o, "\nextern const tide_embed_game tide_game_embed;\n\n"
              "static uint32_t tide_embed_schema(char *out, uint32_t capacity)\n{\n"
              "    return tide_schema_json(&tide_game_layout, &tide_game_embed, tide_game_api.hash,\n"
              "                            tide_game_api.title ? tide_game_api.title : \"\", tide_game_api.tick_rate, out, capacity);\n}\n");
    sb_printf(o, "\nconst tide_embed_game tide_game_embed = {\n"
                 "    %d, %s, %s, %s,\n    %d, %s, %s,\n    %d, %s,\n    %d, %s,\n    %d, %s,\n    %d, %s,\n    %d, %s,\n"
                 "    tide_embed_view, tide_embed_command, tide_embed_start, tide_embed_schema, tide_embed_defaults,\n"
                 "    %d, %s,\n    tide_embed_set_local,\n    tide_embed_write_local,\n    %d, %s, %s,\n};\n",
              components, components ? "tide_embed_components" : "NULL", components ? "tide_embed_component_locals" : "NULL",
              components ? "tide_embed_component_scenes" : "NULL",
              singletons, singletons ? "tide_embed_singletons" : "NULL", singletons ? "tide_embed_singleton_locals" : "NULL",
              prog->command_types.count, prog->command_types.count ? "tide_embed_commands" : "NULL",
              prog->start_scenes.count, prog->start_scenes.count ? "tide_embed_scenes" : "NULL",
              prefabs, prefabs ? "tide_embed_prefabs" : "NULL",
              fields, fields ? "tide_embed_fields" : "NULL",
              extras.count, extras.count ? "tide_embed_extra_types" : "NULL", events, events ? "tide_embed_events" : "NULL",
              placements, placements ? "tide_embed_placements" : "NULL", placements ? "tide_embed_placement_of" : "NULL");
}
