// Whether the local state keeps which prefab each of its prefab roots is of (tide_prefabs): a build for another program
// (tidec --embed) whose local code spawns or loads a prefab, whose view rules show local entities by their prefab
// (tide_packet.shown_local_prefabs)
static bool local_prefab_roots(const gen *g)
{
    if (!g->opts->embed) return false;
    for (int s = 0; s < g->prog->prefab_sites.count; s++) {
        if (g->prog->prefab_sites.items[s]->local_world) return true;
    }
    return false;
}

// A prefab's place among the game's prefabs, as the schema lists them (tide_embed_game.prefabs: their declarations'
// order), or -1
static int prefab_number(const program *prog, const decl *prefab)
{
    int n = 0;
    for (int i = 0; i < prog->decls.count; i++) {
        if (prog->decls.items[i]->kind != DECL_PREFAB) continue;
        if (prog->decls.items[i] == prefab) return n;
        n++;
    }
    return -1;
}

// What notes a local prefab's root and which prefab it's of, and finds it: a table beside the local world's entities
// (tide/attached.h), a row for each root, the rows of entities that are gone taken out each time it doubles. Local
// handles are never made again, so a row left over is no other entity's.
static void gen_prefab_roots(gen *g)
{
    if (!local_prefab_roots(g)) return;
    sb_put(&g->c, "static const uint32_t tide_sizes_prefabs[] = {sizeof(tide_entity), sizeof(uint32_t), sizeof(uint32_t)};\n"
                  "static const tide_columns tide_columns_prefabs = {3, 6, tide_sizes_prefabs};\n\n"
                  "// A local prefab's root: which prefab it's of, its number among the game's (tide_embed_game.prefabs)\n"
                  "TIDE_HELPER void tide_note_prefab(tide_local *l, const tide_entity e, const uint32_t prefab)\n{\n"
                  "    tide_attached *a = &l->tide_prefabs;\n"
                  "    if (a->rows.count >= 64u && (a->rows.count & (a->rows.count - 1u)) == 0u) {\n"
                  "        for (uint32_t i = a->rows.count; i-- > 0;) {\n"
                  "            if (!tide_entity_alive(&l->entities, tide_attached_entity(a, &tide_columns_prefabs, i))) {\n"
                  "                tide_attached_remove(a, &tide_columns_prefabs, i);\n"
                  "            }\n"
                  "        }\n"
                  "    }\n"
                  "    uint32_t row = tide_attached_find(a, &tide_columns_prefabs, e);\n"
                  "    if (row == TIDE_ATTACHED_NONE) row = tide_attached_add(a, &tide_columns_prefabs, e, 0u);\n"
                  "    *(uint32_t *)tide_attached_cell(a, &tide_columns_prefabs, row) = prefab;\n}\n\n"
                  "// ...and the prefab a local entity is the root of, or UINT32_MAX for none\n"
                  "TIDE_HELPER uint32_t tide_prefab_of(const tide_local *l, const tide_entity e)\n{\n"
                  "    const uint32_t row = tide_attached_find(&l->tide_prefabs, &tide_columns_prefabs, e);\n"
                  "    return row == TIDE_ATTACHED_NONE ? UINT32_MAX\n"
                  "                                     : *(const uint32_t *)tide_attached_get(&l->tide_prefabs, &tide_columns_prefabs, row);\n}\n\n");
}

// A specialized recorder per source spawn site. Handles are reserved together,
// followed by all rows, parenting and only then initialization notifications.
static void gen_prefab_recorders(gen *g)
{
    sb *o = &g->c;
    gen_prefab_roots(g);
    for (int s = 0; s < g->prog->prefab_sites.count; s++) {
        const expr *site = g->prog->prefab_sites.items[s];
        const prefab_instance *p = site->prefab;
        const bool local = site->local_world;
        const char *prefix = world_prefix(local);
        sb_printf(o, "TIDE_HELPER tide_entity tide_prefab%d(%s *w, tide_entity scene%s", s, world_type(local), local ? "" : ", uint64_t cause");
        for (int j = 0; j < p->overrides.count; j++) sb_printf(o, ", %s override%d", type_cname(p->overrides.items[j]->type_decl), j);
        sb_put(o, ")\n{\n    (void)scene;\n");
        for (int j = 0; j < p->overrides.count; j++) sb_printf(o, "    (void)override%d;\n", j);
        sb_printf(o, "    tide_entity tide_nodes[%d];\n", p->entities.count);
        if (local) sb_printf(o, "    for (int i = 0; i < %d; i++) tide_nodes[i] = tide_entity_create(&w->entities);\n", p->entities.count);
        else sb_printf(o, "    for (int i = 0; i < %d; i++) tide_nodes[i] = tide_new_entity_key(&w->entities, (tide_entity){w->tide_identity_clock, tide_causal_mix(cause, (uint64_t)i)});\n", p->entities.count);
        if (p->load) sb_put(o, "    scene = tide_nodes[0];\n");
        const int number = local && local_prefab_roots(g) ? prefab_number(g->prog, p->declaration) : -1;
        if (number >= 0) sb_printf(o, "    tide_note_prefab(w, tide_nodes[0], %du);\n", number);
        for (int n = 0; n < p->entities.count; n++) {
            const expr *spawn = p->entities.items[n].spawn;
            const int a = spawn->spawn_archetype;
            sb_printf(o, "    tide_spawn%d values%d = {0};\n", a, n);
            for (int j = 0; j < spawn->args.count; j++) {
                const expr *value = spawn->args.items[j];
                const decl *comp = value->type_decl;
                sb_printf(o, "    values%d.%s = ", n, type_cname(comp));
                gen_value(g, o, comp, value->inits.items, value->inits.count);
                sb_put(o, ";\n");
                if (comp->is_sparse) sb_printf(o, "    values%d.tide_has_%s = 1;\n", n, type_cname(comp));
            }
            for (int j = 0; n == 0 && j < p->overrides.count; j++) {
                const expr *value = p->overrides.items[j];
                const decl *comp = value->type_decl;
                const decl *placed = comp->local_placement && local ? comp->local_placement : comp;
                if (value->kind != E_LITERAL) {
                    sb_printf(o, "    values0.%s = override%d;\n", type_cname(placed), j);
                } else {
                    for (int f = 0; f < value->inits.count; f++) {
                        const field *field = value->inits.items[f].field;
                        if (!field) continue;
                        sb_printf(o, "    values0.%s.%s = override%d.%s;\n", type_cname(placed), field_cname(field), j, field_cname(field));
                    }
                }
            }
            sb_printf(o, "    tide_command *c%d = %scmd_push(w, TIDE_CMD_SPAWN, %d, tide_nodes[%d], TIDE_COMMAND_SIZE(spawn%d));\n", n, prefix, a, n, a);
            sb_printf(o, "    c%d->prefab_pending = 1;\n    c%d->data.spawn%d.values = values%d;\n    c%d->data.scene = scene;\n", n, n, a, n, n);
            if (spawn_has_text(g, a)) sb_printf(o, "    tide_own_spawn%d(&c%d->data.spawn%d.values, %s);\n", a, n, a, world_where(local));
        }
        for (int n = 1; n < p->entities.count; n++) {
            sb_printf(o, "    %scmd_parent(w, tide_nodes[%d], tide_nodes[%d], false);\n", prefix, n, p->entities.items[n].parent);
        }
        for (int n = 0; n < p->entities.count; n++) {
            sb_printf(o, "    %scmd_push(w, TIDE_CMD_PREFAB_READY, %d, tide_nodes[%d], TIDE_COMMAND_HEAD);\n", prefix, p->entities.items[n].spawn->spawn_archetype, n);
        }
        sb_put(o, "    return tide_nodes[0];\n}\n\n");
    }
}
