## `*` on quaternions: Math.Mul and Math.Rotate (2026-11-30)

Owner approved (2026-11-30): `a * b` of two quaternions is exactly `Math.Mul(a, b)` (Hamilton product, b's rotation
then a's) and `q * v` of a quaternion and a `float3` is exactly `Math.Rotate(q, v)`, same bits; `q *= r` follows. Every
other operator with a quaternion stays an error. Decided in spec.md (Vector math, Operators); docs/language/math.md.

- **Checker** (`binary_result`, the arithmetic case's quaternion branch): `T_STAR` with a quaternion left gives a
  quaternion for a quaternion right, and `float3` for a right `type_assignable` to `float3` (an `int3` widens, as
  `Math.Rotate(q, int3)` does). Anything else: "operator X can't be used with A and B" (was "...with quaternions"),
  noting "'a * b' combines two rotations (b's, then a's) and 'q * v' rotates a float3; a quaternion has no other
  operators", or for `float3 * quaternion` "the rotation comes first". A quaternion beside a double or long still meets
  those branches' own errors first. `*=` goes through `binary_result` as every compound does, so `q *= r` works and
  `q *= v` is "can't assign float3 to quaternion".
- **C** (`gen_binary`, before the color branch): `tide_mul_q(a, b)` / `tide_rotate_q(q, gen_as(v, float3))`, the
  functions builtins.c maps `Math.Mul`/`Math.Rotate` to, so the bits are the call's.
- **GPU** (`put_binary`): the same helpers (`H_MUL_Q`, `H_ROTATE_Q`), as `Math.Mul` emits; WGSL's own `*` on the
  vec4 would be component-wise. SPIR-V and HLSL come from that WGSL unchanged.
- **Tweaks' evaluator** (`tweaks.c` `eval_binary`) refuses a quaternion left operand rather than multiplying it
  component by component (it evaluates no quaternion `Math` either).
- **Editors:** `tide/graphOperators` asks the checker, so a quaternion now offers `*` (and `=`, `*=` with a
  quaternion), with a `float3` other only `*`; the graph editor's Multiply follows with no change of its own. tidels'
  hover for the type says the operators.
- Tests: e2e `math` (`math_quaternion_operators_are_mul_and_rotate`: operator, `*=` and call memcmp-equal, int3
  widening, and equal to `tide_mul_q` in C), `shaders/math` golden (+ spirv/hlsl), lsp `lsp_graphs` (graphOperators
  for quaternion, quaternion by float3, float3 by quaternion), errors `quaternion_operator` (now `+`, with the note),
  `quaternion_vector_first`, `quaternion_scaled`, `quaternion_divided`, `quaternion_times_assign_vector`.
- Generated C changes only for games that use the operator (it was an error).

## Generics closed: structs, methods, `where`, uncalled generics, Func values, editors (2026-11-24)

The owner asked for generics' Open part to be closed (2026-11-24), choosing built-in `where` rules and checking an uncalled generic for what doesn't depend on its type parameters. What's built is in `docs/spec.md`, Generics (Decided and Provisional); the user page is `docs/language/generics.md`. How it's built, and what code relies on:

- **Parsing.** `parse_type_params` reads `<T, U>` for a function, a method and a struct (`parse_data_decl`); `parse_where` reads `where T : rule, ...` before a body, into `decl.type_rules` as written. A struct with type parameters is a `DECL_GENERIC_STRUCT` with `generic_parser` (its name's token on), read again for each instantiation by `parse_generic_struct_instance`. A method with type parameters is a `DECL_GENERIC` with its owner, kept in `owner.generic_methods` (never `methods`), read again by `parse_generic_instance` with that owner. Only a struct's methods can (`DECL_STRUCT` or `DECL_GENERIC_STRUCT` owner); a component's, singleton's or event's type parameters are errors. `parse_type` reads `Name<...>` for any name (each argument a `parse_decl_type`, so `T?` is said by the checker); `at_local_decl` and `at_out_decl` read `Name<...> name` as a declaration for any name, as no expression reads `a < b > c`; `Pair<int> { ... }` and `Geo.Pair<int> { ... }` are an `E_LITERAL` with `type_arg_ref` (`generic_literal_ahead`).
- **Lookup.** `find_named` asks `type_param_named` first: the type parameters of `c->generic`, `c->method` and `c->declaring`, each through its owners, so a method of `Pair<int>` and a generic method's instantiation in it find both its own `U` and its struct's `T`. Each binding is a `DECL_ALIAS` (`bind_type_params`) with `generic_of` its generic and `type_param_index`; `check_generic_decl` also gives each generic one unbound alias per parameter, `param_decls`, which tools name it by.
- **Struct instantiations** (`struct_instance`). `resolve_named` sends a `<>` whose name isn't a built-in form to `resolve_instance`: the generic struct, its count, each argument at `ARG_ELEMENT` and `type_arg_ok`, its `where` rules, then the instantiation with those arguments (`same_type`) or a new one, read again, named `Pair<int>` (`decl.name`, `qualified` with its namespace, `generic_name`) with `c_name` `Pair_int` (`c_name_of` of the generic plus `put_type_args_suffix`; `make_cname` and the checker's `c_name_of` return it), in `program.decls` and `generic_instances`, `refuse_c_clash` against every other C name. The name index (`decls_by`) skips it, as it does a function's instantiation. Depth past 8 is the endless-chain error.
- **Steps.** An instantiation can be made at any point of `check()` (an alias, a field, a signature, a body), so `program.instance_step` says how far every struct has been taken, and `raise_instances` takes every instantiation there together, a step at a time (`take_step`): `INSTANCE_FIELDS` (`resolve_field_types`, and its generic methods' `check_generic_decl`), `ORDERED` (`order_struct`), `CHECKED` (`check_fields`), `SIGNED` (`check_method_decls`), `BODIES` (each method's `check_method_body`, merged into the root checker, with the "which this instantiates" note). One made during another's step (`program.ready_step`) is taken at once to the step before it, what that step needs of it (a field's type, that it's a struct; a body, its signatures), and the step's own loop takes it on; so `Graph<T>`'s fields naming `Edge<T>`, whose code reads `Graph<T>`'s fields, check in order, and `A<T> { B<T> b; }` with `B<T> { A<T> a; }` is the containment error wherever it's first named. `check()` calls `ready_struct_instances` at each boundary, and its loops skip instantiations and `DECL_GENERIC_STRUCT` (`struct_instance_of`). A probe's own struct goes through every step by itself (`ready_probe_instance`). (An independent review, 2026-11-24, found the first version took each instantiation all the way at once: one made inside another's fields was checked before them, and its bodies' findings merged into a checker that was dropped.)
- **Generic methods.** `find_method` finds a plain method first, then a generic one; `sharing_name` lists both, so `check_overloaded_args` picks as it does for functions. A call `pair.Tag<U>(...)` keeps its `<>` until the receiver's type is known: the refusal of types on a method waits for it, but where the receiver is a built-in name (`named_receiver`); a struct's, component's or singleton's method refuses them itself (`refuse_type_args`), and so do a namespace's enum and command, `Combat.Stance<int>(1)`. A method's instantiation is held to its type's other methods' C names too. `place_generic_instance` puts a method's instantiation in its owner's `methods`, which codegen writes with its type, and skips `refuse_c_clash` for it. `check_method_decls` marks plain and generic methods of one name as sharing it.
- **Inference** (`infer_type`) also goes through `Mesh<V>` (and the asset reference a `Mesh<V>` value is, `asset_ref_of`) and a generic struct's instantiation, `Pair<T>` against its `type_args`. That closes the Geometry gap: `Geometry.Append(vertices, indices, mesh, transform)` takes a `Mesh<V>` (`notes/geometry-package.md`).
- **`where`** (`check_type_rules`, in `check_generic_decl`, and for something with no type parameters in `check()`'s first loop) turns the written rules into `param_rules`, `RULE_` bits (`ast.h`). `type_rules_met` checks type arguments at `resolve_instance` and `instantiate_for_call` (quietly for overload candidates, `loud`), with `rule_met`: `equatable()` or a struct's own `operator ==` (`struct_has_operator`), `is_scalar_number`, an enum or `operator <`, and the map-key kinds. A struct's operators aren't known before `INSTANCE_SIGNED`, so before then its rule goes on `program.pending_rules`, which `check_pending_rules` says after the signatures.
- **Uncalled generics** (`probe_uncalled_generics`, after the method bodies). Uncalled means no instantiation a call picked (`instantiated`: a struct's always are, a function's or method's once placed), as an overload that lost is made and dropped. `probe_generic` makes an instantiation with every argument `T_ERR` through a checker with `probing` set and `root` the program's: a function's (`generic_instance`, which then registers nothing) and its body, or a struct's (`struct_instance(..., true)`, taken through every step but ordering, its generic methods probed too), and generic methods of a plain struct and of a generic struct's first instantiation that nothing made. The probe is `decl.probe` (for tools) and in no program list. Warnings are quiet meanwhile (`diag_quiet_warnings`, `common.h`), but a real instantiation's body checked inside a probe says its own (`place_generic_instance` turns them back on). What it instantiates with known types is the program's: `merge_target` sends a nested checker's lists to the root while probing. Quiet unknowns: `met_unknown` is set where a type or an argument is `T_ERR` in `resolve_instance` and `instantiate_for_call`, so `check_overloaded_args` says nothing more; `check_literal` makes `V { ... }` with an unknown `V` quiet; `check_has` sets it, and an `S_IF` of `has` tests that met one checks both sides while probing.
- **Func values** (`callable_instance`, `callable_check.inc`): a `DECL_GENERIC` among a name's candidates is instantiated from the Func's argument types, then its result type, quietly held to its rules, and placed once it's the one picked.
- **Shaders.** A frag's or vert's parameter type with `<>` is resolved (`Corner<float>`), not found by name. WGSL names come from the C names (`tt_Corner_5float_6` for `Corner<float>`, `tf_Larger_3_0float`).
- **Codegen.** No change beyond the C names: an instantiation is an ordinary struct or function. `grid_shape_name` makes every character that isn't a letter or digit `_` (a `Grid2<Pair<int>>`'s cell name). Text helpers write `d->name`, so a value's text is `Pair<int> { first = 1, second = 2 }`, and the layout names it `Pair<int>`.
- **Same C for every game.** Old (origin/dev 88515764f) and new tidec over all 626 `.sources` lists of the sanitize build (`codegen-diff-all-games` procedure, `--no-line`): 620 the same, 4 failing with both (stale lists), the new `generic_structs` (which the old one can't read), and `tide_geometry`, which now also has `List<float2>`'s helpers: its uncalled `Polygon(..., List<float2> outline, ...)` overload is checked, and names the type, as an uncalled plain function would.
- **Tests:** `tidec_e2e_generic_structs` (instantiations and their sizes, `Graph<int>`/`Edge<int>` made one inside the other, a namespace's `Geo.Spot<int>`, mut and plain methods, a generic method with the struct's T and its own U, `Stack<T>` and `Counter<K, V> where K : hashable` over lists and maps, `Node<T>` holding a list of itself, inference through `Pair<T>`, a struct comparable by its `operator <`, a plain struct's generic method, a generic struct as a component's field and a spawned value, text, and a generic as two Funcs' values in a view); `tidec_shaders_generics` with its SPIR-V and HLSL; `tide_geometry`'s `geometry_append_takes_a_mesh`; error fixtures `generic_struct_*` (`generic_struct_cycle` among them), `generic_overload_loser_checked`, `generic_type_args_enum`, `generic_component`, `generic_method*`, `generic_uncalled_*`, `generic_as_value`, `where_*`, `alias_generic_use` (now the type-arguments error); `lsp_generics` (hovers, definition, rename of the struct, function, type parameter and field, uncalled code read through its probe, completion, formatting); the grammar's "generics scope their type parameters" case. All 2,802 error fixtures, all 290 tidels tests and all 430 grammar tests pass; `tidec_e2e_generic_structs`, `tidec_e2e_generics` and `tide_geometry` pass native (ASan) and as WebAssembly (web-debug); the full native and web suites are CI's.
- **Not built:** inferring a type from a lambda's result; async generics and generic workers; generic components, singletons, events and inputs (an exclusion, `docs/spec.md`).

## Commands are one declaration, called like a function (2026-11-21)

The owner's decision (docs/spec.md, Commands, Decided): `command(string name) Rename(mut Name mine, PlayerID sender)
{ ... }` replaces the payload type, the separate handler and `Send(Rename { ... })`. Calls are `Rename("Ada")` and
`entity.Rename("Ada")`, from local code (submitted) and from match code (queued, no network, no player).

**Still two declarations inside the compiler.** `parse_command` (parser.c) makes a `DECL_EVENT` with `is_command`,
named as the command, with a field for each value of the first parentheses, and a `DECL_SYSTEM` handler of the same
name whose trigger is that type. So everything behind the checker is what it was: the wire format, `TIDE_COMMAND_ID_*`,
`tide_local_send_<C>`, the dispatcher, channels, limits, the embed schema, Unity's C# type. Nothing of the protocol or
of a game's hash changes but through the names (a command's type has the command's name, where it had its own).

- The type is pushed before the handler, with the handler's unit and `dev`. `[Channel]` and `[Unordered]` among the
  pending attributes go to the type (`check_channel` wants the command), the others to the handler.
- The trigger parameter is hidden: `command_payload` on it, named `tide_payload` (the reserved-name check skips it).
  `PlayerID sender`, written anywhere in the second parentheses, is moved to `params[1]` as `PARAM_SENDER`, where the
  checker and codegen always had it. A value and a parameter of one name is the parser's error: the code reads both
  by name.
- `decl.written_payload` on the handler is the first parentheses as written: the type itself, or for an override, which
  declares no type, what it wrote, which `check_handler`'s trigger check compares with the command's fields (names
  and written types, in order).
- **Values by name.** `check_name`, after locals and parameters: a name that is a field of the payload
  (`command_payload(c)`) becomes `tide_payload.name`, an `E_MEMBER` with `payload_value`, checked with
  `check_expr_any` so a `T?` value is its reader's to unwrap. Assigning one is `check_writable`'s error, which names
  the value, not the hidden parameter.
- **Calls.** `check_command_call`: `check_call` after functions (a function of the name still wins: "a call tries a
  function before a type"), `check_method` on an entity (before the entity's own methods are refused to local code;
  `Add`, `Remove`, `Destroy` and `Snap` stay the entity's), and a namespace's `Shop.Buy(1)` (turned into an `E_CALL`,
  its namespace kept in `command_namespace`). It makes an `E_LITERAL` of the command's type from the arguments (by
  place, then by name, defaults left to the literal's own; `command_value` on it so `check_literal` takes the
  declaration it was made for, whatever the calling file can name), leaves what was written in `written`, sets
  `command_call`, and hands the call to `check_send`. Codegen sees a `CALL_SEND` as before.
- **No entity named** (`implicit_target`): set on an `E_CALL` in code that runs for an entity of the match
  (`per_entity && !entity_local`, outside methods). `check_sends` then lets it be, and `gen_send` writes `tide_this`
  where the command `needs_target`, the null entity where it doesn't.
- **Local or match.** In `check_send`: local code, a function (`inherits`, whose act is "calls the command", local)
  and an async function (which it makes a local task) submit, `local_world` true. Anything else is match code:
  `match_called` on the command, and the call goes on as an event's send does (its place among the system's sends,
  the system's `sent_events`, a spawn-like cause from `causal_site`).
- **Generated C for the match's call:** `tide_cmd_send_<C>_cause`, only for commands something of the match calls: a
  `TIDE_CMD_EVENT` of the command's index with `c->sender` no player. The dispatcher is the one players' commands use.
- **Ownership for the match's call.** `tide_me.id != 0 &&` before the owner comparison in `gen_row_filter`, so both
  filters pass with no player. `with ownership` on a command no longer adds `Owner` to `need_mask` (a view's still
  does): the handler is generated for archetypes without it, where `if (tide_sender->id != 0) skip;` keeps players'
  commands out as the missing archetype did.
- A send of a command (`Send(Rename { ... })`) and the old declaration (`command Rename { ... }`) are errors that say
  the new form. `virtual command Name {` is no longer refused as data: it reaches that error.
- The compiler's own commands are in the new form: `TideSetTweaks` and `TideSetField` (tweaks.c), Unity's `OpenScene`
  (cli/unity_assets.c). Their handlers have the commands' names now (`TideApplyTweaks`, `TideApplyField` and `Opening`
  are gone); nothing named them.
- `--outline` prints a command once, `"kind": "command"`, with its fields and its code's `perEntity` and `access`;
  an override in another package is still a `handler` of its own.

**Tests.** e2e: `commands` (named arguments, defaults, a value array), `command_ownership` (a call with no entity
named; the match's own calls, for owned and unowned entities, replayed to the same hash), `command_lists`,
`commands_channels` and the fixtures that used commands, migrated. Errors: `command_declared_apart`, `command_sent`,
`command_call_*` (unknown name, too many, left out, type, no entity), `command_value_twice`, `command_value_mut`,
`command_override_values`, and the earlier fixtures in the new form. Gone, with what they tested:
`command_from_system` (allowed now), `command_sender_type`, `event_command_receiver`, `dev_handler_trigger`,
`virtual_command`, `command_local` (one declaration has one `local` to refuse: `command_local_receiver`).

**Gaps.**

- A function that calls a command is local code's, so a system can't call it (`function_acts_command_from_system`
  says to call the command itself). Making it follow its caller needs the function generated for both worlds, as a
  task that does neither is.
- `entity.Shop.Buy(1)`, a namespace after an entity, isn't read: a `using`, or the command called from its namespace.
- A command's name is still a type in Tide code (`Rename { name = "x" }`, a parameter's type). Nothing needs it.
- A literal's messages say "field" of a call's argument: `Rename(3)` is "field 'name' is string, not int".
- Not built, agreed (spec, Agreed, not built): a call's handle and `await`, a returned value, server calls.

## UnityEngine.Mesh, UnityEngine.Material, UnityEngine.AudioClip (2026-11-19)

Three builtin types for a game made in Unity (the owner's direction; every rule mine, Provisional: docs/spec.md,
Assets; the whole path in notes/unity.md, top section). In the compiler they're three kinds (`TY_UNITY_MESH`,
`TY_UNITY_MATERIAL`, `TY_UNITY_CLIP`, appended to `type_kind`) whose names in `types.c`'s table are dotted, which
`builtin_type_named` matches whole as the resolver hands it a type's written name: so `UnityEngine.Mesh` is found
before any declaration is looked for, with or without a Unity project, and `Mesh` alone stays Tide's generic. Each is
8 bytes (`tide_external_ref`), a rendering resource to the checker (`holds_render_resource_in`: local code alone,
which is what keeps them out of the match with the existing error), a field, an array's element (lists and maps of them: not tried),
impure, and not a worker's. Nothing has members. Two table entries use them: `Draw.UnityMesh` (three
arguments, `tide_draw_external_mesh`) and an `Audio.Play` overload (`tide_audio_play_external`, whose argument
codegen passes as the reference's number, and which takes the frame's audio list first as the other plays do).
`tidec --embed`'s `tide_embed_set_local` takes fields of them beside a Texture's (`embed_given`). No error message
is new, and no test of the language's own: the embed fixture (`platform/tests/embed.tide`) and the Unity Sample
compile and run them. Not done: completion and member lists in tidels beyond the hover text.

## Tweaks, step 5: .tweaks files in place of tweaks.json (2026-11-16)

The owner asked for the file not to be JSON, then for several to a game and values worked out with math and constants;
my picks are in docs/spec.md, Dev tools, Tweaks. The tweaks.json sections below describe what this replaced.

- **Reading** (`tweaks_read(prog, folders, count, deep)`, tweaks.c): only a game with tweaks reads any. With a game
  folder (tide, editors) every `.tweaks` file in it and its folders (`folder_find_own`); otherwise the folders of the
  game's own files tidec is given, not their subfolders (a folder of many test games mustn't share them). Sorted by
  path. Each is lexed as Tide and read by `parse_tweaks_file` (parser.c): `Name.With.Dots = expression;` entries,
  each with its name, place, value and the value's text. The value replaces the tweak's (`code_value` keeps the
  code's; `tweaked_at`, `_text`, `_file`); set twice is an error with both places; an unknown name warns. The files
  go into `prog->tweak_files` (watched, and in the depfile).
- **Checking**: `checker.tweak_value`, set by `check_constant` for a tweak, lets its value read other tweaks (as
  their build values, BIND_CONST); a cycle is the existing "worked out from itself". `check_tweak` then works the
  value out with `tweak_value` and errors where it can't: in every build, so a game that builds is one tide run can
  work out again.
- **Working out** (`tweak_value`, tweaks.c): an evaluator over the checked tree, as the generated C computes it:
  literals (floats parsed as C would, `deg` literals as their radians, `d` doubles), constants and tweaks through
  their values, enum members, unary `-`/`!`, `+ - * / %` (ints wrapping, division by zero 0), comparisons, `&&`/`||`,
  `?:`, constructors (float/int/double vectors, Color with an opaque fourth, `float(x)`/`int(x)` conversions,
  saturating), and Math's float functions componentwise through tide/math.h's own (`tide_sin_f`, `tide_pow_f`, ...), so
  the bits match. Bytes as the tweak's C type (an enum's width). `tweak_value_plain`: a literal, a negated one, an enum
  member or a constructor of numbers, which the menu may write over.
- **Codegen**: `gen_tweaks_api` writes `<out>/<name>_tweaks.bin` (`TIDE_TWEAKS_MAGIC`, a layout hash of the tweaks'
  names, types and offsets, the size, then TideTweakValues as `decl_layout_padded` places it) and the table: each
  tweak's type text, its file (`tweak_file`: where it's set, else the `.tweaks` beside its declaring `.tide`), and
  `plain`; the api's `values` is the bin's absolute path, `layout` the hash. `tide_tweaks_code` is gone.
- **Engine** (tide/tweaks.h): `tide_tweaks_load` (the bin, refused for another layout or size), `tide_tweaks_format`
  (a value as Tide writes it: shortest digits with no exponent, a double's `d`, `Type(...)`, `Type.Member`) and
  `tide_tweaks_save` (over the value on the line that sets the name, from past `=` to its `;`, keeping the rest of the
  file; else a line at the end, the file made). The JSON reader and writer are gone.
- **Host**: `tide_run_tweaks_poll` reads the bin (at most every half second) and takes it when its bytes are new and
  load; the menu shows a worked-out tweak's value read-only and saves a plain one's into its file as it changes.
- **CLI**: unchanged: the `.tweaks` files are among the watched paths; a dev build's change makes the pack and the
  generated files again (tidec writes the bin) without compiling C; without dev it builds.
- Tests: e2e tweaks with `game.tweaks` (comments, a constant, another tweak, the unknown-name warning); the dev build
  also loads the bin and compares it with the world's values, and checks `plain`, `file` and `type` in the table;
  errors `tweak_file_type`, `tweak_file_broken`, `tweak_file_twice`, `tweak_cycle`, `tweak_value_function`;
  `tide_tests tweaks_*` (load, format, save keeping comments and spacing, a new file); `tide_platform_dev_menu` runs
  tidec as tide run would after the menu writes `dev_menu.tweaks` and after an outside save; `lsp_tweaks_file`.
- `tide run`'s watch (`asset_stamp`, cli/build.c) also stamps every `.tweaks` file in the game's folder, so one made
  or removed since counts as a change; and a game with tweaks rebuilds without dev on such a change
  (`assets_affect_match` for any tweak, a file or not).
- The dev menu is a scroll area as tall as the screen (`tide_gui_begin_scroll`, the wheel or a drag), its rows laid out
  (`tide_gui_layout_*`); the pointer is claimed over the list's height, measured as an empty place reserved after it.
  `tide_platform_dev_menu` has seven tweaks, more than its 200 pixels show, and scrolls to the last and back.

## Tweaks, step 3: tweak fields (2026-11-16)

`component Gun { tweak float kick = 0.1; }` (docs/spec.md, Dev tools, Tweaks: what it means is Claude's pick, a value
of the type's that no value holds, not a per-entity default). The parser's data body reads `tweak` before a type and a
name as a constant (`parse_const`) with `tweak_owner` the type, in a unit of its own whose namespace is the type's
qualified name (`Gun`, `Combat.Gun`), kept in `decl.tweaks` and pushed to the program after its type (dev with it).
Everything that names a tweak by its namespace then names it `Gun.kick` unchanged: tweaks.json, TideTweakValues'
`Gun_kick`, the table, the C function of a build without dev. `put_type` qualifies an enum's type with the owner's
namespace. Reading: `owned_tweak` after a type's fields and local fields in a member access (`gun.kick`, the object
not evaluated), before the namespace check for `Gun.kick` (the type looked up quietly), and after properties for a
bare name in the type's methods. Writing any tweak (`check_writable`) and giving one in a value of the type are errors.
Tests: e2e tweaks has `Gun.kick` and `Gun.pace` from tweaks.json, read three ways, and changed in the dev build's match;
errors `tweak_field_write`, `tweak_field_value`.

## Tweaks, step 2: changed while a dev build runs (2026-11-16)

- **tide/tweaks.h, engine/src/tweaks.c** (new, Claude's, beside stats.c): `tide_tweak` describes one (qualified name,
  kind, components, offset in TideTweakValues, component size, Color, an enum's member names and values);
  `tide_tweaks_api` the game's (the table, the values' size, `code()` the code's values, `path` the absolute
  tweaks.json, `here(local)` this machine's copy, `send(local)` the command). `tide_tweaks_read` reads text over the
  code's values (a wrong shape skipped, text that isn't an object false with the code's values);
  `tide_tweaks_write` writes what differs from the code's, `%.9g` floats and `%.17g` doubles, which read back the same.
  - **A hosted server build has no files** (2026-12-02): `tide_tweaks_write` is the one function of the engine's
    library that opens a file (`fopen`), and tweaks.c is compiled into every game. In a managed hosting build
    (`TIDE_SERVER_BUILD` on `__wasm__`, `tide/managed_run.h`) that made the server module import
    `wasi_snapshot_preview1.fd_prestat_get` and `fd_prestat_dir_name`, which the hosting service's import allowlist
    refuses ("Unsupported server import"), so no bundle built since tweaks landed could be deployed. There it now
    returns false without touching a file; nothing calls it in a server (the CLI's dev server does, on the
    developer's machine). Checked by building Duel's bundle with a staged tide (`tide deploy --bundle-only`): the
    module's imports are `env.memory`, `tide_host.entropy`, `tide_host.send` and WASI's `clock_time_get`,
    `fd_close`, `fd_seek`, `fd_write`, `sched_yield`, and the service runs it. **Gap:** no engine test reads a
    hosted module's imports; only `Tide-Engine/tide-services`' `generated.test.mjs` does, with a staged tide.
- **Codegen** (`gen_tweaks_api`): the table, `tide_tweaks_code` (each tweak's `code_value`, or its value where the file
  gives none), `tide_tweaks_here`, `tide_tweaks_send` (`tide_local_send_TideSetTweaks` with the local copy) and
  `tide_game_tweaks()`, which a build without dev or tweaks also has, returning NULL; the header declares it.
  `prog->tweaks_path` (tweaks.c's `absolute`: `_fullpath`, or the working directory joined) is where the build read
  the file or would have.
- **Host** (`tide/host.h`): `tide_host_game.tweaks` (`tide/run.h` fills it). `tide_run_tweaks_poll` before the frame
  reads the file at most every half second of `tide_run_now`, and on new text (an FNV hash) reads it over the code's
  values; when that differs from the local copy, it sets the copy and sends. The dev menu (now shown for dev views or
  tweaks, 320 px wide) has a Tweaks section after the views (`tide_run_dev_tweaks`): a toggle, an enum's button
  stepping its members, a color field, float fields for floats and their vectors, and a field per component for ints,
  bytes, longs and doubles (a double edited as a float); a change sends, writes the file and keeps its hash, so the
  poll doesn't take it as news. The web builds it; fopen finds no file there, so nothing is read or written.
- **CLI**: a dev build's file changes no longer rebuild (`assets_affect_match` only without dev); the watch makes the
  pack again, as for an image.
- Tests: `tide_tests tweaks_*` (reading over the code's, a wrong shape, broken text, `{}`, writing what differs, a
  round trip, cutting short); `tide_platform_dev_menu` (label `gpu`) now builds a copy of its game in the build tree
  and checks the Green tweak: listed in the menu, clicked, the match painting green after the server applied it,
  tweaks.json written as `{ "Green": true }`, then `{ }` saved from outside and the match back to blue within 40 frames.
  The rest of the menu test as before. Native ASan; web builds the host and runs the e2e tweaks tests.
- Gaps: no scrolling in the menu for many tweaks; a web dev build can't read or write the file.

## Tweaks, step 1: declarations, tweaks.json, dev builds' reads (2026-11-16)

docs/spec.md, Dev tools, Tweaks. Steps 2 (live changes, the dev menu's panel, writing the file), 3 (tweak fields) and
4 (editor hints) follow.

- **Parser**: `tweak` before a type and a name (not before `=`, `;` or `(`) reads a constant (`parse_const`) with
  `decl.is_tweak`.
- **tweaks.json** (`tweaks.c`, `tweaks_read`, from `compile_inputs_impl` after `leave_out_dev`): a small reader of an
  object; each value becomes Tide text by its JSON kind (number, `true`/`false`, `[...]` as `Type(...)`, a string as
  `Type.Member`, the type qualified with the tweak's namespace) read by `parse_expression_text`, every node placed at
  the value in the file. It replaces the constant's `value`; `code_value` keeps the code's, which `check_tweak` also
  checks. An unknown name warns. `prog->tweaks_file` goes into the depfile (`build_pack`'s `note_watched`).
- **Checker** (`use_tweak`, from `use_constant`): in a constant context (`constants_only` without `assets_constant`)
  it's an error in every build; field defaults read the value (BIND_CONST); code that runs gets BIND_TWEAK, except
  GPU and audio code (BIND_CONST, the build's value), and in a dev build marks `reads_tweaks`, which
  `mark_roll_callers` carries to callers as `reads_seed` is. `check_tweak` refuses types tweaks.json can't give.
- **Dev builds** (`tweaks_prelude`, parsed as `<tide>/tweaks.tide`): `struct TideTweakValues` (a field per tweak,
  named by its qualified name with `_`, defaulting to the tweak, which the prelude's own unit reads as a constant),
  `singleton TideTweaks`, `local singleton TideTweaksHere`, `command TideSetTweaks` and its handler, which sets the
  match's. Sets `prog->tweaks_live`. Being a singleton, the match's tweaks are snapshotted, hashed and sent with
  everything else.
- **Codegen**: BIND_TWEAK without dev is `tide_tweak_<Name>()`, one inline function each returning the value
  (`gen_tweaks_built`): an inlined value compared with an enum's member was C's self-comparison warning. With dev it's
  `tweaks_of(g)->Name`: the world's `TideTweaks.values`, local state's `TideTweaksHere.values`, Sample's local state's
  or `tide_tweaks_built()`, or a routine's `tide_tw` (`const TideTweakValues *`), handed through calls, operator calls,
  blocks and job captures beside the seed. `shader.c` emits BIND_TWEAK as its constant. Purity: a dev build's read is
  impure.
- Tests: `tidec_e2e_tweaks` and `_dev` (e2e/tweaks/ with its tweaks.json: an int, a float, a Color, a bool, a
  namespaced enum, an unchanged tweak, a helper, a field default, a view; the dev build changing the match's and the
  local copy and reading the new values; the unknown-name warning pinned), errors `tweak_bound`, `tweak_type`,
  `tweak_file_type`, `tweak_file_broken`. Native ASan and web debug; all `tidec_error_` tests; grammar 424; LSP tests.
- A change of tweaks.json under `tide run` rebuilds a build without dev: it makes `game_info.assets_affect_match`
  true, so the watch builds the library rather than only making the pack again (step 2: not a dev build's).

## Scenarios: `--scene` with a scene's fields (2026-11-16)

docs/spec.md, Dev tools. `check_startup`: a `--scene` text holding `{` is lexed as a source named `--scene` and read by
the new `parse_expression_text` (parser.c), which must be one expression, a literal (`E_LITERAL`); its name is looked up
as before (`startup_named`, so a dev scene in a build without dev says it's dev and left out) and a prefab is refused.
It then makes the `tide_startup` function prefabs already had (`prog->startup_create`), whose body is
`Scene.Load(<the literal>)`, dev when the scene is. Two fixes it needed: `Scene.Load` in that function now notes its
act as any function's does (`passed` no longer leaves `startup_create` out), so it's given the world and cause it
loads with (a prefab's went through `check_prefab_spawn`, which did that itself); and `warn_unmatched` says nothing
in a build with `--scene` (the usual start's handlers never run there, by choice). `tide_add_game(... SCENE ...)`
passes `--scene`. Tests: `tidec_e2e_dev_scene` (DEV, "Battle { side = 100, alone = true }": Main's setup never ran,
Battle's once with those fields and its soldiers) and `tidec_e2e_dev_scene_named` (SCENE Battle: its defaults);
`tidec_scene_startup` adds fields of an ordinary and a dev scene, the dev one left out without dev, a prefab with
fields, an unknown field and text that isn't a literal. Native ASan and web debug.

## `dev` declarations (2026-11-16)

Agreed with the owner (docs/spec.md, Dev tools, has what's decided and what's Claude's): `dev` before a declaration
puts it in dev builds only, and code without `dev` can't use it in any build.

- **Parser**: `dev` is a contextual word in `parse_file`'s modifier loop, before an identifier, `mut`, `component`,
  `singleton` or `system`. It sets `decl.is_dev`/`dev_at`, on a type's methods and a scene's preparation too.
  Before `namespace`/`using` or `settings` it's an error. In a type's body (`parse_data_decl`), `dev` before a
  method marks it; before anything else it's an error saying fields are in every build.
- **Leaving them out** (`leave_out_dev`, compile.c): a build without `codegen_options.dev` drops dev declarations
  from `prog->decls` right after parsing, as `keep_declarations` does, and the dev methods of the types kept, and
  keeps them in `prog->left_out` (a method with its `owner`).
- **The rule** (`dev_used`, from `find_named` and the method calls, `find_method`'s two callers): a name or method
  found that's dev, used by code that isn't, is an error naming both. The code is `c->method`, else `c->system`, else the new `checker.declaring`, which the main loops set while
  they resolve and check fields (`resolve_field_types`, `check_fields`), signatures (`check_function_decl`,
  `check_method_decls`) and systems' parameters (`check_params`, which now runs with `c.system` cleared rather than
  the last system's). A generic's instance is dev as its generic is and checks with itself as `declaring`; a method
  copied for a placement keeps its source's `is_dev`; a lambda's generated function (builtin) has `written_in`,
  the code it's written in, which `dev_used` goes by and whose dev it takes. A checker made fresh with no code
  (constant folding) reports nothing: never a wrong error. A build without dev catches the rest: a name or method
  not found that's in `left_out` says it's dev and left out (`dev_left_out`), and for a method that's all it says.
  **Correction (2026-11-17)**: an empty name is never one (`dev_left_out` returns false for it), and a declaration's
  qualified name is compared only where it has one. A `query (...)` parameter has the checker look up an empty name of
  its own, and a dev declaration outside a namespace has an empty qualified name, so any game with a query and a dev
  declaration failed a build without dev with "'' is 'dev'" at 0:0 (found by a prototype's `dev command`). The
  `dev_build` fixture now has a system with a query (`Count`), which fails that way without the fix.
- **Dev views** (codegen, beside `tide_frame`): `tide_dev_view_names[]` (NULL-terminated, the views' diagnostic
  names) and `tide_show_dev_views(const uint8_t *)`, always generated and declared in the header; a dev view's call
  in `tide_frame` is inside `if (tide_dev_shown[k])`, a static array, so it's off until a host shows it. No world,
  local-state or layout change.
- **Options**: tidec `--dev`, `codegen_options.dev`; `tide_add_game(... DEV)`; the CLI's (notes/cli-and-packages.md).
- **Tests**: `tidec_e2e_dev_build` (built without dev: no dev view names, `tide_show_dev_views` changes nothing, the
  match unchanged) and `tidec_e2e_dev_build_dev` (the same game and test with `DEV`: the view listed, run only while
  shown); errors `dev_used_by_system`, `dev_field_type`, `dev_handler_trigger` (dev builds, `// build: dev`, which
  expect_error.cmake now reads), `dev_generic_body`, `dev_lambda`, `dev_method_used`, `dev_method_left_out`
  (without dev), `dev_left_out`, `dev_field` and `dev_namespace`; dev_build.tide has a dev method of a kept struct,
  a dev generic and dev code using both, built with and without dev. Native ASan and web debug pass, and all 2,770
  `tidec_error_` tests with the check's new context.
- `tide schedule`/`shaders` always see dev code.

## Methods on the elements of a read-only list in a loop (2026-11-16)

`for (...) plan.parts[F(k)].Send(E { ... })`, and any method called on an indexed element of a list a system only
reads, generated C clang refused (`tide_list_prepare` through a `const` pointer): the loop-view walk took a method's
receiver for a write of the element. Codegen only, no language change; the checker already refuses every method that
would change an indexed element, and writes through a read-only parameter, saying what to change. What was wrong, the
fix and the test: notes/ecs.md, Loop views, A method called on an element reads it.

## A local worker call's `priority:` (2026-11-15)

Built on the owner's word to go with the recommendations in the spec's Proposed worker extensions. Everything
language-visible is Provisional, Claude's picks (spec: Local workers, Priorities; docs/game/tasks.md, Which call starts
first; docs/game/endless-worlds.md).

- **Spelling.** `Faces(blocks, priority: WorkerPriority.Background)`: a named argument, last, the way `samples:` and
  `lod:` are the engine's one name on a call. `WorkerPriority { Normal, Urgent, Background }` is a built-in enum
  (`prog->worker_priority`, declared with the other built-ins in check.c, in generated C only when a game names it:
  `named_only`, `enum_generated`), Normal its zero. The runtime's `TIDE_WORKER_NORMAL/URGENT/BACKGROUND` are its
  members' numbers; any other number is normal.
- **Checker** (`take_call_priority`, `check_function_call`). The argument is taken off the call before its arguments
  are matched with parameters, when it's last, named `priority`, the name's functions have a worker among them and
  none that isn't a worker has a `priority` parameter. It's kept in `expr.mesh_lod`, the field a mesh draw's `lod:`
  has: every pass that goes through a call's parts already goes through it (lane reads and writes, purity, ordering,
  borrows, asset usage: about twenty walkers), so a priority that reads a component (`chunk.at`) is a read of the
  task's like any other. Errors: a worker's parameter named `priority`; a value that isn't a WorkerPriority; one that
  awaits; `priority:` on the function of an overloaded name that isn't a worker; not last (the usual "no parameter",
  with a note that says where it goes); a member that isn't one (the enum's note).
- **Codegen.** A directly awaited call (`gen_worker_await`) reads the priority into a frame slot
  (`tide_worker_level<k>`) before its ticket's, and reserves with `tide_worker_reserve_at`/`_can_reserve_at`; a call
  with none writes what it wrote before, the same text. A call that gives a handle (`gen_task_value`) reads it into a
  temporary before its arguments and hands it to the worker's adapter as a last parameter `tide_priority`, which the
  adapter has only when some handle call of that worker says a priority (`decl.prioritized_handles`,
  `make_worker_tasks`); the adapter's own await passes it on. Checked: `bench/voxels`' C from its sources as they
  were is the same with the old tidec and the new but for the comparisons below.
- **Runtime** (`engine/src/worker.c`, `tide/worker.h`; notes/schedule-and-threads.md, Worker priorities).
- **Editors** (`compiler/lsp/analysis.c`): `priority:` in completion where an argument starts in a worker's call
  (once, with `WorkerPriority.` after it), the members with what each says in completion and hover, the name reserved
  for rename, and the walker goes through a worker call's priority (hover, references and rename inside it). The
  TextMate grammars know `WorkerPriority`.
- **Tests.** `tidec_e2e_worker_priorities` (six cases with a host of one thread that counts starts: order by
  priority and each level's own order, a default value as normal; four urgent starts then a normal one and the
  background one seventeenth under 40 urgent calls; handles; a cancelled queued call never starts and the ones after
  it do; a priority from a function, a call with its argument named, a plain function's own `priority` parameter;
  room by priority with a host's limit of 4). Seven `tidec_error_worker_priority_*`. `tide_tests`' five
  `worker_priorities_*` (test_worker.c). `tidels_tests`' `lsp_worker_priorities`. `tools/tide-syntax`'s grammar test.
  The worker fixtures there were (`local_workers`, `worker_handles`, `worker_values`, `worker_grids`,
  `tasks_local_fields`, `task_handles`, `scene_preparation*`, `bench_workers*`, `tide_platform_jobs`) pass unchanged.
- **Gaps.** A waiting call's priority can't be changed (cancel it and call again). The value is read before the
  arguments though it's written after them. `expr.mesh_lod` holds two things under one name. Nothing measures a
  group's queues in the profiler: "Queue wait" is one row for every priority. Web and the sanitizers ran none of
  this here (CI's).

## Comparisons clang can settle (2026-11-15)

A comparison that's always true or false is valid Tide with that answer, but generated C is built with warnings as
errors, and clang's `-Wtautological-compare` family (in `-Wall`) calls it a mistake: `((h + f) & 31) == 99`
(`-Wtautological-bitwise-compare`, what voxels' check hit), `h == h` (self-comparison), and with other compilers or
flags a constant past a byte's or an enum's range. The game then didn't build. (`tide build` compiles with `-w`, so
only CMake's games and the tests saw it.)

- **How.** The way generated C already kept clang from a self-comparison (`tide_asset_equal_id`, a helper clang
  doesn't look into): clang's checks read operands through parentheses and the conversions C makes itself, and stop
  at a cast that's written. `put_whole_comparison` (codegen.c, from `gen_binary`'s two paths for whole numbers)
  writes both sides as casts to the type C compares them in, `((int32_t)(a & 31) == (int32_t)(99))`, where the text
  could be settled: the same text on both sides; a side with ` & `, ` | ` or ` ^ ` in it; a number beside a byte, bool
  or enum, or beside an int widened to a long, or beside another number. A cast to the type the operand already
  converts to changes no value. Every other comparison is the text it was (`count == 0`, `i < 10`), so a game's C
  changes only at those shapes: `bench/voxels` at one line, its `& 31` check.
- **`h = h;`** of a local was refused too (`-Wself-assign`): it's written `(void)(h);` now. A field given itself
  never warned.
- **Not folded.** tidec doesn't work the answer out; clang's optimizer does, as before. Two comparisons with constants
  that can't both hold (`h < 3 && h > 5`) were never refused: both sides are cheap, so they're written with `&` on
  unsigned values, which clang's check of `&&` doesn't read.
- **Tests.** `tidec_e2e_comparisons_settled`: 60 answers (masks, ors, shifts, a byte against 0, 255 and 256, an int
  against a long's range, remainders, the same value on both sides, constants alone, bools and enums, pairs that
  can't both hold, a local given itself, branches and loop conditions), built with the engine's flags.
- **Gaps.** Checked with this machine's clang (LLVM 23) alone; Apple's clang and the web's are CI's. A warning clang
  grows for another shape of valid Tide would need its shape added: the alternative, turning the family off in
  generated C with a pragma, would also hide it where tidec's own plumbing compares wrongly.

## Grids as async parameters; a component handed on for its local fields alone (2026-11-15)

Two limits `bench/voxels`' mesher hit (`notes/voxels.md`, section 9 and 12): an async function couldn't take a grid,
and a view that handed its chunk to a local task as `mut` was taken to change every field of it, so its loop over the
other chunks by `chunk.at` wasn't indexed. Every rule is Provisional, Claude's picks (spec: Grids, Grids an async
function takes; Indexed loops, A component handed on to change its local fields alone; Local state, Local tasks and
local fields, What the call changes).

**Grid parameters** (`check.c`). `check_signature` sets `grid_param` for an async function's parameters (still not its
return: a task returns no grid), and `settle_grid_functions` leaves async functions out of the GPU-only guess (an
async function that takes a grid and that nothing calls isn't the GPU's). `check_async_decl` refuses a `mut` grid with
a message of its own ("a task can't keep the caller's grid 'cells' while it waits, so it can't change it", a note to
drop `mut` or take the component or singleton the grid is in) and makes the parameter's type the error type, so its
uses say nothing more: a task's `mut` parameters are its components and singletons alone (spec, Tasks), so a grid
parameter is the task's copy and never the caller's variable. The note of "this can't take a grid" names who can't
now (C, an operator, `Interpolate`, an audio declaration, a function that takes an Action).

**Codegen** needed nothing new: a parameter is a frame field (`add_task`'s `frame_fields_for`), the start and an
awaited call spill each argument into it with `gen_spill`, whose grid case is `tide_grid_carry` (a world's or the
pack's grid copied whole first, a scratch grid moved into the task world's heap), the resume reads it back as the
frame's handle (`gen_reload`: no copy), parameters are never in the live set (`task_declare`), so a wait doesn't spill
them again, and `tide_release_<frame>` lets go of it with the frame. A grid parameter handed to a worker is captured
as any grid is (`tide_worker_grid_capture`). So a parameter costs one copy at the call (two for a world's grid: into
the scratch area, then the frame's heap, as `tide_grid_carry` does for any world grid), however many waits.

**A component handed on for its local fields alone** (`indexing.c`). `changes_local_fields_alone(q)`: a `mut`
parameter of a match component or singleton with a local part whose `match_write` is false (it writes none of its
match fields, itself or through what it hands it to: `spread_local_field_use`, which runs before
`plan_loop_indexes`). `walk_writes_expr` (what the loop changes) notes such an argument in `written_local`, which
`loop_changes` counts only for a place read through a local field (`through_local_field`: a loop over `chunk.faces`,
a local field's list, is changed by it), and `expr_changes_param` (the code changing the key's field of its own
entity, `key_still`) skips it. No key or bound is a local field (`row_path`, `invariant_read`), so nothing a query's
loop reads changes. The first version skipped the argument in `walk_writes_expr` too, which let an `indexed foreach`
over a local field's list be indexed while a call in it added to the list (`indexed_local_list_handed_on`, which fails
with that version). Local code can only hand its own to such a function (`check_local_field_calls`'s "a view can't
change the match, and 'F' changes its 'c''s match fields"), and a match task that writes a match field after a wait has
`match_write` set by `check_writable` as before, so a task never writes match fields from local code and a system's
loop is refused as it was (`indexed_task_changes_key`).

**Tests.** `tidec_e2e_task_grid_params` (`task_grid_params.tide`, four cases; `LAYOUT`, the platform linked where there
is one for `tide_migrate_world`): match tasks `Hold` (a singleton's grid and a local's, both changed and cleared by
the caller after the call; an awaited `Total` with the grid; a copy made of it and changed) and `Survey` (each entity's
field, set back after the call; one entity destroyed while its task waits, its frame and grid let go of with it),
whose frames' copies the world's hash takes in (two worlds differing only in the frame's copy hash apart), a snapshot
rolled back to, a packed and unpacked world and a world carried through
`tide_migrate_world` mid-wait all ticking to the same hashes and values; a local task `Show` given a local singleton's
grid and the pack's `run[1]`, the pack loaded again (`run`'s grids 5 and 6 wide) as it waits, its copy as it was, and
another task after it given the new pack's; the local state's bytes packed and unpacked with it waiting; and a view
`Chunks(mut Chunk chunk, query (Chunk other) chunks)` whose `indexed foreach` finds the neighbour at `x + 1` and starts
`Look(chunk, row.other.blocks)`, which awaits a worker over both grids after the match changed the neighbour (`Dig`):
the task read the copy it was given. With the start's spill made a plain handle copy every case fails. Errors:
`task_grid_mut`, `task_grid_return`, `task_grid_view_writes_match` (a task that writes the chunk's grid from a view),
`indexed_task_changes_key` (a match task that changes the key's field of the system's own entity: still refused),
`indexed_local_list_handed_on` (a view's loop over its component's local list, which a helper it hands the component
to adds to: still refused). `schedule/indexed_loops.tide` pins `Patches`, a view that hands its own component to a
local task and to a helper that writes its local fields alone, as indexed.

**Generated C** of every game in `build/release` (579 source lists; the prototypes aren't configured in this tree),
the base tidec against the new, `--no-line`, plain and `--layout`, the simulation identity left out: 1,146 the same;
`voxels` (its new mesher) and this fixture compile only with the new one; 8 (`tidec_e2e_build_code`,
`_scene_preparation_assets`, `_worker_values`, `_worker_values_visualizers`, which need more than their list) fail with
both. So no loop of any other game changed its plan, and nothing else's code moved. That run was of the first version
of `indexing.c`'s change (above), which plans every loop the final one does and more, and the final one every loop the
base did, so it holds for the final one.

**Gaps.** A grid parameter can't be `mut` (the spec's rule for every non-component parameter of a task). A world's
grid handed to a task is copied twice at the call (scratch, then heap), as `tide_grid_carry` copies any world grid;
a copy straight from one heap into another would save one, but `tide_grid_copy_from` refuses a copy within one heap
(adding blocks can move the source's pages). An async function awaited with a grid parameter of the awaiting task gets
a copy of its own (two frames, two copies) where a read-only parameter could be shared, which would need the child
frame's release not to free it. A grid in a list or a map still can't be an argument (grids aren't elements). A
sharded game's match task carries its grid parameters to another shard through the frame's value codec, as it carries
its grid locals; no test makes one cross. Web, sanitizers and the other platforms are CI's (this was validated in
`release` on Windows only).

**Correction (review, 2026-11-15): C.** `changes_local_fields_alone` trusted `param.match_write`, which only a Tide
body sets: an `extern` function's `mut` parameter never has it, nor a helper's that only hands the component on to C
(`void Shift(mut Patch p) { c_shift(p); }`, a pass-on, which adds nothing). So a system that handed its own component
with a local field to C was indexed by that component's own fields, which C changes: a regression, as every `mut`
argument had counted before. Now the call's function mustn't be `extern` and its parameter mustn't reach C
(`param.c_passed`). `c_passed` was settled in `assign_heaps`, after the loops are planned; its fixpoint is now
`settle_c_lends`, run once the bodies are checked and `mark_c_callers` has run (before `plan_loop_indexes`) and again in
`assign_heaps` for what was checked since (the same fixpoint, so it only adds). Tests: `tidec_error_indexed_extern_changes_key`
(the bound reads the system's own patch, handed to an `extern`) and `_wrapper_changes_key` (a helper passing it on to
C, the key the patch's own `at`): both compiled before the fix. Not changed: local code can still hand its own
component to an `extern` `mut` parameter (`check_local_field_calls` asks `match_write`, which C never sets). C is
trusted there as anywhere; what it writes to the match fields stays in the view's copy (local code keeps its read-only
snapshot of match components, `gen_entity_copies`), so the match doesn't change. Spec, Local state, What the call
changes, says so and leaves refusing it to the owner. Overrides needed nothing: `place_overrides` puts an override in
its virtual's place before any body is checked, so a call's `match_write` is the override's.

**Added after review**: `task_grid_params_of_a_local_task_whose_entity_goes` (a fifth case): the chunk at x = 0 is
destroyed (`Drop`) while its `Look` waits with its copy of the neighbour's grid; the task ends at the next frame's
task pass and the other chunk's goes on to the same result, so the sanitizers see that release in CI (the voxels
mesher's commonest end). Still not tested: a match task with grid parameters started from a per-entity system split
across threads, at several thread counts, and one crossing shards.

Found on the way: a Tide condition whose bitwise part can't equal the constant it's compared with,
`((h + f) & 31) == 99`, compiled to C that clang refuses under `-Werror` (`-Wtautological-bitwise-compare`), so a game
with it didn't build. Fixed the same day: Comparisons clang can settle, above.

## Awaited loads and listings of the server's store (2026-11-15)

`await Storage.Load(key)` (`List<byte> fails IOError`) and `await Storage.List(prefix[, after])` (`StorageKeys fails
IOError`) in match tasks. Every rule is Provisional, Claude's picks (spec: The server's store, Awaiting a load or a
listing; Tasks, the note dated 2026-11-15); what was built, its runtime side, measurements and tests are in
`notes/voxels.md`, section 3d.

- **An engine await that isn't a builtin task.** `check_storage_static` sees `c->awaiting == e` and returns the result
  type, marking `expr.storage_await` and `decl.awaits_store`; without `await` the call keeps its event form and its void
  type, so there's no `builtin_task_start` handle (a kept call is the "doesn't produce a value" error with a note).
  `check_await` takes it as it takes `Web.Fetch`. It notes the task's side as the match's (`note_task_side`), and a
  task already local is refused with a message of its own.
- **A causal site** (`causal_expr`): the operation's identity is `{tide_identity_clock, tide_causal_next(site)}`, a
  spawn's there, so it's the same on every machine, survives snapshots with the frame's counters, and is never two
  operations'. A task handle's identity wasn't used: most tasks have none, and it's the private registry's.
- **The frame** has the request (key, `after`, kind, op) and the answer as the failable result's fields, only in a frame
  of a function that awaits the store itself; frames that await one that does reach it through `tide_await_*`.
  `gen_stored_await` returns `INT32_MAX` until `tide_stored_answered`, so the task pass never wakes it by time; the
  answer sets the row's `wake` to the tick it's given to.
- **`StorageKeys`** is Tide in the storage prelude, with `Listed` (`STORAGE_PRELUDE_LISTED`), so a listing that's only
  an event's adds an unused struct to its program.
- **A key the store refuses fails at once** (2026-11-15, after review): after asking, `gen_stored_await` checks
  `tide_storage_takes(kind, key, after)` and, where the store would refuse the request (no answer will ever come), spills
  `{.error = IOError.InvalidPath}` into the frame's result and marks it answered, so the code after the await runs in the
  same tick on every machine. `tide_stored_ask_*` asks again only for the kinds its function awaits.

Tests: `tidec_e2e_storage_await`, `tidec_e2e_storage_await_shards`, `tidec_e2e_storage_await_hidden`,
`tidec_error_storage_await_*` (nine), `lsp_storage_awaited_completes_and_hovers`.

## Local tasks use local fields (2026-11-14)

The voxel world's gap (`notes/voxels.md`, section 5): a local task couldn't use a match component's local
fields ("a task can't use local fields yet"), so `bench/voxels/play.tide` had its mesher leave each chunk's
faces in a local singleton's list for the chunk's view to find. Now an async function that's local code
reads and writes the local fields of the match components and singletons it takes, through its own
parameter, as a view does, and gets them again with the component each time it goes on. Every rule is
Provisional, Claude's picks (spec: Local state, Local tasks and local fields; Tasks, the two notes dated
2026-11-14).

**Checker** (`check.c`).

- `local_fields_param` takes a task's own `task_ref` parameter: it's the entity's, got again each time,
  not a copy. That one change lets `check_local_field`, helper calls and the propagation see tasks.
- `check_local_field`: in an async function whose world is the match (`task_side == TASK_MATCH`), "'f' is a
  local field of 'C': it's this machine's, and 'F' is a match task, which can't see it", with a note at what
  made it the match's; otherwise `note_side(TASK_LOCAL)` at the use. A match async handler keeps the
  "the match can't see it" error. Local async handlers take only local state (a local handler of a match
  event can't be async), so no handler reaches a match component's local fields.
- `check_async_decl`: `mut` on a match component or singleton **with a local part** no longer makes the
  task the match's at its signature. `check_writable` notes TASK_MATCH where the task's own such parameter
  has a match field written, unless it already uses the local fields: then the both-ways error, which
  `check_local_field_calls` words for a task ("... but a task runs in one world", split it in two). `mut`
  on one without local fields is TASK_MATCH at the signature, as before.
- `spread_local_field_use` is the old first loop of `check_local_field_calls`, now with async callers
  (it skipped them). `settle_task_local_fields` runs it before `check_acts` and `resolve_tasks`, then notes
  each task's side from its parameters' `local_use`/`match_write`, so a task's world counts what helpers,
  awaited tasks and started tasks do with its parameter; `check_local_field_calls` runs it again after
  `plan_shaders` (it only sets flags). A match task that reaches local fields through a helper gets
  `note_side`'s "uses local state here, and changes the match on line N" at the argument.
- The old "uses the local fields of 'C', and a task can't yet" error is gone. A match system starting a
  local-field task gets `resolve_tasks`' "uses local state, on line N, so the match can't start it" alone.
  A view's or local handler's own parameter passed to a task that uses local fields gets `param.task_fields`.

**Codegen** (`codegen.c`).

- `gen_task_resume`: the body takes `C_local *tide_lf_<name>` (const when read-only) after each component
  that `has_fields_ptr`; a singleton's is `&tide_l-><S>_local`, as a view's. The wrapper loads every
  component first (`TIDE_TASK_GONE` without one), then finds or attaches the entity's row
  (`tide_attach_<C>_local` with `tide_entity_born` of the world views draw) and passes the cell. A local
  task's `mut` match component isn't stored back (its world is const, and it wrote local fields alone); a
  `mut` match singleton is a copy, as a view's is.
- **Shared rows.** A task's first segment runs inside the view's call, while the view holds a pointer to
  the entity's local fields. A view's `mut` parameter normally points at a copy of the defaults
  (`tide_ln<i>`) and adds a row after the row's run if the copy changed, which would duplicate the key the
  task just attached. `attaches_first` now includes `task_fields`, so such a view attaches before the run
  and both write one cell. A local handler of a match event does the same.
- **Cell stability.** Adding a row can move the first chunk's cells (`tide_table_add` doubles it). Within
  one resume only the task's own entity is touched (its wrapper, awaited children, tasks it starts, which
  all belong to it), and the row exists before the body runs, so nothing adds under the pointer. No pointer
  is kept across a wait: the wrapper finds the row again each time.
- **A match that's over** (`tide_local.tide_match_over`, a fix for every local task, not just these):
  `tide_local_disconnected` records `tide_task_order`, and the local task pass treats a task of one of the
  match's entities, or a world task whose function takes a match component or singleton, started before it
  as gone. Before, a task of the old match's entity went on for the next match's entity with the same
  handle (another match's identities start over), writing its local fields. Tasks started in the next
  frame's views have later orders and go on.

**Rules** (spec, Local tasks and local fields): what the task reads of the match is the predicted world's,
unblended; local fields aren't in the frame, so rollback and hot reload need nothing new; the task ends
when its entity leaves the world views draw (existing rule), and the fields go when it's in neither world,
so a task never outlives them and never writes for an entity this machine no longer has; hidden is gone;
losing the component ends the task (its load fails) and takes the fields; Forgotten-while-waiting can't
happen (forgetting is at frame start, the task pass after the views ends the task the same frame).

**Tests.** `e2e/tasks_local_fields` (7 cases): the view's write before the start and the task's before its
wait share the row, a worker's result through a helper and text in the fields, two entities' tasks, an edit
remeshing one; an entity destroyed while its task waits (Forgotten sees the task's first step; no row comes
back); a component lost; a match singleton's fields; a destroy predicted and undone (fields kept, task gone,
the view starts another because its `local LocalTask job` handle isn't running); the match over with the
next match's entities at the same handles (fails without `tide_match_over`: checked by zeroing it after
`tide_local_disconnected`); the local state's bytes with tasks waiting (workers drained and restarted).
Errors: `local_field_task` (now a match task, by `Wait.Ticks`), `local_field_task_helper`,
`local_field_task_both`, `local_field_task_from_system`, `local_field_task_copy`.

**Validation** (Windows, release, warning-free): all 2,546 `tidec_error_*`/diagnostics tests; the
e2e, safety, platform and package tests of every game whose C changed and of local fields and tasks
(38: `tidec_e2e_{tasks_local_fields, tasks_local, tasks, tasks_flow, task_handles, task_visibility,
function_tasks, local_workers, worker_grids, worker_handles, worker_values, local_fields,
local_fields_net, local_fields_plain, query_local_fields, fetch, io, frame_time, rolls, render_targets,
target_reads, transforms}`, `tidec_safety_{tasks, gpu_lists, query_local_fields}`,
`tide_platform_{kernels, migrate, occlusion, readback}` (GPU), `tide_lobby_{menu, own, relay}`,
`tide_steam_lobby`, `bench_workers`, `bench_voxels`, `tidels_{tests, stdio, pipe}`); under ASan
(`sanitize`) `tidec_e2e_{tasks_local_fields, tasks_local, local_workers, local_fields,
query_local_fields, function_tasks, task_handles}`. `voxels` built and ran headless (`notes/voxels.md`, section 5). Web,
other platforms and the full suites are left to CI and the coordinator.

**Generated C** of every game in `build/release` (551 source lists, prototypes included) with the old and
new tidec, the output folder and simulation identity left out: 522 the same; the 27 with local tasks
differ by the `tide_match_over` field, its line in `tide_local_disconnected`, the pass's condition (91
tables, 2 of them world tasks that take a match singleton) and so their layout hash; `voxels` and this
fixture compile only with the new one. So the checker's earlier propagation and the deferred `mut` side
change nothing else.

**After its review** (merged into t3/minecraft-scale-world-readiness, 2026-11-14): the local task pass
(`gen_task_pass`) ended a task of a match entity only when the entity was gone; a waiting task whose
entity lost a component it takes stayed in its table, and if the component came back before the wake it
went on with the new instance's local fields, after `Forgotten` had run for the old. Now the pass also
requires `tide_has_<C>(tide_w, owner)` for each match component the task takes, waiting or due, so the
spec's "ends with it" and "Forgotten while it waited can't be" hold. A task owned by a local entity that
takes the match's components or singletons now ends with its match too (`owner_local` and
`tide_match_over`), as docs/game/tasks.md said. `tasks_local_fields_end_with_their_component_while_they_wait`
(Ember: `Wait.Frames(20)`, the component removed and added back) fails without the first. The docs
example and `bench/voxels/play.tide` keep the task's handle (`local LocalTask job`) instead of a flag the
task clears, which stayed set where a task ended with its fields kept; local-state.md says a view that can
start such a task makes the entity's fields its own.

**Gaps.** A destroy this machine predicted ends the task even when the server undoes it (the fields stay):
a task could instead wait while only the confirmed world has its entity, which changes when existing
local tasks end, so it's left for the owner. A local handler of a match event that starts a local task
with its match component hands it no match world (`tide_local_start_*(NULL, ...)`), so the task ends at
once; that's older than this. A view that starts a local-field task makes every entity's row as it runs
for it, written or not. A sharded game's views of other shards' worlds start tasks whose entities the home
world hasn't got, which end at once (older too).

## Grids as bytes (2026-11-14)

`cells.ToBytes()` and `Grid3<T>.FromBytes(bytes)` (`Grid3<T> fails IOError`), for an endless voxel world's chunks in the
server's store (notes/voxels.md, section 4, with the measurements). Every rule is Provisional, Claude's picks (docs/spec.md,
Grids, Grids as bytes); the user page is docs/language/grids.md, Grids as bytes.

**Parser.** `Grid2`/`Grid3` then `<...>` then `.` (`type_then_dot`, as `Mesh<V>.Decode`) is an `E_NAME` with
`type_arg_ref`. Nothing else named a grid changes: `Grid3<A>.B` was two comparisons before, which never checked.

**Checker** (`check.c`). `check_grid_from_bytes`, from `check_method` after `check_font_decode`: the receiver as written
(`resolve_type`, PLACE_LOCAL, which checks the cell as any grid type), an alias of a grid type (`type_alias`, which
`alias_receiver` set), or a bare `Grid2`/`Grid3` (the error says to name the cell). Only `FromBytes` (another name says the
type has that one), refused in GPU code (`gpu_refuses`), one `List<byte>` (`skinned_arguments`). Sets `CALL_GRID_BYTES` (new,
appended to `builtin_call`), `type_decl` the grid, `grid_from_bytes` and `grid_from_bytes_result` on the grid decl, receiver
`BIND_TYPE`. `ToBytes` is `check_grid_method`'s, no arguments, the same refusal, `grid_to_bytes`, gives `List<byte>`;
`FromBytes` on a value says it's the type's. `fresh_grid` takes `??` (both sides) and `try` as `!` already was, so
`field = Grid3<T>.FromBytes(b) ?? Grid3(16, 16, 16)` and `var g = try Grid3<T>.FromBytes(b);` hold a grid of their own.
`CALL_GRID_BYTES` only reads: pure (`purity.c`), not a write (`writes` defaults), not an act (`call_acts` defaults), its
receiver an operand for ToBytes (`call_operands`), a statement's call (`gen_stmt`'s list).

**Codegen** (`gen_grid_bytes`, from `gen_grid_helpers` for a grid decl with either flag). `tide_grid<k>_to_bytes(tide_grid)`
and `tide_grid<k>_from_bytes(tide_list)` (the result with `IOError_InvalidData`), over the runtime's with the shape and
`tide_grid<k>_repair(uint8_t *cells, uint32_t count)`, or NULL where every byte of a cell is a value of it (`cell_repairs`:
ints, bytes, longs, entities, players, structs of those with no padding). The repair works on bytes at offsets the
compiler's layout gives (`decl_layout_padded`, which `gen_fields` writes the same), never a C bool read that could be 2:
`tide_cell_float`/`_double`/`_bool`/`_char` (inline, `tide/grid.h`) at each part, an enum's number by its sorted members
(ranges for up to four runs, a `switch` past that, nothing when every number of its storage is one, comparisons kept off
the storage's ends so clang sees no tautology), `memset` of padding and `tide_empty`, a loop for an array's elements, and
a `T?` field's `ok` made 0 or 1 first and the whole field zeros when it's 0. A game that calls neither generates the C it
did: the flags gate everything, and `bench_voxels` with the old loops gives the hash it was pinned with.

**A field given a copy** (2026-11-15, notes/voxels.md section 4): `field = x.Copy()` (an S_ASSIGN of a grid whose value
is the `Copy` method, not hoisted, to a place that isn't a task's local) is `tide_grid_set_copy(&field, x, &shape,
where)`, generated beside `tide_grid_carry`: a grid code made (the scratch area's, not the pack's) goes to
`tide_grid_set` as it is, which copies its chunks into the field's heap in its records' order and leaves it alone, as
a copy of it would have gone; a world's grid, the pack's, or any going where `where` has no heap (a local, which takes
the handle) is copied first, as before. So `if (Grid3<T>.FromBytes(b) is Grid3<T> got) field = got.Copy();` reads
once and copies once, as `field = Grid3<T>.FromBytes(b) ?? Grid3(...)` does. Nothing a game sees changes: the field's
heap comes out block for block as it did (`bench_voxels`' pin stands). `grid_bytes_measure` has both forms. Not taken,
so still a copy and then the field's (correction from review, the user docs had said "however it's written"): a
field inside a list's, a map's or an array's element (`rows[i].cells = x.Copy()`, which `gen_element_assign` writes
first), and a `Copy` hoisted for the order of evaluation; extending it to the element's path is open, unasked for.

**Runtime** (`engine/src/grid.c`, the grids maintenance exception; notes/runtime-ownership.md): `tide_grid_to_bytes`,
`tide_grid_from_bytes` and `tide_grid_from_memory` (the raw form, for C and the tests). ToBytes reads any grid (a world's
through `tide_heap_read`, the pack's and a scratch grid's through the scratch area), orders the records by a merge sort of
their indices (`order_records`: places come from bytes, and quicksort can be made quadratic), copies a chunk into a buffer
only where it repairs or the chunk passes the size, leaves out chunks of zeros, and writes tokens with room for the worst
case made once a chunk (`out_cells`); the chunk count goes before the chunks in five bytes' room, moved back once known.
FromBytes checks the header (tag, format and dims, the cell's bytes, the geometry format 1 gives that cell, which
`format_shift` works out as `grid_shape` does), sizes up to `INT32_MAX`, the count against the bytes left (a place byte an
axis, a token and a cell each), a sized grid's chunks and `TIDE_GRID_BYTES_MOST` (256 MiB, said on stderr), makes the
scratch grid with the directory's room for them all at once (`scratch_room`), and for each chunk checks its place (a sized
axis's chunks, or `INT32_MIN >> shift` to `INT32_MAX >> shift` on an open one, in 64 bits), that it's after the one before
(`compare_places`, so no place twice and no lookup), decodes the tokens into a scratch block (`in_cells`: a run past the
chunk or past the bytes fails), repairs, zeros what's outside the size and keeps it if anything's left, its record put in
the table by `insert_read`, which refuses a slot more than 256 past its hash's (places chosen to collide). Any failure drops the
grid; what was made is the scratch area's, gone at its mark.

**Tests.** `tidec_e2e_grid_bytes` (`e2e/grid_bytes.tide`, `_test.c`): 45 checks: a 16-cube of air (7 bytes, its size
back), cells set and set back, one of stone (13 bytes), sparse, dense, the dense one into a field and through `try`,
`is` and `!`, the same cells set backwards are the same bytes, the old loops' `Pack` and `Unpack` (kept as the
measurement's baseline) agree, `Block(200)` written as Air, an open `Grid2<int>` at the ints' four corners, a
`Grid3<Wide>` open sideways (an int enum with members apart) and bytes made by hand with a number that's no member, a
struct cell (float, byte enum, bool, char, `int?`) round trip and bytes made by hand with a NaN, a block of 200, a bool
of 7, padding, half a UTF-16 pair and an `ok` of 9, an asset's `Grid2<Color>` (the pack's grid) round trip, entities and
players, every cut of two encodings and a byte more refused, each byte of the dense one spoiled (3,361 of 3,480 still
read), bytes made by hand for each refusal the spec lists, a chunk of zeros and a run written as two (taken). In C: two
encodings whole, all eight by an FNV hash pinned in CMake (`GRID_BYTES_HASH`, `GRID_BYTES_SPOILED`), the fields' cells
read by a host, a copy and the world as bytes, a view's round trip and a local worker's `ToBytes` of a match grid's
snapshot (the same count as the view's), and `grid_bytes_measure`. `tidec_safety_grid_bytes`: the world's grids through
bytes and back every tick under the host's snapshots and packing (a 16-cube, an open grid at the ints' corners, a
2-billion-cell grid hashed by place, struct cells), cuts every 7 bytes, every byte spoiled (4,096 read, into the world),
65,537 chunks refused with the log's line, a NaN, a bool of 9 and a block of 7 repaired. `tests/test_grid_bytes.c` (in
`tide_tests`), every read from an allocation the bytes' own size: a round trip of 3,000 cells across sized and open
axes, every cut and three flips of every byte of 40 chunks at the ints' edges (none cut reads; what reads writes bytes
that read back as the same bytes), 6,000 random inputs of which 2,000 are made as the format has them (each reads) and
the rest spoiled or of no format, places at `INT32_MIN >> 6` and `INT32_MAX >> 6` read and one past them refused, cells
past a 20-wide side zeroed in the chunk, a 20-byte struct's repairs, the two counts past what bytes hold, and places
made by inverting the directory's hash so they share a slot (200 read, 300 refused). Errors: `grid_bytes_on_value`,
`_bare`, `_argument`, `_to_bytes_arguments`, `_static_name`, `_gpu`, `_unwrapped`.
`lsp_grid_bytes_completes_hovers_and_checks` (notes/editors.md). Release: those, `bench_voxels*`, `tidels_tests` (280),
every `tidec_error_*` and `tidec_warning_*` (2,566), every safety fixture (27), and the grid, decode, mesh decode, JSON,
worker grid, local worker, parallel, fails, optional field, pure call and storage fixtures; sanitize (Windows ASan): `tide_tests
grid`, `tidec_e2e_grid_bytes`, `tidec_safety_grid_bytes`, `tidec_safety_grid_values`, `tidec_e2e_grid_values`,
`bench_voxels`, `bench_voxels_checked`. Web and the docs site's build weren't run here: the e2e's hash is meant to be the
web's too.

**After its review** (merged into t3/minecraft-scale-world-readiness): a sized grid's chunk counts could multiply past 64
bits and wrap (notes/memory-safety.md, Chunk counts past 64 bits), now saturated; the alias form
(`using Blocks = Grid3<Block>; Blocks.FromBytes(bytes)`) has a check in `tidec_e2e_grid_bytes` (46 now); the spec names
`LocalEntity` cells beside `Entity`, and says that bytes `ToBytes` wrote of an open grid filled at places chosen to collide
can be refused when read back, as a world's own grid doesn't limit its probes.

**Correction (2026-11-15)**: `grid_bytes_in_views` crashed on macOS and Android, nowhere else: its `tide_local` was
on the stack unzeroed, and `tide_local_init` lets go of what a local world had first (`tide_entities_free` of whatever
the stack held). The test's, not the runtime's; it's `= {0}` now, as every other test's is. A `lldb` backtrace from a
scratch CI run found it: `tests/test_main.c` now flushes each test's line, so a crash's log shows the tests before it.

**Gaps.** Bytes of another chunk geometry aren't read (a future format would say so), and the bytes don't name the cell's
type, only its size. A field given what FromBytes made copies it from the scratch area (a read straight into a world's heap
would save that). An open grid's hashed directory is slow for places chosen to collide (spec, Grids, Open).

## Array and list constants written out (2026-11-14)

Owner approved the recommendation ("go with your recommendations"); the rules are picks, Provisional in spec.md
(Constants; Arrays and Lists lost their "not a constant yet"). Before, only build code made a list constant
(`const List<int> X = F()`, the pack's) and arrays were refused outright.

- **Checker.** `constant_type` no longer refuses arrays or lists; `constant_element_ok` says what a table holds:
  plain values (no `holds_heap`/`holds_grid`, resources, callables, `Mesh`, entities, ECS types or `T?`), with a
  switch-expression note for text. Maps, sets and grids keep "can't be a ... yet", now with a note naming arrays
  and lists. A list's value must be a list literal or another list constant (`settle_list_constant`, after the
  value is checked): it keeps the literal in `decl.list_literal` and `array_of(element, count)` in
  `decl.list_array` (named; TY_ERROR for `[]`), through any chain of list constants. Anything else (a `switch`
  of lists, say) is an error naming build code. Built list constants are unchanged (no literal, the pack's).
- **Constants of them:** `is_constant` takes `E_INDEX` of constant operands. `fold_int` folds an element of a
  constant table by a constant index (`constant_items` follows constants to the literal; the element type's zero
  past either end; a byte element's low bits) and `Enum.Values()[i]`, and an array's or a list constant's `.count`.
  So `const int THIRD = QUAD[2];`, `case QUAD[5]:` and `int[QUAD.count] seen;` work. `check_member` gives a list
  constant's `.count` a `c_constant`, as arrays' have, so neither C nor WGSL evaluates the list for it.
- **C.** An array constant is its value where read, as before for any constant (`gen_as` of the E_LIST:
  `((tide_arrayN){{...}})`, indexed through `tide_arrayN_get`, which takes it by value; clang's optimizer turns the
  compound literal into constant data). A list constant's `QUAD[i]` is `gen_listed_element`: the same compound
  literal of `decl.list_array`, through `tide_arrayN_get`, or `((void)(i), zero)` for an empty one; `pointerable`
  is false for it, so `MORE[i].kind` reads a value, and `open_loop_views` skips it (no `tide_list_loop` made from a
  scratch list nobody reads). A whole read is unchanged: its literal, a scratch list (`tide_list_from`), which
  `foreach`, `Contains`, arguments, `Draw.Mesh` and assignment take as any list.
- **GPU** (shader.c): `listed_constant`, `put_listed` (`array<T, N>(...)`), `ex_listed_index` (`tide_el<n>`, the
  arrays' bounds-checked reader), `.count` as an int, `foreach` through `st_foreach`'s array path; an array
  constant was already an array value there. A list constant read whole, or passed to a function taking a list
  (`refuse_whole_list`, also in the call's data argument), is an error naming `QUAD[i]`, `.count` and `foreach`;
  an empty one, or one over 4096 values (`SHADER_LISTED_MOST`), is refused where it's read (the checker refuses
  the longer ones first since the review fixes below).
- Tests: `tidec_e2e_constant_tables` (float/int2/float3/struct/enum/byte/nested arrays and lists, `Values()`, type
  aliases, by `int(kind)`, past either end, `[]`, a list constant naming another, folded elements in constants, a
  `case` and an array length, a field default, Contains/IndexOf, a function taking a `List<int>`, a world copy
  that's its own, a view, a `local worker`, `Draw.Mesh` of two list constants), `shaders/constant_tables`
  (golden, spirv-val, FXC), `platform/tests/shaders.tide` Sink checks against CPU Marks, errors
  `constant_list_of_text`, `constant_array_of_text`, `constant_list_of_lists`, `constant_list_of_entities`,
  `constant_array_count`, `constant_list_not_written_out`, `constant_list_write`, `constant_array_write`,
  `constant_map`, `constant_index_variable`, `gpu_constant_list_whole`, `gpu_constant_list_empty`. Removed, as they
  pinned the lifted refusals: `array_const`, `const_list`, `alias_const_array`, `alias_const_list` (their aliases
  are in the e2e now).
- Gaps: text in tables (arrays of strings; the note names a switch expression); `foreach` over a list constant on
  the CPU copies its literal into scratch once per loop (an array constant's doesn't); a list constant read whole
  is a scratch list made where it's read, not a shared one; on the GPU the table is written inline at each read,
  not as a module-scope `const`; no `==` between tables; a conditional of two list or array literals
  (`WIDE ? [8, 16] : [4, 8]`) has no type to give them (name two constants instead, which fold).
- **Review fixes (2026-11-15).**
  - A list constant whose hidden array would hold more than `TIDE_ARRAY_MOST` values, all of its elements' lengths
    together (`List<int[1024]>` of five), was accepted and wrote C that didn't compile: a long array has no
    by-value `tide_arrayN_get` (gen_array_helpers). Reading it out of a scratch list instead would copy the whole
    literal at every read and grow scratch on every loop pass, and a pointer to a compound literal puts it on the
    stack in an unoptimized build, so `settle_list_constant` refuses it, as the GPU did, with a note naming build
    code (whose list is the pack's, any length). The GPU's own 4096 check (`SHADER_LISTED_MOST`) is now one no
    program reaches. Fixture `constant_list_too_long`; the e2e has a list of exactly 4096 (`CUBES`, 8 x 512).
  - `constant_items` returns what a table is while compiling: the literal, a `Values()` call (so `case ALL[1]:` and
    `int[int(TREES[1])]` fold for `const T[3] ALL = T.Values();`), a `default`'s zeros, through constant
    conditionals and switches and an element of an element (`GRID[1][2]`). `constant_element` is its element by
    a constant index, which `fold_int` and now `setting_float` use (`maxRewind = REWIND;` of `REWINDS[1]`, the LOD
    multiplier too).
  - Text's character under `constants_only` (`const char FIRST = NAME[0];`, a field default) is an error in
    `check_index`, as it was before `is_constant` took `E_INDEX`; tidec doesn't fold it and the GPU has no text.
  - A constant naming one build code makes (`const List<float> SAME = CURVE;`, `CURVE[1]`) says so
    (`first_built_constant`) instead of the generic "must be a constant expression", naming code, field defaults,
    and build code making this one too (`Head(CURVE)`, which works: build code reads other built constants).
  - Notes: an enum index (`SIZES[kind]`) writes `SIZES[int(kind)]`; a struct element holding text names the field
    and the switch; a resource element names assets and local fields.
  - Built array constants (`const int[4] SQUARES = Squares();`, which `constant_type` took once arrays were
    constants) are owned: `e2e/build_code` reads one by index, count, past its end and foreach.
  - Tests: e2e `constant_tables` (`TIERS` of an enum declared after its readers, folded into an array length and two
    cases; `GRID[1][2]`; `default`'s zeros; `maxRewind` from a table; 4096 values read by index, loop and foreach),
    `build_code`, fixtures `constant_list_too_long`, `constant_text_character`, `constant_names_built_list`,
    `constant_array_enum_index`, `constant_array_of_struct_text`, `constant_list_of_textures`.

Validation of the three 2026-11-14 completions above (vector equality, enum order and `Values()`, constant tables),
Windows, Clang 23.1.2, Node 24.22.1: `sanitize` passes the three new E2Es, the related `constants`,
`constant_flow`, `build_code`, `worker_values`, `arrays`, `lists`, `lists_held`, `maps`, `nested`, `defaults`,
`default_value`, `math`, `switch_values`, `commands`, `text_arrays`, `optional_fields`, `type_aliases`,
`alias_assets` and `indexed_loops` E2Es, all 2,824 error, warning, shader golden, SPIR-V, FXC, schedule and outline
checks, the 280 LSP tests and `tide_platform_shaders` on Vulkan; `web-debug` passes the three new E2Es on WASI and
`tide_platform_shaders` on WebGPU. The new tidec compiles all 548 `.sources` lists of the sanitize build, but for
four whose build code needs `--build-cc` (built and passing through CMake). The docs production build passes.

## Enum ordering and `Enum.Values()` (2026-11-14)

Owner approved the recommendation ("go with your recommendations"); the rules are picks, Provisional in spec.md
(Enums and switch), moved out of its Open list.

- **Ordering:** `binary_result`'s `< <= > >=` take two values of one enum (`same_type`), by their numbers. C compares
  the stored values (`uint8_t`/`uint16_t` for byte/ushort enums, so `Voxel(-1)` is 255); WGSL the i32 the enum is
  there. `fold_bool` already folded enum members through `fold_int`, so constant orderings fold. Enum shorthand
  takes the other operand's enum for ordering too (`ordered` beside `compared` in E_BINARY checking). Errors:
  `note_enum_comparison` after the operator error, for two enums (`int(a) < int(b)`) and an enum beside a number (a
  member, or `int(x) < n`). Indexed loops already bound scalar keys by `<`; enum keys go through it unchanged.
- **`Values()`:** `CALL_ENUM_VALUES` (appended to `builtin_call`, so no other call's number moves), checked in
  `check_method` beside `Count()` (`named_enum`, so a member named `Values` and a value's `.Values()` keep their
  meanings). Its type is `array_of(enum, Count())`, marked named. An alias (a member with an earlier one's number) is
  at its own place, so `Values().count == Count()`. Over `TIDE_ARRAY_MOST` members is an error naming a `for` over
  `Count()`; an empty enum already fails at its declaration. `is_constant` takes it as it takes `Count()`.
  C: `((tide_arrayN){{Phase_Warmup, ...}})` (`enum_member_cname`); WGSL: `array<i32, N>(0, 5, 6)`; purity.c,
  shader_prep_codegen.inc and `own_cell_only_expr` list it (and `Count()`, which the last didn't) as a constant.
- **Editors:** completion offers `Values()` after `EnumType.` (not after `case`), hover and signature help show
  `E.Values() -> E[N]` (analysis.c, `lsp_enum_values_and_order`).
- Tests: `tidec_e2e_enums` (`enums_order_by_their_numbers`, `enum_values_are_every_member_in_order`: gaps, aliases,
  byte wrap, shorthand, a field default, passing the array to a function, constants), `shaders/enum_values`
  (golden, spirv-val, FXC), `platform/tests/shaders.tide` Sink checks against CPU Marks, errors
  `enum_order_other_enum`, `enum_order_int`, `enum_values_arguments`, `enum_values_instance`,
  `enum_values_wrong_length`; the LSP case above.
- **Numbering order (review fix, 2026-11-15).** Enums were numbered in declaration order in the "declarations"
  phase, after constants, settings and field types, so a member, an array length (`int[int(Tree.Oak)]`) or a
  setting (`tickRate = int(Rate.Fast)`) that read an enum not numbered yet folded it as 0, silently for a member
  (`A_X = 0` in game.h). `decl.numbered` (0, 1 checking, 2) and `number_named_enums` walk the checked value,
  through constants, `Values()` and table elements, and `check_enum` each unnumbered enum it reads first, in that
  enum's unit; `array_type` and `check_settings` call it with no enum. In a member's value, its own enum's member
  at or after it (`Step.Values()[2]` in member 2, `First = int(Step.Second)`) and an enum being numbered (a circle)
  are errors. `.count` of an array reads no member. `kind.Values()` / `kind.Count()` of a value get a note naming
  the enum's. Tests: e2e `enums` (`Ahead` from `Behind` declared after it, `Behind.Third` from `BEHIND[0]`, a
  singleton's two lengths), errors `enum_member_after`, `enum_member_later`, `enum_members_circle`, the two
  `_instance` fixtures' notes. A member that reads an enum still being numbered at an earlier member is refused as
  a circle, though it could be worked out.

## `==` and `!=` on vectors and colors (2026-11-14)

Owner approved the recommendation ("go with your recommendations"); every rule is a pick, Provisional in spec.md
(Vector math). Games had ~90 uses of `Same(int2, int2)`/`CellEqual` helpers and `a.x == b.x && a.y == b.y`.

- **Checker** (`binary_result`): `==`/`!=` of two numeric vectors of one size give `bool` (in the switch's T_EQ case
  for int/float, in the double branch for anything beside a double vector); two Colors in the Color branch. Same
  widening as `+`: int vector beside float is float, either beside double is double. Refused, each with a note
  (`note_vector_comparison`, after the error, also from the Color and double branches): vector beside a number (write
  `float3(...)`), two sizes, `< <= > >=` on vectors or colors (a component or `LengthSq`), matrices (columns),
  `Rect` (its `position`/`size`), quaternions (no `==`: `a.value == b.value` for the numbers, `Math.Abs(Math.Dot(a, b))`
  near 1 for the rotation, as q and -q are one). Quaternion `==` was in the first draft and taken out for that
  ambiguity (Unity's `Quaternion.==` is a dot-product test). `note_missing_operator`'s struct note now says a vector
  field compares whole. `equatable` (List Contains/IndexOf/Remove) takes vectors and colors.
- **C** (`gen_binary`, before the vector arithmetic branch): `tide_equal_<suffix>(a, b)` with both sides `gen_as` the
  widened type, `!` for `!=`; `tide_equal_color` for colors. The helpers are in `tide/math.h` (`TIDE_EQUAL` for
  f/d/i 2-4, every component's `==` joined with `&`, no branch) and `tide/color.h` (agent-maintained math/color
  runtime: runtime-ownership.md). List helpers' `index_of` uses the same call for vector/color elements (`whole`).
- **GPU** (`put_binary`): `all(a == b)` / `any(a != b)`, int vectors converted to float beside a float one. Both
  translators already had `all`/`any` (spirv.c, hlsl.c).
- **Constants and folding:** a constant or field default may compare vectors (C works the value out); `fold_bool`
  doesn't fold them (as it doesn't fold float comparisons), so they're not `case` labels or setting values.
- **Indexed loops:** indexing.c's `relation` already took `row_vector == fixed` as an equality on each component, and
  negation (`!=` under `continue`) as no bound; nothing reached it before this. `e2e/vector_equality` runs a 65-cell
  list through such a guard (planned "indexed by cell.x"; the guard still runs for each candidate).
- Tests: `tidec_e2e_vector_equality` (int/float/double 2-4, widening, -0 and NaN, colors and alpha, `default`, each
  side once in order, constants and field defaults, List<int2>/List<Color> Contains/IndexOf/Remove, the indexed guard
  and an unindexed one), `shaders/vector_equality` (golden, spirv-val, FXC), `platform/tests/shaders.tide` Sink
  checks against CPU-computed Marks (a mutation of one failed the pixel), errors `vector_compare_scalar`,
  `vector_compare_sizes`, `vector_order`, `vector_order_double`, `matrix_compare`, `quaternion_compare`,
  `rect_compare`, `color_order`, `color_compare_vector`, `list_contains_matrix`; `struct_compare` still passes.
- Generated C changes only for games that compare vectors (new calls) and for games with lists of vectors or colors,
  which now also get the three unused-unless-called `index_of`/`contains`/`remove` helpers.
- Gaps: no `==` on arrays or structs (unchanged); no folding of int vector equality for compile-time choices
  (math.md says so: a constant from one isn't a `case`, a length or a setting).
- Review fixes (2026-11-15): the e2e's evaluation-order check is `Next(c) == Next(c) - int2(1, 0)`, true only left to
  right (it compared (1, 0) with (2, 0), false either way); spec's `Math.Hash` bullet, which this entry's edit had
  cut into, is whole again; color `==` is in views.md and the spec's Views and drawing colors bullet.

## world.Edit, and `with ownership` on command handlers (2026-11-14)

The owner approved both on 2026-11-14 ("go with your recommendations"), from Mount & Rifle's campaign (79
`world.Set<` calls, 25 `mut var x = found;` re-copies, one-field wrappers like AddMoney that exist to hold a
Get/Set pair, and 35 command handlers opening with `if (sender != owner.player) return;`) and bannerlord-duel
(150 Gets, 75 Sets). Everything below the two approvals is my pick, Provisional in spec.md (The World;
Commands, Provisional).

**`world.Edit<T>(entity, name) { ... }`**

- **Syntax.** A World call that takes a block, the binding a bare name in the argument list, as
  `items.Sort(a, b) { ... }` names its elements: the one block call that already declared names. Not
  `mut var party` (the parser refuses `mut` at a call: "only 'out' is written at a call"), not `out mut var
  party` (out says the call only gives the variable a value), not a new statement keyword (the task asked for
  the block-call shape, and stacking with commas then works for free: `world.Edit<A>(a, x), world.Edit<B>(b,
  y) { }`). `<T>` is required, as for Get/Set/TryGet. No `else` form and no bool result: a block call is a
  statement, and an else would be a second block every one of the ~120 walkers of `expr.block` (check.c,
  codegen.c, purity.c, indexing.c, the lane analyses, the language server) would have to learn; `Has` before
  it says the same.
- **Checker** (`check_world_call` with `edit`, `edit_allowed`, `edit_conflict`, `check_edit_block` in
  check.c). The binding is a synthetic `param` (NEW, never in any decl's `params`) with `mode = PARAM_MUT`,
  the component's type and `param.edit` = the call; `expr.edit_binding` points at it. `find_param` looks in
  `checker.edits` (a stack of `edit_scope`: binding, call, and the `parallel`/`compare` in force as the Edit
  began) before the code's params, so the name resolves as BIND_PARAM, "already declared" covers it, and
  every rule for a `mut` component parameter applies: writes, `mut` arguments, methods with `this`
  (`component_binding` takes it as attached), heap/C lends (`world_place`). The block is checked by
  `check_edit_block`, never by check_stmt's generic call-block branch (S_EXPR skips an Edit by name and
  World object; error paths check it through `check_world_args`), with no `block_depth` (it's ordinary code
  that runs once: queries, Sorts and loops inside are fine). Effects as a Set: `world->written`,
  `note_world_use(..., true)`, `note_text_write`, `stands_alone`/`call_acts`, indexing.c's world_sets.
  Refusals: no block or not a statement; second argument not a bare name; read-only World; a view's match
  component; inside a parallel step or a comparison; `await` inside (check_await, as `edits.count`); the
  binding read from a parallel step or comparison started inside the block (check_name, by the scope's
  recorded parallel/compare; lambdas already refuse capturing a component); the binding handed to a task's
  component parameter (task_ref: "own" excludes it); `Edit<T>(this, ...)` where the code takes T as a `mut`
  parameter, or in T's own method (beside a read-only T it's allowed, and is what a Set is there: the read
  parameter's copy, lists too, is the system's `keeps_read_copy`, as `world_sets_component` is true);
  Get/TryGet/Set/Edit of T inside the block whose handle is the Edit's as written (`same_handle_written`:
  `this`, one read-only local or parameter, or the same fields of one; GetPrevious is exempt). Warnings, once
  every body is checked (`warn_unused_edits`, over `checker.edit_bindings`, as a function's `mut` parameter
  being written is known only then): a binding nothing names ("never used, so the Edit changes nothing"),
  and one only read ("never changed, so the Edit only reads it", pointing at TryGet: the Edit still counts
  as a write of every entity's T). `world->written` stays set for a read-only Edit, so the `mut World`
  warning comes after the TryGet change, not beside the Edit's.
- **Wrong calls say one thing** (`check_world_args`, `edit_shaped`): a World call that's wrong already (no
  `<T>`, an unknown or non-component type, the wrong world, a misspelled method, a refused Edit) and reads
  as an Edit (a block, a bare name second that's new) checks its block through `check_edit_block(c, e,
  NULL)` with a binding of `T_ERR`, after its own error: uses of the name resolve quietly, `check_name`'s
  parallel/comparison refusal and `edit_conflict` skip an error binding, and only the call's error is said.
  A refused `World` parameter (an async function's) makes any call on it quiet the same way.
  `tests/edit_errors_alone.cmake` pins each path's first and only error.
- **Codegen** (`gen_world_edit`; `tide_world_edit_<C>` in gen_component_access, behind
  `decl.world_edit_used`). The entity once into a temporary; `T *name = tide_world_edit_T(world,
  tide_bindings, e, &row)`: the active binding tide_bound_component finds (the code's own `mut` parameter of
  that entity, an enclosing Edit of it, through helpers), else `row` loaded from the lanes, else NULL (gone, no
  T, another shard's) and the block is skipped. Inside the `if`, a new `tide_component_binding` for it heads
  a block-local `tide_bindings` (shadowing the outer one), so a helper's Set or Edit of that entity finds and
  replaces or aliases it, exactly as for a `mut` parameter; `tide_owner_entity_/world_<name>` give methods
  their entity and world (gen_component_owner, component_owner_world). The store, `tide_store_T` (lanes that
  differ, tide_table_scatter; preparation state kept), is pushed as a `gen_open` cleanup, so `closing()`
  emits it before every `return`, `break`, `continue`, `try` and `fail` leaving the block, as a GUI container
  is closed. A task's own `return`, `fail` and `try` go through `gen_task_leave`, which closes the containers
  its code opened before `return TIDE_TASK_DONE;`, the result already spilled to the frame (before review a
  task's `return` in an Edit skipped the store: the change was lost, and as `tide_text_set`/`tide_assign`
  had released the stored row's old text and lists, the stored row kept released handles). The binding E_NAME is `(*name)`/`name->` (is_pointer_param), `place_where` gives the
  component's heap, so list/text/grid writes go to its own memory with no copy; `call_operands` skips the
  name argument. Borrowing: with lanes there's no row in memory to point at, so a copy of the lanes is
  unavoidable; everything else is borrowed (the containers, an active binding).
- **Semantics settled by that**: an Edit is a Get-change-Set that can't miss its Set, plus aliasing that
  Get/Set lacked: Pay(this) through a helper changes the system's own `mut` binding (+10, +1, +100 is 111,
  where Set would have discarded the unfinished 10); two Edits of one entity are one component. A Set of the
  edited entity inside the block (through a helper) replaces the binding whole, as for a `mut` parameter. Get
  and queries of it inside the block read what's stored.
- **A read parameter's copy behind a guard** (`gen_row_copies`, `gen_row_copies_rest`): a read parameter
  beside a World Set or Edit of its component with lists is copied (`tide_copy_T`, scratch) so the Set can't
  change it. In a guarded system that copy was made before the guard and its scratch reset only for rows the
  guard let through, so every skipped row's copy stayed in scratch past the tick (the Set path had it too;
  `e2e/world_edit`'s Settle, gated by mode, found it as `tide_scratch_mark() != 0`). The copy is now made
  after the guard, for the rows it lets through; the guard reads the gathered value, as nothing has changed
  it yet.
- **Schedule**: a World Set, whole component (`world_use.writes`), one thread for a per-entity system. Field
  granularity was weighed and not built: Edit's load and store would have to touch only lane masks the lane
  analyses compute for the binding (they're per system parameter, `code_reads(sys, i)`), and `world_use`
  would need masks; it changes no threading (a Set keeps the system in order anyway), only which other
  systems wait. Gap below.
- **Editors**: `world_calls` has Edit (hover, completion with a block snippet); completion in the block
  knows the name's type (collect_locals pushes a synthetic local for `edit_binding`).

**`with ownership` on command handlers**

- **Spelling**: the existing filter, not a new word. `ownership` already means "the player this code is
  for": a view's is this machine's; a command handler's is its sender, which the connection names and every
  machine agrees on. Match code has no machine, so there's nothing for the local meaning to be confused with
  there; systems and event handlers still refuse it. Also the owner's word ("don't rename it").
- **Checker** (`check_ownership`): `command` (a non-local handler of a command) passes both of its
  refusals; `with` adds Owner to `need_mask` as for views. The sender is optional in the parser now
  (`parse_handler`: none when `)` follows the trigger); a handler with neither a named sender nor an
  ownership filter is an error at the check of its parameters, worded as the requirement it is ("must name
  the player who sent its command"; a named sender that's never read is accepted, as before). Its note
  offers `with ownership` only to a per-entity handler (`sys->per_entity`): a global one has no entity, and
  the filter would make every global Send of it an error. Three printers that took params[1] as the
  sender (put_override_start, the language server's two headers) check its mode.
- **Codegen**: nothing new but `tide_me`. The dispatcher's per-entity case already ran `gen_chunk_columns`
  and `gen_row_filter`, which filter by `tide_owner.player == tide_me`; for a command handler `tide_me` is
  `*tide_sender` (the dispatcher's argument, `&c->sender`) instead of `tide_l->Session.player`. A dropped
  command is a skipped case: handled, sequence consumed. Command handlers can't be async, so the task-start
  path has no filter.
- **Editors**: hover on `ownership` in a command handler says it's the sender's; completion offers it after
  `with`/`without` in a command handler's parameters (`command_handler`).

Tests: `e2e/world_edit` (3,000 parties in two archetypes with a sparse filter: the ring Give, by Edit,
equals GiveTwin, the same code by Get/Set, field by field, lists and text included, every tick, in place
and beside a snapshot, replayed, packed and unpacked, and on the platform's threads; continue/break/return
out of the block and a function's `return p.gold`; a gone entity and one without Party skipped; the code's
own binding through a helper and two Edits of one entity; a Bag's list grown into chunks, text and a map,
then a Set of the same entity through a helper inside the block; a grid's cells a chunk apart; an event
handler, an async handler before and after its wait, a command handler, and a view's Edit of a local
component; `Self()` on the binding is the edited entity; a `try` passing an error on and a `fail` out of
the block, with text and a list; an async handler's `return` out of the block before its wait, with 3,000
list elements and long text, and after it, its blocks checked again a tick later; comma-listed Edits of two
entities and of one entity twice, both changes landing, and a `return` out of the shared block; `Edit(this)`
beside a read-only Party in a guarded system: the parameter, its list and text keep their values, Get reads
the stored one, scratch is back to its mark), `e2e/command_ownership` (three counters, player
0's, player 1's and nobody's; pokes and steals from both players with and without the filter and the
sender's name: run, dropped, sequence consumed, resend refused, replay equal), `schedule/world_edit` (which
says "it edits"), eighteen error fixtures (seventeen `world_edit_*`, `command_unnamed_sender` with its
note), `edit_errors_alone` (eight wrong Edits and a global command handler without its sender, each with one
error, the global one not offered `with ownership`), the warning fixture `world_edit_unused`
(never used, only read, and the six ways a binding is changed), LSP `lsp_world_edit` (with a comma-listed
Edit left as written by the formatter), `lsp_command_ownership`; `world_unknown_method` lists Edit.

Gaps: no `else`; schedule by fields for an Edit's binding (above); Edit of the code's own entity beside a
`mut` parameter of it is refused where knowable rather than aliased (aliasing does happen through helpers);
the task paths of `try` and `fail` out of an Edit can't be reached yet (an async function can't take the
World), but go through `gen_task_leave` like `return`; an Edit's binding read inside a
parallel step or comparison is refused rather than captured; Mount & Rifle and bannerlord-duel weren't
changed to use either (read-only references).

Validation: native sanitize (Windows ASan, heap checks): the two e2e targets, world/world_set_*/
world_functions/commands/ownership/ownership_events/handler_queries e2e, all 2,607 error, warning and
schedule fixtures, `tidels_tests`; web-debug: the two e2e targets. Linux/macOS/MinGW/Android are CI's.
After review (native sanitize only, at the owner's request that suites run in Actions): `e2e/world_edit`,
`command_ownership`, `world_set_read`/`_own`/`_mut`, `row_lanes`, `view_reads`, `component_loads` and their
codegen checks, `edit_errors_alone`, the 182 World/async/task/command/owner error and warning fixtures,
`schedule/world_edit`, `world`, `world_functions`, `queries`, `tidels_tests`. The docs build and web runs
are left to the Build workflow.

## Symbols read by code: defined(NAME), define(NAME, default) and --define NAME=value (2026-11-14)

The owner approved "a define with a value, readable as an expression" ("go with your recommendations"); the
spelling and every rule are my picks, Provisional in spec.md (Conditional compilation). Mount & Rifle has ~300
`#if` lines, many only to pick a constant (`#if NO_PREPASS / const bool PREPASS = false; / #else ... #endif`,
three army sizes by `#if ARMY_50 / #elif ARMY_BIG / #else`); each is now one line.

- **Lexer** (`lexer.c`, the symbols block): `build_symbols` keeps `{name, value}` (`build_symbol`; `value` NULL for
  none), `lex_define("NAME=value")` splits at the first `=` (`lex_define_name_length`) and a name defined again
  takes the later value. `lex_define_ok` is the command lines' check (the name as `lex_symbol_ok` takes it, any
  value). `lex_symbol` (what `lex_symbols_read` lists) gained `value`; `read_build_symbol` records it whenever the
  symbol has one, however it was read. A file's own `#define`/`#undef` are also kept past its lexing
  (`kept_symbols`, by `loc.file`, the last word standing; a file lexed again first forgets its own, and
  `lex_symbols_reset` clears them), so `lex_read_symbol(name, file, &value)` answers as `#if` would in that file:
  the file's own, then tide's versions, then the build's (noted). -1 for a `TIDE_` name that's no version.
  `cond_equality` refuses a number, text, `'`, `-` or `.` after `==`/`!=` with a note pointing at `define`.
- **Checker** (`check_symbol_call`, just before `check_call`, which sends `defined`/`define` there once nothing in
  scope has the name, below): the
  call becomes the literal it reads as (`check_has`'s way), so `fold_int`, `is_constant` (which also takes the
  unchecked calls), array sizes and `switch` cases see a literal. `defined` → `E_BOOL`, its args dropped.
  `define`: the default is `is_constant` (with a check that a member chain's root isn't a local, a parameter or a
  field: `army.start` reads like `Combat.MAX` until checked) and checked by `check_constant_expr`, with
  `c->define_want` (set in `check_expr_want_any` for a `define` call) when that's a define type the default
  converts to. Not defined: `*e = *default`. A value: `define_literal` makes an `E_INT` (with `is_long` for a
  long; byte through the existing "int constant fits a byte" rule), an `E_FLOAT` (text as written, `d` added for a
  double, a negative one as `E_UNARY` minus, finite by `strtof`/`strtod`), an `E_STRING` (escaped for
  `gen_text_literal`, UTF-8 checked), an `E_BOOL`, or `.Member` shorthand for an enum, then `check_expr_want`.
  `defined`/`define` are in `is_builtin_name`.
- **Identity** (`gen_header`): a symbol with a value is `NAME="value"` in the symbols comment (quotes, backslashes,
  `?` and anything outside printable ASCII escaped, so the comment's line can't end early or splice); one without
  is `NAME=0/1` as before, so a game reading no valued symbol has the header it had.
- **Command lines:** tidec's `add_define` and `tide`'s `--define` take `lex_define_ok`; `tide` keeps one entry per
  name (the later), so C's `-D` is said once (`c_defines` passes `NAME=value` as clang reads it). `tide.packages`
  conditions (`compiler/lsp/packages.c`) compare names up to `=`. CMake `DEFINES` pass `NAME=value` through to
  tidec as they are.
- **Tests:** `compiler/tests/e2e/defines` (now `DEFINES FAST WIDE SIDE=50 BIG=-9223372036854775808 SMALL=255
  SCALE=-2.5 FAR=0.1 "TITLE=..." EMPTY= SLOW=false ARMY=Huge`: every type, a value's escapes, an empty one, an int
  default read as a float, a valueless symbol as a bool, a file's own and another file's, an array field's
  default and a system's body), `tidec_lexer` (`lexer_symbols_with_values_are_read_by_file_and_noted`), error
  fixtures `define_value_int/range/float/bool/enum`, `define_no_value`, `define_arguments`, `defined_arguments`,
  `define_not_constant(_call)`, `define_type`, `defined_tide`, `define_function_name` and
  `directive_compare_value` (`expect_error.cmake` reads `// define: <S>` lines after the first as `--define`),
  `lsp_directives`, and the CLI's `tide_cli_build_report` (C gets `-D BATTLE_TEST=7`, the header says it, another
  value is another identity, the later of two wins, a bad value's error and fix, `--define =7` refused) and
  `tide_cli_packages` (`--define STEAM=480` takes the `#if STEAM` branch).
- **Review fixes (2026-11-15):**
  - *Shadowing.* `check_call` takes `c->define_want` first (so no later call sees it) and sends `defined`/`define`
    to `check_symbol_call(c, e, want)` only after callable locals, parameters and fields, an `Action` parameter,
    the type's own methods and a preparation owner's: a method `define` called with an implicit `this` was read
    as the build's symbol before. As `Spawn`. `is_builtin_name` still refuses them for types, functions and
    constants. LSP: both are in rename's `reserved[]`, offered in completion and in `call_forms` signature help
    (`DEFINED_DOC`, `DEFINE_DOC`).
  - *Type.* The value reads as `want` only when `type_assignable(want, default)` (so a long's int default reads a
    long; `type_is_numeric` has no long), otherwise as the default's own type, so where it goes takes or refuses
    the literal as it would the default, in every build. A byte `want` with an int default (one that fit no byte:
    `check_expr_want` would have made it a byte) is replaced by the default itself, as the byte rule in
    `check_expr_want_any` would otherwise take a small value and refuse the big default. `check_construct` gives
    a `define` argument of a vector (dim > 1), `Color` or `quaternion` the part's type as `want` (not `int(x)`'s
    conversions). Elsewhere (`?:`, arithmetic, `Math`) the default decides, and `define_literal`'s `by_default`
    note says to write `1.0` (a decimal value) or `5L` (a whole one past an int).
  - *Where a bare symbol came from.* `lex_read_symbol` gained `bool *own` (the file's `#define`/`#undef`
    answered); the no-value note says to take that `#define` away, or to give the build's a value or read it with
    `defined`. `define` of a `TIDE_` or `PACKAGE_` name is an error in every build (they never have a value).
  - *Floats* that round to zero in their type (`define_nonzero`) are refused: C refuses `1e-50f`.
  - *`#if` and values.* `cond_reader` keeps the valued build symbol its last operand was (`valued`, `value`;
    parentheses clear it); `cond_equality` refuses `==`/`!=` beside one, `read_condition` gives a leftover `<`,
    `>` or `=` the value note (`cond_value_note`), and `cond_primary` refuses `defined(` with a note to write the
    name alone. `packages.c`'s conditions say the same (`condition.valued`, `condition_end`).
  - *DEBUG with a value.* `main.c` adds its `DEBUG` only when the command line named none, so `--define DEBUG=3`
    keeps its value in a debug build (C got two `-D` before, and the lexer the later, valueless one); the
    reload player's build drops `DEBUG` by name, value or not; `tide_add_game` adds `--define DEBUG` only when
    `DEFINES` has no `DEBUG`, and `<target>_schedule` now passes `${defines}`.
  - *Tests:* `e2e/defines` (`MANY=5000000000` into a long, `SPOT_X=0.5`/`RED=0.25` as a `float3`'s and a
    `Color`'s parts, `#if SIDE` for a valued symbol, a struct's own `define` method), fixtures
    `define_default_fits(_plain)` (the same three errors with and without `// define:` lines),
    `define_int_default_decimal/long`, `define_value_underflow`, `define_no_value(_build)`, `define_tide_symbol`,
    `define_hidden_by_func`, `directive_compare_symbol_value`, `directive_compare_order`, `directive_defined_call`;
    `compiler/tests/shaders/defines.tide` (a frag's `define`/`defined` as WGSL literals; `expect_schedule.cmake`
    now reads `// define: <S>` lines too, so the `tidec_spirv_`/`tidec_hlsl_` runs build it with its defaults);
    `tidec_lexer` (`own`); `lsp_directives` (completion, a method `define` with no diagnostic, rename refused);
    `tide_cli_build_report` (`tide schedule --define DEBUG=3` reads 3, a plain debug schedule gives the no-value
    error); `tide_cli_packages` (`#if STEAM == 480`, `== DEMO` beside a valued STEAM, `> 400`, `defined(STEAM)`).
- **Not built / gaps:** a file's `#define NAME value` (a file's symbols stay valueless: a value there is a
  `const`); `#if` reading values; `char` and vector values; a settings or `tide.packages` place to list defines;
  whether `#if A == B` between symbols with no values should be refused too (it compares their being defined, as
  C#'s does) — all Open in spec.md. On Windows a value outside ASCII given on a command line arrives in the
  console's code page, not UTF-8, and is refused with the "has to be UTF-8" note, which says so on Windows (seen
  through CMake's command); `tide` and tidec read narrow `argv`. A text value passes to handwritten C as tokens,
  so an apostrophe warns in every C file (`docs/tools/cli.md` says so). Source float literals that overflow or
  round to zero in a float (`1e50`, `1e-50`) still reach C as `1e50f`, which clang refuses under `-Werror`: the
  parser checks only a double's overflow (a gap of literals, not of defines).

## Vectors, colors, quaternions, sets and maps by a number in JSON (2026-11-14)

The owner approved arrays for vectors, colors and quaternions ("go with your recommendations"); the rules are my
picks, Provisional in spec.md (JSON). Mount & Rifle kept float[3] fields and twin structs for its saves and gear
catalog only because JSON refused vectors. Sets as arrays and maps by a byte, an int, a long or an enum came out
of the same code for about 80 generated-C lines, so they're built too; a map by a `char` is not (Open).

- **Checker** (`check.c`, the JSON block): `json_holds` takes the eleven vector kinds, a set whose key `json_key`
  allows (string, char, byte, int, long, enum), a map whose key it allows (string, byte, int,
  long, enum), and `TY_ERROR` (said where it's declared, so no second "JSON has nothing for <error>").
  `json_takes` takes a struct, a list, a set or any map as `T`. `mark_json` gives a vector no declaration: the
  program keeps a bit per kind (`program.json_vector_reads/writes`, `1 << kind`, a `_Static_assert` that each
  kind is under 64). The notes after "JSON has nothing for" say what a map's key, a set's key and a matrix can be.
- **Codegen** (`gen_json_helpers`): `json_vector_parts` says a vector's numbers (count, C place, float/double/int),
  `gen_json_vector` writes `tide_json_get_<C type>` (`tide_json_get_tide_float3`: no game type has a `tide_`
  name) and its writer. The reader fills the place's numbers in turn through a table of pointers, refuses the
  item past the count before writing it, gives false unless the count is exact (a color's 3 or 4, alpha 1.0f for
  3), and a `null` number writes nothing. Sets are their own loop over `prog->maps` (`is_set`): an array of keys,
  each read into a local of its stored type and added with `tide_map<n>_add(..., TIDE_IN_SCRATCH)`, written over
  live entries. A map by a number reads its key's text with `tide_str_parse_long` and a range check (none for a
  long), by an enum a static table of names then `tide_str_eq`, digits that fit the storage otherwise; writing
  quotes `tide_str_add_long`'s digits or the first name a number has. No runtime function was added: everything
  is generated over `tide/json.h` and `tide/text.h` as they were.
- **A game with no vector, set or numbered map in JSON generates the C it did** (by construction, not diffed over
  every game): the new loops emit nothing without a bit or a marked set, and a map by text writes the same text.
- **Tests:** `compiler/tests/e2e/json_vectors` (46 checks: every kind, defaults and `null` numbers, NaN as `null`
  back to the default's number, wrong lengths, non-arrays, ints that aren't whole or don't fit, vectors in lists,
  maps, arrays and a `T?`, sets of int/string/enum/char/byte with repeats, maps by int/long/byte/enum and an enum
  `: byte`, keys that aren't numbers or members, roots that are a list, a set and maps; in C, the bits of 0.1,
  -0, 0.70710677 and 0.30000000000000004, the written text, and `JSON_VECTORS_HASH`, shared by native sanitize
  and web-debug). `compiler/tests/safety/json` gained `shapes` (131,073 numbers for a vector and a color, a set
  of them, 2,000 keys of 1,000 numbers, a key of 131,072 digits and one of 64 letters, and 1,320 spoiled bytes of
  a pose). Error fixtures: `json_map_key` (now `Map<char, string>`), `json_set` (now `Set<Entity>`),
  `json_field_nested` (now `float4x4`, the matrix note), `json_set_float` (one error, no follow-up),
  `json_field_entity`, `json_read_value`, `json_write_singleton` (their new wording). Hover docs for
  `Json.Read`/`Json.Write` in `compiler/lsp/analysis.c`; `tidels_tests json` passes.
- **Not built:** maps by a `char`; matrices (refused, as before); a way to say a vector's array may be short.

## Scene.Switch, scene loads in functions, local fallback offline (2026-11-14)

Owner: scenes felt awkward to switch between ("I imagine scenes almost as what I'm mainly doing ... menu is
gone sort of thing"); of three proposals he took "just allowing scenes to be more easily dealt with" and
turned down scene-scoped declarations for now ("i might change my mind"). No repository game called
Scene.Load before this: each has one `scene Main` and a page enum. Names and rules below are my picks,
Provisional in spec.md (Scenes; Functions and blocks).

- **Scene.Switch(scene, components...)** is a CALL_LOAD with `expr.switches_scene` (check_scene_call takes
  "Switch" as a load; messages name the call written). gen_load and gen_spawn's prefab branch wrap the load
  as `(tide[_local]_cmd_unload_all(w), tide_cmd_loadN(...))`. `cmd_unload_all` pushes TIDE_CMD_UNLOAD with
  id 1 and a null entity (id was always 0 before); `apply_unload` on a nonzero id walks every scene
  archetype of its side from its last row and calls `unload` on each root, the same walk `unload` does over
  a scene's rows. It's apply-time, so a scene loaded earlier in the tick is in its table by then and goes;
  the switch's own load is later in the queue and stays. Nothing new in the runtime: the command kinds are
  generated. Owned prediction, parallel.c's queued effects, purity and the GPU's refusal already key on
  CALL_LOAD.
- **Sharded matches refuse Scene.Switch** at the call (`prog->shards`): cmd_unload defers by
  `tide_shard_may(w, scene)`, and an unload of every scene has no entity to ask about. Not worked out, not
  a decision.
- **In functions and methods:** the `in_routine` refusal is now only for code that doesn't inherit (GPU
  code, operators, Interpolate; an operator's and Interpolate's own messages). `passed` (inherits, not
  `startup_create`) takes the world from the scene's side for a load and from Entity/LocalEntity for an
  unload, as async functions already did, and calls `note_act` ("loads scenes", "switches scenes",
  "unloads scenes", their local forms; spawn true for loads so the caller counts as spawning), so
  check_acts gives the cross-side errors at the call. `loads_scenes` is set on `reading_code(c)`, the
  method included, and still propagates to callers, so `prepare` reaching a load through a helper gets the
  prepare error (errors/prepare_nested_load now expects it).
- **`local Scene.Load/Switch(...)`** for prefabs, which have no side: parse_primary marks `Scene`
  (`placement_local`), and at_local_decl stops reading `local Scene.` as a declaration.
  check_prefab_spawn: a function's or a task's load is the match's unless placed; other code keeps its own
  side. Errors: before a match scene, in match code, before Scene.Unload.
- **Local startup fallback** (gen_apply's "Every scene unloaded" branch): when local, the condition also
  needs `Session.state == TIDE_SESSION_OFFLINE && tide_request.kind == TIDE_REQUEST_NONE`. The request
  check covers the frame a view calls Session.Start and unloads the menu: the host takes the request after
  the frame, and run.h/host.h report Connecting from the next one. The match's fallback is unchanged.
- Editors: `scene_calls` has Switch (completion, hover). The grammar needed nothing.
- Tests: `e2e/scenes_switch` (a function's load, switch and unload; a HUD loaded earlier in the tick going
  with the rest; an entity in no scene staying; Main not coming back across a switch and coming back after
  the last unload; the same from a snapshot), `e2e/scenes_switch_local` (a function's local switch; the
  startup not loading while Connected, Connecting, or offline with a request waiting, then loading),
  `e2e/prefabs` (a function's `local Scene.Load` of a prefab and its unload), errors
  `scene_load_function_from_view`, `scene_switch_function_from_match`, `scene_local_load_match_scene`,
  `scene_switch_in_operator`, LSP `lsp_scenes`. `errors/scene_load_in_function` is gone.
- Gaps: no test runs a real session through menu, match and back (the fallback's conditions are set by
  hand in the fixture); nothing unloads every local scene without loading one (a view that runs for no
  entity and has no HUD scene still needs the menu's handle); a scene's fields are still only read by code
  that runs for the scene's own entity; Scene.Switch in a sharded match.

## Linear sampled-image roles (2026-11-14)

[Linear] is a static source role for Texture/TextureArray/Cubemap fields and singular assets, preserved by
GPU helper source specialization. check_linear_uses rejects unannotated CPU escapes; field/default checks
consume marked sources or permit Color grids/known runtime RGBA8 images. Deferred source-format validation
follows constructor assignments, including later target changes. Typed references and their sizes are unchanged.
Header role comments and [Linear] layout field names make role changes migrate to destination defaults.
Parser diagnostics explicitly reject local/parameter attributes. The shader capture wrapper selects the
*_source_linear entry point; WGSL itself performs no manual transfer conversion for a marked read.
Contracts, Provisional picks, importer/cache/alpha details and validation: textures.md top section and spec.md.
Numeric-role integration retains Color for every Linear source. [Raw(T), Linear] is refused, numeric helper
parameters cannot borrow a Linear color source, and numeric direct-draw consumption cannot erase its mark.
All seven numeric target formats have explicit no-sRGB-counterpart diagnostics. Typed SampleLevel of the formats
every device blends reads between levels (render-targets.md, top); Linear color SampleLevel keeps the color path.

## Numeric GPU images (2026-11-14)

The approved frag output types, Format members, typed Texture/Texture3D roles, per-image clears and storage
format connection are implemented. Checker/parser/codegen contracts and exact shader/compiler tests are in
shaders.md; resource encoding, clears and reload contracts are in render-targets.md. Existing generated C,
headers and packs retain their identities apart from compiler-source simulation IDs when none of the new
features is used (the five-fixture plain/layout comparison is recorded with compiler validation).

## Reads of any target image (2026-11-14)

`await target.Read(image)`, `Read<T>(image)` and `ReadDepth()` give `Grid2<Color/float/float2/float4/int>`;
`target.colors.count` is an int. The cell type is written at the call and checked after every body against the
target's constructor formats (`check_target_read` beside the numeric output and clear checks, shader_kernel.inc):
it can't be inferred while a body is checked, as a field's assignments elsewhere aren't known yet. `<T>` on a
method named Read is decided by its receiver's type. `expr.read_kind`/`read_image` carry the request to codegen,
which calls `tide_render_target_read_begin_as`. Picks are Provisional in the spec (which image a read is of, and
as what); contracts and tests are in render-targets.md, Readback of every image.

## Awaited render-target pixels (2026-11-14)

RenderTarget.Read is local async, failable Grid2<Color>, lowered through the existing GPU ticket frame field.
Direct awaited/default-unwrapped grid results count as fresh; is Grid2<T> can unwrap a failable grid, and named
grid aliases still require Copy when stored. Read argument/unawaited/window diagnostics pin the fix. Pixel
fixtures exercise generated async C and grid ownership; contracts and backend tests are in render-targets.md.

## Texture3D and kernel image writes (2026-11-14)

`TY_TEXTURE3D` is appended after TY_GPU_LIST to preserve every existing type identity. It is a local
40-byte tide_texture3d_ref, with RenderTarget-like shared ownership: constructor Texture3D(int3[, Format]),
Resize(int3), Dispose(), size:int3 and contentRevision:long. Metadata is read-only; only local code may
construct, resize or dispose it or read its revision. GPU code samples at float3 (Point/Bilinear,
Clamp/Repeat/Mirror, no mipmaps) or reads an exact int3 cell. Grid3<Color>/Grid3<float> convert to a
volume wherever the type is wanted, using the grid's chunk-aware runtime path. Raw volume fields and
Raw Grid3 conversions preserve numeric channels. No Texture3D asset form or slice-drawing API is added.

A kernel assigns a whole image cell with =, without mut. Render target images take int2, volumes int3.
Component/compound stores are refused with second-image/read-edit-write guidance. CPU/frag/vert stores,
including through helpers, are refused. Static format provenance, read/write exclusion and four-write
limits are in shaders.md and the spec's Provisional rules.

Local serialization must capture a resized volume's current depth even through stale shared references.
Only programs naming volumes get a private raw local packer and public wrapper: it unpacks into an
independent temporary local state, resolves volume leaves in singletons, local/attached tables, task
frames, queued payloads and nested containers, and packs that copy. The const original is unchanged and
heap TLS is restored. IO/worker tickets use the existing unpack reset; resident arenas are detached from
the temporary's ownership while preserving their original serialized references. This costs a temporary
local-state serialization on reload, never a frame's or match's work. Resource adoption/recreation uses
tide_texture3d_resolve/recreate as other managed image references do.

Tests (Windows sanitize): 26 image/volume diagnostic fixtures, the images shader golden/SPIR-V/FXC,
lsp_texture3d, and tidec_e2e_texture3d: Resize 2x2x2 to 3x4x5, shared aliases, nested holder and list,
original refs unchanged by packing, current depth serialized and full recreation at that size.
Baseline tidec built inside this checkout from 091d93582 using the same toolchain/runtime: compute,
textures, texture_arrays, render_colors, render_samples and queries generate identical C/headers except
for compiler-source simulation IDs, identical game API hashes, and byte-identical packs. All 183 shader
checks pass; no existing golden changed. Remaining combined native/web runs are recorded in compute.md.

## Pure functions, merged calls and `cached` (2026-11-13)

The checker works out which functions and methods are pure (`decl.pure`, with `impure_why`/`impure_at`/
`impure_through` for the first reason one isn't), repeated calls of a pure function with the same arguments in
one body become one hidden read-only local (`tide_same<n>`, a change to the tree made at the end of `check()`),
and `cached` before a function (a contextual word, parsed where `build` is) makes it remember its results in a
table of the program's own. All of it, with its contracts, tests, measurements and gaps:
[pure-functions.md](pure-functions.md). What other compiler work has to know:

- **A new expression kind, statement kind or `builtin_call` is impure until `walk_expr`/`walk_stmt` in
  `compiler/src/purity.c` list it**, and not "stable" (never an argument of a merged call) until `stable` does.
  Both are whitelists on purpose: a missed merge is only slower, a wrong one is a wrong result.
- **The tree a pass sees after `infer_purity` in `check()` can have `S_VAR`s nobody wrote** and `E_NAME`s where
  calls were (`analyze_parallelism`, everything in codegen, `tide schedule`). The editors' tree never does
  (`asset_metadata_only`), nor one built with `tidec --no-call-merging` (`program.calls_as_written`).
- **A node the checker shares between two places must stay one node**: the merge rewrites calls in place and
  marks them `pure_seen`. A parameter's default, the same node at every call that leaves it out, is never
  rewritten (`written_arg`).
- `tidec --no-call-merging` and `--no-cached` (`NO_CALL_MERGING`, `NO_CACHED` in `tide_add_game`) are for the
  tests and benchmarks that compare a game with and without.
## `previous` on a query binding (2026-11-13)

`query (previous Trooper other) others`: the owner's word and meaning, the rest Provisional. The checker's rules
(`check_previous_binding`), what a tick keeps and how rows read it, the schedule and the index are in
schedule-and-threads.md, top section; the spec's is Read-only entity queries. `param.previous`, `decl.kept_previous`,
`decl.previous_reads` and `program.keeps_previous` are its marks in the tree. Owned prediction's selection counts a
`previous` read as a read of the component (its writers the tick before are wanted).

## Dense Owned dependency graphs compile in the embedded compiler (2026-11-07)

0.7.0-nightly.2's Owned dependency closure emitted one separate conditional per
producer edge. Mount & Rifle's FULL_WORLD/PREDICT_OWNED release generated 123
systems and 5,431 edges: the fixed-point loop alone was 717,821 C bytes. Embedded
Clang exited with 0xC0000005 and no diagnostic under the reported -O2/CodeView
flags. The copied original game_part2.c reproduces this without building or
writing the game checkout. A standalone selector containing only those branches
also reproduces it. System Clang succeeds; changing only a scratch copy of the
embedded executable's PE stack reserve from 1 MiB to 64 MiB makes the isolated
selector compile. This establishes compiler-stack sensitivity of the expanded
control flow; no debugger crash backtrace or general LLVM fix is claimed.

The generator now emits the same consumer/producer pairs, in the same order,
as constant uint32 data and iterates them with one small fixed-point loop.
Eligibility checks, roots, closure, scheduling and singleton semantics are
unchanged. Empty edge sets emit neither an array nor a loop. No runtime API,
world state, ABI, compiler flags or installed executable was changed. Replacing
only that loop in the copied failing translation unit reduces it to 98,783 C
bytes and compiles with the original embedded compiler and exact reported
flags (exit 0, nonempty object). Original copied input still exits 0xC0000005.

The generated owned_dense fixture has 80 mutually dependent global producers,
an owned reader and unrelated global work: 6,400 edges. Its generated-C guard
requires the compact table and exact edge count. Execution checks the cyclic
closure, no-owned roots, omission of unrelated work and full confirmed ticks.
All nine scoped CTests pass on Windows ASan and WASI: dense execution/codegen,
owned_dependencies and its split variant, predict_owned and its split variant,
predict_near, predict_kept and predict_range_control. The dense selector's actual
generated translation unit also compiles with embedded Clang and the reported
release flags. Scratch originals/logs/objects are in
build/owned-compile-regression (ignored); no game files were changed or game
builds/runs performed. Full battle performance and a packaged-nightly gameplay
retest remain unmeasured here. This fixes a compilation regression, not evidence
that Owned has closed its CPU gap with Delay.

## Owned singleton dependency selection (2026-11-07)

The owner changed Owned's contract: predict singleton work needed by owned
entities, leaving unrelated singleton work to confirmed ticks. This supersedes
the earlier all-singletons policy below. owned_prediction_codegen.inc derives
a conservative directed data/effect graph from component/singleton parameters,
World/query summaries, synchronous helper/accessor/operator/callable bodies and
event handlers. Mutable access also reads. Per-tick eligibility scans each
match archetype once for near/far live rows; ordinary owned entity systems seed
the set, then producer closure includes required global systems and intentional
with-Far dependencies. Ordering attributes alone never seed or add a producer.
Existing schedule/waits still order selected work; excluded runners are no-ops
with zero estimated work and no writable preparation.

Potential Owner-bearing spawners remain roots while any entity is owned.
Dynamically targeted Add/Remove/Destroy/SetParent/scene operations conservatively
write all data; lifecycle handler dependencies are retained. Shared task
continuations remain roots because Task identity/registries are not partitioned
by ownership. C's declared access stays trusted. These conservative boundaries
can retain work that more precise entity/field/effect analysis could exclude;
this is not a guarantee of a minimal controller program or a measured battle gain.

Generated worlds carry a private prediction flag and system-selection array.
They are read-only during worker dispatch, copied with prediction snapshots,
excluded from logical hashes/codecs/migration metadata and cleared in raw packed
headers and after raw loading. The flag is set by the existing predict_far
callback and reset after system execution. Owned always reports partial
prediction, even if no entity is Far, because singleton work can be excluded.
near_same compares singleton state only if selected code uses it. Heap, input,
task and structural comparisons remain conservative. Spatial range selection
and full confirmed/server execution keep their original policy.

owned_dependencies and its split-C variant check transitive singleton chains,
query reads, a helper's World.Set, helper-sent events, a future owned spawn and
its Spawned prerequisites, delayed task completion, unrelated ordered global
work, no-owned execution, snapshot copies and raw state restoration. Both have
zero repairs/resyncs through 720 fixed-seed updates. Existing predict_owned
retains its observation dependency explicitly. Nine scoped CTests pass on
Windows ASan and WASI, including existing spatial/kept/network/canonical tests.
The docs production build passes. Integer-only Owned code also exposed unused
far-blend statics; they now carry unused attributes like other optional helpers.
No new runtime function/callback or session ABI field was added.

## Excluded canonical chunks avoid writable preparation (2026-11-07)

gen_canonical_lanes previously began/copied and finalized writable lanes for
every admitted physical chunk before row-level Far filtering, even when all
rows were excluded. Canonical preparation/finalization now skip chunks whose
Far presence bytes are all nonzero when that system excludes Far. Tags are
fixed for a predicted tick; mixed chunks, holes with zero tags, ordinary sparse
filters and all confirmed/server execution retain their existing paths.
No runtime API, system ordering, query semantics or stored state changes.

The retained [Owned replay diagnosis](repro/owned-replay-20261107/README.md)
includes a 1000-row/88-lane negative control. Across 200 partial ticks the old
generated path calls writable begin 200 times; the new path zero times, with
Counter.calls zero and identical final world hash 1444539242358288980. This
counts unnecessary preparation calls, not allocation bytes or battle speedup.
Native ASan and WASI pass predict_owned, its split variant, predict_near,
predict_kept and canonical_rows (five CTests per platform), covering mixed
near/far chunks and existing canonical snapshot/COW behavior.

## Owned prediction (2026-11-07)

Release CI caught the enums fixture still expecting Prediction.Count() to be
two after Owned was added. Its expected count is now three; enum counting and
runtime behavior are unchanged. The focused enums target passes on native ASan
and WASI after correcting that stale expectation.

The built-in Prediction enum appends Owned, accepted by the prediction setting.
It creates the existing hidden sparse Far tag for all match archetypes, rather
than only positioned ones. Generated marking follows the nearest explicit
Owner on an entity/ancestor chain; unowned entities are excluded irrespective
of position. Singleton systems continue to run. Range plus Owned is diagnosed.
No new runtime callback or world field is introduced beyond the reused Far tag.
Contracts, deterministic controls, native/WASI/split validation and remaining
coverage are recorded in netcode.md, Owned prediction. Spec and user matches
page distinguish approved inclusion/singleton behavior from provisional spelling
and ancestor precedence. Existing prediction modes retain their lowering.

## Narrow transient match-query reads (2026-11-07)

Plain canonical match `foreach` lowering now finds the component bytes consumed
by its body and copies only their lanes. Ordinary stored fields and direct
vector swizzles can narrow; properties, composed swizzles and uncertain places
read their receiver conservatively. Whole rows/components, whole-value helper
arguments, extern consumers, async/task code, shards and materialized parallel
rows retain full copies. Partially gathered transient rows are zero-initialized,
including unused vector lanes that C helpers may receive by value. No partially
filled row is persisted, hashed, packed or passed to a whole-value consumer.

Within one canonical query invocation, eligible code retains read-only column
pointers for each admitted archetype's most recently visited physical chunk.
Only selected lane pointers are materialized. Entity location and live row/sparse
filters still run in canonical key order; sparse presence is read anew. A
component writable through `World.Set` is read from its current published pages
for every row. Other component columns can be reused: immediate Set replaces
component pages without moving entities; Add/Remove/Spawn/Destroy remain deferred.
Code reaching game C, async/tasks or shards keeps per-row metadata refresh.
The cache is bounded stack metadata, ends with the loop and adds no world/local
fields, runtime API, snapshot ownership or reload state. Ordinary lists and
presentation traversal do not change.

`query_narrow` covers 3,000 wide (352-byte/88-lane) rows across two archetypes and
multiple chunks: xz through a float2 helper, a zero-demand entity-only binding,
all lanes observed by trusted C, canonical later-row Set with shared snapshots,
other-component Set while entity/Marker columns are reused, raw-world resume and
unchanged snapshot hashes. Its deliberately unused binding warning is pinned.
`query_read_paths` covers a reordered vector property whose 12-byte receiver
coincides with the returned vector's size, and a composed yx.x swizzle.
Windows ASan and WASI pass both fixtures, `queries`, `world_set_read`,
`canonical_rows`, indexed/plain loops and their tick-by-tick differential (eight
CTests per platform). The complete native ASan suite passes all 3,237 CTests;
the UDP server smoke required a retry after an unrelated process released port
7777 (the exact CTest then passed). The complete WASI/web suite passes all
3,053 CTests. Both full native/web builds are warning-free with the platform
enabled.
Indexed candidate lowering is unchanged; its plain path
uses these reads and remains bit-identical. Broader validation and release CPU
measurements are recorded with delivery; generated lane counts alone do not
establish a speedup (LLVM can remove unused copies in small unsplit callers).

Release measurement isolates the production split-code/ThinLTO path using the
same frozen fixture and runtime library: eight alternating blocks, each with
20 warmup ticks and 2,000 measured ticks, hashing every measured tick. Initial,
final and folded per-tick hashes, results and work counts agree. Mean current-
thread CPU falls from 16.18359375 to 5.69921875 seconds (2.8396x, 64.78% less);
mean wall time is 16.234489175 to 5.7123322 seconds and cycles are 76,074,765,175
to 26,734,726,120. This is a split canonical-query kernel result, not a general
whole-game speedup. Post-ThinLTO machine code retains the baseline full-gather
call; the unsplit control instead lets LLVM eliminate unused copies already.
The retained [reproducer](repro/canonical-query-cpu/README.md) includes the
PowerShell driver, C host, flags and fixed-work checks. Its compact
[summary](repro/canonical-query-cpu/summary-20261107.json), per-run results and
source/binary manifest retain the evidence. The actual mount-and-rifle 349c35a candidate's
BuildKitBodies inner Trooper query also uses exactly two lane pointers/copies
(x/z offsets 0/8) in both admitted archetypes; its outer Place copies remain
whole because the body passes that value to whole-place consumers.

The matched 1,000-bot game runs use the exported **player 2** profile, confirmed
by its player/players metadata. Both run 2,100 frames and 15,977 ticks/system
calls; final t=34 counts agree (389 ours, 366 theirs, 3,024 shots). Profiled
system time per tick falls from 14.16188 to 11.99609 ms; BuildKitBodies per call
falls from 4.38333 to 1.88990 ms. Match work per frame, including reruns, is
111.88273 to 95.75445 ms. This is a scoped CPU reduction, not a reduction in
prediction work or a display-FPS claim: BotSense is 3.33345 to 3.56047 ms/call
and FallOnField is 0.31870 to 0.32635 ms/call in these runs. Inputs, prediction,
visibility and gameplay code are unchanged. Exact commands, source/compiler
identities, profile scope and all measured fields are in the compact
[game/kernel comparison](repro/canonical-query-cpu-20261107.json) and the
[reproducer README](repro/canonical-query-cpu/README.md). Raw profiles/captures
remain ignored build artifacts.

## Defined task deadline and tick boundary arithmetic (2026-11-07)

Linux UBSan found that `tide_task_after` evaluated `INT32_MAX - now` in signed
32-bit arithmetic; a negative restored/shard clock overflowed before the
saturation check. The helper now adds in int64 and clamps the result to INTMAX.
Positive waits from negative clocks keep their intended deadline; nonpositive
waits still return the current clock. The generated tick increment also uses
unsigned addition followed by the existing Tide int conversion, preserving
wrap at INTMAX without signed C overflow. Scheduling semantics do not change.

`task_clock_bounds` checks a wait from -15 to 85, saturation of a wait begun at
INTMAX-1, and tick progression through INTMAX, INTMIN and INTMIN+1. The negative
clock case also detects the old incorrect saturation without relying on UBSan.
Windows ASan and WASI `task_clock_bounds` and the shard retry fixture pass
after the fixes.

## Bounded view interpolation lookup expansion (2026-11-07)

Foldline's partial-field view query admitted 32 archetypes. Each query branch
forced its previous-world lookup inline, and that lookup contained all 32
component storage shapes and their field lanes. The resulting quadratic
expansion exceeded V8's function-local limit before the WASM module could
instantiate. Large previous-field lookups are now explicitly outlined: more
than eight storage shapes, or more than 128 shape/lane combinations across
multiple shapes. Small and single-shape lookups retain their existing forced
inline path. This changes neither view traversal order nor interpolation,
match state, generated layouts or the runtime API.

`view_lookup_size` exercises 32 shapes and 20 float lanes, reading a subset
through a blended view query. It checks halfway/latest values and unchanged
match hash. Restoring only the previous forced-inline attribute in its generated
C reproduces V8's local-count failure (`tide_query_Read_1`); the outlined module
instantiates. Windows ASan and WASI `view_lookup_size` and `view_queries` pass,
as does the
same new fixture compiled with `-O2` and the existing strict float flags.
Foldline's WASI game/test/render targets build; all four web CTests pass,
including the browser render checks, layout export and map tools. Recompiling Foldline's generated game C with `-O2`
and the same strict float flags also passes V8 compilation, exports all 14 built
maps, and passes its simulation checks. Foldline's four native CTests pass;
native replay/campaign hashes match the optimized WASI run exactly
(15199560312636401323 / 10564020633757747729). Native/WASI layout exports are
byte-identical (215,447 bytes, 14 maps).

## Event-order fixture oracles after logical identities (2026-11-07)

CI found two remaining fixtures that expected numeric initializer order after
structural Send systems correctly switched to canonical source order.
`events_batch` now derives an independent lexicographic full-key sender oracle
from the initial world. It checks each phase and sparse filter in that order,
then checks handler-generated Echo events behind the entire recorded tick in
their enqueue order. The actual trace list is never sorted. Existing C-call,
unfinished-record, snapshot, raw-world and threaded-schedule checks remain;
each target additionally must receive all seven applicable health events.

`events_runs` uses the same independent source-key oracle for its C model's
Hit, Ping, Roll and Graze phases. Handler-generated echoes and local hearing
records follow their original enqueue order. `Log.targets` remains the authored
list, with each surviving target's payload ID checked against its list index;
ordinary list semantics do not change. This corrects test expectations, with no
production event behavior or hash-pin changes.

Validation: Windows ASan and WASI each pass `events`, `events_lookup`,
`events_batch` and `events_runs` (four CTests per platform).

## Stable causal entity identities and canonical match iteration (2026-11-06)

Owner-approved implementation replaces physical slot/generation handles with an
opaque 16-byte `Entity`/`LocalEntity` (`uint64_t birth, lineage`, alignment eight).
The public simulation identity clock starts at one, survives snapshots, raw/delta
world transfer, recipient projection loading and reload, and advances once after
a completed tick. Physical dense slot indices and free lists remain private.
The Entity type has no new Tide fields or operators; C equality, hash, physics,
seeding and serialized references use the complete logical identity.

Generated code records declaration-local causal sites and allocates a bounded
counter array sized from that declaration's AST. Each site increments its own
64-bit counter, so executing a different private site cannot advance a visible
site's occurrence. Root contexts combine code identity and the source entity;
helpers fork by their written call site and occurrence, query rows by their
logical entity, prefabs by their source invocation and child ordinal, and events
by their recorded causal send identity and handler. Task frames persist the path
and counters across waits. Transient contexts keep pointers only on the C stack;
frame counters are accessed through object-byte pointers and fixed-size memcpy,
avoiding array arithmetic across individual scalar frame members. No component values or global allocation/handler turn
counts are hashed into match identity. The old value-derived presentation birth
hash is replaced by a hash of the logical identity alone.

Since 2026-11-12 a site's count is added to the hash of its cause and site rather
than mixed into it (`tide_causal_next`): the same inputs, and one site's
occurrences for one cause are consecutive lineages, in the order they're made
(ecs.md, A spawn site's entities in the order they're made).

Query iteration executed by match/simulation code is now ascending
`(birth, lineage)` across all admitted
archetypes. Structural/event and otherwise serial per-entity systems
use the same order, merging maximal physically contiguous same-archetype/chunk
runs through the existing batching/COW/extern-row bridges. Independent row
updates can retain physical parallel traversal because they expose no modelled
cross-row ordering. Ordinary extern C function calls retain their prior parallel
eligibility; determinism, external state and thread safety stay the game's
responsibility, and their independent-row calls promise no global serial order.
Presentation/view query traversal, local entity traversal and ordinary list/map
insertion order retain their existing contracts. Spatial indexed-query searches remain enabled; candidate execution is
sorted by logical identity, matching the canonical plain traversal. A public
spawn's identity is independent of hidden allocations,
but code that actually depends on absent hidden state can still need authority
corrections. Static causal sites and observable behavior are not a new secrecy
mechanism; no private payload, private allocator count or free-list metadata is
published to obtain stable IDs.

The only new generated runtime allocation calls are the agreed
`tide_new_entity_key` / `tide_entity_create_key` boundary, plus the approved
`tide_entities_ordered` / `tide_entities_ordered_archetypes` borrowed-order lookups.
Their immutable derived key arrays stay valid through structural changes until
entity settle. Plain match queries and canonical system wrappers cache only keys
in their statically admitted archetypes, so a per-row query over two fighters does not scan thousands of
unrelated entities. Empty admitted sets emit no walk. The runtime copies the
archetype set values, invalidates filtered arrays when logical membership or an
entity's archetype changes, and drops derived caches on snapshot copy. Sparse
presence filters and current component values remain live reads in the loop.
Spatial indexes sort only their candidate hits (notes/indexed-loops.md).
Canonical writable component lanes are prepared once per physical chunk before
logical-order runs and finalized once afterward. Each run reads the current
published pages, never a saved pre-system image. The prepared pages preserve all
rows and untouched bytes, and unchanged pages regain the prior shared page/hash
at finalization. Same-component World reads/writes keep their existing dynamic
in-place path; different-component World.Set does not force every logical row to
copy its whole component chunk again.

Projection load/reload stages its transactional world on the heap, frees that
shell after successful ownership adoption, and destroys/frees it on invalid data.
The 65,536-player fixture exceeds the WASI stack once public lifecycle counters
join its input arrays; staging the complete world as a C stack value is unsafe.
Envelope validation precedes allocation, and failed decoding preserves the old
world and restores heap binding. `players_ceiling`, projection truncation and
reload fixtures validate the boundary on native ASan and WASI.
Logical-key duplicates,
including a spawn destroyed earlier in the same clock, fail closed rather than
probe for another logical ID or alias existing references. Physical lookup may
probe hash buckets with exact full-key equality. Unkeyed C/local allocation stays
separate and does not promise recipient-stable match identity.

Focused compiler fixture `stable_entities` combines public spawners in different
archetypes, an omitted hidden spawner, two helper call sites, queued targeted
events, expiry/reuse and repeated projection loading. It checks permitted hashes,
canonical query order and exact public projectile identities/gameplay values.
`canonical_rows` covers 3000 rows across two archetypes, canonical C runs,
partial-chunk writes against shared snapshots and preservation of untouched
fields. Whole-chunk replacement pages are used only for a canonical run that
covers the whole physical chunk; a partial run must preserve other rows.
`stable_async` separates causal provenance from hidden Task slot allocation and
checks persisted counters through raw-world resume. Player membership is public
in authenticated frame events (before input filtering); per-player clock-local
Joined/Left counters distinguish repeated lifecycle events in one tick. The
public array costs eight bytes per configured maximum player in the world and
projection, resets after the tick, and participates in copy/hash/raw/delta/reload.
A separate public per-clock Main-root occurrence scalar permits initialization
and implicit Main recreation in the same clock without aliasing. It has the same
persistence/reset contract, covered by `stable_main`.

Task handles themselves still use the existing global task serial and physical
registry slot. Stable Entity IDs do not make a public stored Task handle
recipient-independent when an absent hidden execution starts another task first;
that separate design gap is not changed here. Waiting tasks' Entity birth
provenance never derives from that Task serial/slot.

Focused validation: Windows ASan and WASI pass `stable_entities`, `stable_main`,
`stable_async`, `canonical_rows` and the existing `destroy_rows` regression.
The latter includes a trusted C observer followed by a direct queued Destroy,
which must still traverse canonical sources. Direct system AST effects participate
in split eligibility, independently of helper capability summaries. Both targets
produce the same `queries` semantic hash (`8FA74C3B18C86E22`). Filtering the cached
order restores the 4096-row per-entity query fixture from scanning all unrelated
keys: its isolated 16-tick test drops from 11.629 seconds to 253 milliseconds on
Windows ASan; WASI takes 356 milliseconds after the fix. These correctness-test
timings are diagnostic, not release game performance measurements. The indexed,
plain and differential indexed-loop fixtures also pass on WASI.
Entity-dependent simulation/random, asset, text and raw/wire regression pins are
updated only after matching native/WASI outputs. Local-field/local-event and
plain variants agree on semantic hashes and portable delta bytes; raw save header
pins remain pointer-width specific. The ordered-schedule golden now records the
canonical source-order dependency between the two per-entity spawning systems.
The demo simulation hash changes with logical identity while its pixel assertions
remain intact.

# Language features, as tidec builds them

## Mixed position widths in prediction lookup (2026-11-06)

Mount & Rifle exposed `tide_shard_where` reading `.z` from a `[Position] float2`
when the program's first position had three axes. This shared lookup used the
program-wide shard dimension count for every field; C partitioning exposed it
in a plumbing part but was not the cause. `gen_position_where` now bounds emitted
axes by the individual field's width, as `gen_far_rows` already does. Double2
uses the same guard. Sharded games retain their checker requirement that all
positions have matching dimensions.

No axis interpretation, selection priority, layout, runtime API or language
semantics change: two-dimensional positions still use x/y with zero z. Mixing
map x/z coordinates with world x/y/z coordinates needs a separate owner decision.
The `predict_near` fixture now includes a three-axis position declared before
its two-axis bodies, and a split-C variant compiles, links and executes the
same network/prediction checks.

Validation: both ordinary and split fixtures pass on Windows ASan (`sanitize`)
and WASI (`web-debug`), four CTests total, with strict warnings. No browser/GPU
coverage is needed for this coordinate emission repair; other native OSes are CI.

## Deterministic scene preparation (2026-11-05)

Owner-approved syntax: `scene Campaign { prepare(mut Geography geography) { ... } }`, including mandatory
parentheses for no dependencies. One block per match scene; its fields/methods and root `this` are in scope.
Other access uses explicit match parameters, helpers and queries. Initial and later committed loads prepare before
Spawned; preparation's entities exist by root Spawned. Ticks/Time wait locally, networking and views continue.
Every full-state peer generates independently; the server never waits for client readiness. Slow peers catch up.
Progress uses ordinary component/singleton fields. `Scene.IsPrepared(scene)` reads local completion;
`Scene.IsPrepared(scene, player)` reads server-acknowledged readiness. Waiting/timeouts/kicks are game policy.

Parser/checker/codegen lower a scene-owned block to a private targeted match handler with an implicit mutable
scene receiver. Unqualified scene member access resolves to that receiver. User parameters cannot be filters;
required root components are checked against reachable archetypes and actual presence at execution. Helper/event
effects propagate refusal of nested scene loads and async starts. Existing match capabilities exclude local I/O.

Generated scenes carry hidden engine-owned completion/player bits and a load ordinal for blocks. An inaccessible
match singleton allocates ordinals, preserving load order across archetypes/reused entity IDs. Normal setters and
row write-back preserve metadata, even for whole scene assignments. Row write-back uses the scheduler's output
lanes: bypassing them with a world store let lane completion adopt uninitialized pages, caught by the transition
regression and fixed. Completion defaults true when migrating an already activated root; actual loads reset false.

Host callbacks defer preparation at start/tick boundaries. `tide/preparation.h` runs an independent world on the
existing background provider and adopts completion at the same tick. Direct generated C world init/tick entry
points prepare synchronously. Progress snapshots publish between complete top-level preparation statements after
mutable parameter write-back; they are observational, never simulation inputs. Long loops/helpers need not publish
intermediate progress. Generated loop/helper/handler safe points stop abandoned Tide work; trusted C must return.
Readiness reads declare global scene-component read effects, including through helpers, so they cannot race
mutable scene rows. Synchronous local handlers cannot read current match readiness; views can.

Input capture uses raw world packing/unpacking rather than cross-thread COW: page reference counts are not atomic.
Publication likewise builds an independently unpacked snapshot on the worker and transfers exclusive ownership under
a lock. The main thread acquires that endpoint without decoding it, never sharing pages with the running worker.
Completed state can use ordinary COW adoption after the provider has finished. This avoids a page-reference race
that a shared published snapshot would have had. Input capture is linear in current world size; publication is linear
in generated state size and happens on the worker. No per-loop-iteration snapshots are inferred.

Session/readiness/visibility contracts: netcode.md. Ownership: schedule-and-threads.md, memory-safety.md and
runtime-ownership.md. Reload: hot-reload.md. Provisional limits documented in spec/user docs: sharded matches
reject preparation; no background provider runs synchronously; visibility clients receive the permitted server
result because they may lack private generation inputs. No engine readiness timeout was added.

Coverage: `scene_preparation_empty` covers empty blocks, local/helper/named-argument readiness and no-heap code.
`scene_preparation` checks startup/transition ordering, fields/methods, Spawned queries, multiple loads,
player index 64, whole-value replacement, packed/hash/snapshot state, queued/running cancellation, published progress,
local/verified lifecycle and slow independent peers without resync. `scene_preparation_visibility` checks a namespaced
scene's root dependency, hidden Recipe absence, permitted results, readiness and recipient-private ordinals.
Negative fixtures cover syntax, placement, duplicates, dependencies, async/nested loads and readiness argument types.
LSP/outline/grammar expose the authored block without synthetic declarations. The schedule prints preparation
separately from event handlers; its golden pins helper-propagated readiness dependencies without a World parameter.
`scene_preparation_assets` compares serial and actual background parallel generation using packed build constants;
preparation step callbacks bind the pack on helper threads, including query steps.

Validation before dev integration: Clang 23.1.2 / Windows ASan and WASI / Node 24.22.1; all preparation fixtures,
readiness-only compilation, diagnostics, LSP, debug split-C compilation/link/run and 354 grammar checks pass. Docs
production build passes. The full native run passed 3187/3189: one new diagnostic expectation was corrected and its
focused run passes; the other failure is Render3D post's sampler expectation, already fixed in incoming origin/dev.
The full web run passed 3015/3016 with the same existing Render3D expectation as its only failure. Native engine/LSP
suites also pass after the session changes. Final merged validation is recorded below. Other OSes/Android are CI's;
no CI was dispatched and no private prototype was changed.

Merged validation (2026-11-06): kept both sides of the worker pack-binding conflict, using
`is_worker || preparation_cpu` for parallel callbacks. Full sanitize and web-debug builds are warning-free.
The affected preparation/readiness/diagnostic/schedule/worker/query/world-set/visibility/split-code/Render3D checks
pass 49/49 natively (including the complete LSP suite) and 47/47 on WASI. The incoming Render3D post fix passes on
both. Debug code/plumbing partitions and ordinary distribution partitions each compile, link and run all seven
non-platform preparation cases. The merged docs production build and all 356 grammar checks pass. No remaining
failure from either full-suite run is unresolved; the new tests and merge overlaps were validated without repeating
unrelated suites. Provisional feature limits above remain explicit in the spec and user guide.

## Build-code constants in workers (2026-11-05)

Build-code list constants are hidden packed assets even when their producer reads
no source asset. Generated local worker entry points did not call tide_pack_use,
leaving tide_pack_memory NULL on fresh pool threads. List indexing then read a
small pack offset as an address. The worker_values regression reproduces that
access violation under Windows ASan in tide_list_at via a helper reading constants.

Worker entry points and their parallel list/grid callbacks now bind the pack with
the existing tide_pack_use, as tick/frame entry points do. This supports the intended
constant value reads without changing language semantics, capture ownership,
runtime APIs, match state or pack format. Built constants affect program identity
and changes rebuild code rather than performing a live asset-only replacement.
Live asset reads in workers remain subject to their existing checker restrictions.

worker_values checks a 4 KB source decoded into integer constants, an integer list
made without an asset, and a list of structs containing float2s, a float and an int.
Reads pass through an ordinary helper, directly in a worker and inside a parallel
loop. The host loads its embedded pack and checks completion and exact results
both with synchronous execution and with the actual native pool; the visualizer
variant covers typed list wrappers too.

Validation: built the four affected Windows sanitize targets and passed
local_workers, worker_values, worker_values_visualizers and worker_grids (4 CTests).
Built the three ordinary targets in web-release and passed their WASI CTests
under Node 24.22.1 (3 CTests). No browser, other native OS, or mount-and-rifle run;
mount-and-rifle was not edited. No docs change is needed for this implementation
repair of existing constant semantics.

## Stable generated C partitions (2026-11-05)

`codegen_options.split_code` / `tidec --split-code` cut generated C into four translation units using two binary
passes of the existing plumbing splitter. `partition == -1` retains the debug code/plumbing policy; 0 and 1 choose
by bits of the symbol-name hash. Function bodies stay intact. Types/macros/prototypes are repeated; cross-part
references promote internal linkage and rename private symbols to avoid host/pack collisions. Small immutable
constants retain the existing sharing policy. Conservative dependency propagation can leave a retained copy unused,
so shared constants carry `unused` explicitly. Prototype emission ends any trailing line comment before its semicolon.

`tide_game_api` always lands in part zero: only that object's header stamp needs the changing simulation identity.
`write_code_parts` writes `<name>.c` and `<name>_part1.c` through `_part3.c`; `<name>_parts.txt` lists each generated
source as `plumbing thin filename` (two 0/1 flags and a basename). A nonpartitioned group has one record. Debug's
own game code remains whole/unoptimized; its plumbing can partition. `split_code_min_bytes` is zero for explicit
tidec use and 4 MiB in the CLI. Without `split_code`, the ordinary one-file output remains supported.

Correction (2026-11-06): a split now first moves the large constants (const variables over `SPLIT_SHARED_CONST`,
mostly shaders' code) into `<name>_data.c`, listed last, written even when it only declares (`partition ==
SPLIT_DATA`, `split_name.data`). The code is then halved by hash bits into `split_code_parts` parts (default 4, up to
16) while each keeps `split_code_part_bytes` of code: tidec keeps four, the CLI asks for up to 16 of 512 KiB.
Measurements are in cli-and-packages.md, Faster edit builds of big games.

No Tide semantics, generated runtime calls, layouts, ordering, snapshots or hashes change. ThinLTO preserves
cross-part optimization opportunities, not an identical machine-code layout. Stable-part regression changes one
function's numeric body and checks that exactly one C part changes and repeated generation is identical. Real
native/web links and execution cover pinned cross-platform math, nested container ownership, tasks, compute/shader
arrays and a debug-code/optimized-plumbing combination. CLI/cache/CMake contracts and measurements are recorded in
cli-and-packages.md and tide-programs.md.

## Tide compilation progress labels (2026-11-05)

The terminal build display now receives synchronous compiler progress through
`compile_set_progress`/`compile_progress` in common.h. The CLI installs the receiver
only around source generation and copies labels under its existing feedback lock.
Parsing and method checking name the Tide source; imports name each resolved file
(including individual glob matches); packing names the qualified asset declaration.
Generating C has its own label. The terminal uses basenames so absolute directory
prefixes cannot hide the filename. Redirected output and build-report stages stay
unchanged. This is host-tool feedback only; no generated code/runtime contract changes.

Validation: Windows Clang 23.1.2 ASan builds of tide, tidec and CLI tests;
CLI unit/help and recompile CTests pass. The recompile regression checks actual
parsing, checking, file import, asset packing and C-generation notifications.
Docs production build passes with the usual unstaged example-page 404s.
Other OS terminals remain CI/manual coverage; no web runtime code changed.

Progress counts follow-up (2026-11-05): the compiler callback now includes
completed/total item counts (zero total means indeterminate). Parsing counts input
files, importing counts each resolved set of files (glob matches included), and
packing counts asset declarations. The existing terminal bar shows those stage
counts and percentages; checking and C generation retain activity animation.
Counts describe work items, not time estimates or whole-build completion.
Redirected output is unchanged. ASan CLI unit/help and compiler recompile checks
pass, including notification count bounds and parsing/import completion. Docs
production build passes; other host terminals remain CI/manual coverage.


## GPU lists written through functions (2026-11-05)

A function the GPU runs takes a `GPUList<T>` and writes, adds to or uses atomics on it (or on a field of a struct
it's given): the checker notes it on the parameter (`param.gpu_written`, `gpu_adds`, `gpu_atomic`) or the function's
field lists (`decl.adds`, `atomics`, `gpu_writes`, now any GPU code's), and `settle_gpu_list_writes`
(compute_check.inc, after `settle_grid_functions`) hands them to callers over `c->calls` to a fixed point, then
checks Add's rules through calls. `call_site` gained `statement` (the call is a statement of its own) and `looped`
(in a loop's body, condition or step), set where calls are noted (`check_method_args`, overloads, property sets).
Add's once-a-path check and a kernel's one-axis group moved there from `check_kernel_flow`. The shared-race warning
(`shared_races`, `group_uniform`) is gone: the writes are guarded instead. Details: notes/compute.md, Closing the
gaps.

## Unread results of calls that keep their order (2026-11-04)

Fix, found building Mount & Rifle with dev: a statement that is a call with a result, whose arguments
make it keep its order (an `out` argument, a call before it), ran into a temporary and then left the
temporary's name as the statement, `tide_called1;`, which clang refuses (`-Wunused-value`). The
`S_EXPR` case for calls now writes `(void)` before a hoisted result that isn't void. The `Tally` case in
`compiler/tests/e2e/out_params.tide` (`out_declared_wherever_a_call_is`) pins it.

## Read-only list foreach borrows its elements (2026-11-04)

mount-and-rifle's DrawWays (a view, `foreach (var piece in pieces.all)` over ~500 structs of two lists, ~2,000
corners each) spent 41 ms a frame copying each element, its lists included, into scratch
(`tide_copy_<Piece>(tide_list<n>_get(...))`), against nothing for `pieces.all[k].surface`. Codegen-only, no language,
runtime-interface or layout change: the element stays a read-only value, and anything taking it elsewhere still copies
it (`gen_value_of` on a local isn't fresh: `kept = piece`, `Add(piece)`, `return piece`).

- **When it borrows** (`foreach_borrows` in codegen.c, used by `gen_stmt`'s list `S_FOREACH`): the element type holds a
  list (`type_has_list`; plain elements generate what they did), the code isn't a task (`g->task`: a wait lets
  anything run), and nothing in the body can disturb the source (`borrow_disturbed_stmt`/`_expr`, over statements,
  switch cases, call blocks, lambda bodies and draw operands). Disturbing: an assignment, `++`/`--`, or any writing
  call (`writes()`: its receiver and every argument, conservatively) whose place overlaps the source's
  (`borrow_overlaps`: same root, the local, parameter or `this`, and the paths agree up to the shorter, fields that
  differ being apart and any index matching any index); a mut method of `this` called bare when the source is in
  `this`; a call to an extern, a routine reaching the game's own C (`reaches_extern`; the engine's order-keeping builtins don't count) or a task-starting one, or one that changes the world
  (`changes_world`, `takes_world_bindings`); a non-reading `CALL_WORLD`; an await or a task start; a query foreach
  inside. The code itself setting the world (`world_sets`, `takes_world_bindings` of `g->code`) keeps the copy unless
  the source is in a local. A computed source is the loop's own copy (`foreach_value`), which nothing else names; a
  source through a property is never borrowed.
- **Why it's safe.** The checker refuses every write through the foreach variable (`check_writable`, "read-only copy
  of a foreach element"). With nothing in the body able to change the list or its elements' lists, the handles the
  element holds point at what it had for the whole body; readonly parameters are already copied at a call where a
  `mut` argument could alias them. Outer and inner loops are decided apart: an outer loop whose body (the inner loop
  included) writes the source copies, so an inner loop borrowing from that copy is safe.
- **Maps, sets and arrays (2026-11-05).** These took entries and elements shallow whatever the body did: an array
  foreach whose body replaced `pair[0]` read the replacement's list through its variable (0, then 1,000 parts where
  it had 4: a freed block read through a stale handle), and a map entry's value was the same kind of handle, kept
  across waits in a task. Now `foreach_borrows(g, s, held)` decides them too, `held` being what a round holds: a
  map's value type (`gen_map_foreach`: `.value = tide_copy_<T>(entry->value)` when it copies; a set's keys hold no
  list), and an array's element type, where a copy is the whole array as the loop found it
  (`tide_array<n>_copy(...)` into `tide_all<n>`; an array nothing writes, `array_unwritten`, has no copy helper and
  needs none, and a fresh array is the loop's own). Read-only loops generate what they did. Generated C over every
  source list: only the Box2D package's two map loops in its topology pass (which remove and replace entries of the
  map they walk) now copy, in every game that uses it (towers and the box2d tests).
- **Generated C.** Old and new tidec over every `.sources` list in build/sanitize (476, prototypes included),
  `--no-line`: all differ only in the simulation identity (the compiler's sources are in it) but 18, whose only change
  is such loops borrowing: banked, foldline, sidekick, the lobby/steam-lobby packages, asset_borrows, asset_meshes,
  mesh_decode, mesh_runtime, nested, skinned_defaults, safety optional_fields and the new fixture.
- **Measured** (release, Windows, Ryzen 9 7900X shared with other sessions; a scratch view over a local singleton of
  500 pieces, 2,000 `{float3, float3}` corners and 2,000 ints each, summing three reads a piece; median of 200
  frames, three runs): 6.0 to 7.4 ms a frame before (minimum 4.7), 0.009 to 0.016 ms after, the same sum.
- **Tests:** `tidec_e2e_foreach_borrow` (maps and arrays read only taking no scratch, and with the body removing
  and replacing the entry or both elements seeing them as the loop found them and taking scratch; a set's plain keys;
  a read-only loop beside writes to a disjoint field and locals taking no
  scratch, nested loops, an element kept past the loop staying its own copy, and loops whose body empties an
  element's list, empties the list, calls a `mut` helper given the singleton, or replaces the element, each seeing the
  element as it was and taking scratch; a view's loop over the match taking none; snapshots unchanged), plus the
  changed targets' own tests on native and web.

## Generated C in two files (2026-11-04)

`codegen_options.split_plumbing` (`tidec --split-plumbing`) cuts the finished generated C into `<name>.c`, the
game's code, and `<name>_plumbing.c`, for debug builds to optimize the plumbing alone
(`compiler/src/plumbing_split.inc`). Codegen's part: `gen.code_at`, the definitions an edit of the code changes,
which stay in the code's file, and `write_pinned`, `#line` pinning streamed to the file. Nothing a Tide programmer
sees changes, and without the option the output is as before. Details, tests and measurements:
notes/cli-and-packages.md, Optimized plumbing in debug builds.

## Grids as values (2026-11-03)

The owner, reworking build code: grids work as values in all code, not only in build code ("`build` making code
behave in a different way, that is a nono"). docs/spec.md, Grids, has the rules; docs/language/grids.md, Grids in
code, the user page.

**Checker** (check.c). `fresh_grid(e, returning)`: a grid of its own is `default`, a call or a method (`Grid2(...)`,
`cells.Copy()`, any function's result), a conditional of two, and when returning a local (`BIND_LOCAL`), which the
function is done with. It gates three places that took only `is_new_grid` before: an assignment to a grid
(`check_assign`), a local's value (`check_var`, after the GPU's `names_grid` case, which still names a grid in a frag,
a vert and a function only they call), and `check_return` (a build owner's return says "an asset's grid is its own").
`local_type` no longer refuses a grid type. A local grid in async code is refused (a task can't keep one). Field
defaults keep `own_grid`. `check_signature` sets `grid_param` for the return type of an ordinary function (not
extern, async, operator, interpolate, audio, worker or shader), so `method_type` takes a grid there, with a message
for the rest. Grid parameters lost the build-only case, and the mark that made a function taking a grid `gpu_only` at its
signature moved after the calls are known: any function takes one, `mut` too, but `out` (an error that says to
return it) and `mut` in a worker or a shader, and `settle_grid_functions` (before `check_gpu_only_calls`) marks a
function that takes a grid `gpu_only` when only code the GPU runs calls it, or nothing does, as every such function
was before, so generated C still leaves those out. A local naming a grid parameter (`var mine = tallies;`, which a
shader helper in platform/tests/shaders.tide does) is kept in `grid_names` and is the copy error only if its function
isn't the GPU's once that's settled.
`check_grid_method` adds `Copy` (no arguments, refused in GPU code). `thread_grid(e)`: a grid whose root is a local or
a grid parameter, which a caller can pass a local; `check_parallel` refuses those (but in a worker), and the automatic
parallel foreach in a system skips them.

**Codegen.** Little changed: a local grid is a `tide_grid` with `TIDE_IN_SCRATCH` as its `where` (`place_where`), a
`mut` grid parameter is `tide_grid *` with its caller's `where`, returns are the handle, and `cells.Copy()` is
`tide_grid_copy(g, &shape)`. Assigning a field `tide_grid_set`s it, which copies a scratch grid's cells into the
world's heap (runtime-ownership.md). Calls passing a field's grid to a non-`mut` parameter pass the handle, as build
functions did.

**A task's grids across its waits** (2026-11-14, render-targets.md top section; the `grid_async_local` error below is
gone): a task's grid local, a name `is` gives, a failable or `T?` local holding one and a statement's earlier await's
grid go into its frame as `tide_grid_carry` copies, come back as the frame's, and are copied by `tide_grid_mine`
(`place_where`) before the task writes them; match tasks keep theirs in the match heap. `tidec_e2e_task_grids`.
Corrected (review, 2026-11-15, render-targets.md top): a statement's hoisted temporaries are dead once it has read
them (`task_forget` in `gen_stmt_now`: after an S_VAR, S_EXPR or S_ASSIGN, and after an S_IF's or S_SWITCH's
condition), so `var r = await t.Read()` and an `is` name carry one copy, not the await's too; a task's `foreach` over
an asset reads the asset in place (`foreach_value`); and a list or a map of grids in a frame (a computed container,
a `switch`'s result) goes through `tide_list%d_carry`/`tide_map%d_carry` (`gen_grid_container_carries`), every grid
the frame's own copy, so no pack handle waits in a frame.

**What stays refused.** Structs with grids in locals, returns and copies; `Grid2(...)` as an argument (functions take
no new grid in `arg_fits`); lambdas capturing a grid (a stored callable captures plain values); worker code keeping a
grid local (worker_check.inc), so a worker can't call a helper that makes one; grids in lists and maps.

**Tests.** `tidec_e2e_grid_values` (e2e/grid_values.tide, _test.c): locals made by a function past one chunk, `mut`
parameters on a field's grid and a local's, reads of a passed grid, `Copy` leaving the original, a field given a
function's grid and a copy, open 3D grids, a local given a new grid and cleared, returns from both branches, a view
making grids in local code, world copy/pack/unpack with the field's cells, and the scratch mark back at 0 after the
system. `tidec_safety_grid_values`: hostile sizes and places on locals, copies of a grid too big to list its chunks,
fields taking them, foreach at the int limits, and 2000 grids made and dropped in one system, every tick. Errors:
`grid_return_param`, `grid_parallel_local`, `grid_async_local`, `grid_out_param`; `grid_copy`, `grid_local`,
`worker_grid_local`, `worker_grid_helper_local` and `worker_grid_return` say the new messages;
`grid_function_param`, `grid_function_cpu_call` and `worker_grid_cpu_caller` were removed (all three are allowed
now, and covered by grid_values and worker_grids). Codegen diff (old and new tidec, `--no-line`, plain and `--layout`, every
`.sources` list in build/sanitize, the prototypes' too: 462): every game's C is the same but for the simulation identity,
which the compiler's sources are part of; only the three fixtures written in the new form differ, as the old tidec
refuses them. Full native sanitize (3025) and web-debug (2896, without the prototypes) suites passed.

**Gaps.** A field can't be given a local (`terrain.heights = local;` is an error: `local.Copy()`, which copies twice,
once into scratch and once into the world); a move from a local's last use isn't there. A parallel loop can't go
through a local's grid. A worker can't make a grid. (GPU code can't pass a grid `mut`: what a frag reads is read-only.)

## Build code (2026-11-03)

`build` functions, assets and constants whose value is build code, built constants and their checks are in
notes/assets-and-files.md, Build code: parser.c (the `build` word; a block after an asset or a constant is an error),
build_check.inc (the made functions, `check_build_code`), and the changes to `is_constant`, `use_constant`,
`check_constant`, `constant_type`, `find_named` (ClipData and MeshLevel once named) and `check_new_mesh` (levels).

## Diagnostic mesh asset names (2026-11-03)

Generated frames scope a diagnostic mesh-name callback alongside their existing
view source. It matches current asset geometry handles without reading game
values later, and restores the caller's callback after views. Static collections
use their stable resolved geometry and glob key; skinned collections use their
asset declaration name. Shared packed aliases report the first matching name.
Strip-names uses existing opaque asset diagnostics and hides glob keys. No
language semantics or new generated runtime call; hosts/game libraries rebuild
for draw-list/mesh metadata layout. Asset-mesh and skinned-rest E2Es check names.


## Correction age between rendered frames (2026-11-03)

Generated games with corrected fields expose `tide_local_age_views(local,
seconds)` through the host's optional `age_views` callback. It performs the
existing correction decay without changing `Frame.dt` or local random state.
The host ages existing errors before each session update, including updates
while waiting for the GPU; newly received errors therefore start at that update.
`tide_local_frame_time` still sets the full rendered-frame duration and reseeds
local randomness exactly once per frame, without also aging corrections. No
Tide syntax, match state, interpolation or correction decay arithmetic changes.

Direct generated-C callers in editor previews, the demo, example/package test
hosts, compiler/safety tests and benchmarks call both phases where needed.
Their previous frame duration, RNG and correction-aging behavior is preserved.
Unity travel preview's zero-second frame-time
call needs no age call because zero aging is a no-op. The correction fixture
checks two update intervals with a fresh error between them, unchanged random
state and frame duration during aging, and one full frame duration/random seed
at the next draw. Existing half-life and Transform checks use the age function.
Native/web validation is recorded with the host's GPU-wait update changes in
`notes/standard-host.md`.

## Names `is` gives are list wrappers too (2026-11-04)

With visualizers (debug builds), `if (F() is List<T> got)` declared `got` as a
plain `tide_list` while every reference to it read `got.list`, as any list local
does (`typed_list_local`), so clang refused the foreach over it ("no member named
'list'"; mount-and-rifle's `Directory.GetDirectories(folder) is List<string>`).
`declare_bindings` now declares a list binding as its `tide_local_list<N>` and
the test's assignment writes its `.list`. Without visualizers nothing changes.
`fails.tide` reads an `is List<int>` binding with a foreach, and
`tidec_e2e_fails_visualizers` builds that fixture with wrappers on every preset.

## Worker parallel captures with debugger list wrappers (2026-11-02)

`gen_parallel_call` preserves a captured list local's `tide_local_list<N>`
wrapper when visualizers are enabled. The capture context expects that wrapper;
the snapshot and ownership walkers instead receive its `.list` storage. Without
visualizers the temporary remains a plain `tide_list`. The previous initializer
mixed those two C types and failed when a worker's parallel pass read another
local list (mount-and-rifle's terrain height/vertex passes).

This changes no Tide semantics, runtime call, ownership policy or scheduling.
Captures still fully materialize before entering the parallel pass and live in
the worker's existing private heap. Nested list snapshots use the same recursive
walkers, and only the outer debugger wrapper needs unwrapping.

`worker_values` now runs two parallel passes over 4,096 entries, reading a local
integer list and a nested integer list, checking every first-pass result and
source updates observed by the second pass. The existing host runs with no jobs
provider and with the native shared pool. A separate native
`tidec_e2e_worker_values_visualizers` target always enables wrappers, independently
of the build's visualizer setting, so the regression remains covered in CI.

Validation: Windows ASan builds and all four focused tests pass (`local_workers`,
`worker_values`, `worker_values_visualizers`, `worker_grids`), covering wrapped
and plain list locals. The three ordinary fixtures also pass on web-release
under WASI with Node 24.22.1. Browser worker scheduling and other native platforms
were not exercised in this scoped fix; existing runtime scheduling is unchanged.

## Mesh<V>.Decode (2026-11-02)

Owner-approved (assets-and-files.md, The static mesh reader in the engine):
`Mesh<V>.Decode(List<byte> bytes)` gives `Mesh<V> fails IOError`, the same
geometry value `Mesh(vertices, indices)` makes. Rules are Provisional in
docs/spec.md, Decoding a mesh.

- **Parsing.** `Mesh<...>` followed by `.` after its `>` (`type_then_dot`,
  token lookahead as `at_type_argument`) is read as `SkinnedMesh<...>` is: an
  `E_NAME` with `type_arg_ref`. Nothing else named `Mesh` changes.
- **Checking** (`check_mesh_decode`, from `check_method` after
  `check_skinned_static`): the receiver is `Mesh<V>` as written
  (`resolve_mesh`, PLACE_LOCAL) or an alias of the geometry Mesh, which
  `alias_receiver` has already replaced by the builtin type and left in
  `receiver->type_alias`. Only `Decode` (other names: "has the static method
  Decode(bytes)", with a note naming the constructor); refused in frag/vert
  (`gpu_code`, as `check_new_mesh` and skinned ops are); `mesh_vertex_ok`
  checks the vertex; `skinned_arguments` the one `List<byte>`. Sets
  `CALL_MESH_DECODE`, `type_decl` = the Mesh decl, `decl.mesh_decoded`,
  `program.mesh_decodes`, `uses_text`.
- **Codegen.** `gen_mesh_decode` (beside `tide_mesh_make_<ref>`, for each
  decoded Mesh decl) writes `tide_mesh_decode_<ref>(tide_list)`: flatten,
  `tide_mesh_data_decode(..., TIDE_MESH_ANY, &tide_mesh_decode_limits, ...)`,
  `tide_mesh_data_with_tangents` for a `float4 tangent` (as `pack_mesh`'s
  variant), or for `joints`/`weights` the skinned decoder then
  `tide_mesh_data_of_model`/`_rest`/`_finite` and `_bones` per vertex (as
  `pack_mesh` with `rest`); scratch lists filled by `mesh_fills`, defaults by
  `gen_value`; `id = tide_mesh_key(...)`. The call site is
  `tide_mesh_decode_<ref>(bytes)`. Games that decode include
  `tide/mesh_data.h` and `tide/skinned_data.h`; others generate what they did.
- **Identity.** `collect_asset_dependencies` seeds each decoded Mesh's vertex
  into the default closure, as SkinnedMesh's Decode results are.
- **Editors.** `mesh_calls` (`Decode`) is the geometry Mesh's in
  `methods_of`; completion after `Mesh<...>.`; hover and signature help
  through `CALL_MESH_DECODE` beside `CALL_SKINNED`; `format_method` names
  the Mesh type and substitutes `Mesh<V>`. As for SkinnedMesh, a value's
  completion lists `Decode` too.

Tests: `tidec_e2e_mesh_decode` (GLB, embedded glTF and an alias's decode,
OBJ into a vertex with a default and a float4 tangent, a mesh with bones,
each equal to its asset field by field; refusals of text and no bytes; `is`
unwrapping; a list of asset and decoded meshes; key equality; snapshot, hash,
pack and unpack; a world hash pinned, the same on native and web; a local
decode and the match's drawn as one GPU mesh), five `mesh_decode_*`
diagnostics, `lsp_mesh_decode_completes_hovers_and_checks`, and
`tests/test_mesh_decode.c` for the reader.

## Actionable compiler diagnostics (2026-11-02)

The owner requested a pass over Tide's error messages for clear explanations
and useful fixes or workarounds. The compiler changes are diagnostic-only:
accepted syntax, checking rules, exit codes, code generation and runtime contracts
are unchanged. Existing messages that already explain the fix remain concise.

- Lexer messages explain how to close an unfinished comment, save invalid text
  and character literals as UTF-8, and replace non-ASCII names. Invalid numeric
  literals describe the digits and suffixes allowed for their base. Literal
  overflow notes give a representable range or suggest a suitable alternative.
- Parser messages distinguish an inferred local that needs an initializer from
  an explicitly typed local that can be assigned later. Repeated Sample,
  Sanitize and Predict methods say to combine their logic into one method.
  Grid3's missing-cell-type example now correctly uses Grid3, formerly Grid2,
  and its grid-default workaround supplies all three dimensions.
- The tidec driver identifies unknown, incomplete and repeated options before
  its usage text, and distinguishes missing inputs/output from a depfile used
  with an inspection mode. Source, response-list, overlay and depfile failures
  include path/permission or disk-space recovery guidance.
- Checker examples now use mutable locals when copying, changing and replacing
  indexed values. Mut/out and pose diagnostics cover indexed destinations
  without calling every container a list; out-field and optional-field fixes
  describe valid writable destinations. Foreach guidance distinguishes map,
  set, text, list and array sources. Missing accessor, texture-constructor and
  unsupported grid-copy messages explain an available path forward.
- Await diagnostics cover started handles, synchronous calls and callback
  limitations without suggesting async Action functions or workers. Void
  failable calls no longer receive the invalid `?? fallback` suggestion:
  their errors are handled with `is` or `!`, or propagated by a suitable
  `fails` declaration. These are wording corrections to existing rules.

Regression coverage: existing literal, encoding, duplicate-input and local
fixtures pin the added guidance. Four diagnostics_frontend_* fixtures cover
an unfinished comment, Grid3's example and duplicate Sample/Sanitize methods.
tidec_diagnostics_frontend_cli checks 13 driver invocation/file failures with
their existing exit codes and rejects sanitizer reports. Six new
diagnostics_checker_* fixtures pin void-try, await-in-Action and foreach
map/set/text guidance, and 24 existing checker fixtures pin revised messages.
The language basics page explains how to read the error and its notes and
correct common literals.
The compiler's notes/suggestions continue through the existing common sink to
editors; no new diagnostic API or editor-specific duplicate is introduced.

Validation: the warning-free Windows ASan tool build and all 2,203 selected
compiler error/warning, lexer, driver, CLI and language-server CTests pass.
The docs production build passes. A positive compiler probe also accepts the
copy/change/writeback and optional-field out/mut workarounds. These diagnostics
run in native host tools for every game target; no web runtime or generated-C
behavior changed, so no separate web runtime suite was needed. This pass does
not claim every game-specific error has one universal fix; shader/runtime
boundaries and import format decisions remain unchanged.

## Shared shader preparation inside read-only view runs (2026-11-02)

The forest's opaque pass already joins trees into a handful of GPU runs, but
each generated shade wrapper still resolves the same textures and numeric
lists and completes the same shared uniform packet for every tree. The compiler
now reuses that completed preparation inside a proven read-only view invocation.
Shader code, resource conversion routines, draw order, geometry, per-instance
packing, runtime interfaces and match state are unchanged.

`shader_prep_codegen.inc` recursively checks the authored body and synchronous
helper/operator/property graph, expanded constants, omitted/default initializers and the runner's
fresh attached defaults. Mutable parameters/queries, container writes or
construction, CPU callable/Action execution, externs, tasks/workers, GUI/audio,
world writes, Query parameters, resource operations and custom interpolation retain the original
path. World.Get is excluded because its implicit interpolation is outside that
graph; Has and the ordinary transform helpers remain supported. GPU callback
values do not execute their bodies on the CPU. Read-only Texture.size calls
keep their original evaluation and ordering. Both authored metadata reads and
generated shader-size captures use a private adapter: a nonzero target identity
disables reuse before the host target-pixel callback, for the rest of the scope.
Pack/grid/empty texture metadata keeps reuse. Genuine extern calls still exclude
the region even though metadata reads also use the existing calls_c summary.
CPU builtins are limited to the arithmetic Math/quaternion/matrix owners.
Debug.Log, other host builtins and Draw.MeasureText's host font callback retain
the original path.

Each eligible runner owns two lazy entries per reachable supported shader,
allocated in scratch before any row/query/default mark. A private TLS scope is
saved, installed and restored; ineligible runners mask inherited scopes during
reentrant frames. Entries keep copied packets and numeric identities, never
borrowed source storage. Keys compare zero-initialized semantic source fields,
active heap/pack identities, heap high-water marks, selected draw-list identity,
frame/epoch and the exact initially packed uniform bytes, including GPU seed
and frame-random words. Count words start at their ordinary zero value, then
the completed conversion counts are retained with the finished uniforms.
Pending heap releases and non-pack scratch handles force the original path.

Hits also validate each resolved slot's identity, version, space, format,
dimensions, frame/epoch and writer kind. This is necessary because sampling one
grid through color and Raw Texture fields overwrites the same slot. Sampling
bits are still computed normally. Supported sources initially are numeric List,
Texture (including persistent/packed grid references) and DepthTexture. Direct
Grid, Map/Set, Cubemap, texture-size shader metadata, instanced, skinned and blit
wrappers retain their existing path. A wrapper called outside an eligible
scope performs only the private scope lookup/branch before its original work.

The new `shared_bindings` fixture checks six distinct instance tints, A/B/A/B/A/B
resource choices, shared uniforms and numeric-list counts/data, source edits
between frames and unchanged match hashes. Its private target includes generated
C and counts the actual conversion calls: two list and two texture conversions
for six draws on every invocation, plus exact restoration of an outer scope.
`shared_bindings_fallback` checks transitive C effects, scratch reuse, list/grid
mutation, mutable helper/callable/Action effects, operators/properties, implicit
defaults, expanded constants, both managed-size metadata paths, text-measure
callbacks and color/Raw slot aliasing in sixteen scenarios, using captured
packets and actual texture bytes. All 2,911 native sanitizer and 2,797 web-release
CTests pass. After the final narrow text-measure exclusion, all three focused
fixtures pass again on native and web. Forest shader/image equivalence and
measurement scopes are recorded with the final optimization run in render3d.md
and bench/results/forest-batch-20261102/README.md.

## Meshes the game makes: Mesh(vertices, indices) (2026-11-02)

Owner-approved design (one type, `Asset<Mesh<V>>` split back out, match state
allowed, a keyed draw entry point); detailed rules are Provisional in
docs/spec.md, Meshes the game makes. Supersedes "both spellings are one type"
from Static mesh values keep stable IDs (2026-10-30).

- **Two reference decls a mesh type.** `asset_reference_of(c, mesh, at,
  geometry)` keeps one builtin struct per (Mesh decl, `asset_ref_geometry`).
  The geometry one is `Mesh<V>` (type name `Mesh<V>`): hidden `long id`,
  `List<V> vertices`, `List<int> indices`, 24 bytes. The other is
  `Asset<Mesh<V>>`, the id alone. `resolve_mesh` and asset names (globs'
  elements too) give the geometry decl; `Asset<...>` gives the ID-only one.
  Skinned references are unchanged (`geometry` is forced false).
- **Conversion** Asset -> Mesh in `type_assignable` and `gen_as`
  (`gen_mesh_of_asset`: `{.id = (e).id}`); never back. Static `.Value` on
  either gives the geometry decl.
- **Ownership** is ordinary: the asset-ref decls are emitted first in the
  struct-helper loop (`tide_own_/release_/assign_/copy_`), before the program's
  structs that hold them. Snapshots, hashes, packing, codecs, hot-reload
  layouts follow from the struct's fields.
- **`Mesh(vertices, indices)`** is `CALL_NEW_MESH` (`check_new_mesh`,
  dispatched like `Grid2(...)`, from `check_call`, from `check_expr_want_any`
  for a list literal's vertex type, and for an alias of the type). V must be a
  3D vertex (`vertex_dims` 3); indices a List<int>; refused in frag/vert
  (`gpu_code`). Codegen calls the generated
  `tide_mesh_make_<ref>(vertices, indices)`: two `tide_list_copy`s (scratch,
  asset lists stay borrowed) and `id = tide_mesh_key(...)`, negative.
- **Resolver**: the geometry decl's `tide_resolve_<ref>` returns its own lists
  for `id < 0` before the asset switch; `.vertices`/`.indices` and Draw's
  two-list expansion are unchanged.
- **Equality** stays `tide_asset_equal_id` on ids: made meshes compare by
  content key; a made mesh is never `default`.
- **Draw key**: `keyed_mesh_draw` wraps an E_METHOD draw whose first argument
  is a geometry Mesh in `(tide_draw_mesh_key(tide_draw, resolve(m), m.id),
  draw, tide_draw_mesh_key(tide_draw, {0}, 0))`. `collect_ordered` hoists a
  mesh made or returned by an E_CALL within a draw, so it's made once.
- **CPU-only marking**: `holds_heap_beside_meshes` replaces `holds_heap` where
  mesh collections set `borrows_asset_collections`; a single Mesh value's own
  lists don't make a function CPU-only or worker-refused. Workers still refuse
  Mesh values at their boundaries (`asset_ref_of`), JSON refuses the builtin.
- **Glob metadata**: `#mesh-values` rows are now 24-byte Mesh values (list) or
  40-byte map entries (value at 16), allocated by `tide_pack_skinned_list` /
  `tide_pack_skinned_map` (same row sizes, text index) and overwritten with
  `{id, 0, 0}`; load code reads `tide_ref_mesh` / `tide_ref_mesh_entry`.
  Pack format and kinds are unchanged.

Tests: new `mesh_runtime` E2E (24/8-byte layouts, copy independence, asset
and made meshes mixed in lists/maps, Asset->Mesh, `.Value`, equality,
snapshot/hash/pack/unpack round trip, three draws of copies as one instanced
run of one GPU mesh kept across frames, the runtime key/hint contract).
`mesh_values` re-pinned to 24/48 bytes and its reordered-pack swap to 24-byte
metadata rows. Diagnostics: `mesh_made_arguments`, `mesh_made_2d`,
`mesh_made_indices`, `mesh_made_not_asset`; `asset_reference_vertex` and
`skinned_asset_reference_static` now name `Mesh<Vertex3>`; the LSP hover pin
in `lsp_asset_meshes` follows the new text. Gaps: no skinned or 2D made meshes;
LSP has no signature help for `Mesh(`. Merged with `lod:` on mesh draws (same
day): its want wraps the keyed draw, and `tide_draw_lod_version` mixes into
keyed versions as into list versions.

## Generic functions and `has` (2026-11-02)

The owner approved Claude's recommendations for the Geometry package (2026-11-02: "go with you recommendations"): generic functions with C#'s inference (generics step 3, functions at least), a compile-time field test `V has <type> <field>`, and `Weld` requiring the vertex struct's `==`. What's built is in `docs/spec.md`, Generics (Decided and Provisional). The rest of the third step was built 2026-11-24 (Generics closed, at the top of this file).

How it's built, and what code relies on:

- **Parsing.** `parse_method` reads `<T, U>` after a function's name (`at_method_from` skips it with `skip_type_params`). A function with type parameters is a `DECL_GENERIC` holding `type_params`, their locations and a copy of the parser from its first token (`generic_parser`). `parse_generic_instance` reads the declaration again from there for each instantiation, as placement methods are read twice: the checker annotates and rewrites its tree, so each instantiation needs its own. A method with type parameters, and an override, are errors. Calls take types in `<>` before their arguments (`expr.type_args`, `parse_type_args`, on `E_CALL` and `E_METHOD`); `at_type_argument` now also takes a top-level comma, `[`, `]`, ints and `?` between the `<>`, as C# reads `F(a < b, c > (d))` as a generic call. `T has float3 normal` is `E_HAS` (contextual: a name followed by `has` and a type reads no other way), at `is`'s precedence.
- **Names.** A `DECL_GENERIC` is a function to lookup (`is_kind`, `same_role`, `same_name_kind`) so plain functions and generics share names as overloads; every pass that walks `DECL_FUNCTION` skips it. Instantiations are `DECL_FUNCTION`s with `generic_of` set; the name index (`decls_by`, not the C-name one) leaves them out, so only their generic finds them.
- **Type parameters are aliases.** Each instantiation has a `DECL_ALIAS` per parameter (`type_arg_decls`, `type_param` set, `alias_type` bound). `find_named` looks there first while `checker.generic` is the instantiation, so every place a type name is read (`resolve_named`, `find_type`, struct literals, `has`) gets the type with no change of its own; `resolve_alias_at` and `method_type` return the bound type without re-reading a written alias.
- **Inference and picking** happen in `check_overloaded_args`, which every call of a generic goes through (`check_routine_args`): once the arguments are checked, each generic candidate becomes its instantiation (`instantiate_for_call`: types from `<>`, or `infer_type` matching each parameter's written type against its argument's type through `List`, `Set`, `Map`, `Grid2/3`, arrays and `T?`), and the usual overload rules pick, a plain function winning over an instantiation. With one candidate its inference errors are said (`loud`); with several, a generic that can't be instantiated just doesn't fit.
- **Instantiating.** `generic_instance` finds the instantiation with the same type arguments (`same_type`) or parses one, binds the parameters, checks its signature with a nested checker, and names it in C: the generic's name with `c_suffix` = each type argument's letters (and its parameters' types where generics share the name), `tide_function_Max_int`. `place_generic_instance`, when a call picks it, puts it in `program.decls`, checks its body with a nested checker (as `check_placement_body` does), merges the nested checker's lists, notes the call ("in 'Max<Pair>', which this call instantiates") after errors in its body, refuses a C-name clash, and runs `mark_io_callers`, `mark_roll_callers` and `mark_act_callers` again so a system being checked sees what the new body does. Depth past 8 (`GENERIC_DEPTH`) is an error.
- **`has`** (`check_has`) resolves its type and field type and becomes an `E_BOOL`. `S_IF` with a condition of `has` tests alone (`has_condition`: `!`, `&&`, `||`) is replaced by the side that runs, before anything of it is checked, so codegen and every later pass see only that side.
- **Not built then** (2026-11-02): an uncalled generic's check, generic structs and methods, a generic as a `Func` value, editor support; all built 2026-11-24 (Generics closed, at the top). Async generics and workers are still errors.
- **Tests:** `compiler/tests/e2e/generics` (inference through containers and `T?`, types in `<>` including a parameter only `<>` gives, a plain overload winning, `has` with `else`, `!` and `&&` over a struct with and without the fields, generics calling generics, recursion through one instantiation) and `compiler/tests/errors/generic_*.tide` (clashing arguments, a parameter nothing gives, the count in `<>`, `<>` on a plain function, a parameter named as a type, an error inside an instantiation with its note, an endless chain, a method's type parameters, a generic as a value, a component as a type argument). The full sanitize build compiles every repository game with the changed parser and checker. `packages/geometry` (`notes/geometry-package.md`) is the first package written with them.

## `lod:` on mesh draws (2026-11-02)

`check_mesh_draw` takes a last argument named `lod` off `args` (with its name and place) before peeling verts,
frags and values, and checks it once the vertex's dimensions are known: a float or int (`check_expr_want` with
float), refused on a 2D vertex, kept as `expr.mesh_lod` with `mesh_lod_vertex`. Any
other name written on a mesh draw's argument is an error naming `lod:` (it formerly fell through to the overload
mismatch). `gen_expr` writes a call with `mesh_lod` as `(tide_draw_want_levels(tide_draw, (float)(m), layout),
<the call>, tide_draw_want_levels(tide_draw, 0.0f, NULL))`, the call generated from a copy without `mesh_lod`.
The multiplier is evaluated after hoisted operands, which keeps written order, as it's written last. Works for
lists, `Mesh<V>` values (whose arguments are rewritten after the peel), instances, shaders and targets (the list
is `tide_draw` for every destination) and models with bones, where `tide_draw_want_bones(tide_draw, (model).data)`
follows the want, the model being the operand the skinned adapter already reads (`e->skin_mesh`). The language
server offers `lod:` in completion after a mesh draw's lists and shows it last in 3D forms' signature help
(`MESH_LOD`). Feature notes: assets-and-files.md, Levels of detail for meshes a game makes.

Integration with shared shader preparation: the retained `mesh_lod` child must
participate in purity, lane read/write, borrow, worker, asset/dependency and
writer/operand-order analysis. It is taken last in `call_operands`, preserving
earlier captured values when the LOD expression has a declared mutable effect.
Conditional asset traversal leaves the identity of programs without LOD unchanged.
Fallback scenarios 17/18 check a transitive extern grid edit from `lod:` and a
declared mutable helper after an earlier transform argument, using actual texture
bytes, transforms and unchanged match hashes. Four focused probes per platform,
then 61 affected native ASan and 65 web-release tests pass. Rebuilt release forest
shader blocks and all pixels in three captures still match the baseline; no new
post-merge performance claim is made. Evidence: bench/results/forest-batch-20261102/validation-merge.json.

The later skinned/model-LOD merge needs the same retained operand appended before
`call_operands` returns from its skinned written-argument path. `lod_generated`
checks an earlier transform and an earlier argument inside the LOD helper against
a later declared mutation, one mutation/instance and an unchanged match hash.
Generic instantiations are checked ordinary functions; their bodies/effects and
the selected compile-time `has` branch remain visible to the preparation proof.
All 26 focused native ASan and 26 web-release checks pass, and rebuilt release
forest shaders/pixels still match. Evidence: bench/results/forest-batch-20261102/validation-finaldev.json.

The runtime static Mesh-value merge introduces `CALL_NEW_MESH` with ordinary
argument operands; the shared-preparation switch's unsupported-call fallback
already excludes its scratch copies. No new retained AST child needs a visitor.
All 14 native ASan and 15 web-release overlap checks pass; rebuilt forest shader
blocks and all three captures' pixels/work/world hashes still match baseline.
Evidence: bench/results/forest-batch-20261102/validation-meshvalue.json.

## Non-drawing views of shader components (2026-11-01)

The forest stress scene exposed an overly broad partial-lane fallback: a
component named by any shader forced every view of that type to gather and
blend all its match lanes, even a view only binding attached local fields.
The existing lane-read analysis now applies to non-drawing views of these
components too. An attached-only binder has a zero numeric-lane mask; ordinary
field readers retain their precise masks and normal selected-lane blending.

Drawing views retain the complete shader-input fallback. Views do not carry
the helper-only `decl.draws` summary, so a conservative AST walk detects direct
Draw/GUI operations, drawing-helper calls and nested blocks/operands before
allowing the optimization. Correction, custom Interpolate, verified/joined
bindings, local-component writeback, heap-reading interpolation and sharding
retain their existing guards. Attached fields still use their current local
cells and normal writeback; no API, runtime call, layout, ownership or language
semantics change is introduced.

The extended `view_reads` fixture uses a shader-read material with an attached
counter. Generated-C checks require zero numeric lanes for its binding view,
selected lanes for its ordinary reader and complete lanes for its drawing
view. Execution checks blended and current values, actual shader capture,
persisted attached writes and unchanged current/previous world hashes.
The five affected E2E targets build warning-free on native ASan; all six scoped
CTests pass (`view_reads`, its generated-C assertions, `view_corrections`,
`view_queries`, `local_fields` and `query_local_fields`). Final integration
passes all 2,908 enabled native sanitizer and 2,794 enabled web-release CTests.
Independent drawing-traversal review finds no blocker. Three corresponding
1920x1080 forest before/after captures have zero changed RGBA pixels.
[Paired measurements and reproduction](../bench/results/forest-opt-20261102/README.md)
cover the combined safe list-cache, shared-binding-factory and partial-lane
changes; they do not isolate this compiler optimization's timing contribution.
No forced-inline heuristic is shipped or measured.

## LOD attribute multiplier (2026-10-31)

The owner approved `[LOD(multiplier)]` multiplying the destination's pixel
tolerance. Parser attribute values retain ordinary expressions; the checker
requires an optional positive finite constant float/int using existing
constant checking and numeric folding. The AST retains the checked multiplier
beside `decl.lod`. Pack generation passes it on without changing simplification
or generated draws. Default 1 preserves earlier pack/content identities;
other values distinguish geometry handles even for the same source/layout.
Spec/user docs and editor hover describe composition. Five new diagnostic
fixtures cover zero, negative, nonfinite, text and runtime values; the existing
arity fixture now uses two arguments. Tests and pack/runtime contracts are in
assets-and-files.md, Asset LOD tolerance multiplier.

## LOD error tolerance setting (2026-10-31)

The approved `Draw.LODPixels(float pixels)` / `Draw.SetLODPixels(float pixels)`
setting uses ordinary `add_setting` registration, including no-argument forms
and render-target receivers. It inherits local-only capabilities, setting-form
diagnostics, cleanup on early exit, and editor completion/hover. There is no
new code-generation branch; GUI.Draw setup stops copying the removed global
tolerance field, keeping ordinary destination-local settings. The default is 1 pixel; higher values allow coarser
automatic levels, positive fractions retain detail, and invalid values reset.
Forced levels override it. Spec and user docs describe the public contract.
Runtime state/boundary and native ASan/WASM validation are in drawing.md.
Two new diagnostic fixtures pin block/Set misuse; language-server tests check
window/target completion and both setter signatures in hover.

## Fresh pose and conditional value copies (2026-10-30)

Performance review found generated playback helpers copying the result of
`model.defaultPose` before editing it, then copying a conditional whose selected
arm already returned an owned Pose. `is_fresh` now recognizes SKIN_OP_REST_POSE:
the property uses the same constructor as the already-fresh Skeleton.RestPose
method. It also recognizes a conditional only when both arms recursively meet
the existing freshness rules. Exactly one arm executes, with normal authored
effect order; a mixed fresh/borrowed conditional still takes its ordinary copy.
No ownership representation, arithmetic, API or local-return rule changes.
In the measured 55-node target, these two redundant copies each moved 2,200
transform bytes plus allocation metadata per sample. The copy when returning a
local Pose remains; no general escape or move analysis is introduced.

Sampling adapters now query clip duration only for Playback.Loop. Clamp and
unknown playback enum values pass seconds directly to the sampler, as before,
without an otherwise unused model-open/clip lookup. Loop wrapping and all
sampling arithmetic remain unchanged.

`value_fresh` compares constructor scratch allocation with the runtime rest-pose
operation for both defaultPose and a pure conditional of helper calls. It also
covers nested conditional branch effects, ordinary/mixed borrowed Pose copies,
an escaped helper-local Pose, list and nested-struct isolation, persistent
ownership, snapshots and serialization. Generic heap-valued conditionals use
the same proof, so native and WASM compiler suites are included in validation.
The full native ASan suite passes all 2,906 enabled tests, including 61 GPU and
29 safety checks. The full web suite passes all 2,794 enabled tests, including
22 WebGPU, 10 D3D11 and 24 safety checks. Both retain the pre-existing disabled
MicroDuck case. Existing exact world/pose hash pins remain unchanged. Final
paired measurements, unchanged harness, raw runs, identities and methodology
are archived in `bench/results/retarget-playback-20261030/README.md`; the combined
compiler/runtime changes reduce the 1,000-pose batch cost by about 48% for baked
playback and 26% for live retargeting. Smaller batches have lower gains, as the
archive details. These changes add no API or language semantics.

## Dynamic retarget baking (2026-10-30)

Owner-approved `mapping.Bake(source, target[, sampleRate])` is an instance
operation on RetargetMap, with Animation and AnimationCatalog overloads. The
optional float rate defaults to 60; the baker also accepts zero as that default.
Both overloads use ordinary `fails IOError` values and report InvalidData with
the shared baker's diagnostic. The catalog result is plain AnimationCatalog,
without compile-time inferred members. Named arguments retain authored argument
evaluation order after evaluating the receiver once. CPU restrictions follow
the existing skinned operations.

Generated adapters call the agreed shared `tide_retarget_bake` helper for a
selected clip and `tide_retarget_bake_with_budget` for ordered catalog sources.
One zero-initialized budget bounds samples, transforms, key reads and bytes
across the whole catalog. Each part is staged as ordinary scratch bytes; any
failure resets all staged results and publishes no partial catalog. A selected
clip's new index is zero, and names/durations plus target skeleton identity are
preserved. Empty/default catalogs fail InvalidData. The map's current root and
chain settings are copied into the bake; later edits affect only later bakes.

The agreed `tide_skinned_own(data, where)` ownership hook promotes stored
Animation model bytes to the existing immutable asset-descriptor/payload form.
AnimationCatalog keeps an ordinary source list and promotes each inner model.
Heap-path provenance preserves these hooks in nested structs, optional storage,
components and container elements; assignment acquires the new value before
releasing its predecessor. Scratch values remain ordinary lists, existing
immutable values retain descriptor leases, and ordinary snapshots/codecs apply.
Repeated assignment of the same immutable Animation retains the existing
descriptor through the normal list-set fast path.
This makes stored baked or decoded animation playback use the immutable sampler
cache without retaining any input value or pack. Pose/model layouts are unchanged.
The existing skinned E2E world's exact hash intentionally changes from
13181359130345510980 to 18284937891356215991 because its stored decoded Animation
now owns an immutable descriptor instead of a mutable byte-list allocation.
Native ASan and WASM agree on the new hash; pose values, snapshot independence
and packed-state equality remain unchanged. This is an ownership representation
change, with release-configuration confirmation included in final validation.

`retargeting_dynamic` covers runtime Decode input, a selected second clip,
direct/escaped/multi-source catalogs, failable helper propagation, named effect
order, immutable completed bakes, error paths, pack unload, copies, snapshots,
serialization, self-assignment, nested structs/lists/fixed arrays/maps/optionals,
unchanged world state during scratch operations and stable repeated sampling
storage. Four `retarget_bake_*` diagnostics pin the overload's source/target/rate
types and instance-only call. All 23 affected native ASan and 22 affected WASM
CTests pass, including the full engine suites, after the intentional hash-pin
correction above. The existing skinned hash also matches in release. All 17
related LSP tests and the production docs build pass. The dynamic-bake fixture's
world hash is pinned to 6273408732930949875, identical on native ASan, WASM and
release; all three final pinned-fixture checks pass.

## Imported humanoid profiles and baked retargeting (2026-10-30)

Owner-approved `.humanoid.json` `HumanoidRig` assets and
`[Retarget(sourceRig, targetRig)]` on Animation/AnimationCatalog use the shared
runtime preparation/transfer algorithm during import. The result is ordinary
target-skeleton canonical animation data; generated playback has no retarget
operation. Dynamic Pose.Retarget remains unchanged. Schema and syntax are in
docs/spec.md and docs/game/animation.md.

`humanoid_assets.c` resolves explicit rest or named-clip reference poses through
the existing file reader, applies finite local calibration edits, runs Auto,
then exact-name role overrides. Unknown/duplicate keys, invalid references and
ambiguous explicit names diagnose at the asset. Profiles may remain partially
discovered; baking validates required roles through Create. No manifest recursion
is introduced: references import as glTF/FBX animation data. JSON work is bounded
by HUMANOID_PROFILE_MAX_BYTES (1 MiB) and HUMANOID_PROFILE_MAX_VALUES (16,384).
Editor metadata-only checks retain the profile's resolved paths and asset type
without reading the profile or importing/discovering its reference rig. Full
builds validate profile contents and bake; ordinary edits do not run FBX import
or Auto for a HumanoidRig declaration.

Profiles are singular assets. A private versioned byte payload contains four
aligned ordinary list blocks: geometry/clip-free canonical skeleton, calibration
TRS, 55 role indices and statuses. Generated loaders construct the HumanoidRig
from those immutable pack handles; original skeleton identity is preserved.
The existing complete byte fingerprint preflight authenticates embedded list
headers and payload before replacement. Normal generated list ownership handles
copying, detaching edits, world fields, snapshots and packing; no new runtime
pack kind or pointer-bearing game value is introduced.

Retarget is the only declaration attribute using `attribute.call` and the normal
argument parser, with two positional profile names followed by named numeric
settings. Checker resolution supports forward profile declarations and refuses
dependency cycles. `rootOffset` accepts constant float3 construction; other
settings accept numeric literal/constant arithmetic. Selected Animation imports
bake one clip and reset the stored index to zero; combined catalogs retain their
source/clip ordering and inferred aliases. Source cache objects are never edited:
only the current declaration's asset_match selects derived canonical bytes.

Derived disk cache keys cover canonical source bytes, both compiled profiles,
options, automatic-scale choice and baker version. The cached payload carries
its own SHA-256 and must pass full canonical validation, or is rebuilt. Profile
manifests, reference files and external buffers become side dependencies before
cache lookup, including when release strips profiles used only by a bake.
Profiles used by runtime code retain ordinary asset usage and match identity.

Coverage added: retargeting_baked E2E compares baked/ordinary sampling against
live maps, manual statuses, separate actual exports, calibration, controls,
forward declarations, catalogs, copies, snapshots, serialization and rejected
profile pack changes. retarget_asset_* diagnostics cover attribute placement,
types/options, collection profiles and malformed schema. retarget_assets.mjs
checks cold/warm/repaired cache output, calibration/options identity and
transitive dependency output. Native full-suite validation passed 2,923 tests;
two test-fixture failures were corrected (the extended asset-type diagnostic and
a JSON fixture directory accidentally treated as a diagnostic program), then all
nine affected checks passed. Humanoid asset editor regressions pass 2/2, asset
type completion passes 1/1, and the production docs build passes. Native ASan and
WASM each pass all 25 runtime/baker checks. The ignored real-asset fixture passes
1,181 bake/live comparison samples across five clips with identical native/web
printed maxima. The full web suite passes all 2,812 enabled tests (one existing
disabled Newton test). Final integration results are in tide-programs.md.
Final review also corrected relative URL profile references to ignore slashes
inside query/fragment text when selecting the profile URL's parent; the focused
cache/import fixture exercises parent-relative and root-relative model URLs.

## Static mesh values keep stable IDs (2026-10-30)

Owner-approved follow-up: ordinary Mesh<V> lists/arrays should use the existing
asset-ID machinery internally, sharing large geometry and borrowing it on access.
This supersedes the Mesh collection/field/async restrictions recorded below.

Non-import Mesh<V> types and expressions canonicalize to the existing checked
Asset<Mesh<V>> struct (one hidden long). Explicit Asset spelling denotes the
same type; Value is identity for static meshes. vertices/indices resolve the ID
through the generated typed resolver, and Draw's existing two-list expansion
uses that path. Match/local fields, lists, arrays, maps, nested structs and task
state use ordinary ownership, padding, snapshots, hashes and codecs. Geometry
members remain immutable. Skinned Value semantics and worker restrictions stay
as before. A generated equality helper avoids C self-comparison warnings when
comparing a handle with its Value.

Imported declarations retain raw TY_MESH/tide_mesh_lists for pack building and
loading. Glob imports add private generic list/map metadata entries named by a
SHA-256 lookup of qualified-name + #mesh-values. Values are 64-bit IDs; geometry
blocks remain shared and unchanged. Singular IDs keep the existing positive
63-bit qualified-name FNV identity. Glob IDs additionally hash a zero separator
and the authored file key. All static/skinned singular and static glob IDs are
sorted and checked for collisions before code generation.

Each load clears compiler-private geometry caches and binds actual pack rows
by their metadata IDs. Compiled ID switches resolve those cached two-list
handles. Reordering the glob/pack rows therefore cannot change a retained
selection. Unknown/removed IDs read empty geometry. Metadata map records use
the ordinary generated handle-map layout (24-byte rows, ID at offset 16); raw
mesh map records retain their original value at offset 12. Builder allocation
is reused with compile-time size checks and byte copies. No runtime function,
raw mesh pack kind, geometry format or engine ABI changed. Server asset pruning
retains matching glob domains as well as singular assets for received IDs.

mesh_values pins eight-byte scalar IDs and sixteen-byte pairs, ordinary Mesh
annotations/aliases, nested lists/arrays/structs, maps, mutable/return helpers,
copy independence, snapshot/pack equality, task waits, unknown IDs, and a
replacement pack whose raw mesh rows and ID metadata are reversed. Existing
asset_meshes, LOD, mesh_bones, alias_assets, asset_references, no-asset signatures,
skinned references and asset-usage checks retain their drawing/import/reload
coverage. Old refusal fixtures are removed or updated to the handle diagnostics.

Validation: ten affected E2E programs pass on Windows ASan and WASI, plus the
native asset-usage target. The 2,117-case diagnostic sweep had six old expectations;
two obsolete errors were removed and the other four corrected cases pass (2,115
remaining cases). The 264-case LSP sweep had two stale resource-collection
expectations from the preceding completion; both corrected cases pass, along
with mesh/reference/alias checks after direct-member/type-tree updates. The
production docs build passes on Node 24.22.1. GPU backends and other native
platforms remain CI coverage.

## Resource values in collections (2026-10-30)

Owner-requested completion after a sound-layer implementation worked around
Clips being refused in lists. Lists, arrays and map values now accept Clip,
Texture, DepthTexture, Cubemap, RenderTarget, Sound and structs holding them,
including nested containers. Existing ownership helpers already copy these
values and any text/lists alongside them. Clip/texture collections use normal
helper parameters, returns and mutation rather than the old asset-only borrow.
Only Mesh collections retain the unique borrowed-pack contract. Grids, ECS
declarations, borrowed contexts and direct optional/result elements retain
their existing restrictions; this is not support for every type expression.

The recursive local-only checks remain. Resource collection helper signatures
retain the transitive CPU-only marker, so GPU helpers cannot gain dynamic
resource collection access. New resource_collection_gpu pins that boundary;
asset_borrow_gpu continues to pin the Mesh borrow boundary.

Generated resource rebinding visits arrays and live list/map elements, prepares
packed wrappers before mutation, and selects the local heap explicitly. Sound
collection traversals are read-only; voice identity extends the existing field
path/entity identity by list/array positions or map insertion order. No runtime
entry point or representation changed.

resource_collections executes owned Clip parameters/returns/mutation, nested
resource/text copies, Clip arrays and integer-keyed maps, five distinct voices
across lists/arrays/maps/nested lists/arrays in lists, pack reload, local saved
state restoration and pointer clearing during resource rebinding. clip_values
now also covers list/array/struct storage without assets or audio playback.
Old refusal fixtures now enforce local-only state or the retained Mesh borrow.

Validation: 101 focused Windows ASan CTests (97 diagnostic cases and four E2E
programs), six dependent native checks including asset usage, all nine matching
WASI E2E programs, and the production docs build pass on Node 24.22.1. The final
CPU-only diagnostic addition passes both the resource and Mesh boundary cases. GPU rendering and other
native platforms were not run; these changes introduce no shader operations.

Merged current dev retargeting work; the only conflict was this notes preamble,
resolved by retaining both entries. The four resource/container E2E programs
and incoming retargeting fixture rebuild and pass on native ASan and WASI.
Three GPU boundary diagnostics pass, including a helper constructing its own
Clip list. Existing Mesh/grid restrictions describe current missing lifetime
mechanisms, not a permanent language decision against borrowed collections.

## Standalone humanoid pose retargeting (2026-10-30)

Owner-approved automatic-plus-manual runtime retargeting is independent of
tide-motion. The compiler provides lazy `HumanoidRig`, `HumanoidBone`,
`HumanoidBoneStatus`, `RetargetMap` and `RetargetError` builtins in the existing
skinned implementation. Existing programs which only sample/bind poses do not
gain those types or new adapters. The runtime boundary was agreed before use:
`tide_humanoid_auto`, `tide_retarget_create`, `tide_retarget_apply` in
`tide/retarget.h`; runtime contracts and tests are in assets-and-files.md and
runtime-ownership.md.

- `HumanoidRig.Auto(referencePose)` copies the reference and discovers roles.
  `rig[HumanoidBone]` returns a typed Bone; whole assignment checks its original
  skeleton identity. A default Bone explicitly unmaps; wrong-identity bones and
  out-of-range roles are ignored. `GetStatus(bone)` exposes Missing, Automatic,
  Uncertain or Manual. The role enum follows Unity HumanBodyBones order (55
  values, UpperChest last). Unset reads produce a fully default Bone, never a
  forged fingerprint with a negative index. Synthetic role indices cannot be
  passed by mut/out, or written through a collection-element copy.
- `referencePose` is an ordinary editable Pose field. A hidden original data
  value keeps old role indices from being applied to a replacement skeleton;
  Create diagnoses such replacement and returns IncompatibleSkeleton. A manual
  `HumanoidRig { referencePose = pose }` initializes all other roles to missing
  on its first typed assignment. Profile copies own independent reference/list
  values. Explicitly calling Auto is the only rediscovery operation.
- `RetargetMap.Create(source, sourceRig, targetRig)` returns the normal failable
  value with RetargetError values 1..6: InvalidRig, MissingBone, AmbiguousBone,
  InvalidReferencePose, IncompatibleSkeleton, UnsupportedScale. Its source is
  the actual export's Skeleton, independent of calibration. Generated adapters
  retain only the immutable prepared byte list with ordinary list ownership.
  Its runtime header records source/target node counts and full 32-byte skeleton
  hashes; Apply validates the supplied poses against them before writing.
  Keeping duplicate source/target canonical data in each map was removed in the
  final performance audit: packed assets share their payloads, but decoded/owned
  model data would otherwise be deep-copied with every map. Maps therefore store
  only preparation data, never complete geometry or clip payloads.
  The public rootScale/rootOffset/headingDegrees and
  spineDistribution/twistDistribution fields stay mutable; successful Create
  sets the runtime's leg ratio and unit distributions. Plans freeze reference
  edits until recreated.
- `pose.Retarget(source, mapping)` has the existing mutable Pose capability,
  evaluation-order and collection-copy checks and returns the runtime's bool.
  Failed calls leave the destination unchanged. Mutable effect analysis sees
  it alongside Sample/Blend, including helper ordering and scheduling. Public
  fields use normal owned-struct access; private bytes/indices remain hidden.
- `Animation.skeleton` and `Pose.skeleton` expose dynamic catalogs. Inferred
  model skeletons can erase their catalog into a plain Skeleton parameter or
  variable; conversion evaluates its operand once and copies owned data when
  appropriate. Existing checked model catalogs remain available. No typed
  animation/pose catalog inference expansion is introduced.

The original glTF fixtures in `compiler/tests/e2e/retargeting/` are generated by
retargeting_make.mjs: anatomical calibration, reordered export with an extra
wrapper and different default hips, and a target with doubled dimensions.
`retargeting.tide`/`retargeting_test.c` exercise discovery, manual/unset/foreign
assignments, statuses/invalid roles, manual-only profiles, preparation failures,
source export resolution, ratio/root/chain settings, target bone edits/blending,
reference edits versus frozen maps, named-argument effect order, persistent
values, snapshots and pack/unpack. Seven `retargeting_*` diagnostic fixtures pin
role and source types, readonly receivers, hidden data, mut-reference rejection
and the collection-copy rule. Native Windows ASan and WASM both passed the six
affected CTest targets: retargeting (two internal cases), skinned, animations,
animation_imports, skinned_rest and skinned_defaults. Native diagnostic fixtures
passed 7/7; existing native CPU skinned tests passed 62/62. The docs site passed
`npm run build` (expected absent unstaged demo URLs only). User API and examples:
docs/spec.md and docs/game/animation.md.

Limitations: humanoids only; no IK/contact/foot-plant solver or automatic entity
movement. Rotation and hips translation transfer preserves target segment
lengths; other animated local translations are not copied. Palm/leaf roll with
insufficient anatomical rays can need calibration or a post-transfer edit.
Reference anatomy and post-transfer artistic offsets are separate operations.
Runtime discovery thresholds and detailed rejection/distribution
rules remain provisional in the spec.

## Arrays of text and lists (2026-10-29)

The owner, after the GUI showcases hit "an array's elements are plain values,
not text": "behind the scenes we can have a special case for arrays that point
at strings in the heap to not slow down arrays as they are right now. lists too
I suppose." Array elements are now any value but a grid; the plain-only rule was
the original arrays build's pick (2026-10-06), not the owner's decision.

- **Plain arrays are untouched.** The special case is keyed on `type_has_text`
  of the element (`array_holds_heap` in codegen.c): only those arrays get
  ownership helpers, and plain arrays keep `tide_array<n>_set`, their lanes,
  SIMD, inputs and GPU use, and generated C as before.
- **Storage:** text elements are `tide_text` handles (`elem_ctype`), as struct
  fields are; lists/maps/sets their `tide_list`/`tide_map`. `tide_array<n>_get`
  of text returns a `tide_str` via `tide_text_view`; a pointer read through
  `tide_array<n>_ref` is viewed the same unless it's a raw place; `foreach`
  views each element; a literal's text elements are `tide_text_temp`.
  `array_cname` names arrays of lists and maps by the list/map index, since every
  list is a `tide_list` in C (`List<int>[2]` and `List<string>[2]` collided).
- **Ownership:** `gen_array_heap_helpers` emits `tide_array<n>_own`, `_release`,
  `_assign`, `_put` (element store with `where`) and `_copy` (when lists are
  inside), each one loop over the elements, recursing by element type through
  `gen_heap_op`/`gen_heap_assign` (text, list, map, struct helpers, inner
  arrays). No length limit: code size doesn't grow with N.
- **Field paths:** `heap_path.array` makes a heap-holding array field one path,
  like a list's. Consumers: struct own/release/assign/copy and T? release call
  the array's helpers; memset consumers (fresh rows, heard plain, embed
  defaults, layout defaults) zero the whole field; `gen_confirm_value` and
  `gen_scratch_value` loop over elements (`tide_k<depth>`); heard maps the
  path to the array type for the value codec (which already handled arrays);
  shard singleton release; embed fixes loop per element, embedded commands
  decode an array of text per element and zero other heap arrays. Hot reload
  carries text as plain bytes with the heap, so arrays need nothing there.
- **List and map helpers** treat a heap array element as a container (`held` =
  `tide_array<n>`); map slots likewise (`gen_map_slot`); `element_copy_open`
  copies arrays with lists.
- **Writes:** `a[i] = v` on a heap array is `tide_array<n>_put(..., where)`
  (where = the root holder's, `place_where`); a heap array field or local
  assigned whole is `tide_array<n>_assign`; a field through array indexes
  (`a[i].label = x`) goes through `gen_element_assign`, whose last store is the
  ownership-aware assign for heap targets. check.c's `element_path_in_place`
  allows heap targets only when every index on the path is an array's: through
  a list or map element they're still taken out and put back (that element is
  the list's, not the holder's). `mut` arguments from array elements remain
  refused, as for plain arrays. Methods on a list field of a struct that's an
  array element (`shelf.bags[0].parts.Add(x)`) stay take-out/put-back.
- **Checker:** `array_element_ok` accepts text/lists/maps/sets/structs holding
  them, refuses grids (and structs holding grids); `holds_text`, `holds_list`,
  `holds_list_but_bytes`, codegen's `type_has_text`/`type_has_bytes` look
  inside arrays, so mut parameters get their `where`, events/commands their
  heap handling, etc.

Tests: `e2e/text_arrays` (components, singletons, struct elements written whole
and by field, arrays of lists added to and assigned, `string[2][2]`,
`List<string[2]>`, `Map<int, string[2]>`, events, forward structs with lists,
`List<Bag[2][3]>`, `T?` fields in array structs, text display, foreach, reads
and writes past both ends, destroy, snapshot equality, steady heap over 250
ticks, local state pack/unpack); `e2e/commands` `commands_carry_arrays_of_text`
(wire bytes checked, delivered, truncation refused); errors
`array_text_through_list_element` and `array_of_grids` replace six fixtures
that pinned the old refusal. A sweep also compiled a `verified` view reading
one, JSON of a struct holding one, and the `--embed` build, warning-free.

## Whole cached-chunk task shortcut (2026-10-29)

Split systems with an eligible retained sparse selection, an apart variant and
32-128 bytes of accessed component data have a small private task wrapper.
For one whole chunk, it validates the existing exact cache key and rare count,
skips zero matches, and captures every changed component's lane pages. Every
page must have one reference before any hash metadata changes. It then marks
those pages stale and calls the same cached rows helper directly; private pages
need no begin/end bookkeeping. Readonly component pages may remain shared.

The original task is an explicit non-inlined fallback for shared pages, pieces,
stale/dense selections and unsupported archetypes. Task counts, work estimates,
queue contexts, archetype offsets, row order, scratch marks and row signatures
stay the same. The shortcut changes no arithmetic, component/world/cache layout,
snapshot value, hash, packed bytes, runtime API or reload contract. The native
prefetch loop is unchanged. Benchmark evidence and validation are recorded in
benchmarks.md and `bench/results/bevy-next-20261028-final/README.md`.

## Retained sparse row selection (2026-10-28)

Compiler-private follow-up to the rare-mask path: eligible match systems retain
each chunk's sparse selection between ticks. `rows_cache_codegen.inc` emits a
world-owned derived cache, built only by the tick's caller before
`tide_run_systems`, never by its per-worker prepare callback or count callbacks.
Each plan owns its exact archetype, shift and ordered presence-column/required
flags; each chunk owns its actual row count, passing count, retained presence
pages and the first 128 ascending uint16 row indices. Chunks have at most 2,048
rows; only passing counts below ceil(rows/16) consume those indices, so at most
127 are read. Task pieces find their bounded index span by binary search.

Retained pages force ordinary presence writes through existing copy-on-write.
Unchanged page identities and row counts therefore prove membership exactly,
without a content-hash assumption. A changed filter shape, chunk count or page
rebuilds the affected entry; a saturated page reference count leaves it invalid
and falls back. Tasks validate the full key again and never mutate caches: a
post-prepare replacement falls back to the existing count/filter paths. Cached
rare rows use a separate loop whose one selection pointer replaces the existing
presence parameters, retaining the original lane/1,000-parameter budgets.
Apart/COW, scene, Owner, C, World-alias and task-start restrictions remain.

Eligible games append one opaque cache pointer to `tide_world`. World hashes
and component layouts are unchanged. Copy keeps the destination's owned cache,
never the source pointer; free releases its retained pages and allocations.
Raw packing clears the pointer and unpacking clears it immediately after
copying the raw header, before any rejection/free path. The zero raw header
grows by the pointer and ABI padding; layout metadata and allocation sizes keep
using the full world size. Deltas already use their separate value header.

Payloads contain no function or static-descriptor pointers. Same-layout reload
can keep them: new code checks exact owned filter keys rather than trusting a
system ordinal. `TIDE_ROWS_CACHE_ABI` in the generated header must change if any
private payload structure or cleanup contract changes, forcing ordinary layout
migration while the old build can still free its cache. Existing runtime calls
are sufficient; there is no new runtime API, Tide syntax, arithmetic order,
entity order, deferred timing or snapshot value. Thirty-three scoped checks per
platform pass on native/WASI, with the 18 affected checks rebuilt after the final
guard; 66 cross-engine comparisons and 75 native baseline hash/normalized-pack
checks also pass. benchmarks.md records the measurements and retained probes.

The native cached loop may hint the next four selected rows' component lanes
when its needed components total 32 through 128 bytes and it changes at least
one, only when the chunk passes fewer than ceil(rows/64) rows. Membership caching
still uses the separate ceil(rows/16) threshold. The loop receives the existing
selection object through its one private selection parameter, and aliases its
indices locally. It warms only the first min(4, selected count) indices, then looks ahead
only while that next index is inside the selected span. Each hint uses its
lane's existing pointer and width, read/write intent from component access,
and locality 3. `__wasm__` excludes the hint-density bool, both hint blocks and
their loop overhead.
This changes no body calls, arithmetic order, cache payload ABI or runtime API.
The cache-only, broad-hint and guarded direct comparisons are linked from the
final 240-process report, `bench/results/bevy-cache-20261028-final/README.md`.

## Rare sparse row masks (2026-10-28)

For the same conservative in-place eligibility as the mixed row selection
below, a sparse-only system whose existing pass count is below one match per
sixteen rows uses a separate private loop. Each full block of 16 rows loads exactly 16
presence bytes per filter, compares each required column with nonzero and
each excluded column with zero, and combines those comparison masks. SSE2 and
ordinary WebAssembly SIMD extract one bit per row; other targets extract the
comparison lanes with integer operations. Matching bits run in ascending order
through a nonzero-guarded count-trailing-zeros loop. A short final block uses
bounded scalar presence reads and shifts only by row offsets below 16.

This transient loop remains the fallback when no retained selection is usable.
The vector load is reached only when 16 actual rows remain in the task's range;
the first table allocation may hold just four rows. No mask persists across a
block, call or tick. The existing count scan, rows function parameter budgets,
apart/COW copying, scene filtering and Owner/C/World/task fallbacks are unchanged.
There is no runtime function, layout, scheduling or observable semantic change.

`sparse_masks` compares four intersecting presence columns against an independent
C model at empty/short allocations and around 16/128/2048-row boundaries. It
checks bit-zero/bit-fifteen matches, empty blocks, ascending list writes,
deferred removal, byte-lane updates, serial/pieced execution, snapshot
immutability and packed restoration. The generated-C check requires bounded
loads, guarded bit enumeration and portable extraction, and retains the apart
and scene-filtered paths. All 18 affected native/WASI checks and 66 cross-engine
comparisons pass; benchmarks.md records performance and retained diagnostics.

## Mixed sparse row selection (2026-10-28)

The Bevy comparison identified random sparse presence branches as a serial
iteration cost. Eligible in-place mixed sparse/scene filtered system loops
compact matching row indices in fixed blocks of 128, then execute those rows
in their original order. The task or piece uses its existing pass count to
choose this separate loop variant only when at least a quarter of its rows
pass and at least a quarter are skipped; other densities retain the ordinary
filtered loop, except sparse-only matches below one per sixteen rows, which
use the bit loop above. There is no additional density scan or runtime signature.
The compaction stores an index before adding its
zero-or-one pass bit; at scan k its output index is at most k, so an all-pass
block still writes only slots 0 through 127. The last block is bounded by the
task's existing row range. There is no game-sized stack allocation, persistent
index cache, speculative execution of skipped bodies or runtime entry point.

Only chunk-stable sparse presence and scene membership are pre-scanned.
Structural changes remain deferred. Ownership-filtered rows, C-calling systems,
World alias/write paths and task starters retain their original loop. Apart
loops still copy excluded rows unchanged, and all-pass/empty chunk handling is
unchanged. Component layout, arithmetic, ordering, snapshots and hashes retain
their existing contracts. This adds no language feature or user-visible API.

The focused sparse_rows E2E checks all/none/mixed blocks, low/high passing
densities, and chunk/tail
boundaries, multiple required/excluded masks, scene inclusion/exclusion, ordered
list writes, byte-lane updates and deferred presence removal, comparing in-place,
shared-snapshot and pooled execution. Existing rows and sparse fixtures retain
broader ownership, World/Owner and snapshot page checks. Validation and actual
performance measurements are recorded in benchmarks.md after coordinator runs.
The independent pure-update/conditional-Destroy lowering is described in
ecs.md, Pure row updates before conditional destruction.

## Shipping diagnostic metadata (2026-10-27)

Owner-requested first reverse-engineering deterrent: codegen_options.strip_names
(`tidec --strip-names`) replaces system/view profiling and extern-row labels,
shader descriptor labels, event-chain and command diagnostics with numbered
labels. Debug.Assert retains its condition, authored message and line number,
but omits its copied source line and replaces its source path with a source ID.
The private <name>.names file beside generated C maps those labels, asset IDs
and fingerprint request ordinals back to declarations/paths. A subsequent
unstripped generation removes an old map. Nothing copies it into game outputs.

Generated asset loads and private fingerprint preflight select existing
SHA-256 name IDs directly. The owner approved the new runtime lookup before
generated code used it; see runtime-ownership.md and assets-and-files.md.
Header/layout and simulation identities, pack bytes, authored strings and data
keys are unchanged. Names required by layout/embed, model catalogs and explicit
debug/text/JSON output are not obfuscated. The later shader-names follow-up
(shaders.md, Shipping shader identifiers) shortens source-derived identifiers in
shipping GLSL/WGSL while preserving its operations and bindings. This is metadata
removal, not encryption, copy prevention or control-flow obfuscation.

Coverage: release_diagnostic_names_preserve_identity_and_keep_the_map_private
pins byte-identical headers/packs, stripped versus debug labels/source text,
preserved authored messages and map creation/removal. tidec_release_names
runs skinned_test.c against explicitly stripped generated code on native/WASI,
retaining the existing SKINNED_HASH and all asset/snapshot checks. CLI artifact
checks and combined validation are recorded in cli-and-packages.md.

## Native debugging: pinned lines, Tide-code entry lines, plumbing without debug info (2026-10-26)

Line mode only (`codegen_options.line_directives`; `--no-line` output is
unchanged, checked over every game's source list): `pin_lines` repeats a
statement's `#line` before each of its code lines, so C's line counting can't
attribute them to the next Tide lines; `code_start` gives a Tide-code
function's signature and prologue its declaration's line; `TIDE_HELPER` is
`nodebug` (unless `TIDE_DEBUG_PLUMBING`) and Tide-code functions and their
prototypes use `TIDE_CODE` (`code_helper`). `--visualizers` writes
`<name>.natvis` and `<name>_lldb.py` (`debug_views_codegen.inc`), and gives
list locals and by-value list parameters a struct of their own per element
type, read as `<name>.list` (`typed_list_local`, `typed_list_param`).
Contracts, tests and gaps: `notes/debugging.md`, Typed list locals.

## Declaration-only package dependencies (2026-10-25)

The inherited --declarations filter removed package functions/shaders before
checking package field types/defaults. A real Render3D consumer failed with six
errors for Lit, Deform and the StandardUV/StandardCoverage/StandardSurface
callbacks. The filter now retains package functions/shaders like builtins;
all nonbuiltin systems/views/handlers and the game's own functions/shaders are
still excluded before checking. The change is only compile.c's existing filter.
Normal compilation, package body checking, asset imports and defaults are
unchanged. There are no checker flags, signature stubs or substituted values.
Retained package draw helpers can plan/emit GPU shaders; the Unity caller already
skips publishing shaders for this fallback. Game-defined shader/callback field
dependencies remain an existing limitation rather than a new mode contract.

tidec_declarations_only uses the real Render3D sources with incomplete game code,
checks every package component and concrete callback dependency, and syntax-checks
the generated C17 with the configured clang/target. It also pins package shader
planning and ordinary missing-asset and invalid-package-body rejection. The
existing data-error/header/game-code exclusion probes remain. The focused native
tidec build and tidec_declarations_only pass (1/1; 1.14 s), including strict C17
syntax with the configured clang. No generated program or GPU work ran here;
the final full native/web debug builds and suites now pass, including the
web-target C probe: 2,800 native and 2,696 web enabled CTests. The original
disabled fixture remains disabled. Independent correction review is clean.

## Checked skinned asset references (2026-10-25)

The owner approved Asset<SkinnedMesh<V>> alongside static Asset<Mesh<V>>.
The existing hidden declaration identity, expected-type conversions, aliases,
equality, snapshots and serialization remain unchanged. Eligibility and Value
typing share compiler-private type helpers; matching inferred skinned imports
uses existing skinned assignment guarantees. Value exposes the declared model
type, without forwarding inferred catalog names. Generated resolvers return
the current global's three original pack handles in that type, acquiring no
owned model storage and preserving current palette proof and imported LODs.
Ordinary assignment of the resulting model still follows existing ownership.
Server selection retains the complete matching dynamic resolver domain and
vertex-default dependencies. Existing worker live-asset/value restrictions apply.
No engine function, runtime API, pack kind or model representation is added.

Source-prepared coverage: skinned_asset_references (conversion/aliases, prefab,
match/local placement, identity/evaluation order, dynamic catalogs, snapshots,
packed state, unknown IDs, never-loaded globals, matching reload, rejected missing
entries/changed typed geometry, palette memo and imported LOD preservation); the asset-free reference fixture
also resolves a skinned Value. New diagnostic fixtures preserve borrowed,
static/skinned and vertex mismatch, read-only and ordering restrictions plus
worker direct/nested/helper rejection. asset_usage adds dynamic server retention;
the LSP case checks the reference and dynamic Value/catalog chain. User assets,
animation docs and the decided/provisional spec are updated.

Native/web debug builds and the Asset E2E pass after correcting its deferred
local Spawn expectation. The full configured native run had one new diagnostic
fixture reaching the older list-element-copy error before its expected Value
error; assigning Value directly, as the static reference test does, fixes that
fixture and its targeted check passes. Independent Asset review is clean.

Actual-unload follow-up (2026-10-25): Value keeps a named
asset global's borrowed lifetime, as the declared static Asset contract does.
`tide_pack_unload` releases the region/proofs without clearing generated globals;
it does not promise that a known reference becomes a default model or that stale
typed lists support Count. The added E2E avoids stale typed-list dereferences,
compares checked skinned catalog/direct draw behavior with the named asset,
pins identity and unchanged match hashes, and restores catalog/packed palette/LOD
paths after reload. A second draw list captures while loaded and prepares only
after unload; its logical geometry, instance/uniform packets and palette/influence
bytes must equal the list prepared before unload. Existing low-level tests keep
ownership of palette arithmetic. skinned_asset_reference_erased_catalog rejects
`.Value.animations.move` even when the referenced asset declares Move: plain Value
exposes the declared dynamic catalog. No compiler/runtime changes or new engine
entry point are needed. These follow-up E2E and catalog diagnostics pass on
native and WASI. Combined renderer/suite results are in render3d.md; no separate
client/server SimulationID parity fixture was added for this reference subtype.

## Statically Raw Texture fields (2026-10-25)

Owner-approved extension of [Raw] to Texture fields, following raw grids.
Field initializers, defaults and assignments accept direct Raw assets/Texture
fields/Color grids or default, including aliases and attached local state.
Shared post-checking validates complete destination expressions, so switch arms
cannot bypass the role requirement. Raw Texture reads join the existing deferred
use check; size, destinations and read-only GPU helper source substitutions are
permitted. Unannotated scalar storage, returns, CPU/mut/out arguments and direct
draws retain the escape diagnostic. Selected overload conversions now apply the
same Raw-grid rule as ordinary calls. Whole structs retain declared field roles;
no new type, C storage, runtime bit or ABI is introduced. Shader/capture, reload
and focused validation contracts are in shaders.md, textures.md and hot-reload.md.
Editor Raw help and its existing protocol regression cover the extension.

## Repeated query loops and attached defaults (2026-10-25)

Render3D material integration exposed an unused generated const when one
foreach reads only match fields and a later foreach of the same query forwards
the component to an attached-local helper. The query's existing shared read
analysis supplies the default local part to both loops. Each declaration now
gets the generator's ordinary `(void)` marker, retaining its scope, initialization
and attached lookup behavior under strict C17 warnings as errors. No runtime,
capability, match layout or language/API change is introduced. The added
query_local_fields case exercises both loops, nonallocating declared defaults,
current attached values after writes and unchanged match hashes. Its complete
12-case native E2E and the existing query safety fixture pass within the 15
focused native compiler checks recorded in shaders.md. Full native/web validation
remains for the combined integration.

## Transform correction defaults (2026-10-25)

After the measured comparison in notes/benchmarks.md, the owner approved making
position and rotation smoothing built-in Transform defaults. Its synthesized
localPosition/localRotation fields now carry the existing view_correction roles
1/2; localScale stays ordinary interpolation. This reuses the generated
correction/decay/Snap/reset paths without introducing a runtime entry point or
changing match storage or the algorithm. Generated local state gains the usual
transient correction table, and match entities keep the existing birth metadata
used by tagged components. No source attributes are injected into note_position:
explicit game and package positions still precede the existing hierarchy-root Transform fallback,
and a Transform in a 2D sharded game does not introduce a conflicting 3D position.
Local bindings remain current and verified bindings bypass prediction errors.

World.LocalToWorld, ParentToWorld and World.Get retain their stored-state
contract. Transform.position reads the presented receiver's localPosition with
stored ancestors, as before; this does not implement hierarchy presentation
interpolation or continuous reparenting. An intentional reparent plus Snap clears
the child's error through the ordinary mechanism. Transform retains its existing
40-byte TRS layout, simulation values, snapshot/packing and hash behavior.

Three transforms E2E cases cover correction continuity and 75 ms decay of
position/quaternion, untouched scale, zero-error/shortest-path tick interpolation,
confirmed/local bindings, hierarchy-property versus stored-query reads,
reparent/Snap/reset, transient local packing and immutable world hashes. An AST
regression pins both roles and preservation of explicit 2D shard positions. The
benchmark's real Transform control now follows the tagged default. New rows mark
transform_defaults, while the analyzer continues accepting historical untagged
control rows; the saved pre-default measurements and identities stay unchanged.

Validation: warning-free full native/web debug builds. All 2,749 enabled engine
native checks pass, and the engine-only web suite passes all 2,645 enabled checks
(512.73 s), including WebGL/D3D11/WebGPU. Both retain the existing disabled
MicroDuck right-turn case. The transforms and real-Transform benchmark targets
also pass optimized native/WASI checks (six CTests). The final benchmark metadata
adjustment passes all 16 native/web debug benchmark checks, and its analyzer
validates the historical 24-process/288-row evidence in an ignored scratch copy.
The production docs build passes. Existing simulation/math/random pins are
unchanged. Clang 23.1.2, Node 24.22.1, pinned WASI SDK 24; no Vulkan validation
layer, other OS, Android, MinGW, sanitizer or manual CI validation is claimed.

The initial cached native configuration also included private prototypes:
2,760/2,761 enabled checks pass (315.41 s); only Cracked's pre-existing match pin
fails, at bf53c0610c47764e. All 2,749 engine test names are independently matched
to passing results. A baseline compiler built here from df9c397b's check.c and
the otherwise unchanged compiler objects generates byte-identical Cracked
game.h/game_pack.c and identical game.c after normalizing only its emitted
output filename in debug line directives. This change has no effect on that
failure; no prototype or pin is edited. Both debug caches now exclude external
prototypes, and the final web suite is engine-only.

## Constant-size component loads and typed asset equality (2026-10-25)

These are separate compiler changes during the Render3D CPU recording work.
Entity component loads now emit the existing gather convention's fixed-size
`memcpy` per lane through inline `tide_table_get`, replacing the generic gather
call inside private generated `tide_load_<Component>` helpers. Canonical layout
still supplies the lane width, byte offsets and padding, and the existing table
descriptor supplies chunk/row addressing. Match/local placement, entity-generation
and sparse-presence checks, missing-value behavior, copies and current-page reads
are unchanged. Empty components keep their existing one-byte C representation.
Stores, runtime functions/interfaces, storage and deterministic arithmetic are
unchanged. There is no retained pointer or cache. `component_loads` covers 1/2/4
byte lanes, exact padded layouts, aliases, second-chunk match/local rows, current
replacement pages with an immutable snapshot, tags and absent/stale entities or
components. Its generated-C check also rejects a return to generic entity loads.
Existing world_functions/world_set_read/world_set_mut, sparse, rows, transforms
and type_aliases retain broader semantic coverage.

The owner separately approved typed asset identity equality. `==`/`!=` accept
the same canonical Asset<Mesh<V>> type and compare its existing stable identity;
the hidden field remains hidden. Existing contextual named-asset/default
conversions apply, with no new implicit conversions, ordering, cross-vertex-type
comparison, runtime call or worker/GPU capability. Known-reference bool folding
uses declaration identity (collisions remain compile errors), including empty
reference constants. Ordinary ordered operands preserve once-only evaluation and
snapshots beside writes. asset_references and alias_assets cover same/different
names, equal geometry under different names, aliases/helpers/defaults, constant
folding, side-effect order, unknown received identities through packed state and
changed geometry on reload. Diagnostics pin ordering, incompatible vertex types
and borrowed mesh comparison. The provisional checked-reference spec and asset
guide describe the approved behavior.

Final compiler validation: warning-free full native/web debug builds; all 2,726
enabled native CTests pass (181.02 s), as do all 2,622 enabled web CTests
(572.99 s). The production docs build passes. The earlier 14 focused native
checks also pass, including generated-C loads, equality diagnostics and existing
hidden-field/borrowed-value/worker boundaries. Final independent compiler review
is clean; compiler source did not change after the full suites. Web validation
uses the existing SDK 34 cache rather than pinned SDK 24. Standalone spirv-val,
Vulkan validation layers, other operating systems, mobile and sanitizer coverage
remain unavailable on this machine. The later package-only zero-view clip
completion passes nine targeted native checks (6.81 s), eleven web checks
(93.89 s), including WebGL/D3D11/WebGPU, and both optimized native Vulkan/OpenGL
quick checks (1.45 s). Its final state review is clean; no compiler changed or
full suite rerun was needed for that package completion. No performance result
is claimed here; no runtime source changed.

## Scoped GUI offset writeback (2026-10-25)

The owner's next GUI priorities introduce GUI_SCROLL lowering, without changing
general language semantics. Its two arguments are staged in written order;
mutable-path indices are frozen once. The active runtime receives only a C
local offset. gen_open.after adds ordinary checked assignment after close,
including return/break/continue cleanup. Existing list/map/grid/array assignment
lowering resolves current storage and refuses removed list indices. No game-heap
pointer survives the body. Shared builtin signatures expose Rect overloads,
Scroll and FocusNext/ClearFocus. Full contracts and tests: notes/gui.md.

## Started task handles and worker controls (2026-10-25)

The owner approved calls returning started handles, `rebuild.Cancel()` and
`await build`, consistently for async functions and workers. Declarations keep
completion types. Match/local placement uses Task<T>/LocalTask<T>, with void
forms Task/LocalTask and complete `Task<T fails E>` result spelling. Copies
share one operation and repeated awaits receive value copies. Cancellation
propagates to the cancelled operation's waiters; cancelling one waiter leaves
other consumers intact. Unused directly awaited workers can be abandoned.
Compatible local save/reload must preserve surviving logical handles.

The implementation uses opaque 16-byte identities, world-owned
slot registries and typed completion tables. Generational lookup validates the
operation's code, row and identity, and old/default handles cannot alias new
operations. Ordinary async starts retain fire-and-forget; worker adapters are
rooted by their consumers. Iterative tracing follows handles in world values,
active frames and cached results, reclaims unreachable result cycles and trims
dead registry tails. Hidden handle-bearing frame slots that leave scope are
released at suspension. Repeated awaits copy ordinary values independently.

Calls of Wait, Storage.Flush, Web.Fetch and request.Send also produce handles
through private checked async entries. Source metadata preserves their authored
editor/identity occurrences. Task result arguments retain optionality and the
complete fails type. World-neutral async bodies defer handle placement until
their own world is settled; helpers with explicit LocalTask returns retain that
capability. All handle C aliases share one fixed representation, with source
types remaining invariant.

Task passes resolve already-waiting dependencies before their continuations
using an iterative walk over start-ordered due rows. Generated thread-local
execution context carries cancellation through directly awaited children and
synchronous helpers, and is saved/restored around independent starts. No native
callback, pointer or execution context enters match or saved local state.
Frame-layout fingerprints now include nested container, enum and result shapes.
No public cancellation outcome or WhenAll API was approved; bare match workers
stay reserved.

Focused native task_handles (ten cases), worker_handles (six deferred-provider
cases), IO and fetch checks pass. Coverage includes shared cancellation, repeated
failable/list values, stale identity reuse, result cycles, 128 bursts with stable
heap use, match snapshots/packed state, local saves, inferred placement, engine
timers and self-cancellation through helpers while an independent task survives.
The new LSP case passes, as do all 290 shared grammar checks. The first
broad native build found the shard handoff's positional tide_due initializer;
it now uses named members after the private scheduling record grew.

The owner deferred distributed match handles to a separate pass. Sharded games
now reject first-class match handle use with an explicit diagnostic; local
handles/workers and existing directly awaited/discarded match async calls remain
supported, with a positive sharded local-worker fixture. Per-recipient visibility
treats tasks as authoritative server work: private registries, waiting arguments
and cached results are omitted from projection/schema. Published handles are
stale where their operation is absent; projected clients cannot start retained
match operations. task_visibility checks privacy markers, hashes, repair and
absence of identity aliasing.

The same pass replaces worker ticket list scans with a hash index and targeted
retirement, adds provisional admission/transfer limits and frame-thread worker
profiling, and adds generated cooperative safe points.
Focused worker/runtime/one-slot/nested-await/grid restoration checks
pass. A frame-release audit also found that compiler-private captured
grid slots need explicit grid release; that correction is part of this pass.

Actual layout migration preserves running/completed handles and makes handles
to dropped tables harmless. Nested same-sized result changes invalidate both
active/cached fingerprints. Declared handle types keep their world's serial
registry even if a reload removes every producer, preventing later identity
reuse. An attached-field regression keeps a worker result reachable only
through a component's local fields. Starting its consumer exposed an existing
gen_entity_copies bug: local callers must not store/reload read-only presentation
copies of match components merely because their attached fields are mutable.
Local fields remain accessed in place; no async attached-field capability is
introduced.

Validation before dev integration: both complete Windows debug builds are
warning-free. Full suites cover 2,661 enabled native checks (215.87 s) and
2,556 enabled web checks (402.28 s), including Vulkan/OpenGL, WebGL/D3D11/WebGPU,
browser rooms/migration, threaded workers and unchanged deterministic pins.
Two native/one web failures were obsolete immediate-await expectations in LSP
and Fetch diagnostics; they now check started handles and the actionable
await-before-unwrapping diagnostic. After those corrections and the attached
boundary fix, all 44 affected native and 42 web checks pass. The production
docs build passes. Both suites retain the existing disabled MicroDuck
right-turn case. Clang is 23.1.2, Node 24.22.1, TIDE_EXTERNAL_DIRS is empty,
and hidden/muted test safeguards remain enabled. Vulkan validation-layer,
other OS, Android, MinGW and sanitizer coverage remain CI work. No CI was
dispatched. Clean paired performance measurements and dev integration remain
pending; no timing claim is made while the shared gate sees other builds.

Dev integration through 1a1e4f7f/259e7a54 retains incoming aliases, custom GUI
composition and shader/Earth work. Scope cleanup now preserves both owned worker
temporaries and reverse-order GUI/Draw restoration on each captured draw list.
The incoming has_local match-copy guard is retained. Task aliases exercise
canonical local and failable match handles; task_layout also requires a
producer-free declaration to retain its serial registry. The JetBrains grammar
snapshot includes both incoming aliases and task types.

Both refreshed complete debug builds pass. All 2,626 enabled web tests pass
(614.90 s); the 2,731 enabled native run (342.39 s) found only an editor test
PID-file race. Its child now writes a terminated PID line and the reader waits
for that complete line within the same three-second bound; the rebuilt editor
Play check passes. No production editor behavior or timeout was changed.
All task/worker/alias/GUI, deterministic and browser/GPU checks pass.
The merged production docs build and all 299 shared grammar checks pass.
The pre-existing disabled MicroDuck right-turn test and unavailable platform
coverage above remain unchanged. No extra CI run was dispatched.

The first quiet-gated 24-row voxel comparison is retained, including adverse
small/fallback results. It motivated removing redundant per-statement checks
from pure worker bodies, while retaining loop/body/helper safe points and
statement checks in async tasks and their synchronous helper chains.
The final frozen 24-row batch passed the unchanged guard after one timeout
amid other checkout CTests; all rows validate and both binary identities match
the manifest. Large-burst copying stalls improve substantially, with mixed
small-burst/contention tradeoffs. Full methodology, both raw batches and
limitations are in notes/benchmarks.md and bench/results/worker-controls/.
No deterministic expectation, guard or disabled test was weakened.

## Transparent type aliases (2026-10-24)

Owner-approved general language feature: `using Name = Type;` declares a
namespace-scoped name for a closed type. An alias is shared across that
namespace's files and imported/qualified like ordinary types. It can appear
among declarations, including inside namespace blocks; file-scoped namespace
headers and namespace imports precede aliases, as other declarations. The target
reads names in the alias's own declaration scope, supports ordinary forward types and other aliases,
and is checked even when unused. Generic alias declarations are not supported.

DECL_ALIAS retains the authored alias_ref, canonical alias_type and resolving
state for cycle diagnostics. Uses resolve the same underlying type in their
ordinary placement, preserving numeric conversions, overload identity,
component IDs/capabilities, local/resource restrictions and container ownership.
There is no generated alias type, new runtime function, layout or ABI. Primitive
constructors and static APIs, struct/component literals, enum members/conversion
and byte/int backing aliases, arrays/optionals, Func signatures, configured
shader stages and Asset<Mesh<V>> use the same existing checked paths. Authored
type_ref.alias and expr.type_alias remain separate for navigation and rename.
The outline reports an alias with its canonical target. Editor contracts are
in notes/editors.md; decided syntax/semantics are in docs/spec.md and the
namespaces/types user pages.

Asset classification now inspects resolved types instead of the written
Mesh/List/Map syntax, including aliased element/key types and qualified package
alias chains. Singular bytes remain distinct from byte-file collections;
existing invalid-asset diagnostics, pack kinds/importers and borrowing rules
are retained. Shader alias literals require the same function bindings as
their stages; a qualified stage resolves Func aliases in its own namespace.

Coverage: type_aliases exercises primitives and numeric/static operations,
canonical ECS/query/World access, arrays/optional/list/map/set values,
forward/declaration-scope name binding, Func captures/mut arguments and configured
stages. alias_assets checks packaged Mesh aliases, singular/list/map imports,
borrowed helpers, Asset references, snapshot/pack roundtrips and reload.
Diagnostic fixtures cover cycles through several type forms, duplicate names
and canonical overloads, invalid/open targets, missing shader bindings and the
underlying mesh/resource/callable restrictions.

Scoped validation: both native E2E targets and 67 selected alias/asset checks
pass. The complete 1,999-test pre-existing compiler diagnostic run found only
three asset wording regressions; their original messages were restored and
their checks pass. Grammar passes 290 cases. All 256 native LSP cases pass,
including five alias protocol cases. The foreign-stage/missing-binding and
aliased Random/grid-constructor regressions
pass in the selected checks. Final full integration results are below.
No determinism expectation was changed.

Independent review found and corrected canonical cache initialization for
forward aliases reached from Func signatures, optional aliases bypassing
field/function restrictions, composite aliases reaching ECS component fallback,
aliased enum backing during forward constant folding, container aliases escaping
constant-type checks, and enum aliases in Stage/Channel/Filter/Wrap attributes.
Enum storage also resolves lazily before a conversion: an array bound evaluated
while initially resolving aliases must use the canonical backing width before
the ordinary enum prepass. alias_canonical_array checks matching int[2] alias
and field identities with the backing alias declared before or after the array.
Dedicated regressions cover each; source occurrence identity also covers
qualified constructors, World type arguments, bare component names and aliased
enum attributes. The existing header-order rule is pinned for aliases too.
Two nested-optional alias diagnostics preserve the existing prohibition on a
T? holding another T? and pass in the final selected checks.

Final integration after the GUI/local-worker merge: full warning-free native/web
debug builds and CTest suites pass (2716 native, 2611 web enabled tests, with the
unchanged disabled Microduck right-turn fixture). The production docs build and
live Render3D browser example
pass; its Mesh3D asset alias is exercised on Vulkan/OpenGL/WebGL/D3D11/WebGPU.
The aliased-stage consumer also passes six FXC /WX compilations across three
Unity APIs and both stages. Web uses the existing SDK 34 cache rather than
the pinned SDK 24 toolchain; remaining platform coverage is in render3d.md.

Separate existing gap: a used Func with fixed-array arguments has a generated-C
type-emission failure even without aliases. This task preserves that boundary;
alias_canonical_array checks canonical array identity through outline output.

## Alias and local-worker merge boundary (2026-10-25)

The merge retains canonical alias types at worker boundaries and both editor
and grammar paths. Owned-value restrictions still inspect the underlying type,
including nested callable/shader bindings, resources and worlds. Readonly grid
input snapshots follow the later Local worker audit contract below.

The integration audit found that reading an Asset<Mesh<V>> reference's Value
was not recognized as a live-asset borrow. The merged worker_invalid_expr retains
the asset_ref_value check alongside BIND_ASSET in the incoming complete AST walk.
Asset handles remain refused recursively at worker boundaries.
worker_asset_reference pins the direct read and
worker_alias_asset_reference pins aliases plus helper forwarding. This is a
compiler-only correction with no runtime or ABI change. Both negative fixtures
pass in the combined native/web suites.

The mixed Render3D/worker consumer exposed task-start component synchronization
writing through a view's readonly match world and reloading its presented match
values. gen_entity_copies now leaves match component copies intact in local
execution, while retaining match-side and local-world component flush/refresh.
Attached local fields continue through their existing separate publication path.
The local_workers regression starts an awaiting task after an attached-field
write, preserves the blended numeric match value across that start, and checks
the attached result plus unchanged current/previous match hashes. This changes
only compiler emission; there is no const cast, runtime API or ABI change.
Focused native builds pass, with all 7 local_workers and 5 function_acts checks.
The reported Render3D mixed consumer regenerates and passes strict C17 syntax
checking with warnings as errors. Independent review cleared both merge fixes.
Initial combined warning-free full native/web builds and all 2700/2595 enabled
CTests pass (520.36 s / 783.59 s), retaining the existing disabled Microduck case.
The production docs build, live Render3D WebGL example, 257 native LSP tests
and 293 shared grammar tests pass. Toolchain limitations remain as recorded
above and in render3d.md; no runtime interface or determinism pin changed.

The subsequent origin/dev merge through a6ed9bfd retains custom GUI composition,
the broader worker asset walk, owned readonly grid snapshots and both sets of
notes. The readonly match-copy guard in gen_entity_copies and the attached-field,
blended-value/hash regression survive the automatic merge. This conflict
resolution changes no runtime code or design. Independent merge review is clean.
Refreshed warning-free full native/web builds and all 2716/2611 enabled CTests
pass (298.33 s / 539.43 s), with the existing disabled Microduck case unchanged.
The refreshed production docs build and live Render3D example, all 257 native
LSP tests and all 295 shared grammar tests pass. The web build retains the
existing SDK 34 cache and the platform-coverage limits recorded in render3d.md.

## Custom GUI composition (2026-10-24)

The owner delegated GUI implementation/API choices with performance first.
`GUI.Draw`, `GUI.Key` and `GUILayout.Reserve` use the shared builtin catalog.
GUI_KEY supplies an unsalted source seed; runtime scopes compose the data key.
GUI_DRAW lexically redirects the implicit Draw list, including helper calls.
Draw settings capture their original list; reverse-order early-exit cleanup
restores both lists across GUI.Draw. UI code is never replayed for layout.
GUIControl adds pointer edges/cancellation and a float2 position; its generated
adapter leaves explicit padding zeroed. Contracts, tests, validation and remaining
GUI work: `notes/gui.md`, Custom control composition.

## Local worker audit (2026-10-24)

The gap pass closes live-asset access through loop offset expressions, increment
targets and Asset<Mesh<V>> handles. The worker's AST walk includes loop by/offset
operands, step statements and drawing/skinning operands; asset-handle Value reads
are borrows even when no asset declaration is named. Asset handles are refused
recursively at input/result boundaries. The offset and two handle fixtures were
accepted by the previous checker and now receive the required errors; the step
fixture also pins the traversal. All 13 worker diagnostic fixtures pass locally.

Runtime abandonment skips queued calculations. Disposal first abandons every
item, then helps/drains the provider, so helping cannot start another calculation
whose group is also being disposed. A callback that already observed a live item
can finish privately; only provider-published completion permits release. No new
runtime API, language spelling or match behavior is introduced.

test_worker checks queued versus running/completed abandonment, provider-owned
item lifetime, once-only release and cancellation of all deferred/fallback work
on disposal. local_workers now awaits through an intermediate async function:
owner loss, restoration and retained reload traverse its nested worker frame.
Changing the source before pack/rebind still returns the child's saved arguments.
The three runtime and six typed lifecycle cases pass on native initially.
The platform job test also cancels a running background callback after its
started signal, checking that its private capture survives until provider
completion and is released once on the frame thread.

The owner then approved read-only Grid2<T>/Grid3<T> worker input snapshots,
preserving the restrictions on grid locals/results. A private generated capture
helper copies the source directory and chunks into the job's input heap through
existing heap APIs, including packed images, bounded empty grids and open grids.
Inputs are copied before enqueueing and are never stored as live grid borrows in
task frames. Restored tasks recapture their current saved arguments/bindings.

Grid-reading helpers reachable from workers receive ordinary CPU bodies, using
worker_cpu call reachability and a separate transitive gpu_sampling flag. This
does not grant a normal view or match system permission to pass grids, and a
worker calling a sampling helper is still rejected. Await does not propagate a
worker's execution capabilities back to its local caller. Independent grid
foreach bodies use the existing planner over the private input snapshot; a
temporary handle slot keeps its parameter read-only. Reductions stay ordered.
LSP completion retains CPU list operations when a worker calls a grid helper.

worker_grids checks local and match bounded/sparse/open/empty grids, both int edges, ordered
reductions, automatic foreach callbacks, list-parallel reads through a helper
chain, source mutation, packed asset replacement, restore and fallback/real-pool
execution, with unchanged match hashes during frames. Seven grid diagnostics preserve read-only, local/return, ordinary CPU
caller and GPU sampling restrictions. The owner requested proposals too: spec.md
records invocation priorities, structured task cancellation, cooperative
interruption and deterministic resumable match workers as unapproved proposals.
Worker-called helpers cannot use shader grid alias locals to evade the current
grid-local restriction. Automatic worker foreach loops are settled again after
transitive C effects are known, just like system loops; the two-helper C visit
probe checks serial row order across chunk boundaries.

Argument-order follow-up (2026-10-25): the new positional and nested-await grid
cases reproduced late capture. Worker awaits now own argument lowering instead
of having the outer ordering pass execute those arguments first. Calls with grid
inputs and effectful/waiting arguments capture every argument in written order.
Earlier grids enter private owned frame slots immediately, so later waits,
failure, owner loss and pack/restore use ordinary frame ownership. Slots are
released after dispatch captures its independent input. Pure calls retain the
single-copy path. Capture refreshes source/destination addresses after heap
allocation, including capture into the caller's local heap. worker_grids checks
positional/named order and restore during a later argument's await; worker_values
pins once-only positional/named scalar effects. No public grid local or runtime
API was added.

Final validation (2026-10-25): warning-free complete native/web debug builds;
all 2,648 native and 2,543 web enabled CTests pass, including the final argument
order/restoration cases, runtime cancellation stress, complete LSP executable,
native GPU and browser WebGL/D3D11/WebGPU checks. The existing disabled MicroDuck
right-turn test is unchanged. Production docs build and diff checks pass.
Windows, Clang 23.1.2, Node 24.22.1; external prototype directories remain disabled.
The checkout has no Vulkan validation layer. Other OSes, Android, MinGW and
sanitizers remain CI coverage; no workflow was manually dispatched. Match
determinism expectations are unchanged. No performance claim is derived from
these validation runs, which overlapped other agents' integration work.

## Local workers (2026-10-24)

Owner-approved direction and spelling: `local worker` functions, awaited from
local async code, with owned CPU inputs/results and existing loop rules.
Bare `worker` stays rejected for a future deterministic-match contract.
Implementation choices are distinguished from decisions in the spec's Tasks.
worker_check.inc/worker_codegen.inc extend the existing checker/codegen.

Calls decide an async caller's side as local and propagate through its normal
starters/awaited parents. Bodies run to completion without awaiting. Reachable
world/frame, rendering/audio, filesystem/network, live-asset, task-start and
implicit match-randomness access is rejected. C stays trusted. Boundaries accept
owned CPU values, including nested containers, plain fixed arrays and optional/
failable results; bindings, resources, queries, devices, grids, Actions and
mut/out parameters are refused. Overrides preserve worker execution kind.

Generated walkers fully materialize inputs, including packed lists, into a
private heap before dispatch. Each job also owns an output heap. The frame
acquires detached scratch results before releasing a completed job. Ephemeral
optional/failable strings own private bytes instead of caller scratch pointers.
Only integer tickets enter local task frames; restore/rebind clears them and
restarts pending calls. An owner disappearing abandons publication while the
group retains captures until callback completion. Reload/disposal drains jobs
before code unload.

Explicit parallel loops accept owned local plain-value lists. Output lists and
readonly captures are heap-backed before sharing, with the existing independent
step rules. List foreach/for order is unchanged. Automatic foreach analysis is
currently grid-only; workers do not take grids, so this does not extend that
analysis. Worker callback emission also closes list-cache patches before
gen_tasks switches output buffers; the otherwise-open patch caused a compiler
crash with worker loops plus multiple async functions.

Coverage: local_workers checks geometry/text ownership, discarded scratch and
changed sources, real pool execution, owner loss, saved local state and retained
rebind. worker_values checks nested text lists/maps, fixed arrays, optional
strings, failable strings and void. Negative fixtures cover bare/misused worker
declarations, match starts, mut inputs, bound values, frame helpers and assets.
Pool stress runs more jobs than threads, each with parallel work. LSP and shared
grammar pin hover/symbol/formatting/highlighting.

Validation: warning-free native/web debug builds, full suites passing 2,604
native and 2,499 web tests, with the existing disabled MicroDuck right-turn case
unchanged. Final test additions pass all 12 selected checks on each target,
including readonly worker captures, threaded optional/error values, all eight
worker diagnostics, the complete 250-case LSP executable natively and a served
browser frame running background/parallel work beside simulation. The shared
grammar passes 282 cases and the production docs build passes. Clang 23.1.2,
Node 24.22.1, Windows; native GPU/WebGL/D3D11/WebGPU checks pass. This checkout
has no Vulkan validation layer. Android, other OSes, MinGW and sanitizers remain
CI coverage; no CI workflow was dispatched. Existing determinism pins are intact.

Remaining: owned grids, priorities, public handles/explicit cancellation,
preemption and match workers. Existing async component/local-field restrictions
are unchanged: publication currently uses local singletons or local entities.

Integration with incoming callable/shader support retains both notes entries.
Callable and shader-binding structs are explicitly excluded at worker value
boundaries, including nested fields: they are local execution/rendering values,
outside the initial owned CPU-data contract. worker_callable pins the rejection.
Merged validation through origin/dev d90a787c: warning-free full native/web
debug builds and all 2,636 native and 2,531 web enabled tests pass (245.43 s /
425.05 s, four jobs), retaining the existing disabled MicroDuck case. This
includes incoming callable/Render3D checks and native/browser worker coverage.
All 286 shared grammar checks and the merged docs production build pass.

## Mutable callable arguments (2026-10-24)

Owner-approved: `Func<mut Vertex, void>` accepts a matching named function or
typed expression lambda, forwards the caller's writable storage through helpers
and generated dispatch, and leaves captures read-only. This applies to ordinary
CPU values and GPU-local values under existing access rules; no runtime or
backend interface changes. `out` callable parameters remain outside this change.

The parser records each Func argument's mut location in `type_ref.arg_mut` and
retains it in type text. `decl.call_mut` participates in signature interning,
generated type/dispatcher identities, target identity and overload selection.
Mode prefixes distinguish mutable slots in those identities. Inferred function values
retain their modes. The generated dispatcher's ordinary parameters carry
PARAM_MUT, so checking, ownership, evaluation order and C/GLSL/WGSL forwarding
reuse normal calls. The result cannot be mut. A default/unknown target performs
no writes. Lambda parameters now carry function_param, including mutable ones:
without it WGSL treated a forwarded mutable lambda argument as a value and
generated an invalid pointer-to-value copy. Captures are always PARAM_READ.

`e2e/mut_callables` checks scalar and field writes, forwarding, returned captured
lambdas, named/inferred targets, exact mode separation, multiple mutable aliases,
left-to-right reads beside writes, defaults and unchanged match hashes. Array
elements retain the ordinary take-out/change/put-back rule. Seven diagnostic
fixtures cover wrong modes, lambda modes, read-only arguments/captures and a mut
result. `e2e/gpu_functions` now deforms each SDF quad through distinct named or
captured mutable callbacks, with compensated centers keeping the same pixel
expectations; its frag also reads a nonvoid callback's result and changed argument.
Configured mutable vert bindings are exercised too. The smaller `shaders/mut_callables`
fixture pins GLSL/WGSL and joins available SPIR-V/HLSL validation.

Validation: full native debug passed all 2,605 enabled tests (165.28 s, four
jobs); full web debug passed all 2,501 (334.33 s, four jobs). Each retains the
existing disabled Microduck right-turn limitation. Native pixels passed on
Vulkan/OpenGL; web pixels passed on WebGL, ANGLE D3D11 and WebGPU. FXC validated
the mutable-callable golden; the complete 250-test language-server executable,
all 282 grammar tests and the docs production build passed. No determinism
expectations changed. Web uses the same ignored SDK 34 fallback described below;
pinned SDK 24 downloads and GitHub fetch still fail DNS resolution. There is no
standalone spirv-val or Vulkan validation layer on this machine.

Integration (2026-10-24): fetched and merged origin/dev through 85f14e4f after
GitHub DNS recovered. Compiler/editor code merged cleanly; the two top-of-file
notes conflicts retain both the callable entries and incoming editor/startup
entries. The merged full native debug suite passed 2,621 enabled tests (211.08 s)
and full web debug passed 2,515 (361.12 s), each at four jobs with the existing
disabled Microduck right-turn limitation. New editor/startup coverage and the
callable CPU/GPU probes pass together. The merged docs production build passed.
Web retained the local SDK 34 fallback above. No code corrections or additional
determinism expectation changes were required for integration.

## Callable values and configured GPU stages (2026-10-24)

Owner-approved foundation for separate `render3d` and future `render2d`
packages: typed function parameters in GPU code, helper forwarding, explicit
`Shade { distance = Circle }` bindings, local component storage, and heterogeneous
instance callbacks dispatched in one shader. No rendering package is implemented
here. Render3D's PBR, baked indirect lighting, probes, shadows and post-processing
remain the agreed direction, not implemented features.

`callable_types.inc` and `callable_check.inc` implement `Func<A..., R>` as private
ordinary structs containing a target tag and owned typed capture fields. Named
functions and typed expression lambdas populate a closed target set per resolved
signature. Generated ordinary dispatcher functions initialize a result, switch
over targets, and return once; this avoids ANGLE D3D11's X4000 on returns inside
switch cases. CPU and GPU use the same checked AST and normal call/effect/resource
analysis. There are no stored native function pointers, new runtime functions or
generated-C/runtime ABI changes.

The initial language spellings and restrictions are provisional in spec.md,
Callable shader values. Captures copy plain values at construction, including
numeric structs and fixed arrays; no stack borrow escapes. Resource/heap captures,
borrowed component/world/query/input context, nested lambdas and recursive capture
layouts are diagnosed. Explicit parameters and named assets retain their normal
GPU rules. Missing/unknown callable tags return the result's default. Configured
stages with invalid required tags skip submission. These values and their
collections are local-only, including through nested structs and attached fields.

A stage binding is a private struct associated with its declaration. Its public
type is the stage's name. Each function parameter reads its named binding field;
other stage parameters retain their existing source binding. Draw wrappers receive
binding values explicitly, separately from ordinary draw values and components.
The Mesh, Instanced, target, skinned and Blit paths share this machinery. Binding
factories evaluate once, in written draw-operand order. Callable and stage types
go through normal array wrapping; stored indexed stage values can be drawn.

Capture fields and named function tags have stable qualified identities for
ordinary local serialization/migration. Lambda identity also uses its containing
declaration and source location: moving one may invalidate old bindings, which
must then be reconstructed. Unknown identities never retarget arbitrary code.
Target identity collisions are diagnosed. Captures currently reserve fields per
target of a signature; compact overlapping payloads and static-target specialization
remain performance work. Existing GPU uniform/attribute limits apply.

Coverage: `e2e/gpu_functions` exercises exact overload selection, qualified function
references, inferred named functions, helper forwarding, returned closures,
capture-at-construction semantics, local/attached storage, local pack/unpack,
stored/returned/inline/indexed stage bindings, fixed arrays, custom vert plus frag,
Blit, zero-argument/void/default callables, skipped unconfigured stages, factory
evaluation order and unchanged match hashes. Four distinct SDF instances remain
one run. Nine GPU/CPU lambda capture variants force field-vector growth: earlier
callable literals resolve their stable field names during emission, rather than
losing initializers through stale arena-copy field pointers.
`shaders/callables` pins GLSL/WGSL and joins SPIR-V/HLSL validation. Eight diagnostic
fixtures cover invalid signatures, captures, placement and bindings. GPU pixels
and actual draw counts are checked by `platform/tests/gpu_functions.c` on native
and web; editor contracts are in editors.md.

Validation: full native debug passed 2,595 enabled tests (final run 169.29 s,
four jobs), and full web debug passed 2,492 (667.80 s). Each retains the existing
disabled Microduck right-turn limitation. The final array/indexed-binding changes
also passed all 13 scoped web checks after rebuilding the affected targets.
The docs build and all 280 shared grammar tests passed. Native pixels ran on
Vulkan and OpenGL; web pixels ran on WebGL, ANGLE D3D11 and WebGPU. FXC validated
the HLSL fixture. Standalone spirv-val and a Vulkan validation layer were absent.

GitHub DNS prevented downloading pinned WASI SDK 24. Web validation used an
ignored local toolchain file with the already-installed SDK 34 sysroot/builtins,
clang 23 and Node 24.22.1; all Tide tools/programs were built in this checkout.
The checked-in toolchain is unchanged; pinned-SDK-24 coverage remains unavailable
on this machine. External prototype directories were disabled for both presets.

## Inherited prefab values and selected startup (2026-10-24)

Owner-approved: matching nested `entity ExistingChild { Component { field =
value }; }` blocks override inherited descendant values per instance. Only
existing component fields may change; no inherited component/child additions,
removals, replacement or alternate base. Nested-instance roots retain ordinary
authored additions. prefab_check.inc merges matching blocks into the existing
composition without adding entities or changing reference scopes, defaults,
placement checks, complete-tree construction or root-first Spawned order.
Duplicate blocks/fields and unknown/type-invalid/empty/bare/new component
overrides are diagnosed. The native editor writes/reset these same value blocks.

The project may choose `settings { startScene = Qualified.Name; }`; CLI
`tide run/build <project> --scene Name` overrides that choice for compilation.
Absent selection keeps existing Main generation. Names select prefab or scene
declarations, never text/calls/initializers. CLI lookup has no source-file
namespace/using context. A selected prefab lowers through a checked private
Scene.Load factory, loading its authored root in match placement without a
wrapper or handwritten Main. Ordinary selected scenes retain defaults and
match/local placement. Normal lifecycle, views, input/camera, Session.Start()
default and empty-world fallback use the selection. Main source is untouched;
duplicate Main and invalid/duplicate persistent settings remain errors even
with an override. Startup enters simulation identity and asset-use analysis.
No generated-C/runtime API was introduced.

The native editor's Play uses private original-path source replacement and an
isolated cache to compile applied drafts, then the ordinary host; these private
flags are intentionally absent from public docs/help. Persistent startup is
written separately by Set startup. Authoring preview still skips gameplay
initialization. Current user docs/spec replace earlier Main-only and inherited
read-only statements; historical sections below describe their original builds.

Validation: full native/web debug builds pass; the engine/compiler/platform
checks, 249 LSP cases and all seven final editor CTests pass. Prefab coverage
includes deep overrides/defaults/references/lifecycle/entity counts on match and
local placement, plus twelve structural/value diagnostics. scene_startup pins
normal lifecycle, default Session.Start/fallback, snapshots/packing, source
identity/asset closure and CLI/persisted/overlay selection. Startup authoring
passes 18 source-preservation/namespace/conflict cases; the complete native UI
creation/extraction/instance loop and twelve inspector focus/undo regressions
pass. The production docs build passes. The unrelated external Cracked hash-pin
failure reproduces with the HEAD compiler, and optional external browser
playthroughs were not completed; details and remaining platform coverage are in
notes/editors.md. No expected deterministic result was changed.

Remaining: inherited structure edits, top-level variants, language-server entity
path refactors/completion, child-to-prefab-root path syntax, authored attached
local fields and automatic live-instance reconciliation. Authoring transactions
and extraction/reference limits are in notes/editors.md. CLI integration and
validation belong to notes/cli-and-packages.md.

## Shard attributes (2026-10-23)

`reach`, `[Position]` deciding where an entity is, `[Native]` and `[Together]` (which replaced `shardRange`, `[Partition]`, `[PerShard]`, `[Shared]`, `[Ghosts]`, `[GoesWith]` and `Shards.moves` the same day): rules, checks and generated code are in `notes/sharding.md`, The language side; the spec's Shards section has them as Provisional. `field` has `native` as its last member, so positional `field` initializers end in `false`.

## LookRotation of any length (2026-10-22)

Found by the BANKED prototype's first-person arm IK:
`quaternion.LookRotation(elbow - shoulder, up)` with a 0.29 m forward turned the
bone the wrong way and scaled it by 0.58. `tide_lookrotation_q` used `forward`
as the matrix's third column unnormalized, so any forward that wasn't unit
length built a matrix that was no rotation and Shepperd's method returned a
wrong, non-unit quaternion. The docs gave LookRotation no unit-length
requirement, and FromToRotation (2026-10-18) and Unity accept any length, so
it was a trap rather than a contract. A conventional completion under the
existing math maintenance; no signature, builtin or generated call changed.

- **Behavior (decided, spec and `docs/language/math.md`):** forward and up are
  normalized with FromTo's rescaling (`tide_fromto_unit_f3`), so finite nonzero
  vectors across the float range work. A zero or nonfinite forward gives
  identity. If `cross(unit(up), unit(forward))` has squared length below 1e-10
  (length 1e-5, Unity's `Vector3.kEpsilon`), which covers a zero or nonfinite
  up and one along forward either way, the result is
  `tide_fromto_q(float3(0, 0, 1), forward)`: Unity's own fallback
  (`Quaternion.LookRotation(Vector3.up)` is euler (270, 0, 0)), reusing
  FromTo's decided half-turn axis for forward = -z. Otherwise the side is
  normalized, up becomes `normalize(cross(f, side))` and the right column
  `cross(up, f)`, so the frame is orthonormal to rounding even when the first
  cross product is inexact (up within a few degrees of forward), and the
  quaternion is normalized. The threshold rather than exact zero also keeps
  GPUs that fuse the cross product's arithmetic on the CPU's branch.
- **Results change for every call,** unit inputs included, by the rescale and
  final normalization (a few ulps); no cross-platform pin includes
  LookRotation, and none changed. The previous parallel case returned the
  degenerate matrix's quaternion, which only the old test's "no NaN" accepted.
- **Tests:** `math_lookrotation_takes_any_length_and_keeps_its_frame` (the
  arm's 0.29 m case, lengths from subnormal to the float maximum, agreement with
  unit inputs, 10,000 random pairs at four scales checking a unit result,
  forward equal to normalized forward, up perpendicular, on up's side and in
  the plane of up and forward, and a frame 2e-5 off up outside the fallback);
  `math_lookrotation_without_a_side_turns_from_z_and_without_forward_is_identity`
  (zero/NaN/infinite forward give identity bits; up parallel, opposite, scaled,
  1e-6 off, zero, NaN, infinite and the float maximum each equal FromTo from
  +z bit for bit; straight up is Unity's (270, 0, 0)). The old parallel check in
  `math_normalize_gives_zero_for_what_has_no_direction` now also requires a unit
  result. GPU side and probes: `notes/shaders.md`. `compiler/tests/safety/math`
  still calls it with arbitrary values.

Validation: full native debug passed all 2,515 tests (Vulkan and OpenGL
probes included). The full web debug run passed 2,415 of 2,416; the one
failure was the new helper's X4000 on ANGLE D3D11, fixed with a single return,
after which the three web shader pixel tests (WebGL, WebGL on D3D11, WebGPU),
the golden/HLSL/SPIR-V checks, engine tests and math fixtures passed on both
native and web. Other platforms are CI's; no workflow was dispatched.

## Computed properties and attached component context (2026-10-21)

Owner-approved: user-defined C#-style get/set properties, with the engine using
the same facilities; world position on Transform; attached components can reach
their entity/world; performance is a requirement. The decided/provisional split
in docs/spec.md distinguishes that direction from the implementation spellings
and edge choices below.

Parser properties are separate from stored fields. Accessors are ordinary
methods with independent component-placement bodies. Reads lower to getter
calls; assignments lower to mut setter calls. `value` is an implicit read-only
setter argument. Getter-only and setter-only declarations work. Compound
assignment evaluates the receiver once, getter, RHS, then setter; numeric
increments retain the calculated value before a clamping setter runs. CPU and
GPU lowering agree. A returned property value cannot supply a writable subfield
or mut/out reference. Literals initialize stored fields. Accessors inherit normal
caller effects, scheduling, permissions, container ownership and GPU restrictions.

Component methods/accessors have contextual `world` and existing entity `this`.
Only direct component parameters/query bindings supply ownership; synchronous
forwarding retains it and explicit copies detach. A fixed-point pass requests
entity and world side arguments only for helper parameters that need them.
Ordinary field-only helpers keep their existing ABI. `local Transform` on an
ordinary helper selects local context; a value-only helper retains the existing
copy rules. Task component references derive context anew on resume. Verified
bindings retain their world through helper/query/Action forwarding. Recorded
match-event values retain identity but do not grant historical World access.
No pointer enters stored components, snapshots, journals or task frames.

A component method uses contextual world access or an explicit World parameter,
not both. Fields/parameters named world retain their existing shadowing. Structs
and singletons gain properties but no implicit entity/world. Setter permissions
follow mut-method permissions; match writes remain forbidden in views and local
state remains forbidden in the match.

Transform.position is parsed Tide accessor code, using public
World.ParentToWorld(this) and its current localPosition. ParentToWorld is a
generated hierarchy query, including retained visibility anchors when a parent
has been projected away. Ordinary roots/dead handles give identity. The setter
inverts that parent matrix and changes only localPosition. Nonfinite inputs,
singular matrices and nonfinite results leave it unchanged. Identity parent
matrices avoid inversion. Ancestors remain stored-state reads. Engine accessors
instantiate only when called, so unused properties introduce no hierarchy state.
Storage stays the three local TRS fields. No runtime export or cache was added.

properties exercises explicit/implicit accessors, getter-only/setter-only forms,
clamping prefix/postfix increments, compound order with C probes, checked array
paths (including nested fields and invalid indexes), list ownership/copies,
attached helper/query/Action forwarding, parent-relative conversion, in-flight
local writes, local/verified worlds, unchanged frame hashes, singular parents,
snapshot replay and packing. visibility_projection compares property positions
bit-for-bit with composed stored matrices at hidden hierarchy boundaries, while
retaining its existing hash pin. Nine negative fixtures cover invalid access,
detached context and view writes. The old query-this/helper-this error fixtures
now detach explicitly; their previous direct bindings are valid. Shader goldens
and the CPU/frag/vert PropertyProbe cover accessors and clamping increments.

Performance probe: Clang 23.1.2 -O3, no fast-math/FMA; generated game and baseline
compiled together, linked against this checkout's debug engine. Baseline C takes
the same bound Transform, checks its parent, returns localPosition at a root,
otherwise transforms it by the stored parent matrix. No visibility policy in
the probe. Two noinline wrappers keep call boundaries equal; inputs vary each
iteration. Minimum of five alternating warmed C/property runs, repeated reads
at depths 0/1/32/256 (1M/300K/30K/3K iterations per run). Native nanoseconds per
read, C/property: 11.08/11.83, 74.56/76.81, 2436.88/2426.05,
19112.60/19020.87. WASI with ordinary SIMD under Node 24.21.0:
16.83/17.45, 129.18/130.32, 3520.14/3501.62, 27780.27/27621.30.
Root overhead is below 1 ns in these runs; deeper differences approach noise.
These are compiler-abstraction comparisons, not release-engine end-to-end
benchmarks. Existing hierarchy traversal/scratch cost remains; no cache or
arithmetic reordering was used to improve the numbers.

Validation: complete warning-free native/web debug builds and both full suites
completed (2,465 native / 2,406 web). Their only initial failures were the three
obsolete this/query/World diagnostic expectations described above. Updated
negative cases and final container/Action/packing/recovery additions pass all
15 selected native and 14 selected web checks, including the full language-server
test executable. Existing determinism pins are unchanged. Native GPU, OpenGL,
WebGL/D3D11 and WebGPU tests pass; this machine has no Vulkan validation layer.
All 274 shared grammar tests and the production docs build pass. Android, other
operating systems and sanitizers remain CI coverage; no CI was dispatched.
Integration: merged origin/dev through 97848ffe. Source merged cleanly; both
notes retain the incoming entries. Rebuilt overlapping compiler/editor, hierarchy,
prefab, engine/stats and embedding targets; all 1,974 selected native and 1,970
selected web checks pass, including every compiler diagnostic, complete editor
tests and the new prefab duplicate-error fixture. CLI/server tools rebuild;
stdio, pipe, CLI unit and telemetry checks pass (4/4, telemetry repeated against
the rebuilt CLI). The merged docs production build passes. A final narrow
regression ensures a property called Interpolate stays a property rather than
being interpreted as the engine's method callback; properties pass again on
native/web after that guard. Existing actual Interpolate diagnostics retain
their callback rules.

## Names in other namespaces, and Unity's folder names (2026-10-21)

An unknown name's error lists the declarations of that exact name in other
namespaces, the first four and how many more (`other_namespaces_note` in
`check.c`, before the "did you mean" note, which it takes the place of): one
"there's 'A.B.X': write it so, or 'using' its namespace", several "there's
'A.X' and 'B.X': write the one you mean". `find_in` falls back to
`find_in_folders` for a name `UnityEngine.Prefabs`, `UnityEngine.Scenes` or
`UnityEngine.SceneContents` hasn't: the one declaration of that name in their
sub-namespaces, as tide unity names a project's prefabs and scenes by their
folders (`notes/unity.md`, Named by their folders). It scans the declarations,
on a miss in those three namespaces only. Test: `tidec_unity_folder_names`.

## A diagnostic is said once (2026-10-21)

The owner removed a field from a component and Unity's Console had each of the
three prefabs' and scene's "has no field" errors twice. A prefab's values are
checked on their own (`prefab_check_values(..., neutral)` in `check()`, so an
unused prefab's errors show in editors) and again at each Spawn or Load of it
(`check_prefab_spawn`), and each check said the same errors: a prefab spawned
in three places said them four times. `common.c` now keeps a 64-bit FNV hash
of each error, warning and info said since `diag_reset` (severity, file, line,
column, message: `said_before`) and drops one it said already, with its
notes and suggestions (`muted`, until the next diagnostic), and counts it as
no error of its own; tidels gets one too, through the same path. Messages are
formatted once (`message_of`, malloc'd past 1024 bytes, where the sink cut
them at 1024 before). A collision of two hashes would drop a real
diagnostic, which 64 bits make unlikely. A "has no field" error in a Unity
prefab or scene (its source's path ends in `.prefab` or `.unity`:
`unity_authored`) is neither: the value is left out of the literal, saying
nothing (owner, the same day: `notes/unity.md`, Fields the component no longer
has). Test:
`tidec_prefab_error_once` (`compiler/tests/prefab_error_once.cmake`: a
`.tprefab` spawned twice says the error once; the same text as a `.prefab`
builds, saying nothing of it).

## Word suggestions (2026-10-21)

The owner, of hints: "the better hints the better code". AI trials wrote
`keys.right` and `keys.left` and got no "did you mean", as no key is within two
edits; the script parser already guessed `leftShift` for `shift`. `suggestion`
(`compiler/src/common.h`) now also keeps the first candidate with the wrong name
as a whole word of it, ignoring case (`word_rank` in `common.c`). A word starts
the name, or starts at a capital, a digit or after a `_`, and ends at the name's
end, a capital, a digit or a `_`. A first word beats a later one: `up` is
`upArrow` rather than `pageUp`. Candidates of the same rank go by the order
they're offered, which for fields is declaration order: `right` is `rightArrow`
rather than `rightShift`. Wrong names under two characters get none.
`suggest_note` prefers a close name, unless it is shorter than the wrong one and
a word candidate exists (`up` is `upArrow`, not `u`). Every `suggest_note` caller
gets the fallback, and so does the editors' quick fix through the suggestion sink.
`suggest_close` alone (`tide add`'s package names) is unchanged. Tests:
`tidec_error_key_word_first`, `_later` and `_prefix_wins`.

## Scene filters: `with scene Arena` (2026-10-20)

Owner's spelling (`with` alone would change `event(Spawned) Setup(with Main)`,
which runs once, into every entity of Main); the rest is Provisional in the
spec's Scenes. Parser: after `with`/`without`, the word `scene` before a name
sets `param.scene`. Checker (`check_scene_filter`): the name must be a scene
component (a prefab or another kind says so), pushed to `decl.in_scenes` /
`out_scenes` (twice, or in and out, are errors), the param typed void with
`scene_of` the scene; a scene filter alone makes the system per-entity, over
the scene's side; a scene of the other side is an error. Override signatures
compare `scene`/`scene_of`, and print `with scene Arena`. Codegen
(`gen_scene_filters`): `tide_in_scene_<S>(entities, scene)` (alive, in an
archetype with S) and `tide_entity_in_scene_<S>(w, e)` (by the entity's row's
scene column) for each scene some code filters by. Rows: `scene_filtered`
makes `rows_filtered` true; `gen_row_filter` skips by `tide_scn[tide_i]`;
`gen_rows_count` counts passing rows by `tide_scenes` (from
`gen_rows_presence`), so chunks with none are skipped and all-pass chunks take
the unfiltered loop; C systems' run matcher includes it. Handlers: the per-row
dispatch through `gen_row_filter`, async handlers' task start, availability
listeners (`tide_available_<E>`) and heard events' listener bits
(`tide_hear_<E>`) by the target. A scene load sets the root's scene column to
itself, so the root counts, which the spec says. Also: the never-runs warning
notes `with scene` when a system needs a scene's component; a filter naming a
prefab says it's a prefab (`errors/system_filter_by_prefab`).

Tests: `e2e/scene_filters` (systems in and not in an arena, a scene filter
alone counting the arena's entities with its own, a Spawned handler, a
targeted event's match handler and async handler, views with both filters; a
local handler compiles), errors `scene_filter_not_a_scene`,
`scene_filter_in_and_out`, LSP `lsp_scene_filter_names_its_scene` (rename
reaches the filter, hover), and the grammar (`keyword.other.scene` right after
with/without, before a name).

## Map views (2026-10-20)

Owner-approved runtime use (runtime-ownership.md): every function body that
can index lists or maps declares, beside `tide_lc`, `tide_map_view tide_mv[n]`
and `tide_map_views_none(tide_mv, n)` (`declare_list_caches`, both counts
patched in by `close_list_caches`), a view for each map it reads or sets by
key, slotted by what names the map (`view_slot`, as `cache_slot`), so
`scores` and `seen` don't share one. `map_views` is on wherever `list_caches`
is, parallel loops' tasks included. Through it, `m[k]` calls
`tide_map%d_cget`, `m.Has` `_chas`, `m.Get` `_ctryget`, `m.TryGet(k, out v)`
`_ctryget_out`, a path into a value (`m[k].x`) `_cat`, and `m[k] = v` (not on
an element's slot) `_cset`. The plain helpers stay for the compiler's own
generated code (visibility, hierarchy, client state) and anywhere without
views, each now its `c` form with a view of its own. Only the views' handles
are set at entry; a view's other fields are read only once it's found
something. ecs.md, Map views across a function, has the runtime contract.

## Events in runs (2026-10-20)

Compiler-private, with no language, runtime-interface, layout or hash change
(measured in notes/benchmarks.md, Events, second round). A system whose whole
body is one batchable Send (`batch_event`, unchanged) used to reserve a
24-byte `tide_command` per row; it now records runs:

- `gen_sent_runs` (only in a game with such a system, `program_batches`):
  `TIDE_CMD_EVENTS`, last in the kinds' enum, `tide_sent_<Event>` (the target,
  then the value: 12 bytes for an `int` event), and `tide_sent_push_<Event>`,
  which pushes one queue item through `tide_queue_push`: the ordinary head
  (`id` the event, `depth` the system's `tide_chain`, `entity` null), the
  count at `TIDE_COMMAND_HEAD`, then the entries at `TIDE_SENT_AT`, as many
  as fit a queue page (`TIDE_SENT_MOST`, at least one). The chunk loop
  (`gen_chunk`, `rows_batched`) pushes a run per page's worth of rows and
  hands each row its entry (`tide_reserved` is a `tide_sent_<Event> *`; NULL
  in rows functions that filter, which send the ordinary way).
- `tide_apply_from` takes a run with `tide_apply_events`, which calls the
  event's `tide_dispatch_run_<Event>`: each entry in order, its handlers, then
  `tide_hear_<Event>` when the tick records, as `tide_apply_event` takes one
  event. The run's depth is the one each event had; what handlers record goes
  behind the whole queue as before.
- Events sent the ordinary way get a loop of the same kind (`event_runs`: the
  match's events that handlers or listeners take, not commands or events with
  text). `tide_apply_event` (match) takes the queue's place too and hands the
  item to `tide_dispatch_items_<Event>`, which counts the items right after it
  in its page with its head (size, kind, event, depth: a page's items are back
  to back, so that's `used` and the item's size, read before any is taken),
  takes them all in order and moves the place past them. A system's loop
  whose Send is in an `if` or a function, or a handler sending to many,
  records such items. What a handler records meanwhile goes after them, as
  before.
- Both loops are `gen_dispatch_each`'s, `noinline` so each has the registers
  to itself, and step from one event to the next by a count, not by reading
  where the next one is, so the lookups of many targets are in flight at once.
- Those events' dispatcher is split (`gen_dispatcher`, `split`): finding the
  target (`gen_dispatch_locate`) and `tide_dispatch_at_<Event>(w, target,
  loc, event)`, everything after it (`gen_dispatch_handlers`). Where one
  archetype takes the event (`dispatch_candidate`), the loop reads that
  table's count, page array and first handle once and finds each target by
  `index - first` checked against the row's handle, with two calls of
  `tide_dispatch_at`, so the found one knows its archetype; a miss (another
  archetype, a moved row, a gone or reused handle, the null target) takes
  `tide_entity_location`. That's sound because no handler moves an
  archetype's rows: spawns, adds, removes and destroys wait in the queue,
  and what a handler writes (its `mut` components, `World.Set`) changes lane
  pages, never the entity column or the page array. Other events' loops call
  `tide_dispatch_<Event>` for each.
- `tide_settle_item` settles a run's targets and entity fields, though a
  batched system never spawns, so its queue isn't settled.
  `tide_command_fits` doesn't list the kind: a run is only in the queue during
  the tick that sends it, never in a world's bytes, and one from bytes fails.
- Old and new tidec over every game's source list (`--no-line`, the
  simulation identity lines aside): 196 of 325 generate what they did, the
  129 whose match events handlers or listeners take have the loops.
  `tide_table_column_mut` (tide/table.h) no longer writes back a page pointer
  that didn't change, for every game.
- Tests: `compiler/tests/e2e/events_runs` (3,000 targets in two archetypes,
  5,000 shooters, six ticks: runs of three events, items of a fourth sent in
  an `if`, a sparse filter, an event whose handlers take two archetypes, the
  world as target, a Destroy queued before the shots, rows a removal moved,
  slots a handler's spawn took again, handlers that send and spawn, a local
  handler that hears the runs) against the same worked out in C, on one
  thread, through a pool that says it has four (each chunk's own queue) and
  from the world as bytes. Breaking the found check, the fallback or the
  items' count fails it. `events_batch` and `events_lookup` still pass.

## Empty scene shorthand (2026-10-20)

Owner-approved: `scene Name;` is a complete empty scene declaration equivalent
to `scene Name { }`, including `local scene` and declarations in namespaces.
Braces remain valid. Only scenes gain this shorthand; other data declarations
still require braces. `parse_data_decl` receives the scene flag before reading
the body and records the semicolon as the declaration's end. Checking, generated
types, startup and scene lifetime use the existing paths, with no runtime change.

The existing scenes_fallback and scenes_local E2E fixtures now exercise shorthand
match/local Main startup and reloading. lsp_empty_scene_declarations covers
namespaced loads, local scenes, hover/references/rename, outline/completion,
formatting/idempotence, declaration boundaries and missing-body diagnostics.
Shared grammar probes cover both spellings; the all-E2E grammar check recognizes
that a shorthand scene has no body. The spec and Scenes page document the rule.

Validation: warning-free native/web debug builds; all 2,477 native CTests
(including 36 Vulkan/OpenGL GPU checks) and all 2,383 web CTests (including
WebGL, D3D11 and 11 WebGPU checks) pass. The full LSP suite, all 268 grammar
cases, production docs build and diff check pass. One-off comparisons of match
fallback, local and namespaced scenes produce byte-identical generated C and
headers for braced/semicolon forms with --no-line; no determinism pin changed.
Clang 23.1.2, Node 24.21.0 and Chrome 155.0.8059.85 were used. Other OSes,
Android, MinGW and sanitizers were not run on this Windows machine; CI was
not dispatched.

## Performance pass: list writes and grid windows (2026-10-20)

Two compiler-private changes, no language or runtime-interface change (measured
in notes/benchmarks.md, Performance pass):

- A list type's cached write helpers (`tide_list<n>_cset`, `_cslot`) skip
  `tide_list_prepare` when the function's cache is writable for that same list
  and still holds (`CACHE_OWNS` in codegen.c, `tide_list_cached_at_mut`'s own
  test). Only `tide_list_cache_fill_mut` makes a cache writable, after the
  helper prepared the list; it never caches a scratch or pack list and refuses
  an asset descriptor, and preparing only ever acts by changing the list's
  handle, so it would change nothing. Every element a loop wrote used to pay
  two block lookups and an asset-registry check for it.
- A windowed parallel loop over a grid of one-cell blocks whose step writes
  `cells[at]` at the top of its body before anything can end it
  (`writes_own_cell`, `may_leave_step` in check.c: no return, fail, or
  continue/break of the step before it; `stmt.writes_own`) no longer copies
  its whole window into the copy the steps write: every cell put back is
  written. A tile where the grid has no chunk, whose blocks are checked first
  and may skip, still copies. `compiler/tests/e2e` grid fixtures and the
  safety suite cover the loops; versus_life and versus_sand pin the results.

## Building a game for another program: --embed (2026-10-20)

`codegen_options.embed` (`tidec --embed`, `tide_add_game(EMBED)`, `tide unity`)
writes the layout and `tide_game_embed` (`compiler/src/embed_codegen.inc`,
after `gen_layout`) into the `.c` alone, so the header and the game's hash are
the same as a plain build's (checked on three games). It holds: the view packet
writer, modeled on `tide_world_print`'s walk over every match archetype and
component (sparse presence included), blending each value with views'
`tide_prev_<C>`/`tide_blend_<C>` (the owned variant where a custom
interpolator reads the heap), owner flags from `Owner` against `Session.player`,
parents from `tide_parent_of` where the game has a hierarchy, component and
singleton local fields, and `TIDE_HELPER tide_embed_fix_<T>` turning text and
plain-element list fields into STRINGS handles (maps, sets, grids and lists of
heap-holding elements zeroed); command types' layouts appended after the
layout's types and a dispatcher onto `tide_local_send_<C>` with the target,
refusing a wrong size and commands holding text or lists; START by scene name
over `start_scenes` with defaults (text zeroed); tables of components,
singletons, local parts, whether each component is a scene's (`is_scene`),
commands, scenes, prefabs and non-plain fields (text,
list with element size and type, map, grid, entity); `schema`, through the
engine's `tide_schema_json`; and `defaults` (`tide_embed_defaults`), each kept
match component's `gen_value` with no inits, text and lists zeroed under a
scratch mark as START's are, which the schema writes as hex. Entity rows end
with `tide_entity_born`, and `entities_born` is true for any `--embed` build,
so every spawn there keeps it (notes/unity.md, Identity and pooling). A build
without `--embed` generates what it did.

Check: every one of the 324 source lists in a debug build generated with
`--embed` and compiled under `-Wall -Wextra -Wpedantic -Werror`; the first run
found an unused `out` (fix helpers of types with only maps/grids) and an unused
`place` (games with no component), both fixed. Runtime contract and tests:
`notes/standard-host.md`, `notes/runtime-ownership.md`.

**Events, text commands and command defaults for another program (2026-10-22, owner: "yeah I think that makes
sense"; `notes/unity.md`, Events, commands and singletons in C#).**
- **Taps.** With `--embed`, `add_embed_taps` (`compiler/src/compile.c`, after parsing, before checking) parses a
  source `<tide-embed-events>` of two local handlers for each of the game's own match events (not built in, local
  or a command): `local event(E heard) TideEmbedHeard<n>() { }` and its `verified` twin, flagged `decl.embed_tap`.
  So another program hears what the game's local handlers would, by their machinery: predicted and verified, once
  each under rollback, late joiners' arrivals, recorded text. `gen_heard` calls `tide_embed_heard_<E>(&event,
  verified, target, tick)` for a tap instead of its handler; `collect_heard_reads` marks a tap's event read whole,
  so its text and lists are recorded. `gen_embed_heard` (embed_codegen.inc, before `gen_heard`) keeps each heard
  event's record (a 32-byte header, then the value with its text and lists copied into the store's own STRINGS)
  in a static `tide_packet`, which the next view packet writes as its EVENTS section (the target's place among
  the packet's entities where it's the same entity) and empties; outside a match it's dropped. The outline leaves
  taps out, and the header's first line doesn't name their source.
- **The same game.** A tap must change neither the header nor `TIDE_SIMULATION_ID`, or Unity builds wouldn't play
  with other builds. The local state's event log (`tide_local.tide_heard`) is now there in any game declaring a
  match event of its own (`program_has_match_events`), tapped or not, so a game with events and no local handlers
  has it in every build (its plain header changed once, for that). `listener_wire` (`compiler/src/asset_usage.c`)
  leaves taps out: they hear only the game's own events, which no server journals to recipients. Checked: every
  one of the 330 source lists of a debug build gives the same header, but its first line, with `--embed` and
  without (`TIDE_SIMULATION_ID` included); before `listener_wire` left taps out, two visibility games differed.
- **Commands with text and lists.** `tide_embed_command` takes such a command's text and `List<byte>`s after its
  value as STRINGS lays them out (a count, `{offset, length}` entries, bytes), each field holding its entry's
  place + 1: `tide_embed_command_text` (UTF-8 checked, `tide_text_temp`) and `tide_embed_command_list`
  (`tide_list_from`), under a scratch mark; the command is then written into a scratch buffer and checked
  (`tide_write_command_<C>`, `tide_game_check_command`) before `tide_local_send_<C>`, so one too big says false
  rather than ending the program as local code's Send does.
- **Schema.** Commands' and tapped events' fields are in `tide_embed_fields` (by the schema's numbers, after the
  layout's types), so their text and lists say so; extra types are the commands and then the tapped events;
  `tide_embed_game.events` names the events; `defaults` gives commands' declared defaults too.
- Tests: `embed_heard_events` (each Ticked heard once as predicted and once confirmed, with its label and its
  entity's place), `embed_commands_and_scenes` (Rename's text and bytes, cut short, a missing entry, bad UTF-8),
  `embed_schema` (Ticked an event, listed after the commands), all in `platform/tests/embed.c`.

**Containers in the view packet (2026-10-22, owner: "lets bridge any gaps").** `gen_embed_packers` (embed_codegen.inc,
emitted by `gen_embed_heard` before `gen_heard`, so heard events use them) writes a packer for every list
(`tide_embed_list<n>`), map and set (`tide_embed_map<n>`) and grid type (`tide_embed_<shape>`) and every type's fix
(`tide_embed_fix_<T>`, prototypes first, as they call each other): `embed_fix_value` makes a value's heap fields the
packet's handles wherever they are, so a list's elements, a map's keys and values and a struct's fields can hold
text and containers in turn. A list of plain elements is `tide_packet_list`; others are copied into the scratch area,
fixed and written as one entry; a map walks `tide_map_next` in insertion order into count, keys (to 8 bytes),
values; a grid writes its directory's chunks as they are (`tide_grid_records`, `tide_grid_chunk_at`), so it costs
what it holds, with a 48-byte header (dims, cell, shifts, size, chunks); a grid of cells holding text is 0. The heard
events' store copies its STRINGS into each packet first (`tide_embed_heard_strings`), so their handles are the
packet's unchanged and nothing is remapped. `tide_packet_text`/`_list` start each entry from a multiple of 8
(`align_text` in `engine/src/embed_game.c`), so another language reads elements in place. Packet version 4. Test:
`embed_containers` (a singleton's `List<string>`, `List<Note>`, `Map<string, int>`, `Set<int>` and `Grid2<byte>`,
each read back as the header says), and Ticked's `List<string>` through `embed_heard_events`.

**The packet carries what's read (2026-11-19; notes/unity.md, The packet carries what Unity reads).** `gen_packet_view`
puts each component's block (its rows and values, and its local fields' block) and each singleton's (and its local
fields') inside `if (tide_packet_wants(out, <its layout type>))`, the host's set of what the other program reads
(`tide_packet.wanted`; NULL for everything, which is what the dev inspector's packets have). What isn't read costs that
test: no count pass, no blend, no heap fields packed into STRINGS. The entities' rows and parents are always written.
A tap (`tide_embed_heard_<E>`) returns before copying anything for an event that isn't read
(`tide_embed_heard_wants`, by the pointer and count the last `tide_embed_view` call was given), and the heard store is
dropped by `tide_embed_heard_taken`: set as a packet takes the records, acted on by the next tap or the next packet
that isn't `tide_packet.again`, so the same frame's packet can be written again with its events. The packet's format
and version are as they were: a section is there or it isn't, which readers already took.

For `tide unity --assets`: `compile_input.text` gives a file's text in place
of reading `path` (the CLI's Tide text of a Unity prefab or scene), and
`parse_file` treats paths ending `.prefab` and `.unity` as `.tprefab` files,
so they hold prefab declarations only (`notes/unity.md`, Authoring as built). A system's or view's parameter or filter naming a prefab (a Unity scene's too) says it's a prefab and how to filter its entities, rather than "unknown component" (`errors/system_filter_by_prefab`).

## Double Position correction smoothing (2026-10-20)

The owner requested [Position] on double coordinates. The checker now accepts
double and double2/3/4, alongside existing float types, while retaining the
match-only, no-arguments, Snap/conflict and custom-Interpolate restrictions.
Double matrices remain invalid; Rotation still accepts float radians/quaternion.

The existing generated correction path already stores the error in the field's
declared C type and performs subtraction, accumulation, application and decay
multiplication in that type. No numeric codegen or runtime helper was changed.
The float frame interpolation fraction and existing float exponential decay
coefficient widen for double arithmetic. The same 75 ms half-life and all float
behavior remain unchanged. Errors remain private local presentation state,
excluded from match hashes and local/match packing; snaps, identity changes,
confirmed removal and timeline replacement retain their existing reset rules.

Four double regressions extend view_corrections: all four scalar/vector sizes,
nested structs and Snap boundaries, component and singleton presentation,
billion-unit fractional offsets, fractional errors requiring binary64 precision,
ordinary movement and accumulated corrections, decay, zero-error interpolation,
two views, unchanged world hash/values/packed bytes and cache resets/lifetime.
The seven existing float/rotation regressions remain intact. New diagnostics pin
double matrix rejection and unchanged double Rotation rejection. LSP hover and
user docs/spec identify the newly accepted types.

Validation: full native debug passes 2,469/2,469, including 34 Vulkan/OpenGL
GPU tests; full web debug passes 2,378/2,378 (2,367 ordinary/WebGL and 11 WebGPU).
All 11 view_corrections cases pass native/WASI debug and optimized builds;
all 16 correction diagnostics and the full LSP suite, including double Position
hover, pass. Production docs build, all 268 shared grammar cases and the staged
diff check pass. No determinism pin changed. Debug uses clang 23.1.2 with Node
24.21.0 and Chrome 155.0.8059.85 for web; native optimized uses clang 18.1.8.
Linux, macOS, Android, MinGW and sanitizer coverage were not run on this Windows
machine; CI was not dispatched.

## Per-field Snap (2026-10-27)

The owner approved `field.Snap()`, spelled `f.since.Snap()`, on 2026-10-27: the
per-field counterpart of `entity.Snap()`, for a float reset along with an enum
(Banked and Parry: the new stance drawn with `since` blended backwards to 0, a
1.4 m pop in Parry's sword hand). Only the field skips blending, for the one
interval ending at the tick it snapped; the rest of the type blends. The edge
rules below are my picks, Provisional in `docs/spec.md` (Views and drawing).

Built compiler-only, no runtime change:

- `check_method` hands `Snap` on a field place to `check_field_snap`
  (`names_snapped_field`): an `E_MEMBER` with a `field`, or a `BIND_FIELD`
  name in a method. Entity-typed fields still snap their entity, singletons and
  components keep `check_snap`, and a struct's own `Snap` method wins.
- Refused, each with its own diagnostic (`errors/field_snap_*`): a struct's
  field (snap the component field holding it; a struct-typed field snaps the
  whole struct), types that don't blend, `[Snap]` fields, fields correction
  smoothing moves (`[Position]`/`[Rotation]`, or a struct holding one: snap the
  entity, which clears the error), types with a custom `Interpolate`, local
  state, views and local handlers, and the input's methods. Otherwise it is a
  write of the field: `check_writable` decides, so systems, match handlers,
  match tasks, and functions and mut methods passed it may call it (unlike
  `entity.Snap()`, which routines can't).
- The field gets `snap_counted`; after checking, `check_program` appends a
  hidden `int tide_snaps_<field>` per such field to its component or singleton
  (before a singleton's `tide_snaps`). Codegen increments it through the
  field's own address and `offsetof`, wrapping through uint32, and
  `gen_blend_fields` wraps that field's blend in
  `if (before->tide_snaps_<f> == v->tide_snaps_<f>)`. Every path calling
  `tide_blend_<C>` (view parameters, verified joins, query rows, singleton
  copies, correction smoothing's endpoint blends) inherits it. Fields never
  snapped generate exactly what they did.
- The counter is ordinary match data, so snapshots, rollback, packing and
  deltas, hashing, host migration, shard handoff and hot reload carry it. It
  changes the layout (and match compatibility) only of games that snap that
  field. Like the singleton's, embed descriptors list it as a field.
- Editors: completion offers `Snap` after a blending, non-`[Snap]`, uncorrected
  match field in systems, handlers and routines (`snaps_alone`,
  `changes_match`); hover has its own text (`FIELD_SNAP_DOC`).

Tests: `e2e/field_snap` (a timer reset in a mut method with its sibling
float2 blending, a struct-typed field, a singleton field, verified views and
view query rows at the jump and the next interval, the counter in snapshots and
the hash), eight error fixtures, and `lsp_snap`. Native debug: the new e2e,
blend, view_corrections, view_queries, every snap error fixture and tidels.
Web debug: field_snap and blend. The change is guarded to games that use it, so
full suites weren't run.

## Double math and matrix completion (2026-10-20)

The owner corrected the foundation's narrow scope: double trig and matrices
belong with double support. All existing component-wise Math functions now
accept doubles and double vectors, including Sin/Cos/Tan/Asin/Acos/Atan/Atan2,
Exp/Exp2/Log/Log2/Log10/Pow. double.PI/TAU/E provide binary64 constants without
changing existing Math constants. No old float arithmetic or pins change.

Double2x2/3x3/4x4 kinds are appended, eight-byte aligned, with columns,
row/column construction, identity, negation, addition/subtraction, scalar scaling,
Mul/Transpose/Inverse/Determinant, Transform/Rotate and double4x4 builders.
Matching float matrices widen implicitly and explicit constructors narrow per
component. Mixed matrix addition/subtraction retains double precision. TRS
accepts a double3x3 or the existing quaternion; quaternion construction widens
components before matrix arithmetic but cannot restore absent input precision.
The compiler walks double matrix columns for input/command repair and raw/delta
bits, interpolation and inspection. Other storage uses the existing flat value
paths. Layout metadata keeps matrices PLAIN as before: identical matrix types
survive reload; a precision/type change retains the new default.

engine/src/math64 vendors the portable non-FMA binary64 subset from musl 1.1.18
(Sun fdlibm/FreeBSD), separate from unchanged in-house float functions. Its source
and license notices, namespace/word-access adaptation and checksum are recorded
in that directory's README. Correct rounding for every input is not promised.
Tests compare 398 golden values generated independently with mpmath 1.3.0 at
400 decimal digits, within one binary64 ulp, and cover special values, huge-angle
reduction, subnormals and large-position matrix inverses. A new exact-result pin
is A8DEFF186244546C; the existing 8D8432D419DF4D83 pin is unchanged. E2E exercises
scalar/vector math, matrix builders/operators/conversions, command columns,
raw/delta input, repair, snapshots, recipient state and interpolation. Compiler
diagnostics, LSP column/constructor/math signatures and shared grammars cover
the language/tooling boundaries. Double noise, double quaternions and automatic
camera-relative rendering remain outside this work.

Validation: full native debug passes 2,467/2,467, including 34 GPU tests with
Vulkan validation/OpenGL; full web debug passes 2,376/2,376 (2,365 ordinary/WebGL
and 11 WebGPU). Both debug builds use clang 23.1.2; Node 24.21.0 and Chrome
155.0.8059.85 run web coverage. The eight focused double runtime tests and four
E2E cases pass native/WASI debug and optimized builds, with both bit pins
agreeing (native optimized also uses clang 18.1.8). The final optimized E2E
rerun includes mixed-precision rotation construction and default-overload cases.
All 398 reference cases pass within one binary64 ulp; regenerating the checked
reference header is byte-identical. Full LSP tests, the production docs build,
all 268 shared grammar cases and the staged diff check pass. No old pin changed.
Linux, macOS, Android, MinGW and sanitizer coverage were not run on this Windows
machine; CI was not dispatched.

## Double scalar and vector foundation (2026-10-20)

The owner approved double, double2, double3 and double4 as the first large-world
increment. Existing literals/default types, Transform, cameras, physics and GPU
values remain floats. The spec separates this approval from first-build spelling
and conversion choices. Binary64 type kinds are appended so existing type IDs
and their simulation-schema records do not change merely by adding the feature.

Decimal d/D literals retain binary64 precision; unsuffixed/f literals still round
to binary32 first. Byte/char/int/long/float widen to double, and matching int/float
vectors widen to double vectors. Long conversion can round beyond 53 bits.
Numeric arithmetic promotes to double before operating, including scalar splats;
vector constructors/swizzles and explicit narrowing follow existing conventions.
Float narrowing is nearest/even with signed infinity on overflow and canonical
NaN; integer narrowing truncates, saturates and maps NaN to zero. Byte keeps the
int conversion's low eight bits. Numeric defaults and floating remainder rules
are unchanged. Concrete float operands continue to select float builtins beside
`default`; a wider double overload is not an ambiguity by itself.

Basic component-wise Math, square roots, interpolation and radians/degrees,
vector dot/length/distance/normalize/reflect/reductions/cross and exact-bit Hash
use inline tide_*_d/d2/d3/d4 helpers in the existing math maintenance area.
Normalize uses the binary64 minimum-normal squared-length threshold. Transcendental
and noise double functions, double matrices/quaternions, position correction
attributes and automatic camera-relative rendering are outside this increment.
Existing Math constants remain floats. Shader checking rejects doubles before
numeric GPU packing and explains converting in local code before drawing.

Ordinary fields, structs, arrays, list/map values, grid cells, optionals, tasks,
extern signatures, events/commands, snapshots, packing, recipient codecs and
view interpolation retain full double values. Each component is eight bytes,
eight aligned; generated explicit padding/size assertions use that layout.
Views retain the existing float interpolation fraction and operate on values in
double precision. Input/command bits use two ordered 32-bit words, low first;
input deltas use one changed flag plus the 64 bits when changed. Repair and
bounds walk all double components before input Sanitize. No session protocol,
container representation or exported networking function changed.

Text generalizes the existing exact integer printer to binary64 with shortest
round-tripping digits and fixed F0..F17. double.TryParse and scalar JSON double
fields use exact integer division, not libc parsing. The reader retains 800
significant digits and a nonzero tail, with 128-word bounded integers; the
printer uses 40 words. Negative zero and nonfinite JSON match float rules.
Hot reload adds an appended DOUBLE layout kind, preserves matching double
fields and widens byte/int/long/float fields of matching dimensions; narrowing
retains the new declared default.

Coverage: double E2E checks billion-unit offsets, arithmetic, mixed promotions,
constructors/swizzles, geometry, basic math/hash, safe casts, optional/list/map/
array/grid values, text/JSON, C value/out ABI, source operand order, waiting tasks,
commands including truncated payloads, raw input/deltas and repairs, COW replay,
raw/recipient round trips and view interpolation. Eleven diagnostics cover
narrowing, invalid operations/sizes/attributes, literal overflow, transcendentals
and GPU use. Runtime tests cover all finite exponent classes of both signs,
integer/float narrowing boundaries and NaNs, shortest/JSON round trips, exact
rounding ties including a 2,200-character subnormal midpoint tail, and a 10,000
case arithmetic/geometry/text bit pin: 8D8432D419DF4D83. No prior pin changed.
Lexer, LSP, grammar and migration checks cover the tooling boundaries.

Validation: all 2,465 native debug tests pass (2,431 ordinary and 34 GPU),
including compiler diagnostics, the LSP harness, migration, Vulkan validation
and OpenGL. The uppercase degree diagnostic fixture now expects `180DE` rather
than `180D`: D is a double suffix before the continuation is rejected. The full
web debug suite passes 2,374/2,374, including WASI, WebGL/ANGLE D3D11 and WebGPU.
Both final debug builds use clang 23.1.2, Node 24.21.0 and Chrome 155.0.8059.85.
The initial fallback clang 18.1.8 web build exhausted V8's call stack in the
existing thousand-deep drawing fixture; rebuilding with clang 23 passes it
without changing source, test depth or stack limits.

The four focused runtime tests and four double E2E cases also pass optimized
native and WASI builds. The new bit pin agrees in native/web debug and optimized
builds; no prior determinism pin changed. Production docs build, all 268 shared
grammar cases and the staged diff check pass. Linux, macOS, Android, MinGW and
sanitizer coverage were not run on this Windows machine; CI was not dispatched.

## Shared player ceiling (2026-10-20)

The owner approved maxPlayers from 1 through 65,536, sharing the ceiling used
by dedicated-server connections and native room peers. The default remains 16;
the setting still determines the world's input layout, generated Audience size
and build compatibility. Compiler diagnostics use TIDE_PLAYERS_MOST; builtin
help and user documentation now report the same range. Values above it remain
compile errors, with the existing full-input-traffic scaling explanation.

Generated Session ABI headers identify player protocol 16. Generated raw-save,
network-delta and page-hash/need headers use temporary heap buffers, including
a separate baseline only when needed; all are freed after their synchronous
codec operation. This avoids stack overflow from a large match's fixed input
arrays without changing serialized values, padding, hash ordering or runtime
function calls. No new generated-C runtime function is required.

players_ceiling compiles the exact ceiling and tests input index 65,535, the
separate server slot, Audience word 2047, snapshot/delta transfer and reconnect
recovery. players now covers 270 real sessions and a 300-player projected
Audience. Runtime/protocol contracts and final validation: notes/netcode.md.

## Inside Out API and aggregate-copy completions (2026-10-20)

Authorized conventional additions: `Math.AsInt` reinterprets float/float2/float3/
float4 as int equivalents; `Math.AsFloat` is the inverse. Both use memcpy-based
inline math helpers, not pointer aliasing or numeric conversions. Float/vector
`Math.Hash` hashes exactly those int bits through the existing xxHash32 mixers
and keeps its nonnegative 31-bit result. Positive/negative zero differ. Existing
integer/long signatures precede float signatures so their overload resolution
and deterministic pins stay unchanged. CPU tests cover normal/subnormal values,
infinities and explicit NaN payloads; GPU tests compare finite input bits and
all four hash arities against CPU results.

Codegen also uses private const-pointer signatures for read-only aggregates of
at least 128 bytes and read-only method receivers when it can prove no source
mutation during the call. No Tide alias/reference behavior is added. Overlapping
mutable input types (including nested fields/containers), world writes, sends,
spawns, tasks, extern calls and Action helpers keep the ordinary value path.
Extern, async, operator, Interpolate, audio and input entry ABIs are unchanged.
(2026-11-05) "Extern calls" means a game's own `extern` C, reached directly or
through helpers (`decl.reaches_extern`, propagated with `calls_c`). `calls_c`
alone also marks the engine's ordered builtins (render-target and cubemap
creation, Resize/Dispose, Texture.size and contentRevision, file and network
I/O), which keep their place among C's calls but can't reach a value a caller
lends: a helper calling only those borrows. Found in Mount & Rifle's
performance pass, where a helper reaching an extern copied a 452 KB local
singleton on every call. `readonly_aggregates_codegen` checks that a helper
reading a render target's size borrows its `Big` and `WithC`, which reaches C,
keeps its copy.
Recursive type inspection is bounded and fails conservatively. Later argument
side effects retain existing ordered snapshots; non-addressable values use
caller-owned compound literals. Shared GPU helpers retain their shader ABI.

`readonly_aggregates` runs 40 KB values through 96 recursive function and method
calls and tests disjoint mutable results, overlapping values/fields, implicit
method forwarding with container outputs, later operand mutation and C mutation.
`float_bits` checks all scalar/vector bit-cast and hash overloads. `screen_scale`
checks current-frame metadata, default scale and changes between frames; three
diagnostics pin match/GPU/write rejection. Editor tests cover new math help and
Screen metadata. `notes/private-prototypes.md` (tide-prototypes) saves all remaining design ideas.

Validation: full warning-free native/web debug builds pass. All 2,452 native
CTests (2,418 ordinary plus 34 GPU) and all 2,361 web CTests pass, including WASI
execution, shader pins/SPIR-V validation and Vulkan/OpenGL/WebGL/WebGPU/D3D11-WARP
checks. The 241 editor cases and production docs build pass. Actual
unchanged Inside Out source generates successfully, with SeatOf/Together/HallOf
receiving `const Workshop *`; that generated C passes strict native and WASI
syntax checks. No private prototype browser playtest, CI dispatch or deployment
was performed. Other OSes, Android and sanitizers remain CI coverage.

## Explicit skinned instance overload (2026-10-20)

Owner-approved `Draw.Instanced(SkinnedMesh<V>, instances, ...)` follows the existing
instance struct convention, adding optional CPU `Pose pose` alongside optional
`float4x4 transform`. Checker expansion preserves written operand order and
rejects incorrectly typed pose fields; absent pose fields request authored rest.
Each valid item captures its pose using the existing skinned runtime interface.
The instance list follows the model/pose argument borrow rule when no later
operand can change it; later Tide/C effects preserve nested value snapshots.
No general GPU support for Pose or implicit shader inputs was added. See
`notes/drawing.md` for the full contract, fixtures and validation.

## Recorded containers for local handlers (2026-10-19)

Owner-approved: local match-event handlers read text, lists, maps, sets and
grids from their existing recorded endpoints. Direct parameters use the event
turn; query rows use tick end; verified delivery uses the confirmed recording.
Attached local fields remain current. Match data stays read-only and existing
copy restrictions, including grids, are unchanged. This supersedes older
omitted-heap statements below and in the local-handler/query notes.

Private read analysis follows selected member paths through synchronous
functions, method receivers, implicit method calls and borrowed queries to a
fixed point. An explicit whole-value copy reads its fields; conditional reads
are possible reads, and dynamic fixed-array indexes select the possible
elements. Unread containers remain zero in the fixed record and have no tail
encoding. Component/singleton captures use eligible listener masks; event
payloads use the union of possible local reads, and shared query shapes use
their readers' union. A container read captures that container's value, rather
than specializing its representation to an individual count/index operation.

The existing visibility value codec is shared in value_codec_codegen.inc.
Generated journals append bounded, owned serialized tails after their fixed
payload/rows. Existing log copy/take/replay/confirmation/clear/free operations
therefore own the complete value lifetime, with no runtime interface change.
Before local delivery the log is decoded once into a temporary heap, shared
across its handlers/query rows and freed after delivery. The match/local heap
resolvers and scratch mark are restored. Recording explicitly resolves each
source world's heap, including old availability endpoints. Explicit local
value assignments acquire their ordinary local ownership before that heap goes.

Recipient validation retains zero-handle, canonical bool and private/Resident
checks on fixed records, then validates tail spans/padding, presence flags and
typed values in an isolated temporary heap before dispatch. It preserves
component visibility and rejects bad data without consulting live heap offsets.
Delivery tolerates listener subsets already reduced by occurrence deduplication;
authoritative input validation still requires canonical capture presence.
Value decoding retains the existing 256-level codec nesting guard. Journal
build identity includes capture paths, reader masks and codec shape. Observed
event-payload container contents contribute to occurrence identity; component,
singleton and query snapshots do not. Unread event containers remain omitted.
No world layout, allocator, deterministic hash/packing or engine API changed.

event_containers has seven runtime cases: recorded turn versus tick-end data,
lists/text/nested maps/sets/open grids, helper/method/query forwarding, local
copies surviving world/journal disposal, chunked values, changed event content,
replay/confirmation, destruction/log copies, recipient privacy/checked tails,
old/new availability heaps and byte-identical journals beside three unread
5,000-element containers. Three obsolete rejection fixtures are removed.
visibility_lifecycle keeps its forged-handle tests with the now-variable tail.
Public Events, Functions and the decided/provisional spec document the contract.
Validation: both full debug builds pass without warnings. All 2,438 native
CTest cases pass (2,406 non-GPU in 128.78 s, then 32 GPU in 14.94 s), including
all 240 editor cases. All 2,348 web debug cases pass in 321.89 s, including the
seven new runtime cases on WASI and WebGL/D3D11/WebGPU coverage. The production
docs build passes. Final compiler-only comment/indent cleanup was rebuilt on
both host tools; emitted behavior is unchanged. Exact determinism pins remain
unchanged. Private prototypes stayed disabled; no Gravewake browser playtest,
CI or deployment was run. Linux/macOS/MinGW, Android and sanitizer configurations
were not run on this Windows machine.

## Query rows reach attached local fields (2026-10-19)

Owner-approved after reviewing the query(mut Fighter fighter) example: local
code reads current attached local fields through query bindings, and mut
bindings write only those fields. Match values and entity handles remain
read-only. This includes verified and recorded match rows: local state has no
history. Ordinary copies still omit local fields; a direct binding passed to
an ordinary helper retains its capability. Read-only borrowed queries accept
mutable sources; mutable helper bindings require mutable sources. Function,
method and recursive forwarding preserve selection, match timing and local
permission. Match systems/handlers cannot gain local access through helpers.
Queries over local-world components still have read-only bindings: this task
extends attached local fields, not whole-component query writes.

Checker propagation follows nested query bindings and component arguments from
rows, then derives local query effects for callers and warnings. Access warnings
run after this propagation, so forwarding a mut binding does not suggest a
capability-breaking remove-mut fix. Query mut calls count as writers for value
evaluation order and dropped-call analysis. Views/local handlers keep existing
serial order and named-phase constraints, without granting a match World write.
Shader inputs still cause local-field propagation before access warnings.

Generated match rows contain an extra private birth identity only when the
query reaches local fields, propagated through borrowed source layouts. It is
plain metadata; event journals never contain local fields or local heap handles.
Purely read-only access resolves current attached state or borrowed defaults
without allocating an attached row. A mutable binding that uses local fields prepares
and borrows its owned cell at row entry, before the body, then keeps that stable
reference. No lookup/reset is hidden inside a C operand. Mutable
outer parameters sharing query access use attached storage up front, so pending
local edits are immediately visible to that query. Read-only outer/row borrows
also share the cell when their routine can mutate it through a query, preserving
live aliasing rather than depending on whether defaults were stored already.
Historical birth mismatches read defaults and mutable access runs
Forgotten/releases/reinitializes in place;
moving/removing that cell could invalidate an active outer alias. This follows
existing listener birth-reset behavior while preserving live cell addresses.
Private get/mut/reset helpers use existing attached/table/ownership functions;
no new runtime API, public event header or match layout/hash/packing changed.
Affected private query/journal layouts and their build identities change.

query_local_fields has eleven runtime cases for borrowed reads/writes, methods,
inlined Actions, default strings/lists/arrays, live reads after nested writes,
outer aliases, source operand order, verified/current local state, delayed event
delivery, birth reuse/Forgotten and an active alias across differing predicted
and confirmed births, plus a filtered mixed verified/predicted row sharing local
state, preparation before assignment operands and readonly outer/row aliases
beside mutable helper queries. Its 5,002-row case preserves
a COW match snapshot/hash.
A scalar-only safety fixture exercises the same private helpers without heap
fields. Seven new diagnostic fixtures replace three obsolete view/listener
rejections. lsp_query_local_fields and existing query tests cover completion,
hover and rejected match writes. Public spec, Views, Functions, Events and
Systems document the contract.

Validation: warning-free native and web debug builds. All 2,440 native CTest
cases pass, split into 2,408 non-GPU cases (125.38 s) and 32 GPU cases (13.47 s)
so native graphics did not overlap browser graphics. All 2,350 web debug cases
pass (294.65 s), including WebGL, D3D11 and WebGPU coverage. These runs include
all eleven query_local_fields runtime cases, the safety fixture and all 240
editor cases. The production docs build passes. Exact cross-platform pins are
unchanged. Linux/macOS/MinGW, Android and sanitizers were not run on this Windows
machine; no CI or private prototype playtests were dispatched.

Correction (2026-10-20): a view's or handler's pointer to a parameter's
attached local fields was `restrict`, while its query rows reach the same cell
and write it (the outer aliases above). That is undefined, and optimized builds
acted on it: in release, query_local_fields failed two checks (the birth-reset
outer alias read 4 rather than 5; ReadWhileWriting saw no change), passing in
debug only because nothing took `restrict` at its word. The fields pointer is
no longer `restrict` (`gen_system_body`'s signature; match-data pointers keep
it, as local code never writes match data). All eleven cases pass in release.
Release CTest wasn't in the validation above, which is how it went unnoticed.

Recorded-owner local event filters (2026-10-19): the shared checker accepts
with/without ownership in local handlers of match events, including verified
and component-free entity listeners. Spawned/Destroyed infer the match side
from the filter alone. Local-world events, Forgotten, conflicting filters and
local-world components remain errors. Generated capture, delivery, availability,
privacy and replay contracts and validation are in
notes/verified-and-local-handlers.md. No new runtime function is used.

## World.Set updates active mutable bindings (2026-10-19)

Owner-approved: Set<T> may overlap a mut T parameter. A successful Set of the
current entity replaces both the stored component and its active mutable
binding immediately, through synchronous helper/method/recursive/Action calls
too. Set to another entity leaves that binding alone; absent/stale targets
remain no-ops. Setting health to 20, then incrementing the parameter, finishes
at 21. Whole replacement discards unfinished edits. Subsequent parameter
edits retain normal write-back timing, so Get/query reads keep seeing the
value published by Set until the invocation puts its later edits back.
Read-only parameters and explicit copies retain their own captured values.

Generated C passes a private chain of typed component IDs, world/entity keys
and mutable-copy addresses through synchronous helpers that can Set. Systems,
handlers and each async-handler resume build that chain on the C stack. It
never enters a task frame, world, header, snapshot, hash, wire format or reload
layout. No runtime API or public C ABI changed. Ordinary World capability,
match/local, view, parallel and comparison restrictions remain. Async ordinary
functions still cannot take World.

The private Set helper validates the target, takes current container ownership
from an active mutable copy when present, assigns the replacement through the
existing ownership helpers, then updates the stored and active values. Set
arguments retain source order and copy container values before replacing their
source. Read-only container arguments to a Set-capable helper are copied just
as beside an explicit mutable argument. Final overlapping row write-back uses
the current table rather than cached lane addresses, preserving COW snapshots
and preceding-row visibility. Other component loops retain their normal path.

Access warnings wait for transitive World effects: Set can itself write the
active binding, so suggesting removal of mut after such a call would change
the following read. The three old overlap error fixtures are replaced by
world_set_mut execution coverage, with direct/helper no-warning LSP checks.
While exercising awaited work, a pre-existing checker gap was corrected:
async handlers now record their awaited-function dependency as async functions
already did, so their frame includes the child state, ownership cleanup and
fingerprint. This is an existing backend contract, not new async syntax.

world_set_mut covers 5,000 rows over chunks/archetypes and sparse selection,
self/other/missing/stale targets, two mutable bindings, recursive methods,
by-reference aliases, Actions, expression ordering, read-only copies and nested
list/map/set ownership, command/event dispatch, async resumes/awaited components,
local views, threaded ticks, COW immutability, rollback and packed roundtrips.
Public Systems, Functions, Events and the decided spec describe the new rule.

Validation: warning-free full native/web debug builds, all 2,430 native cases
(full run plus the corrected matching-entity LSP probe recheck), all 2,340 web
cases, all 239 editor cases and the production docs build pass. The three old
overlap rejection targets became one execution target. Coverage includes native
Vulkan/OpenGL, WebGL/D3D11/WebGPU, the new seven-case fixture and unchanged exact
math/random/physics/world pins. Node 24.19.0 and clang 23.1.2 were used locally.
Android, other operating systems and sanitizers remain CI coverage; no CI was
dispatched and no private prototype browser playtest was run.

## Scalar Clip values without assets (2026-10-19)

Follow-up checking reproduced valid Tide generating invalid C when Clip was
used without an audio asset, Sound or microphone: tide_clip_ref lacked its
defining header. The earlier asset-collection fix covered collection element
types, but scalar signatures, fields and locals still missed it.

The checker now records explicit primitive Clip uses through ordinary type
resolution, field/local fast paths and Clip members such as Clip.none.
Built-in Sound's unnamed fields do not activate this flag. Header generation
includes the existing tide/audio.h definition without enabling asset loading,
playback, audio devices or any match state. Type/lifetime rules and the public
API do not change; no runtime function or layout was added.

clip_values compiles and executes scalar parameters/returns, a struct, local
singleton storage and typed/inferred locals with no assets or audio. Its C
host checks the stored empty handle, no asset/audio feature macros and an
unchanged world hash. The asset-usage unit target independently checks empty
games, unused helper and optional signatures, local and attached fields, and
inferred/typed locals, so one use cannot hide another missing header path.

Validation: warning-free full native/web debug builds and all 2,432 native
CTests (85.83 seconds) and 2,341 web CTests (220.63 seconds) pass, including
unchanged simulation pins and Vulkan/OpenGL/WebGL/WebGPU checks. No public
semantics or user documentation changed. Other operating systems, Android and
sanitizers were not run; no CI dispatched.

## Shaded drawing functions (2026-10-19)

Ordinary synchronous drawing functions can name frags/verts using the existing
mesh, instanced, skinned and blit syntax. Shader component/singleton requirements
match exactly one explicit non-out helper parameter by type, with normal
read-only value and mutable-pointer behavior. No ambient state lookup or new
function capability is introduced. Attached local fields use the existing
actual-parameter/sidecar rules through nested calls and synchronous callbacks;
plain copies have no sidecar. Methods, tasks, match code and GPU code retain
their existing drawing restrictions. The spec's former blanket restriction is
replaced by this completion of explicit helper access; public shader/function
docs and editor completion agree. Compiler contracts and coverage are in
notes/shaders.md. No generated-C/runtime API or world layout changes.

Validation: warning-free native/web debug builds pass all 2,431 native CTests
(150.63 seconds) and 2,340 web CTests (293.82 seconds), including exact-bit
simulation pins, shader goldens/SPIR-V validation, Vulkan/OpenGL and
WebGL/WebGPU pixels. The regression with an out parameter beside the real
input passes on both native and WASI. The docs production build passes. A final editor-only hover
wording adjustment was rebuilt and passed all 239 language-server tests.
Validation used Node 24.19.0 and the configured local Vulkan validation SDK.
Other operating systems, Android and sanitizers were not run; no CI dispatched.

## Borrowed resource asset collections (2026-10-18)

Implemented as an authorized completion of existing read-only helper access:
ordinary synchronous CPU functions/methods accept List<Clip>, List<Texture>,
List<Mesh<V>> and matching Map<string, T> parameters. Arguments name an asset
directly or forward another borrow of the exact type. Count, indexing, foreach,
readonly methods, overloads, named arguments, recursion, methods and synchronous
callbacks retain existing behavior. Individual elements retain ordinary value
rules and may be returned. The collection itself has no mut/out/in/default,
optional, return/error-payload, storage or async lifetime. Externs, operators,
audio declarations and GPU code take no borrow. Clip/Texture retain local-only
capabilities; numeric Mesh geometry retains its existing match reads.

Header generation includes the Clip reference definition for borrowed Clip
list/map signatures even with no declared assets. `asset_borrows_unused` compiles
all six unused collection signatures on native/web without enabling asset
loading or audio playback. This fixes a type-only header omission found in the
final review.

The resolver permits these collection types in helper signatures; the checker
validates borrow uses and direct/forwarded sources. A transitive CPU-only flag
prevents shader helper chains from reaching a resource-collection borrow.
Codegen passes the existing list/map handle, including beside mutable arguments,
in ordered operands and through inlined Action calls. It introduces no owned
collection copy, allocation, runtime call, pack ownership, persistent state,
public C ABI or release-pruning rule. Existing asset/element lifetimes and pack
replacement behavior remain in force. Other resource-collection storage and
unique grid borrowing are unchanged.

`asset_borrows` executes all six collection forms, recursive/method/named
forwarding, readonly map methods, foreach, mutable neighboring arguments,
Action/sort captures, Clip playback, Texture metadata, Mesh geometry, pack
reload and retained-world immutability. Scratch marks verify no passing copy
beside an effectful argument, a mutable list or an Action, and normal cleanup.
Fourteen diagnostic fixtures cover signature/mutation/source/escape/domain
restrictions; existing persistent-resource collection errors remain pinned.
Editor hover explains the borrow, collection completion uses the resolved type,
and GPU completion excludes direct/transitive borrow helpers.

Validation: final warning-free native/web debug builds, all 2,427 native and
2,336 web CTests, and the docs production build pass. The final suites include
the declaration-only header regression, execution/diagnostic/editor checks,
existing exact-bit/network pins, Vulkan/OpenGL and WebGL/WebGPU validation.
Native took 151.49 seconds and web 246.39 seconds. Other operating systems,
Android and sanitizers remain CI coverage; no CI was dispatched.

## World.Set beside read-only component parameters (2026-10-18)

The owner approved lifting the read-only overlap restriction as backend work
on the existing API. Systems, handlers and local views can Set any entity's T
while taking read-only T, including through ordinary helpers, methods,
recursion and inlined actions. Each invocation reads the current component on
entry, including preceding invocations' writes, then keeps that value. World
reads see Set immediately. Tasks get fresh component values on resuming.
Match/local, view, parallel and comparison rules remain in force; no new
implicit World capability is introduced. Mutable overlap was subsequently
extended by the owner-approved rule above.

At this stage check_world_call/check_world_passing still rejected mutable
overlap; that restriction is superseded above. Transitive World effects provide global
write dependencies, heap serialization and a single-threaded system traversal.
Generated rows pass page-slot arrays for components those World effects write,
and reload their current lane addresses at each row. Structural changes remain
queued, keeping the slots stable while Set replaces pages. The same path covers
input's implicit Owner read. Other components retain their cached columns and
normal staged/SIMD behavior; no extra table/entity lookup or eager page copy is
added. Read-only parameters containing lists/maps/sets use the existing scratch
value-copy helpers when Set can overlap, because assignment can reuse stored
container allocations. This preserves the current invocation's values even
after self Set through a helper. Async handler resumes apply that copy too.
No runtime API, public C ABI, world layout, queue ordering or protocol changed.

`world_set_read` checks direct and transitive/recursive/method/action writes
across 5,000 rows, chunks and archetypes, partial and fully matching sparse
chunks, ordinary mutable companion parameters, preceding-row visibility,
snapshot immutability, rollback replay, packed round-trips, the threaded
scheduler, input selection after Owner replacement, local views and heap-bearing
handler parameters through self/other writes and task resumes. The two former
read-only rejection fixtures are replaced by this execution coverage. Existing
capability diagnostics remain pinned; mutable overlap is now execution coverage above.

Validation: warning-free full native/web debug builds, all 2,411 native and
2,320 web CTests, and the docs production build pass. This includes native
Vulkan/OpenGL, WebGL/WebGPU validation, existing exact-bit/network pins, the
new snapshot/row/container/task regressions and the existing mutable-overlap
diagnostics. Native took 133.93 seconds; web took 294.26 seconds. Other operating
systems, Android and sanitizers remain CI coverage; no CI was dispatched.

## Borrowed input parameters (2026-10-18)

The owner approved ordinary parameter syntax for read-only input context:
`bool WantsJump(Controls controls)`. A caller passes its input parameter
directly; helpers forward the same current/previous tick pair. No new owner
lookup, World/singleton/entity/sender capability, allocation or whole-input
copy is introduced. Nested bool edges, held/released input, prediction's edge
suppression, owner changes, server input and replay retain existing behavior.

The checker accepts input parameters in ordinary synchronous functions/methods,
rejects mut/out/in/default/optional/return/escape and diagnoses constructed or
copied arguments that lack the caller's tick context. Async declarations,
including match handlers, cannot retain input; pass ordinary field values.
Mutation diagnostics explain readonly input instead of suggesting `mut`.
Generated private helpers receive const current/previous input pointers. Input
pointer access, calls, action inlining and function-local sort captures preserve
the pair. Existing synchronous callbacks and parallel steps can forward it.
Call operand planning treats input arguments as borrowed reads, so effectful
neighboring arguments preserve source order without making a full input temp.
Existing whole-input text formatting and comparisons remain value inspections;
they do not store or forward an input context.
There is no runtime API, public C ABI, world layout or protocol change.

Correction to the earlier deferred-input note and discussion: custom input
fields are all serialized already. Use-based pruning is for device leaves;
there was no custom input-field pruning pass to preserve or add. Existing
device reachability analysis and custom input packing are unchanged.

`input_borrows` exercises recursion, methods, named/multiple parameters,
overloads, effectful/named argument ordering, action blocks, nested sort
captures, parallel steps, event handlers, retained snapshots and replay.
Existing `input` now reads edges through helper
chains (owner/server selection and owner swaps); `predict` forwards all reads
through a helper (nested edges and guessed-input suppression); `net` forwards
movement/jump reads without changing its bad-network traffic/hash assertions;
`view_time` forwards engine-stamped timestamps. Eleven diagnostic fixtures pin
unsupported signatures, mutation, defaults, missing context and escapes.
Editor completion offers input types in readonly synchronous signatures and
edges through nested input structs; hover explains the caller's tick context.
Public contracts are in spec.md, functions.md and the input guide.

Validation: final warning-free native/web debug builds, all 2,412 native and
2,321 web CTests, and the docs production build pass. Native GPU and WebGL/WebGPU
validation, existing exact-bit/network traffic pins, input edges and guessed
edge suppression, snapshot/replay, the effectful-argument regression and full
LSP/stdio/pipe coverage pass without changing expected values. Other operating
systems, Android and sanitizers remain CI coverage; no CI was dispatched.

## Borrowed query parameters (2026-10-18)

The owner approved read-only borrowing with the existing `query (...)` syntax.
Ordinary synchronous functions and methods require explicit query arguments;
the signature describes row data/filter guarantees, never a new selection.
Bindings match by component type, independently of names/order, with one
unambiguous source binding per requested type. Extra bindings/filters remain
the caller's. Required/excluded filters must already be guaranteed. Local rows
require local bindings; verified/blended/recorded timing comes from the source.
No collection, snapshot or whole-set copy is made merely to pass a query.
Borrowed queries have no mut/out/default, cannot be stored/returned, and remain
outside callbacks, parallel steps and async signatures. Whole rows still cannot
be copied/passed/returned; component copies retain ordinary value semantics.
Recorded rows retain the journal's omitted heap fields, as existing component
forwarding does. No implicit World, singleton or entity access is introduced.

The parser reuses query binding syntax. The checker validates structural row
requirements, marks data used through forwarding, and preserves source domains.
Existing World access propagation now distinguishes explicit World reads from
query reads so a borrowed query grants no ambient world pointer/capability.
Query values are unsettled in evaluation-order analysis: reads beside a writer
remain in their written order. Automatic grid loops that borrow stay serial;
explicit parallel/callback borrows are diagnosed.

`query_codegen.inc` follows static query sources through calls, forwarding,
recursion and multiple query arguments. Source-specialized helpers receive the
existing world pointer or recorded/blended row pointer/count. Iteration reuses
normal query loops and projects only requested components into helper rows.
Equivalent live selections share code; recorded layouts retain their sources.
No runtime API, world layout, container handle or persistent borrow is added.
World.Set helper writes use the existing replaced-page reads. Action-loop reads
use the outer routine's World effects too, so callback writes cannot leave a
cached column on the old snapshot page. Actions with borrowed parameters inline
with lexical aliases; helpers starting tasks keep ordinary owner/singleton rules
and retain no query in task frames. Sort blocks
capture ordinary values, excluding queries. Internal names use reserved tide_
prefixes for count arguments/specializations.

`query_borrows` covers projection, filters, methods, recursive forwarding,
multiple/swapped queries, named arguments, empty sets, action blocks (including
World.Set page replacement under a retained snapshot), sorting,
read/write operand order, short-circuiting, deferred sends, task starts, COW and
replay. Existing `queries` now executes helper traversal across chunks and
threads with its original exact-bit pin; `view_queries` forwards live local,
blended, verified and recorded rows, including owned text/list values in views;
`handler_queries` forwards event/command rows through World-writing helpers.
Thirteen query_borrow error fixtures cover missing/ambiguous bindings, missing
filter guarantees, domain mismatch, escape, mutation and unsupported lifetimes.
Editor completion/hover/signature formatting use the same query representation.
Public contracts are in docs/spec.md, functions.md, systems.md and view docs.

A bounded optimized traversal comparison used 65,536 integer component rows,
4,000 reductions per round and eight alternating rounds. Generated borrowed
query traversal and equivalent handwritten table/chunk traversal used the same
clang 23.1.2 `-O2` strict deterministic flags, with matching sums. Best times
were 8.119 ms and 8.145 ms respectively (ratio 0.997). This measures these
optimized loops, not world construction or general engine performance; linked
engine libraries were the checkout's debug build. Scratch harness/results are
under ignored `build/query-borrow-perf/`.

Validation: final warning-free native/web debug builds, all 2,399 native and
2,309 web CTests, and the docs production build pass. This includes native GPU,
WebGL/WebGPU validation, existing exact-bit/thread/replay pins, the new borrow
and snapshot/action regressions, thirteen diagnostic fixtures and LSP coverage.
Linux, macOS, MinGW, Android and sanitizer coverage remain for CI; none was
dispatched.

Integration with origin/dev retained both editor-note entries at the sole
conflict. Incoming terminal-editor/CLI and GRAVEWAKE changes touch no shared
compiler/runtime source. Rebuilt CLI/LSP targets pass eight scoped CLI/LSP
CTests, including the new installed-editor configuration test; the combined
docs production build also passes. The full suites above preceded this merge.

## Queries in synchronous match handlers (2026-10-18)

The owner approved extending the existing read-only query functionality to
match event and command handlers. The prior audit overstated the need for a
separate ordering design: synchronous handlers already execute serially at
their existing queue turn and can use the same current-world traversal as
systems. `check_entity_query` now refuses only async declarations. No new
runtime function, generated query representation, queue flush, snapshot,
system dependency or simulation layout was introduced.

Queries do not select the event target. A handler taking only queries and
singletons runs once and accepts an untargeted event/command. Outer component
parameters still select a target. Each foreach reads the stored match as it
iterates, including completed earlier handler writes and applied structural
changes. Structural work recorded in the handler remains queued. Existing
World.Set rules and transitive helper access analysis keep query reads current
after page replacement; each row is still a read-only component copy. An own
mut component parameter retains normal write-back timing: querying the same
entity sees its stored value until the handler returns, then subsequent
handlers see the committed value. Spawned includes its new entity, Destroyed
includes the entity before removal. Async handlers/tasks, query/row escape and
match/local access restrictions retain their existing rules.

`handler_queries` covers targeted/world events, query-only handlers, nested
and empty sets, sparse required/excluded filters, interleaved Send/Spawn/Remove/
Destroy, lifecycle queries, destruction requested during traversal, own-parameter
write-back, transitive helper Set calls, heap-bearing rows, COW immutability and
identical replay. Global/targeted commands exercise actual local submission,
sender guards, tick deferral and duplicate sequence rejection. Mutation errors
replace the two old rejection fixtures. The LSP completes handler query headers
and rows, explains queue-time reads on hover and reports query access in lenses.
Public contracts are in docs/spec.md and the systems/events/commands pages.

Validation: fresh warning-free native/web debug builds, all 2,385 native and
2,295 web CTests, and the docs production build pass. The full suites include
the new handler regressions, editor tests, existing deterministic pins,
Vulkan/OpenGL and WebGL/WebGPU checks. Native took 49.77 seconds; web took
262.32 seconds, using Node 24.19.0. Other operating systems, Android and
sanitizers were not run; no CI was dispatched.

## Conventional API completions (2026-10-18)

The owner asked to clear the remaining gaps that follow existing APIs and make
game code easier, without returning for routine language/API choices.

- Contextual `[]` initializes an empty `Map<K, V>` in fields, locals, assignments,
  arguments and returns. It emits the existing zero map handle. Nonempty map
  literals still explain adding entries by key; untyped `var value = []` gains
  no inference rule. `maps` covers nested values, retaining a copied map after
  reassignment, arguments and returns; `map_nonempty_literal` pins rejection.
- Spawn/Add and Scene.Load extra root components accept existing values and
  helper results. Existing argument hoisting evaluates once in written order;
  deferred commands own their copied lists/maps. Sparse presence, placement,
  duplicate-type checks and scene restrictions remain in the existing checker.
  Bare types still apply defaults, local sidecars are not copied, and Remove
  remains type-only. `component_values` checks source mutation, nested map/list
  retention, sparse and added components, scene roots, effectful factories,
  snapshots/packing, local spawning and fresh attached-local defaults. Prefab
  root overrides also accept whole values; literals retain field-wise override
  behavior, while values replace the whole component. The same fixture covers
  prefab Spawn and Scene.Load alongside the existing prefabs regressions.
- Ordinary functions/methods take and return events and commands. Payloads use
  existing value/mut and heap-retention rules; they provide no implicit World,
  entity or authenticated sender. `component_values`,
  `maps` and the existing wire-level `commands` fixture forward complete
  payloads through helpers and retained factory returns, including a local event.
  Numeric payload helper values also work on GPU; nonnumeric fields retain
  normal GPU restrictions. Owned payload reads/returns contribute to the
  existing scratch-use analysis, as ordinary records do.
  Recorded local match-event payloads still omit heap data, as recorded
  component copies already did; forwarding cannot recover omitted values.
- `Texture.size` is a machine-local read-only int2 on CPU and GPU. DepthTexture
  gains the same metadata API in the 2026-10-29 Render3D resolution follow-up,
  including helper calls, source ordering and parallel-loop restrictions.
  Metadata-only shader planning/capture and runtime contracts are in `notes/textures.md` and
  `notes/shaders.md`. New errors pin assignment and match access rejection.

At this pass input parameters were deferred because `.down`/`.up` needed the
previous tick context. Borrowed input parameters above now carry that context.
The earlier concern about losing custom input-field usage was overstated:
declared custom fields are all packed, with use-based pruning only for devices.

Validation: warning-free Windows native and web debug builds, all 2,383 native
and 2,293 web CTests, and the docs production build pass on the final source.
Vulkan/OpenGL and WebGL/WebGPU pixel checks cover the metadata/payload paths;
WebGPU repeats them after device recreation. Existing determinism pins are
unchanged. An earlier serial native run had one audio-device state-cleanup
timing failure; it passed in isolation and both subsequent full native runs
passed, with no audio change in this task. The clean origin/dev merge then
brought the owning thread's audio completion fix and browser-runner fixes,
alongside unrelated Gravewake work. Rebuilt affected targets and reran five
native platform checks (audio, device, new forget regression, Vulkan/OpenGL
shaders) and eight web checks (audio/forget, WebGL/WebGPU shaders, rooms,
handover, ended rooms and threads); all passed. Unrelated game changes needed
no repeated playtest. Linux/macOS/MinGW/Android and sanitizers remain CI
coverage; no workflow was dispatched.

## Conventional math API completions (2026-10-18)

The owner approved `quaternion.FromToRotation(float3 from, float3 to)` and
`float4x4.Scale(float3 scale)` as clear wins following the existing API style,
and clarified that routine completions and edge cases should be handled within
the assigned task without approval questions. Substantive language/behavior
and ownership decisions still belong to the owner; `AGENTS.md` records this
distinction.

Both signatures live in the shared builtins table, so ordinary checking,
named arguments, C generation, editor completion/hover/signature help and
shader-call checking use the existing paths. Generated CPU calls are
`tide_fromto_q` and `tide_scaling_f4x4`, inline in `tide/math.h`. No parser,
capability, evaluation-order or storage rule changes. The existing C matrix
scalar-multiplication helper `tide_scale_f4x4(matrix, scalar)` is unchanged.

FromToRotation normalizes arbitrary finite nonzero directions after dividing
by their largest absolute component, avoiding overflow and squared-length
underflow, including subnormals. Invalid or zero directions return identity.
The ordinary shortest-arc formula is used for nonnegative dot products. Near
pi, cosine of the half-angle is derived from cross-product length rather than
`1 + dot`, preserving small deviations from an opposite direction. Exact
opposites cross normalized `from` with its least-aligned cardinal axis (ties
X, then Y, then Z), and return a unit quaternion with w = 0. Quaternion output
is finite and chooses w >= 0. The scale builder directly sets the diagonal
and homogeneous 1, leaving other entries zero; negative and zero scales work.

Runtime accuracy tests compare independently normalized double-precision
directions after rotation, exercise 10,000 direction pairs, unit lengths,
nearly/exactly opposite directions, axis ties, zero/nonfinite inputs and the
smallest subnormal/largest finite magnitudes. The new
`crossplatform_direction_rotation_and_scale` hashes 100,000 arbitrary float
direction pairs (including invalid values and opposites), plus scaled points;
its pin is `A40EAB68989DC773`. Existing pins are unchanged. The math E2E fixture
checks defaults, positional and reordered named arguments and resulting
rotations/transforms. GPU coverage is recorded in `notes/shaders.md`; public
contracts are in `docs/spec.md` and `docs/language/math.md`.

Validation: full native debug passed all 2,374 tests. The full web debug run
covered 2,284 tests; its one WebGPU shader failure (reserved helper parameter)
was fixed, and focused engine, math E2E, shader golden, WebGL and WebGPU tests
then all passed. Focused native engine/E2E/golden/SPIR-V/Vulkan checks also
passed after the fix. Both native and WASI release engine suites and math E2E
passed, retaining the new exact-bit pin across all four configurations and
all prior pins. The docs production build passed. Other platforms remain CI
coverage; CI was not dispatched.

## Attached local arrays: final prototype compiler audit (2026-10-18)

GRAVEWAKE's `local Shard[4] pieces` report still reproduced: the parser's
lookahead recognized the contextual `local` field modifier before a name,
qualified/generic type or nullable type, but omitted an array's `[`. It parsed
`local` as the type and `Shard` as the field name, then failed at the bracket.
`at_local_field` now includes `[`. This restores the existing array/local-field
contracts; it adds no type, syntax or runtime function. A type actually named
`local` remains unambiguous because the modifier still requires a following
identifier. Match layouts, seeded results and hashes are unchanged.

The existing `local_fields` E2E now keeps a vector array on each match component
and a nested integer array on a match singleton. It checks nonzero defaults
before a row exists, helper writes, vector/swizzle and out-of-bounds writes,
separate entities/machines, disconnect resets and local pack/unpack followed by
continued frames. Its existing plain-world comparison and packed/hash checks
ensure these arrays remain outside match state. User docs and the spec clarify
fixed arrays alongside the other supported local field values.

Whole-singleton replacement was a stale report: current checking/codegen accepts
ordinary `mut` singleton assignment, and `singleton_params` already executes it
through `Replace`. A fresh direct-system probe also compiles. The documented
Resident/grid ownership restrictions still apply. The exhaustive report inventory
and remaining decisions are in tide-prototypes' `notes/private-prototypes.md`, Engine gap audit;
the host save-directory fix is recorded in `notes/standard-host.md`.

Final validation passes all 2,372 native and 2,282 web debug CTests, including
the expanded local-fields fixture and unchanged world/hash comparisons. Builds
are warning-free and the docs production build passes. Toolchain, backend
coverage and unavailable platform checks are recorded with the host fix.

## Follow-up prototype gap audit (2026-10-18)

The first pass was not exhaustive. CRACKED's default singleton Random seeding
also depended on presentation-only declaration order. A checked match-only
singleton ordinal now drives both its seed sites and its simulation-graph record;
details and exact runtime coverage are in `notes/random.md`. No runtime API or
state layout changes. Explicit singleton declaration order remains a match input.

The regression exposed another implementation detail in compatibility hashing:
`_ = expression` and `out _` get C storage names containing source line/column,
and those names were hashed as though authored. The graph now omits discarded
storage names from statements and their bound expressions. Its typed nodes,
ordered edges, calls, values and distinct output bindings still participate.
Formatting/moving discards preserves compatibility; changing their executed
match code still changes it. `simulation_identity_ignores_discard_storage_source_locations`
checks both directions, including a discarded result with an `out _` argument.
Full-suite, optimized parity and docs validation are recorded in `notes/random.md`.

## Compiler gaps found in prototypes (2026-10-18)

This pass fixes three inconsistencies with existing language behavior, without
new syntax, runtime functions, ABI/layout changes or deterministic hash updates:

- SUNDAY SUPPER's `foreach (var p in kit.placed[model])` generated an address
  of a returned `tide_list` value. Lists, maps and sets now share receiver
  lowering that captures the selected indexes/keys once and reads a stored
  container again each round. It retains no pointer into an enclosing
  container across a loop body or wait, so growing/replacing outer storage
  remains safe and inner additions are reached. A computed receiver is
  evaluated once into an owned value. Existing element-copy, insertion-order,
  missing-key and bounds rules remain; reading an absent map value adds no key.
- GRAVEWAKE's integer literals in skinned-draw shader values were captured in
  temporaries, then emitted again as float literals, leaving the captures
  unused under `-Werror`. Numeric widening now reads an existing capture,
  including negative literals and int-to-long conversions; uncaptured
  constants keep their existing literal output and rounding.
- CRACKED's `arena.seats[s].velocity.y = 0` was rejected by the element-path
  checker even though plain stored-field writes and their generated swizzle
  path already existed (`docs/language/text-and-lists.md` already promised
  `trail.points[i].x`). Vector lanes and final swizzles now pass that path for
  list/map/array elements. Readonly/capability, duplicate-lane and intermediate
  temporary-swizzle checks still apply. Heap-valued field/method/argument
  restrictions remain unchanged.

`prototype_codegen` reproduces both invalid-C cases with warnings as errors,
checks live nested list/map/set traversal during inner and outer growth,
once-only/computed receivers, missing and out-of-range accesses, positive and
negative numeric captures, vector/compound/swizzle writes and captured draw
values over repeated local frames. Its waiting match loops replay from both a
COW snapshot and packed bytes. Two error fixtures retain repeated-lane and
temporary-swizzle rejection through an indexed element.

This initial pass left the other reports unverified. The completed follow-up
inventory in tide-prototypes' `notes/private-prototypes.md`, Engine gap audit, supersedes that
temporary list: attached arrays and save isolation are addressed, whole-singleton
replacement already works, and the remaining restrictions/APIs have their actual
design boundary recorded there. Original observations remain in the game notes.

Validation: complete Windows native/web debug builds are warning-free with
clang 23.1.2 and checkout-local Node 24.19.0. The full suites exercised 2,369
native cases (71.65 s, including 31 Vulkan/OpenGL checks) and 2,280 WASI/web
cases (185.35 s, including WebGL/WebGPU). Their only failures were the two new
error fixtures using `// error:` instead of the required `// expect:` header.
After correction, both fixtures and the final expanded `prototype_codegen`
target pass on native and WASI; every other full-suite case passed. Existing
math/random/simulation hash pins are unchanged. All runs used `TIDE_HIDDEN=1`
and browser runners' mute flags. Other OSes, Android, sanitizers and private
prototype browser playtests were not run; no CI or deployment was requested.

## One visibility mechanism for scenes, entities and components (2026-10-15)

The owner approved replacing the separate private-scene API with ordinary
Visibility groups. A loaded root's Visibility.group limits every entity owned
by that scene, including later spawns. Its audience intersects the entity group
and then the component restriction. An inner scope cannot widen its enclosing
scope. Ordinary transform parenting still does not propagate visibility.
Groups do not own scene lifetime; destroying a group conceals its members
without unloading them. A scene with no restriction is public.

Scene.Load(Scene { ... }, Component { ... }, ...) accepts ordinary positional
root components before Spawned initialization. They use Spawn's component
defaults, placement, ownership, duplicate checks and written evaluation order.
A single named scene argument remains supported. Authored prefab Scene.Load
uses its existing root overrides, including Visibility; its special named
visibility argument is gone. Local scene loads accept local root components
but reject Visibility through the ordinary placement diagnostic.

SceneVisibility, Scene.AddPlayer/RemovePlayer, their command kind/payload and
the generated tide_visibility/tide_players scene fields are removed, without
aliases. Old membership calls point to Visibility.Set. Scene components now
contain only authored fields, and the internal prefab scene marker is empty.
The compiler extends Audience's words directly from maxPlayers. Recipient
codecs, lifecycle sanitizers and simulation-schema traversal no longer have
special cases for private fields of scenes. The ordinary private Visibility
policy and group directory keep their existing treatment. No engine source,
exported runtime function, tide_game ABI or session protocol changes.
Generated game layout/build identities change; old world-hash fixture values
that included the removed fields must be updated deliberately and agree on
native and web. The older private-scene descriptions below are superseded.

Regressions cover root components/defaults, sparse presence, owned text/list
values, local placement and source-order side effects before initialization;
live root/content/later-spawn audiences across multiple mask words, scene/entity/
component intersection, projected absence, immutable snapshots and raw packing,
fail-closed destroyed groups, and private root/child Spawned journals. The
200-player membership fixture uses a shared group. Lifecycle query/payload tests
vary private scene-root group policy rather than removed scene metadata.
Removed methods, duplicate root components, extra scenes, wrong component types
and local group writes have diagnostic fixtures. Editor/docs details and final
validation are recorded in their notes and below.

Validation: complete warning-free Windows debug builds and full CTest runs cover
2,364 native tests and 2,276 WASI/web tests, including native Vulkan/OpenGL and
WebGL/WebGPU. Their only failures were 30 complete-world/hash/serialization
baseline cases affected by the intentionally removed fields. Native and WASI
printed identical logical replacement values; all 30 pass on both after updating
those pins. The eight scene/prefab/visibility/player targets pass again with the
final privacy and root-policy removal regressions. All 33 affected optimized
native targets pass too, including every changed physics/game/benchmark pin.
The physics body/native-image/resident-digest/query-answer pins and runtime
math/random/pose bit pins are unchanged. LSP 234/234, shared grammar 244/244 and
the production docs build pass with clang 23.1.2 and local Node 24.21.0. The
checkout's configured builds use that Node; the owner's installation is untouched.
No CI, other OS, Android or sanitizer run was requested/performed.

## Entity/component visibility and shared audiences (2026-10-15)

Two checks came later (2026-11-20, `check_sends`; why and what else was offered: `notes/netcode.md`, top section):
`hostMigration = true` in a program that uses visibility is an error at the setting, and a command handler's `Send`
of a match event that has a local handler is a warning there. Both go by `program.visibility_state`, which naming
`Visibility`, `VisibilityGroup` or `Audience` sets. `checker.send_code` keeps the system or handler each `Send` is
in, beside `sends`; an event's `listeners` aren't gathered yet when `check_sends` runs, so it looks through
`program.handlers`. Corrected the same day: `Storage.Load` and `Storage.List` with an entity put their answer's event
in `sends` with nothing in `send_code` (`storage_check.inc`), and the two places that take a nested checker's `sends`
into the outer one (`MERGE_CHECKS`: a placement body, a generic's) left `send_code` behind, so in a program that
hides state and uses the store tidec read past the list's end and stopped without a word (`bench_voxels`, 19 sends
for 15, which no longer built). Whatever is kept beside `sends` is pushed and merged with it; the store's answers
have no code there (NULL), as they're the engine's.

The owner approved client simulation culling for world chunks, individual
players and private card state. Visibility applies to entities and whole
components; the field-level proposal was withdrawn. A visible component has
all its fields, while a withheld component has ordinary absence semantics.
The server remains authoritative. Games choose spatial/ownership/team policy
and how to expose interactions with hidden state. The exact API spellings,
opaque-handle representation and initial codec choices below are implementation
picks, recorded as Provisional in the spec.

`Visibility { group = group }` is a builtin match component usable through the
ordinary spawn/Add/Remove/mut machinery. It references a shared opaque
`VisibilityGroup`. `Visibility.CreateGroup(Audience)` creates a group,
`Visibility.Set(group, audience)` changes its audience, and
`Visibility.DestroyGroup(group)` invalidates it. IDs increase monotonically and
are never reused. The default group inherits an unrestricted audience; a stale,
destroyed or otherwise invalid nondefault group fails closed. Creating/changing
groups in a projected client world does not change server policy.

`Audience.All`, `.None`, `.Only(PlayerID)` and `.From(List<PlayerID>)` construct
value bitsets sized to `maxPlayers`. `mut` audiences have `Add(player)` and
`Remove(player)`; `Contains(player)` only reads. Invalid/out-of-game player
indices are ignored and never index outside the mask. Two audiences compare
with `==` and `!=` (2026-10-24, Claude's pick, Provisional: Earth's own
comparison only went through the first 64 players), every word of the mask
(`tide_audience_equal`), as `VisibilityGroup` compares its id; the
`visibility_groups` fixture covers a player in the third word. A group's audience is a
live reference, not copied into every member. Per-component restrictions use
`visibility.Set<Inventory>(group)` or `visibility.Set<Inventory>(audience)`;
`visibility.Reset<Inventory>()` restores inheritance. They require an ordinary
writable `Visibility` value and preserve normal helper/caller capabilities.
These calls target match components, never fields, scenes, Visibility itself,
or components whose values require local placement.

Scene ownership defines the enclosing scope. Its root Visibility group limits
the scene contents; entity groups and component override audiences intersect
that limit. A child override cannot reveal its parent.
Ordinary transform parenting does not implicitly create a visibility group.
Static group mutations inherit match effects through helper chains and count
as heap writes in scheduling; input/local/GPU code cannot mutate the directory.
Audience value operations need no match capability. The checker uses the new
`CALL_VISIBILITY` and ordinary writable-place/evaluation-order machinery.

The compiler synthesizes private world-owned directory and policy maps over
existing checked map/heap helpers (`visibility_check.inc` and
`visibility_codegen.inc`). No new exported engine function is called by Tide.
These values participate in server snapshots, hashing, packing and generated
reload layouts. Component override keys hash qualified type names, so source
declaration reordering does not silently retarget retained policies; collisions
are rejected. A renamed type intentionally has another key. Builtin types and
state activate when visibility is named.

Only match component types targeted by Set/Reset gain automatic sparse presence
storage. This avoids enumerating every component subset and reuses ordinary
query/filter/Has/Get/TryGet/task/view presence checks. Such types remain present
on the server unless normal game code removes them. Generated C-system wrappers
split filtered rows into contiguous passing runs; the preexisting restriction on
explicit `[Sparse]` C-system parameters is unchanged. Entity culling omits the
row entirely. Projected worlds do not restart Main or report the match ended
merely because no scene is currently available to that recipient.

`client_state_codegen.inc` writes permitted logical values rather than raw heap
pages. It recursively encodes text, lists, maps, arrays, optional stored values,
plain structs and input device records; map insertion orders are retained.
Grid chunks sort by coordinates, and cells use their typed codec. Allocated
zero chunks are retained: dropping them would change open-grid foreach extent.
Hierarchy links retain only available direct parents/children/siblings; loading
validates reciprocal links and rejects cycles. Cutting a hidden parent entity or
an existing hidden parent Transform detaches the child. If that retained subtree
has a permitted Transform, private client metadata carries the exact parent
affine matrix and rotation, while the child's local TRS stays unchanged. The
prefix uses the server's original multiplication/normalization order, preserving
shear and nonuniform scale. A subtree with no permitted Transform gets no anchor.
Explicit reparenting and destruction clear anchors; ordinary snapshots/reload
retain them. Readers validate booleans, UTF-8,
counts, duplicate map keys/orders, grid coordinates and packet completion before
replacing the previous world. Entity IDs remain authoritative even across large
unseen gaps; their missing slot pages are left absent. Prediction appends beyond
known IDs instead of reusing concealed slots. Encoding/decoding recursive values
is bounded at 256 nested typed values; deeper encoding stops with an explicit
message recommending entity references instead of unbounded value nesting.

Private directory/policy bytes and hidden components' owned data do not enter
recipient state or hashes. Whole match singletons remain public; secret game
state belongs in visibility-controlled entities/components. The current physics
packages need visibility-aware integration before concealing bodies: public
Box2D.Physics.image contains the complete native snapshot byte list,
Box3D.Physics.stamp hashes native world operations, and both packages retain
public collider/rewind lists. Hiding Body/collider entities or omitting Resident
does not restrict those ordinary singleton fields. (Corrected 2026-11-04: all
of those are `[Native]`, which projections now write as 0; notes/netcode.md, A
client's own ticks of its projection.) Internal command
delivery state is restricted to the recipient's own sequence/window; other
players' command activity is withheld. Input audience masks are derived once per
recipient by walking entities, then reused for all input slots. Remote previous
input is normalized to its filtered current input; ordinary completed-tick
endpoints already have equal previous/current input, preserving button edges.
The session uses the bulk input callback to avoid scanning the world per slot.
Source task frames
can contain secrets captured from hidden state, and opaque `Resident` storage
can contain hidden collision/runtime data. Both remain authoritative server
state in this implementation. Joining/repairing clients do not receive those
continuations or resume their server execution; permitted component outcomes
reconcile through the ordinary correction path. Clients may run the tasks and
C-side state they can derive locally, but that is prediction, not a private
server-state transfer. Full-world games retain their existing task/Resident
snapshot and transfer path. The session protocol and lifecycle contracts are
recorded in `notes/netcode.md` and `notes/verified-and-local-handlers.md`.

Coverage: `visibility_groups` checks multiword audiences, bounds, shared changes,
private components, direct overrides/reset, fail-closed destroyed handles,
scene inheritance, helper capabilities, COW snapshots and raw packing.
`visibility_projection` checks secret markers absent from payloads, nested
owned values, canonical equality despite heap/grid insertion history, actual
component/query/C-row absence, filtered hierarchy destruction, all-hidden scene
behavior, sparse high entity IDs and raw round trips, malformed truncation
atomicity, withheld input slots, private command metadata, no-listener destruction
causes and opaque Resident privacy. Exact affine boundary regressions include
nonuniform scale/rotation, hidden parent Transform, reparenting and omission of
anchors for hidden leaf Transforms. Initial recipient state pins canonical hash
`ed6d2f60242f07d3` across native debug, WASI web debug and native release. Its integrated
two-recipient loopback case exercises changing chunk/player/card audiences and
hidden impacts under latency, jitter and loss against retained authoritative
tick snapshots. `visibility_*` error fixtures pin unsupported scopes, local
values, readonly receivers and capability propagation. Final full-suite results
are recorded with the networking/editor changes after validation completes.

Performance measurement (Windows clang 23.1.2, 2026-10-15): the projection
fixture plus 10,000 visible PublicState rows with empty owned fields produced
1,087,683 logical bytes. In release/O2, three runs of 200 calls measured
2.12ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“2.92 ms per recipient canonical hash after changing every added row's integer
column; unchanged worlds measured 2.22ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“3.54 ms. Full-world hashes measured
4.19ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“9.76 us with that column dirty and 2.57ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“11.11 us unchanged. These operations
do different work: full-world hashing reuses cached page hashes and only rehashes
the changed integer-column pages, whereas recipient hashing currently traverses
and serializes every permitted logical value and allocates the temporary byte
stream each call. This is not a comparison of equivalent serializers or a
hardware-independent tick budget. Debug/O0 (40 calls) measured 6.08 ms for the
recipient hash versus 13.88 us for the changed-column full-world hash, and
8.66 ms versus 36.31 us unchanged, including full-world cache warmup. The
visibility path's linear work and allocation remain a performance limitation;
since 2026-10-24 each entity's part is hashed once a tick for every recipient,
and since 2026-11-04 the singletons' lists, maps, sets and grids keep their
hashes while their heap pages don't change (`gen_client_hashes`,
`notes/netcode.md`). The no-visibility path keeps its
ordinary cached full-world hash. The focused release projection fixture passes
all 12 cases and the same canonical pin.

Pre-integration validation: warning-free complete Windows native and WASI web
debug builds pass all 2,357 native CTests (76.53 s, including 31 GPU tests) and
2,270 web CTests (212.18 s, including WebGL/WebGPU). The lifecycle fixture passes
16 cases, covering privacy, rollback, bulk destruction and malformed received
values. LSP 234/234, shared grammar 244/244, VS Code adapter 28/28 and the
production docs build pass with Node 24.21 and clang 23.1.2. Earlier opted-in
Cracked/Foldline native/web targets and tests also passed after the reserved-name
renames; final incoming integration validation follows below. Android, other
operating systems and sanitizers were not run; no CI was dispatched.

Final integration validation: both complete standard builds remain warning-free
after the compiler/session/Box3D overlap through 2c6de193. All 2,359 native
CTests pass (69.54 s, 31 GPU tests), as do all 2,272 web CTests (221.93 s,
including WebGL/WebGPU). All seven simulation-identity cases pass. Cracked and
Foldline targets/tests pass on native/web. The subsequent hosting-console and
Foldline redesign merge through 9f1d3581 changes no engine/compiler source;
the renderer overlap preserves the redesign with eleven Shown-to-Displayed
helper renames. Fresh scoped Foldline checks pass 2/2 native (10.49 s) and 3/3
web (92.66 s), including both rendering backends. The final production docs
build and SEO 3/3 pass with Node 24.21. Both presets finish with optional private
prototypes disabled. Other-platform/sanitizer coverage remains unavailable here;
no CI was dispatched.

## Generated simulation identity (2026-10-15)

`asset_usage.c` now also walks an ordered canonical simulation graph for SHA-256
compatibility. Match schemas/defaults, transitive helpers/tasks, handlers, input
Sanitize/Predict, scenes/prefabs, settings and simulation asset contents enter;
local fields/views/presentation helpers do not. Repeated edges and ordering
participate, with stable numeric node references rather than pointer bytes.
Wire archetypes remain conservative inputs. Codegen fingerprints before server
stripping and emits both `TIDE_SIMULATION_ID` and `tide_game.simulation` outside
the old header-layout hash. CMake normalizes compiler/runtime sources into the
toolchain identity; custom C/library identity is supplied by CLI. Simulation
asset edits require regeneration while visual assets can still repack.

Visibility activation, component automatic-presence classification and resolved
visibility operation modes enter the same graph. An explicit recipient schema
fingerprints the ordered public match singletons, input and per-archetype codec
records, including every effective sparse column and its presence byte. Logical
types have stable numbered records, with fields, container elements and fixed
array lengths visited in wire order; host pointer padding does not enter this
logical schema. A Set/Reset target in an otherwise unused helper still changes
storage and therefore compatibility when it changes the emitted columns.

Visibility games additionally fingerprint the local-listener wire contract:
listener order/names, event and predicted/verified selection, required/excluded
component filters, match payload types and ordered query bindings. Global
listener order matters because it determines shared query-record IDs and the
generated journal build identity. Local bodies, local singleton/field types,
presentation helpers and read-versus-mut access to attached local fields stay
outside this fingerprint when they do not change wire metadata. Games without
visibility keep local listeners outside simulation identity entirely. This
preserves local presentation changes while rejecting different recipient state
or journal layouts before session admission.

Seven compiler regression cases cover helper/view exclusion, ordered shared
edges, simulation/visual asset bytes, listener payload/filter/query changes,
global query-record order, ordinary local-listener exclusion and sparse columns
introduced only by unused visibility helpers. The isolated scratch identity
tests passed before integration; fresh merged validation follows the full builds.
No syntax change; contracts, session tests and validation: managed-hosting.md.

## Frustum culling settings (2026-10-15)

The approved rendering work adds `Draw.FrustumCulling(bool)` / `SetFrustumCulling(bool)` and `Draw.Bounds(float3 center, float3 size)` / `SetBounds` through `add_setting`, including reset forms. Target lookup, editor signatures/docs, block/Set diagnostics and early-exit pops use the existing machinery. No parser/checker, capability or evaluation-order rule changes. Generated fragment-only 3D shaders advertise their position offset for automatic bounds; user verts and skinning do not. `draw_frustum` E2E verifies rejected operands still run, and two error fixtures pin the setting forms. API choices are provisional in the spec; runtime and validation are in `notes/drawing.md`, Frustum culling.

## Dedicated server asset selection (2026-10-15)

Server codegen preserves the ordinary client header/game identity before
selecting simulation assets through asset_usage.c's checked iterative traversal.
No new Tide syntax or match capability is added. Reachable Asset<Mesh<V>> types
keep their complete resolver domain for input/command selections. Host metadata
macros are outside the shared hash. Client-only globals can remain zero in
unreachable emitted code; loaders/preflight/packs retain only the selected
closure. Custom C requires conservative retention or explicit opt-in. Full
contracts, fixtures and validation are in dedicated-servers.md.

CI correction: server codegen skips the asset-array memcpy when the count is
zero, preserving the asset-free program's NULL array without passing it to a
nonnull C library parameter. Run `38716371711` caught this with UBSan while
compiling `server_menu.tide`; validation is recorded in dedicated-servers.md.

## Custom input prediction (2026-10-13)

The owner approved `Predict()` and `[DontPredict]`. Inputs now have an optional
parameterless prediction body with Sanitize's input-only capabilities, including
pure helper calls and existing scratch cleanup. The parser/checker/codegen and
asset-usage traversal carry that body separately from Sample and Sanitize.
Marked direct input fields reset to their declared defaults before Predict;
whole structs, optional fields and fixed arrays retain their ordinary value,
padding and repair rules. Duplicate marks, arguments, placement outside input
and combination with Absolute are errors. The engine-owned viewTime remains
read-only. First-build ordering and restrictions are Provisional in the spec.

Generated prediction adapters use previous guessed values, then marked defaults,
Predict, repair/bounds and Sanitize. The existing guess cutoff applies afterward.
A game's Predict can explicitly replace a marked default. No game-visible world,
local state or time parameter is added. The callback/rollback boundary is in
notes/netcode.md; the tide_game ABI marker changes, without changing world state
layout or the wire protocol. Existing games emit no prediction callback.

predict E2E checks defaults/arrays/optionals, pure computation and text scratch
cleanup, repair/bounds/Sanitize, untouched own samples, remote server input,
button-edge suppression, snapshots and high-latency/loss/jitter sessions with
zero resyncs and quiet-period replay stability. predict_fields and predict_method
exercise each feature independently. Fifteen diagnostics pin signature, purity,
helper capabilities, viewTime and attribute restrictions. Editor integration
and validation are recorded in notes/editors.md.

Remaining: nested-field attributes, age/time-aware prediction parameters and
per-field guess limits are not part of this implementation. Server ticks missing
input retain the existing authoritative held-input rule.

Validation: warning-free complete Windows native and web debug builds pass;
all 2,278 native and 2,243 web CTests pass, including native OpenGL, WebGL/WebGPU,
networking/migration/safety and unchanged determinism pins. All 235 shared grammar
checks and the production docs build pass with Clang 23.1.2/Node 24.16.0.
The predictor's text-scratch branch and idle replay checks are included in both
full suites. Initial focused checks corrected a test-harness null argument,
a viewTime diagnostic pin and Predict's expected keyword grammar scope before
these final full runs. No CI, Android, Linux, macOS, MinGW or sanitizers were run.

## Checked static asset references (2026-10-12)

The owner approved checked asset-reference fields for prefab model selections.
Asset<Mesh<V>> is a synthetic builtin ordinary struct with one hidden long
identity field, one instantiation per Mesh type. Ordinary layout/padding,
placement, ownership, task storage, snapshots, packing and hashing apply without
an engine API or runtime type registry. The first spelling/access and limits are
Provisional in docs/spec.md, Checked asset references.

A matching singular named asset converts under an expected reference type.
Component defaults, authored overrides, arguments (including overload selection),
context-typed conditionals and list elements use that conversion. Expressions
retain BIND_ASSET for dependency pruning and editor rename/navigation. A borrowed
Mesh value, collection element or different vertex type cannot supply identity.
Value reads the current asset global through a private generated typed resolver;
the resulting mesh retains existing borrowed lifetime and read-only restrictions.
Empty/unknown IDs resolve to empty geometry, never an unchecked array/pointer.

IDs are the qualified asset name's FNV-1a hash, masked to a positive 63-bit value,
with zero reserved. Codegen rejects collisions among compiled singular meshes.
Changing a model file or declaration order preserves the reference; changing its
qualified name changes identity. Renamed persisted runtime state is not migrated
to the new identity. Synthetic types introduced only in routine bodies are ordered
after checking as well as during ordinary field ordering. No-assets builds still
emit their empty resolver. JSON rejects the opaque builtin through its existing
rule rather than silently dropping its hidden identity.

asset_references E2E covers defaults, prefab/nested-root assignment, match/local
storage, overloaded calls, conditional/list conversion, current-pack reload,
snapshot and packed-world round trips, unchanged match state during local views,
and arbitrary unknown identities. asset_reference_empty covers a late local type
without any assets. Five negative fixtures cover unsupported resource types,
borrowed conversion, hidden storage, readonly Value and vertex mismatch. The LSP
test covers Value and its mesh member completion without exposing identity.
The shared grammar recognizes Asset as a generic type.
An additional --strip-unused-assets generated-C build/run retains a mesh used
only by a spawned prefab field, omits an unused declaration, and passes the same
snapshot/serialization harness with warnings as errors.

Remaining: other resource kinds, collection-element identity, JSON asset-name
serialization, declaration-rename runtime migration and skinned-model preview.
Editor implementation and native UI checks are in notes/editors.md.

Validation: warning-free complete Windows native/web debug builds and all 2,260
native and 2,225 web CTests pass, including OpenGL, WebGL/WebGPU, existing exact
determinism pins and language-server coverage. All 232 shared grammar checks and
the production docs build pass with Node 24.16.0. The final omitted-model footer
change was rebuilt and passed native UI coverage before the full native suite
reached that test. No engine runtime/API change, CI dispatch, Android, other-host
or sanitizer validation was performed for this task.

## Authored component bindings for the native editor (2026-10-12)

Prefab composition retains the resolved component declaration on the original
authored entry, alongside its checked expanded copy. The native editor uses this
source binding to patch existing overrides by the actual component identity,
including qualified/package names. Placement-specific expansion/checking and
generated code remain unchanged; no syntax, runtime call or layout was added.
The editor's package/nested-override cases exercise this binding. App contracts
and validation are recorded in notes/editors.md.

## Asset value copy implementation (2026-10-11)

The owner approved ordinary asset values sharing immutable storage until the first write. Language value semantics stay unchanged: changing a field/local does not change another copy or the catalog. Generated list setters, mutable slots, RemoveAt/Sort, extern mut wrappers, nested ownership/deep-copy loops and confirmed/interpolated container traversal prepare storage with actual ownership before writing. Plain Clear can release a retained asset descriptor without copying its payload. Nested containers and text/maps still apply their existing ownership rules after outer detachment. The approved runtime boundary is `tide_list_prepare`; `notes/ecs.md` records details. Generated asset globals are marked unused because an unreferenced debug asset is legitimate and newer clang warns on set-only globals. `asset_sharing` covers that texture case and generated mutation/ownership paths. `docs/spec.md` and `docs/game/assets.md` record the agreed copy behavior; Texture/Clip remain resource references.

## Functions and methods start tasks, 2026-10-11

The owner's two standing rules (a function does what the code that calls it
could, with an error only at a call from code that can't; no "not yet" where a
feature could work) and no word of theirs on this one: the lead agent said it
would lift the restriction and the owner didn't object. Every rule is the
agent's pick, Provisional in `docs/spec.md` (Functions and blocks; Tasks). It
was the first of the lobby package's engine limits (`notes/lobby-package.md`).

**Surface.** An async function called as a statement in a plain function or a
method starts a task, as in a system. No new syntax.

**Checker** (`check.c`). `check_task_call` lets an inheriting function through
(`inherits`) and notes `decl.starts_tasks`, `starts_at` and `starts_what`
("starts 'Countdown'") on it, the fields a system's own start always set. An
operator and `Interpolate` are refused where the start is written, with
messages of their own; a frag or vert keeps the old one. The call is still a
`task_call`, with the function as `from`.

- **Which world.** A task's world is `decl.task_side`, which follows from what
  the task does, what it awaits or starts and what the functions it calls do;
  a function that starts a decided task acts in that world (`acts[0]` or
  `acts[1]`, with "starts 'X', a task that changes the match" as its `what`).
  Each depends on the others, so `settle_task_sides` settles them together to a
  fixed point, from `check_acts`, before its errors: `mark_act_callers`, then
  an async caller's side from a callee's acts, an async caller's from what it
  awaits or starts, and a plain starter's acts from its task's side. It only
  assigns where nothing was decided; what disagrees is said by the loops that
  always said it (`check_acts`, `resolve_tasks`). It runs only in a program
  where a function starts a task, so no other program's errors change order.
- **The errors are `check_acts`'s**, at each call from code with abilities of
  its own, exactly as a send's: a view or a local handler calling what starts a
  match task, the match calling what starts a local one, `Sample` and
  `Sanitize`, a frag or a vert, an operator or `Interpolate`, a parallel loop's
  step and a comparison. `check_acts` also looks at callees that only start
  tasks nothing decides (`tasks`), which have no `acts`. `check_audio_bodies`
  says "start tasks" for an `audio` declaration.
- **A task nothing decides** (`TASK_EITHER`) starts in the world of whatever
  calls the function. `decl.runs_in[2]`, an async function's worlds, is filled
  for functions and methods that start tasks too, from their callers
  (`runs_world`, in `resolve_tasks`' loop, over `c->calls`), and a task's
  `runs_in` comes from its starter's.
- **The schedule.** `check_acts` sets `starts_tasks`, `spawns` and
  `writes_text` on a system, view or handler that calls such a function, what
  `check_task_call` sets for a start written in it: one thread, in order.
  `mark_act_callers` carries `starts_tasks` through callers, and its early run
  (before systems' bodies) makes a grid foreach whose step calls one go in
  order (`own_cell_only_expr`). `call_acts` counts the call as one that acts.
- **A task's singleton through a function** (`param.task_own`,
  `check_task_params`). A task's component and singleton parameters are
  `task_ref`: not kept in its frame, got again from the world each time it goes
  on. A start had to pass the caller's own parameter, which a function's never
  was. A function's **singleton** parameter is now taken, marked `task_own`,
  and `check_task_params` carries the mark to the parameters of functions that
  pass theirs on to it, then requires every call to pass a parameter of its own
  (a system's, a task's `task_ref`, or a function's `task_own`): a copy is the
  error, at the call, with the line that starts the task. This is what the
  lobby's `CreateLobby(mut LobbyClient client, ...)` needed. A function's
  **component** parameter is still refused, with a note that says why: code
  that runs for an entity holds copies of its components (`gen_entity_copies`
  stores and reloads them around a start), a function's may be any entity's,
  and the task loads the one of the entity it belongs to.

**Codegen** (`codegen.c`). `takes_task(m)` is a plain function or method with
`starts_tasks`. It's handed, after `tide_scene` and before `tide_dice`:
`const tide_entity tide_task_this, const bool tide_task_this_local, const
tide_entity tide_task_scene` (what a task belongs to), and where both worlds
call it (`task_either`: `runs_in[0] && runs_in[1]`) also `tide_world
*tide_task_w, const bool tide_task_local`. Its worlds go through the
parameters there were: `takes_local` is also true of one whose callers run
locally, `takes_world` of one that has callers at all (a local task reads the
match, so it's handed `const tide_world *tide_w`), and `changes_world` of one
only the match calls.

- **What a call passes** (`gen_routine_call`): `task_owner(g, local)`, which is
  a task's own `tide_this, tide_this_local, tide_scene`, a function's own
  `tide_task_*`, or for a system, view or handler what `gen_task_start` always
  wrote (the entity it runs for, and its scene when that's of the task's
  world). `has_local` and `has_world` say whether the calling code has `tide_l`
  and `tide_w`: a local handler has no `tide_w` and the match's code no
  `tide_l`, and a function that starts tasks is handed `NULL` there, the only
  calls that pass one. `own_routine(g)` is the function whose own code is being
  generated, through functions that take an Action, which are copied into
  their caller and use the caller's names.
- **The start** (`gen_task_start`, with `gen_task_start_in` the block it always
  wrote): in a function, the task's own world, or for a task nothing decides
  the worlds the function runs in: one, both behind `if (tide_task_local)`, or
  none, where nothing that runs calls the function, no world has a table for
  the task, and only the arguments are worked out (`(void)(...)`), so a
  package's functions a game never calls still compile without a warning.
- **Order in the file.** A function that starts a task fills the task's frame,
  whose type is known once the tasks' code has been generated once
  (`gen_tasks`). So `gen_routines` leaves `takes_task` functions out and
  `gen_task_routines` writes them inside `gen_tasks`, after the frames and the
  declarations of the start functions; everything else calls them through
  `gen_routine_prototypes`' declarations.
- `call_keeps_order` counts a call of one that gives a value, as one that sends.

**A program where no function starts a task generates the C it did, byte for
byte**: old and new tidec over every source list in `build/debug`, with
`--layout` and without: 265 of 272 the same, five that use what's new and the
old compiler refuses (`tidec_e2e_fetch`, `tidec_e2e_function_tasks`,
`lobby_try`, `tide_lobby_menu`, `tide_lobby_relay`), and `last_light`'s two
failing with both, run outside the game's folder.

**Tests.** `compiler/tests/e2e/function_tasks` (three tests, natively and on
the web: a function's start, two through another function, a sum's left to
right, a struct's method's, an Action function's and its block's, each in the
order written and waiting in the match's table; a task that rolls, the same in
a second world; a task's own call of a function that starts another; a task a
fuse through a function, ending with its fuse; a crate a task spawned joining
its arena and going with it; the local world's from a view through one
function and two, from a view of the match's entities, each task its entity's
and gone with it, and from a local handler, which has no match to hand on; one
task nothing decides started by the same function from the match and from this
machine; two functions nothing calls). `compiler/tests/errors/function_tasks_*`,
13 files, a diagnostic each (`async_start_in_function`, which pinned the
refusal, is gone). Editors: `lsp_functions_send_and_spawn` (nothing was hidden:
completion always offered async functions in a function; the diagnostics at a
view's call are checked).

**Validation** (Windows, Node 24, with the request's time limit of the same
day, `notes/assets-and-files.md`): warning-free native and web debug builds;
2,230 of 2,230 native and 2,199 of 2,199 web tests, 37 of 37 relay tests, and
the docs production build. Linux, macOS, MinGW, Android and the sanitizers
were not run here, and no workflow was dispatched.

**Not built:** a function's component handed on to a task (above); a method's
own value (`this` of a singleton's method) handed on; `Snap`, `Scene.Load` and
`Scene.Unload` in a function; cancelling a task (no design).

## T? fields, 2026-10-11

The owner asked for them ("we have optional types or whatever but not fields
which is very weird; so we need to add those for consistency"): that a field
can be a `T?` is theirs, and every rule of how is the agent's pick, Provisional
in `docs/spec.md` (Errors, Provisional: T? fields; JSON).

**How it's kept.** A field declared `T?` has, as its type, a struct the
checker makes for that `T`: `value`, of type `T`, and `ok`, a bool
(`optional_field_type` in `check.c`; `decl.optional_of` is the `T?` it's for,
that `T?`'s `decl.stored` is the struct, and `program.optional_fields` lists
them). It's a `DECL_STRUCT` that's `builtin`, named as the `T?` is ("int?"),
in no list of names, ordered among `program.structs` after what its value
holds (`order_struct`). So everything that lays a struct's fields out, pads,
hashes, packs, snapshots, sends as deltas, carries over a reload, owns text
and lists, and repairs an input does a `T?` field's with no code of its own.
In generated C it's `tide_optional_<T>` (`name_program` in `codegen.c`: the
type's name with what C names can't hold as underscores, `tide_optional_int`,
`tide_optional_Combat_Stats`, `tide_optional_List_int`, text
`tide_optional_string`, and its place in the list after one that's taken),
in the header with the structs: the value, `bool ok`, padding written out.

**What code sees.** Never the struct. `check_expr_any` ends by turning the
struct into the `T?` (`read_type`), so a member or a method's own field is a
`TY_OPTIONAL` with `e->field` the field (`is_optional_field`), and everything
the language has for a `T?` local works on it unchanged. What takes a value
for a field (`check_expr_want_any`, `type_assignable` in `types.c`) takes what
the `T?` does. `check_default` lets `null` be a default. `check_writable`
refuses one as a `mut` or `out` argument (the C types differ, so nothing can
point at it as a `T?`), and `element_path_in_place` asks what the field is
kept as, so `rows[i].label = "x"` of a `string?` is refused as a `string`'s
is. `optional_field_ok` refuses a grid and a rendering resource. `T??`,
`List<int?>` (any `<>`) and `int?[4]` are the parser's errors
(`parse_decl_type`, `parse_type`), which say a struct with a `T?` field goes
there. `wrapped_what` names a field in the unwrap error.

**Generated C.** `tide_optional_<T>_get(kept)` gives the `tide_result<n>`
code reads (zeros unless `ok`; text through `tide_text_view`), and
`tide_optional_<T>_of(result)` what's kept (zeros unless `ok`; text through
`tide_text_temp`): `gen_optional_helpers`, both `TIDE_HELPER`s in the `.c`.
A read is `gen_optional_read` from `gen_expr`'s `E_MEMBER` and `E_NAME`,
beside text's `tide_text_view`, with `tide_copy_<struct>` first where the
value has a list, as any value taken out of a place is copied. A write is
`gen_as` with the struct as what's wanted (so a struct's value, a default, a
spawn and a send all go through `_of`), and in `S_ASSIGN` and
`gen_element_assign` the field's own branch: `tide_assign_<struct>` where it
keeps text or lists. `has_defaults` and `gen_value` give zeros for one with
no value, whatever its value's struct defaults to.

**A field with no value is zeros.** `_of` gives zeros; `tide_assign_<X>`
(`gen_text_helpers`) ends by releasing the text and lists of each `T?` field
it left with no value (`optional_paths`) and zeroing it, since assigning an
empty list keeps a block; an input is put right before `Sanitize`
(`gen_clear_padding`, and `needs_repair` is true of one); a command's and a
whole input's bits are read into zeros, and a delta's read ends with it
(`gen_bits`). `random_paths` skips them, so nothing seeds a `Random?`.
`type_blends` (`types.c`) says no, so views snap them. `gen_show_helpers`
has a `tide_text_<struct>` for each one shown: the value, or `null`.

**JSON** (`json_holds` in `check.c`; the struct reader and writer in
`gen_json_helpers`): no reader or writer of the kept struct's own. A struct's
reader sets the field to zeros, then, unless the value is `null`, reads the
value (a struct's from its defaults) and sets `ok`; its writer, for a struct
with any `T?` field, keeps a `first` flag instead of fixed commas and leaves
out a field with no value. A struct with none generates what it did.

**A game with none generates the C it did, byte for byte**: old and new tidec
over every source list in `build/debug` (270, with `--layout` and without).
The six that differ have `T?` fields, which the old compiler refuses: the new
e2e and safety programs, the three that build the lobby package, and the
migration test's. `last_light`'s two fail the same way with both, run outside
the game's folder.

**Tests.** `compiler/tests/e2e/optional_fields` (86 checks in Tide: every
kind of `T`, defaults, `null`, `default`, literals, methods, text and list
ownership and copies, lists, maps and arrays of structs with them, past the
end, as text, JSON both ways, C through `extern`, a scene's, events, a query's
rows, the World, a task across waits; in C: a component set and cleared is
the bytes of one never set and the world's hash where nothing's in the heap,
a copy, the world as bytes, a delta, `OPTIONAL_FIELDS_HASH`, which native and
web share, the input from C with bytes beside no value and as bits whole and
as what changed, commands' sizes on the wire and cut short, local fields,
local events and a local component, and a view between two ticks), natively
and on the web. `compiler/tests/safety/optional_fields`.
`compiler/tests/errors/optional_field_*`, 28 files, a diagnostic each
(`optional_field.tide`, the error that fields couldn't be one, is gone).
`migrate_carries_optional_fields_as_a_value_or_nothing`
(`platform/tests/migrate.c`). Editors: `lsp_optional_fields`, and five lines
of the grammar's (`notes/editors.md`).

**The lobby package** (`packages/lobby`) wrote a lobby's change a struct at a
time and joined the texts, as `Json.Write` wrote every field. It writes one
`ChangeSaid` of `T?` fields now, and `LobbyChange` has `T?` fields where it
had a `sets` flag beside each (`notes/lobby-package.md`).

**Validation** (Windows, Node 24): warning-free native and web debug builds;
2,217 native and 2,186 web tests pass, the web's with the same
`OPTIONAL_FIELDS_HASH`; 225 grammar checks; the docs production build. Linux,
macOS, MinGW, Android and the sanitizers were not run here, and no workflow
was dispatched.

**Not built**: a `T?` as what a list, a map, a set, a grid or an array holds;
a `T?` field as a `mut` or `out` argument; `??=`; `cond ? value : null`
(no local has it either); blending a value between two ticks that both have
one; a reload from `T` to `T?`; `null` written in JSON; a shorter delta for
an input's `T?` (its value's change is sent beside the flag's); a `T?` on the
GPU.

## JSON as a game's types, and text as bytes, pieces and numbers, 2026-10-11

The owner approved typed JSON generated at compile time ("yeah I like that
static thing; makes it simple, straight forward"; a dynamic JSON value was
explicitly not wanted now) and the names of the text primitives ("these are
good to have anyways"). Everything else is the agent's pick, Provisional in
`docs/spec.md` (JSON; Text, Bytes, pieces and numbers).

**Surface.** `Json.Read<T>(string | List<byte>) -> T?`, `Json.Write(T) ->
string`, `[Json("key")]` on a struct's field, `text.ToBytes() -> List<byte>`,
`string.FromBytes(List<byte>) -> string?`, `text.Split(string | char) ->
List<string>`, and `int.TryParse`, `long.TryParse` and `float.TryParse`
`(string text, out T value) -> bool`. `T` for JSON is a struct, a `List<T>` or
a `Map<string, T>` of bool, byte, int, long, float, char, string, enums,
structs of the game's, lists, arrays and maps by text.

**Parser.** `at_type_argument` (`parser.c`) takes a type with types of its own
after a method's name, `Json.Read<List<Score>>(text)`, `Map<string, int>`'s
comma only inside an inner `<>`, so `F(a.x < lo, hi > (y))` still reads as two
comparisons. The type is parsed by `parse_type` and closed by `close_angle`
as `world.Get<Health>` always was.

**Checker** (`check.c`, the block before `check_method`). `Json` is a
built-in owner (`builtin_owner`, `is_builtin_name`: a game declares nothing of
that name). `check_json_call` resolves the type in `<>` with `resolve_type`,
checks the root and everything in it (`json_takes`, `json_holds`, which names
the field that holds what JSON has nothing for), registers the type in
`program.json_roots` (one entry a type, with which of the three functions are
used) and names the call's C function (`tide_json_read<n>`,
`tide_json_read_bytes<n>`, `tide_json_write<n>`). `mark_json` sets
`decl.json_reads` or `decl.json_writes` on the type and the types in it, as
`mark_shown` does, behind `builds(prog)`. `check_from_bytes` is
`string.FromBytes`, reached before the built-in owners as `string` is no type
keyword's owner. `int`/`long`/`float.TryParse` are in the signature table
(`builtins.c`, through `add_gui`, which reads `out` in a parameter list);
`check_parse_call` checks the `out` argument as `check_gui_call` does a
widget's. `ToBytes` and `Split` are text's methods in the table; the check
makes `List<byte>` and `List<string>` (`builtins_use_io`) only where one is
called. All of them are `CALL_JSON`: c_callee with its arguments as values,
text a `tide_str`, an `out` one by address. `stands_alone` lets a `TryParse`
be a statement. `[Json]` is `check_json_attribute`; a field's key is
`json_field_key` (`ast.h`), read off the attribute, so `field` gained nothing.
Each is refused in code the GPU runs (`gpu_refuses`).

**Codegen** (`codegen.c`, `gen_json_helpers`, after `gen_show_helpers`). For
each marked enum, struct, list, map and array, a reader
`bool tide_json_get_<type>(tide_json *j, <stored> *v)` and a writer
`tide_str tide_json_put_<type>(tide_str a, ...)`, declared before any is
defined, so a struct with a list of itself works; then each root's functions,
which give a zeroed `tide_result<n>` unless the whole text was one value.
Readers fill values where they're kept (a list's slot from `tide_list_add`, a
struct's field, text as a `tide_text` in the scratch area), so no value is
copied through the stack on the way and recursion costs a frame of pointers.
A struct's reader starts from its declared defaults (`gen_default`), a `null`
is read by `tide_json_null` before each part, and keys go through one
`tide_json_field` call against a static table of the struct's keys. Writers
take structs and arrays by address. `string.FromBytes` has one adapter,
`tide_text_from_bytes`, in a game that calls it. The header includes
`tide/json.h` only when `json_roots` has entries. `writes` counts a
`CALL_JSON` with an `out` argument, so a `TryParse` keeps its turn like
`Map.TryGet`; a statement of one goes through `gen_expr`.

**A game with none of it generates the C it did, byte for byte**: old and new
tidec over every source list in `build/debug` (259; the two that differ are
the new JSON e2e and safety programs, which the old compiler refuses), with
`--layout` and without.

**Runtime** (the agent's, listed in `notes/runtime-ownership.md`):
`engine/src/json.c` with `tide/json.h` (the reader and the three writing
helpers), `tide_str_parse_int/long/float` and `tide_utf8_valid` in
`tide/text.h`, and `tide_str_to_bytes`, `tide_str_from_bytes`,
`tide_str_split` and `tide_str_split_char` in `tide/list.h`
(`engine/src/text.c`, beside the search they use).

**Numbers.** Text already showed floats exactly (`shortest_digits` in
`text.c`, Burger and Dybvig), so writing reuses `tide_str_add_float`; only
negative zero (`-0`) and the values JSON has no number for (`null`) are the
writer's own. Reading had nothing in-house: the GUI's number fields use
`strtof`, which is local and left as it is (Open in the spec). `json.c` reads
a number's digits once into `number` (128 kept, a flag for a nonzero digit
past them, a 64-bit power of ten that saturates) and makes a float by long
division of two big integers (`wide`, 40 words): 24 bits, a round bit, and
whether anything is left, rounded to even, with the floats under the smallest
normal one taking fewer bits. Past 39 decimal digits it's no float, under
1e-46 it's zero, so the integers are bounded whatever the text. Over 100,000
random texts of up to forty digits with exponents it agreed with this
machine's `strtof` on every one (a one-off check, not kept as a test: the
kept ones pin bits).

**Safety** is in `notes/memory-safety.md`.

**Also fixed**: `gen_print_value` wrote a `case` for every member of an enum,
so one with two names for a number (`Custom = 7, Alias = 7`) in a component
generated C that didn't compile. Found by the JSON e2e's enum.

**Tests.** `compiler/tests/e2e/json` (90 checks in Tide: every kind of field,
defaults, nulls, unknown and repeated keys, round trips, bytes, what's
refused, escapes and pairs, enums by number and alias, nesting at the limit,
lists and maps as the value, 21 floats at the edges, NaN and infinities,
`ToBytes`/`FromBytes`/`Split`/`TryParse`; in C, the floats' pinned bits, the
written text, a copy, the world as bytes, and `JSON_HASH`, which native and
web share), natively and on the web. `compiler/tests/safety/json`.
`compiler/tests/errors/json_*`, `string_*`, `parse_*` and
`text_split_arguments`, 27 files, a diagnostic each. `tests/test_json.c`
(eight runtime tests: the float table, every float's text read back and
against `strtof`, ints, each reader call, a hundred texts that are and aren't
JSON, depth, the two limits, a world's list in chunks, the writers) and
`text_splits_and_goes_to_bytes_and_back`; `crossplatform_numbers_from_text`
in `tests/test_crossplatform.c` pins 100,000 texts' bits and every float's
text. Editors: `lsp_json_and_text_primitives` (`notes/editors.md`).

**Validation** (Windows, Node 24): warning-free native and web debug builds;
2,170 native and 2,141 web tests pass, the web's with the same `JSON_HASH` and
cross-platform hash; 221 grammar checks; the docs production build. Linux,
macOS, MinGW, Android and the sanitizers were not run here, and no workflow
was dispatched.

**Not built**: a dynamic JSON value; `T?` fields (built since: see T? fields, above);
vectors, colors, sets and maps by an int or an enum (built 2026-11-14, the section at the top); telling why a read gave
nothing; indented output or leaving out defaults; `Join`, `byte.TryParse`, a
`Parse` that fails; `TryParse` in the GUI's own number fields.
## AnimationCatalog and bool/out lookup, 2026-10-11

The owner approved the catalog name `AnimationCatalog` and bool/out lookup.
It replaces the former `Animations` type without an alias. Animation and bone
catalogs use `TryGetAt(index, out result)` and
`TryGetByName(name, out result)`; Skeleton uses the latter for bones.
Success assigns the selected value; failure assigns the value type's `default`.
Exact original names, ambiguity rejection, unnamed index access, checked dot
members, flattened source order and each clip's source skeleton are preserved.
The historical entries below describe the preceding API.

`skinned_arguments` checks outputs through the ordinary out-argument machinery,
including named source order, exact types, writable places, delayed locals,
discards, capability checks and definite assignment. Lookup counts as a writer
for ordering and discarded-call analysis, while its receiver is read-only.
Generated adapters copy a selected Animation before assigning through its
existing owned-struct helper; failures release any previous owned result.
Bone failure writes the default Bone. No engine API, canonical asset bytes,
pack format or sampling arithmetic changes. Editor and asset coverage are
recorded in their notes. Warning-free native and web debug builds pass all
2,150 native and 2,121 web CTests, including deterministic hashes and GPU
checks. The docs site build passes. Final diagnostic/hover wording and equivalent
lookup dispatch cleanup also pass the focused lookup/catalog/LSP checks.

## Delayed locals and switch expressions, 2026-10-11

The owner approved both features after showing a local `Animation` selected by
a statement switch. Explicitly typed locals may omit initialization. `var`
still needs a value. A delayed read-only local is initialized once on every
reachable path before reading it; `mut` permits subsequent writes. A statement
switch needs an assigning or terminating default, including for enums.

`assigned.c` tracks definite and possible assignments separately and excludes
unreachable paths from joins. Read-only delayed locals are whole values;
mutable structs retain the existing field-by-field assignment analysis.
Reachable loop back edges are visited again to reject repeated initialization,
while declarations reset their state for each iteration. Callback blocks are
also checked for repeating initialization. Sort's existing capture-write
restriction still rejects initialization of an outer delayed local; a local
declared inside its comparison can be initialized each invocation.
Plain assignments and `out` calls initialize a delayed local; compound writes
and `mut` calls require an initialized mutable value. Generated C gives storage its safe type
default, including padding, without making a source-level read legal.

Switch expressions use `selector switch { constant => value, _ => fallback }`.
The checker validates constant labels, duplicate folded values, a single final
fallback and compatible result types, supplying contextual types to default,
null and collection literals. Each arm owns its out-local scope. Parsing binds
switch after unary operators and before arithmetic. Constant folding supports
integer and boolean results; fully constant expressions also work in field
defaults and constants. Pattern matching and guards remain unbuilt.

C lowering captures the selector once and evaluates only the selected arm,
preserving surrounding operand order. An arm captures an owned collection
value before later operands can change its source, and marks that temporary
as already copied. Existing task-frame declarations preserve selectors,
branch-local temporaries and delayed locals across awaits, snapshots and
replay. No runtime API or ABI changed. GPU and editor details are in
`notes/shaders.md` and `notes/editors.md`.

Coverage: `e2e/switch_values` checks branch initialization, fresh loop locals,
mutable struct fields, out calls, Animation values, constant defaults,
integer/byte/char/enum selectors (including unnamed enum numbers and the
minimum long), inferred/contextual values, lazy effects and operand order,
owned list copies, async waits and snapshot replay. The `delayed_*` and
`switch_value_*` error fixtures pin invalid reads/writes, repeating paths,
missing fallback, duplicate/type/nonconstant labels and result mismatches.
Validation on Windows with Node 24.16: warning-free full native and web debug
builds; integrated suites 2,115/2,115 native and 2,087/2,087 web, including OpenGL,
WebGL and WebGPU CPU/pixel parity and unchanged determinism checks. The final
comparison coverage addition passes 32 focused native and 31 web checks,
including the full native language-server suite, the positive fresh-local
callback and the existing comparison-capture rejection. All 219 grammar
checks and the production docs build pass. Linux, macOS, MinGW and Android
coverage remains CI's job; no workflow was dispatched.

Integration with contextual enum shorthand supplies the selector's enum to
labels and the destination/common arm type to shorthand results. E2E, GPU
parity and LSP formatting cover both typed results and inference from an
ordinary qualified arm. Merge conflicts in the spec and subsystem notes keep
both feature descriptions; the compiler/editor implementations merge cleanly.
The subsequent enum-count/cast-guidance merge also keeps both spec/notes
descriptions. Warning-free native/web rebuilds and 42 focused checks on each
target pass, covering both features' E2E and errors, enum counts/casts, shader
goldens, OpenGL/WebGL/WebGPU parity and the full native language-server suite.
All 219 grammar checks and the production docs build pass again after that merge.

## Contextual enum members, 2026-10-11

Owner-approved `.Idle` shorthand uses the expected enum type. The parser keeps
an `E_MEMBER` with `enum_shorthand` and an implicit `E_NAME` receiver; no new
expression kind, runtime ABI or generated representation is needed. The checker
binds that receiver from typed initialization/assignment, field and parameter
defaults, returns, ordinary arguments, container elements/keys, comparisons and
switch labels. Typed conditionals carry the expected enum into both branches;
otherwise one ordinary branch can supply the other's type. Overload resolution
defers shorthand like `default`, requires enum parameters and never picks an
enum by its member names. Missing/non-enum context and ambiguous overloads need
the qualified spelling. Built-in signatures and fixed Sample filter/wrap
parameters use the same members; implicit built-in enum names retain generated
declarations, bold-font and trilinear flags. Checking still runs ordinary
assignment/capability rules. Source evaluation order and enum numeric values
are unchanged.

Regression coverage: `enum_shorthand_uses_expected_types` in the native/web
`enums` E2E, the `text` E2E's built-in enum arguments and return, four
`enum_shorthand_*` error fixtures, and unchanged GLSL/WGSL goldens for `lit`,
`maps`, `declared` and `cubemaps`. Editor behavior and validation are recorded
in `notes/editors.md`. The spec and Language basics page document the feature;
untyped `var state = .Idle` remains an error. This adds no general backward
type inference, enum-member search or attribute-specific shorthand contexts.

Final validation after merging dev: full Windows native debug (2,085 tests)
and web debug (2,057 tests, including WebGL/WebGPU) pass with Node 24.16.0.
The docs production build and all 217 shared grammar checks pass. Other native
platforms, sanitizers and Android were not run on this Windows machine.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Language

- Enum member counts and cast guidance (2026-10-11, requested by the owner):
  `EnumType.Count()` is a compile-time `int` counting declared members, including
  aliases and a member named `Count`. Explicit numeric values, gaps, negative
  values and backing storage do not change it; `EnumType.Count` remains the
  user's member. Qualified and built-in enum types work. The existing
  `named_enum` lookup preserves local/parameter/field shadowing; calls take no
  value or type arguments and are static, not enum-value methods.
  `CALL_ENUM_COUNT` retains the source call for editors, folds in integer
  constant expressions and emits a literal in C. No runtime API or layout
  changes. E2E enums cover aliases, sparse values, forward declarations, enum
  initializers, constants, field defaults, array lengths, case labels, built-in
  enums and advancing/wrapping a zero-based enum. Error fixtures pin arguments,
  type arguments, instance calls and discarded results.
  The parser recognizes unambiguous `(Type)value` forms, including qualified
  targets and grouped operands, rejects them and prints the exact `Type(value)`
  replacement. Existing parenthesized arithmetic, indexing, postfix steps and
  failable unwraps keep their parsing; ambiguous following operators remain
  expressions. Cast int/float/enum/qualified error fixtures and the LSP recovery
  regression pin the guidance. Enum `Values()` remains unimplemented.
  Editor and GPU integration are recorded in their notes. Validation: complete
  native debug (2,094 CTest entries) and web debug (2,066) suites pass after
  merging dev's contextual enums and texture work, using Node 24.19.0.
  The first native run caught Count completion leaking into enum case
  labels; after the editor-only fix, the full 215-test language-server suite
  was rebuilt and rerun successfully. Shader probes pass on native OpenGL,
  WebGL and WebGPU, and the production docs build passes. Other native platforms
  and Android were not run locally; CI was not dispatched.

- Sample argument bookkeeping (2026-10-11): `skinned_arguments` preserves the
  existing `expr.written` source list when it appends an omitted Playback.Clamp.
  `expr.args` still contains the same full parameter values; named evaluation
  order and generated operations are unchanged. This corrects editor hints for
  the synthetic default; regression and validation are in `notes/editors.md`.

- Conservative release asset pruning (2026-10-10): `codegen_options.strip_unused_assets` defaults false and invokes `program_strip_unused_assets` before any codegen asset metadata is collected. Checking remains unchanged and validates every declaration. The collector follows checked bindings, constants, all emitted helpers/methods, type and omitted argument defaults, operators, statement/expression children and GPU sampler/data metadata; generated types are conservative roots for implicit defaults and runtime Decode. It compacts only `program.assets` in declaration order, with iterative pointer-visited traversal for shared/cyclic graphs. This is declaration pruning, not routine reachability: a reference in an unused helper or type default retains its asset. External C-host/API/pack uses require caller opt-out, which is the default and the automatic CLI/CMake policy whenever C/C++ or prebuilt libraries are present. All seven `tidec_asset_usage` tests passed; asset pack, loader, fingerprint and watch behavior is recorded in `assets-and-files.md`.
- Decimal numeric literals accept a lowercase `deg` suffix (2026-10-10, approved by the owner): `180deg`, `22.5deg`, `.5deg`, `1e2deg` and digit separators. They are ordinary `float` values in radians; unary minus works normally, and variables still use `Math.Radians`. The suffix is exclusive with `f`/`L`, is not allowed on hex/binary literals, and cannot follow a variable or expression. `lex_number` makes these `T_FLOAT`; `parse_primary` strips separators, reads the degree value directly as binary32 with `strtof`, rejects a nonfinite input, then multiplies through the existing `tide_radians_f`. `expr.is_degrees` and `float_value` keep that single converted value while `text` keeps the full source spelling for editors. C codegen emits a round-tripping, nine-digit single-precision literal; GPU lowering uses the same stored value (`notes/shaders.md`). No runtime API or angle type was added. Lexer tests (`tidec_lexer`), `compiler/tests/errors/degree_*` and `compiler/tests/e2e/math` cover suffix boundaries, malformed forms, overflow, float typing, defaults, arithmetic, named scalar Euler calls and bit-identical results to `Math.Radians` on the CPU, including binary32 input rounding, signed zero, underflow and subnormals.
  - Validation: all 2,029 native debug and 2,001 web-debug tests passed, including the OpenGL/WebGL/WebGPU degree probes. The final subnormal additions passed the native math executable and web math test. Grammar tests (208), the focused LSP test and the docs production build passed. The installed package built the literal/scalar/vector/named sample for desktop and web and ran three hidden desktop frames; all 2,434 installed files matched the package, and the updated active VS Code extension's grammar matched the source.
- `quaternion.Euler` takes either a `float3 radians` or three scalar `float x, float y, float z` arguments (2026-10-10, requested by the owner). Both use radians and the existing Z-X-Y rotation order; integers widen normally and the scalar form accepts named arguments. Its signature packs the scalar arguments with `tide_f3` before calling the existing `tide_euler_q`, with no new runtime API. `gen_builtin_call` omits the pack's leading comma when the call has no hidden receiver/draw/audio argument; existing packed draw settings keep their generated C. `compiler/tests/e2e/math` checks bit-identical vector/scalar/named results, integer widening, field defaults and side effects evaluated once in written order, including reordered names. GPU lowering and editor tests are recorded in `notes/shaders.md` and `notes/editors.md`.
  - Validation: all 2,016 native debug and 1,989 web-debug tests passed, including OpenGL/WebGL/WebGPU shader probes; the docs production build passed. Packaged and installed Tide built the scalar/vector/named sample for desktop and web and ran three hidden desktop frames. All 2,434 installed files match the validated package.
- A builtin struct used only as a literal need not have any stored fields in a game. `gen_sounds`'s optional voice helper is `TIDE_HELPER`, so `Sound { }.bus` compiles under warnings-as-errors even when no local state keeps a `Sound`. The existing type and default rules remain unchanged; audio and bus regressions and the package use are described in `notes/audio.md`.
- The compiler's arena (`common.c/.h`) has `arena_checkpoint`/`arena_rewind` for a temporary allocation scope. A mark keeps the current block and used offset; rewind frees newer blocks and restores that offset, preserving everything before it. No pointer allocated after a mark may be published into surviving state, and a mark cannot cross `arena_reset` or an earlier rewind. The editor uses this only around response builders that read the completed analysis and copy all output into a heap-owned JSON buffer; writers that reset/reanalyze or populate retained caches are excluded. `notes/editors.md` records the exact scoped writers, protocol regressions and repeated-request memory measurements.
- A read-only method receiver follows the same container-copy rule as a read-only argument when a `mut` or `out` argument can change it (`gen_routine_call`): its lists, maps and sets are copied after the arguments are worked out, including implicit calls on a method's own value. Calls with no writable container argument keep the existing direct receiver path. `compiler/tests/e2e/evaluation_order` checks field, local and implicit receivers, an aliased whole-struct argument and replacement through `out`, reordered named arguments, nested lists/maps, text elements and sets, with the caller's changes checked beside the receiver's original values.
- Map/set foreach uses `tide_map_next` with insertion-order and index-hint locals (`gen_map_foreach`), rather than retaining a raw entry index through compaction. Tasks spill both integers, never an entry pointer. Generated map entries start with `long tide_order`, and `type_layout` matches the runtime's 24-byte, eight-aligned map. A map ABI marker in the generated header distinguishes games compiled against the older opaque map representation. `compiler/tests/e2e/map_iteration` covers ordinary and waiting loops; representation compatibility and hot-reload markers are described in `notes/hot-reload.md`.
- Control-flow checks share `fold_bool` (`compiler/src/check.c`, declared in `ast.h`) with compile-time integer choices: named bool constants, constant integer and bool comparisons, and their operators and conditionals mean the same thing for return completeness, switch-section exits, loops that cannot finish, and definite assignment (`assigned.c`). `breaks_out` follows the reachable side of a constant `if`, so an unreachable break doesn't make such a loop able to finish. Type and capability checking still visits both branches; only the paths considered for completeness change. `condition_text` (`codegen.c`) writes known conditions as `true` or `false`, so clang sees the same completeness even when the original expression calls an integer helper. A known condition's executed path is pure, so its hoisting is skipped too; its `out` and pattern declarations stay, so skipped locals exist and skipped calls stay skipped. `compiler/tests/e2e/constant_flow` checks those forms, `out` locals after constant `&&` and `||`, and skipped side effects (including ternaries with several calls on their skipped side); `errors/constant_flow_*.tide` keep false conditions, runtime conditions, reachable breaks and invalid unreachable code checked.
- `Color` constructors take numeric scalars and vectors totaling 3 or 4 channels, in order, as vector constructors do (agreed 2026-10-07). `Color(uv.xy, 0)` is `Color(uv.x, uv.y, 0)`, with alpha 1; four channels supply alpha. Ints and int vectors widen to floats, and each argument evaluates once, left to right, on the CPU and GPU alike.
- `Math`'s component-wise functions take a `Color` (the owner, 2026-10-08: "Color is essentially a float4 anyways"; that it's all of them, and that a color mixes with colors and numbers but no vector, are Claude's picks, Provisional in `docs/spec.md`, Vector math): `Math.Lerp(a, b, t)`, `Clamp`, `Saturate` and the rest, channel by channel, alpha too, giving a `Color`. `unify` in `compiler/src/builtins.c` picks `Color` as the call's type; a number beside one is splat (`tide_c_splat`; `vec4(x)` in a shader, `gen_as` and `ex_as`); the CPU's are `tide_<name>_c` in `tide/color.h`, `tide/math.h`'s scalar functions on each channel, and the GPU's are the float4 ones, as a color is a `vec4` there. `compiler/tests/e2e/math` and `compiler/tests/shaders/colors` check them.
- Expressions evaluate left to right on every platform and at every optimization level, whatever order C would pick for a call's arguments, an operator's operands or an initializer's fields (`docs/spec.md`, Evaluation order). Codegen runs what has side effects in a statement before it, into temporaries, in source order (`hoist_ordered` in `compiler/src/codegen.c`): spawns, widgets and calls that draw, calls to C, and calls that write (a `mut` or an `out` argument, a `mut` method, a list's, map's or set's change), with the functions, methods and operators that make them. In a statement with a call that writes, a value worked out before it that it could change is read in its turn too, into a temporary of its own (`tide_read<n>`, with its lists copied), a compound assignment's target among them, and a value worked out after it has the call run before the statement. What's written out several times in C (a vector's parts, a swizzle, a compound assignment's index) runs once, from a temporary. A statement with none of these generates the C it always did. Awaited calls collect their arguments through `arg_in_turn` too: named arguments evaluate in written order before their values go into the child task's frame in parameter order. `compiler/tests/e2e/evaluation_order` checks the results, the same natively and on the web, whose compilers pick different orders, including awaited named arguments, positional arguments before reordered named ones, reads beside writes and nested `out` calls, defaults, and arguments evaluated once before a child task waits.
- **`++i`, `i++`, `--i` and `i--` are expressions too, as C#'s** (the owner, 2026-10-08, of `(++some.count % 2 == 0) ? logo : test`: "i feel like this should be possible?"; they were statements alone, by a Provisional pick; the rules are Claude's picks, Provisional in `docs/spec.md`, Loops). What's built, and what code relies on:
  - **It's an expression that holds its statement:** `E_STEP` (`compiler/src/ast.h`: `lhs` the variable, `op`, `postfix`, and `step`, the `S_ASSIGN` a statement of it always was, sharing `lhs` as its target). `new_step` in `compiler/src/parser.c` makes both, from `parse_unary` (before) and `parse_postfix` (after). `parse_simple` gives back the `step` when the expression it read is one, so `i++;` and a for's step are the `S_ASSIGN` they were, and everything that reads statements (counted loops, a parallel loop's window, batches) sees what it did: old and new tidec over every game's source list, with `--layout` and without, 263 games the same.
  - **The checker checks the statement** (`check_step_value` in `check.c`, which runs `check_assign` on `step`): what a target can be, `mut`, views and the match, a for's variable are that code's, with its messages. The variable counts as read. The type is the target's: an int, a long, a byte or a float.
  - **Codegen runs it before its statement, always** (`hoist_ordered`): the variable read once (`tide_was<n>`), what it becomes worked out from that (`tide_stepped<n>`, by `gen_binary`, as the statement's own arithmetic), and the assignment of that, a copy of `step` with `=` and the temporary for its value. The expression is the first for `i++` and the second for `++i`. **Its value never comes of reading the variable back:** a parallel loop's step reads the grid as it was, so `++cells[at]` read back would be the old cell. It's a write (`writes`), its variable a place (`collect_ordered`), and it must hoist (`must_hoist`), so the evaluation-order rules are a `mut` call's: values beside it are read in their turn, and on a side of `?:` or the right of `&&` it's inside the unit's `if`. The assignment is generated by `gen_stmt` with `gen.bare` set to it, which skips that statement's own hoisting: what the variable runs (an index) is in temporaries already. An expression kind that isn't run through `hoist_spawns` before it's generated would write `tide_not_hoisted`.
  - **A parallel loop's step takes them** (refused at first, lifted the same day when the owner asked): what plans a step reads its assignments, so the two places that do see a step's own (`window_assign` in `check.c`, called for a statement and from `window_expr` for an `E_STEP`'s `step`: a list element's window mark, and a grid write the window can't take; `own_cell_only_expr`, which checks `step` as the assignment it is, so a foreach over a grid still runs at once). `check_writable` keeps a step to its own variables, cell and element as for any assignment. The list loops' flat and batch paths (`flat_list_expr`, `batch_list_expr` in `codegen.c`) don't know the kind, so such a step goes the general way.
  - **Code the GPU runs takes them, each run before its statement** (`st_steps` in `compiler/src/shader.c`, from `st`, which is a wrapper around `st_one`; also lifted the same day): WGSL has no `++` as a value, and GLSL leaves the order of operands open. For each, in the order written, a variable `tide_step<n>` gets the target's value before the step's assignment (`st_assign` of `step`) for `i++`, or after it for `++i`, and `ex` writes that name (`expr.hoisted`, set for the statement and cleared after it, as the CPU's code sets its own). The shader writer has no reads-in-their-turn, so what would make the value differ from the CPU's is refused, each with what to write: the statement naming the variable anywhere else (`names_variable`: a function can only reach a local it's passed), a step on a side of `?:` or the right of `&&`/`||` (WGSL's `select` works both sides out), a target that's no local or parameter, and one inside an expression on a for's or a while's own line, which runs again each round. A refused one is said once (`hoisted` is "0" for the statement).
  - **Editors:** `walk_expr` and `expr_end` in `compiler/lsp/analysis.c` know the kind, and the formatter already kept `++` against its variable (`lsp_increments_as_values`).
  - Tests: `compiler/tests/e2e/increments` (each form, its turn among reads, arguments and a compound assignment, `?:`, `&&`, a while's and a for's condition, fields, a list's and an array's element, a map's value, long, byte, float, a system, a view with a local singleton, and parallel loops over grids and a list and a foreach that runs at once, each step checking the value it was given); `compiler/tests/errors/increment_value_*.tide`; `compiler/tests/shaders/steps` pins the GLSL and WGSL; the `Rest` probe of `tide_platform_shaders` (`steps`: CPU against GPU, in a frag and a vert).
- **`char` is one character of text, and `text[i]` and a foreach over text give one** (the owner, 2026-10-08, of a card with three answers to what `text[i]` gives, a one-character `string`, the code point as an `int`, or a `char` type: "C; its the non-lazy approach"; the gap was found writing `examples/samples/two-forks`, which walked its levels' plans with `plan.Substring(i, 1)`. The rules are Claude's picks, Provisional in `docs/spec.md`, Text). What's built, and what code relies on:
  - **It's a kind of its own that's an int underneath** (`TY_CHAR`, `compiler/src/ast.h`; `int32_t` in generated C, by `types.c`'s table): its code point, so layout, hashing, snapshots, deltas and the world as bytes see four plain bytes and nothing new. `type_assignable` lets one go where an `int`, a `long` or a `float` does, never the other way. It isn't `type_is_numeric`, `type_is_integer` or `type_dim`'s: what goes by those doesn't take a char. **A place that names `TY_INT` in a list of kinds needs `TY_CHAR` beside it**, and has it: what says which values go where (`element_ok`, `grid_cell_ok`, `array_element_ok`, `map_key_ok`, `equatable`, `text_shows_value`), codegen's `gen_as` and `gen_c_as` (to a float or a long), `gen_default`, `scalar_kind`, `flat_list_value`, the lists' compare helpers, `gen_bits`, `has_enums` and `gen_repair_value`, `gen_shader_value`, and the shader writer's `ty`, `type_words`, `put_value`, `map_fits`, `st_switch` and `ex_as`.
  - **The literal is an `E_INT` that says it's a char** (`expr.is_char`, its code point in `int_value`; the lexer's `T_CHAR`, whose text keeps its quotes, read by `lex_char`; `parse_primary` decodes it). So what reads an int literal reads it with no code of its own: `fold_int` (a case's label, a constant), codegen's `E_INT`, the checks of a literal index. **What reads an `E_INT`'s digits again from `expr.text` has to ask `is_char` first**: the shader writer's `int_literal` did, and wrote every char literal as 0 until it didn't.
  - **To an operator a char is an int**: `binary_result` promotes it as it promotes a byte, after text's joins and before everything else, and unary `-` and `~` give an int. `unify` in `builtins.c` takes one as an int for `Math`'s functions. `char(n)` is `CTOR_CHAR` (`check_construct`): `tide_char_of` in generated C, inline in `tide/text.h`; the same bounds through `?:` or `select` in a shader, its argument written out five times, which costs nothing there as steps are hoisted; `fold_int` works it out for constants. `int(c)`, `long(c)` and `float(c)` are `CTOR_SCALAR`.
  - **A text's characters.** `check_index` gives a char for text, and `check_writable` refuses to write through one (an assignment, which `check_assign` hands it before anything else, a step, a `mut` or `out` argument). Codegen writes `tide_str_char(text, i)`. A foreach over text (`S_FOREACH`, in `check_stmt` and `gen_stmt`) keeps the text as the loop found it, a byte offset and a count (`tide_all<n>`, `tide_at<n>`, `tide_i<n>`, declared to a task as an array's loop declares its own, so a wait in the loop keeps them), and reads `tide_str_next(text, &at)` as many times as the text has characters.
  - **The runtime** (`tide/text.h`, `engine/src/text.c`). `tide_str_char` and `tide_str_next` are inline for text of a byte a character (`bytes == chars`, and the byte under 0x80), and call their `_wide` forms otherwise: `byte_of_char` counts the bytes that start a character eight at a time from the text's start, and `decode` gives U+FFFD for bytes that are no character's. Both go by the text's own counts, so an index anywhere, and one past a piece's own end with its text going on behind it, reads `'\0'`. `tide_str_add_char` adds nothing for 0, and `tide_str_add_char_quoted` is how a value shows one inside it (`gen_show_part`). The members' char versions (`tide_str_index_of_char` and the rest) come after the text ones in `builtins.c`'s table, which is what makes a call with text pick text's: the first that fits wins.
  - **`Substring` gives a piece where its text is** (behind the language: it copied its characters into the scratch area unless they ended its text, and walked from the start twice): `{ptr + from, bytes, length}`, the second walk going on from where the first got to. A piece's next byte is its text's, and a NUL only at the text's end: `tide_str_c` copies one that has none, as it always did for text that another was joined to in place (`grow`), so what hands text to C goes through it as before. `at_top` is false for a piece that doesn't end its text, so joining to one copies. `Trim` still copies what isn't its text's end.
  - **Inputs and commands** send one as 21 bits (`gen_bits`) and repair one as they repair an enum (`has_enums`, `gen_repair_value`: one that isn't `tide_char_of` of itself is the field's default).
  - **Hot reloading** carries a char field over to a char field of the same name (`TIDE_LAYOUT_PLAIN`: by its type's name and size). To an int, or from one, the field starts over.
  - **Editors.** In tidels, `T_CHAR` ends an operand for the formatter (`ends_operand`), nothing completes inside one, and the type has its hover, `default`'s, and `char(...)` and `int(char)` in signature help. The grammar scopes `'a'` as `string.quoted.single` with its escapes, as one `match` so a lone quote takes nothing with it, and `char` as a primitive; `language-configuration.json` pairs the quote and keeps `'{'` from indenting the next line.
  - **Measured** (2026-10-08, release on Windows, a Ryzen 9 7900X shared with other sessions and the test suite, 60 to 74% busy; the best of five rounds; a scratch harness that includes the generated C, not a benchmark of the repo): nanoseconds a character for a loop that does what two-forks' `LayOut` does with each (compares it with four literals and looks it up in `"nesw"`), over text of 72, 1,024, 4,096 and 65,536 characters. Of a byte a character: `Substring(i, 1)` before, 51, 330, 1,200 and 19,000 (it was quadratic: 1.2 s for one pass over 65,536); `Substring(i, 1)` now, 17, 17, 20 and 21; `text[i]`, 5.8, 5.9, 6.4 and 10; `foreach`, 6.0, 6.0, 6.3 and 10; C over the bytes, 3.2, 3.1, 3.4 and 4.5. With every eighth character two or three bytes: `Substring(i, 1)` before, 70, 760, 2,600 and 54,000; now 29, 137, 446 and 7,100; `text[i]` 17, 124, 479 and 7,300 (still quadratic, as it counts from the start each time); `foreach` 8.5, 8.3, 12 and 14.
  - **Tests**: `compiler/tests/e2e/chars` (literals and escapes, what compares and converts, a text's characters past both ends, foreach with `break` and `continue` and over a text its body changes, joining and showing, text's members, pieces of text, `switch` on a char and chars as an int's cases, overloads by char, int and text, `mut` and `out`, fields, arrays, lists, maps, sets and a grid's cells, a list sorted, an input repaired and packed whole and as a delta, a command over the wire and one with bits no character has, a task's loop across its waits, a parallel loop's steps, a view's copy, snapshots and the world as bytes, and a pinned hash the web shares), natively and on the web; `compiler/tests/errors/char_*.tide`, `text_index_*.tide`, `switch_text`, `foreach_text_type` and `index_not_list`, a file a diagnostic; `compiler/tests/safety/chars` (indexes at the ints' limits, megabytes of text of both kinds, numbers no character has, a piece read past its own end and joined to); `compiler/tests/shaders/chars` pins the GLSL and WGSL; the `Rest` probe of `tide_platform_shaders` (`chars`: CPU against GPU, in a frag and a vert); `lsp_char_hover_completion_and_format`; the grammar's probe (`characters`).
  - **Not built**: `++`, `--` and `+=` on a char; members that say what one is (`IsDigit`, `IsLetter`, its case); `\r`, `\t` and `\0` in text's literals; a `text[i]` that doesn't count from the start in text with characters of more than a byte (a `for` over one is quadratic, which is why the docs say `foreach`); vector constructors taking chars.
  - Provisional, awaiting the owner (`docs/spec.md`, Text): everything but that there's a `char` and that `text[i]` gives one. The ones most worth a look: a char converting to an int by itself and operators giving ints; `'\0'` as no character, which text shows as nothing; an index before the start reading `'\0'` where `Substring` clamps; `char(n)` of a number no character has being `'\0'`; the three escapes text's literals don't have.
- A game can have several `settings` blocks, in any of its files, and they're one list of what it sets (the owner, 2026-10-08: a second block used to be an error by itself, which was redundant, as what clashes is two that set the same thing; `docs/spec.md`, Settings). A setting is set once among them all: a second one is the error a setting set twice in a block always was, at the second place, with a note that says where the other one is (`set_before`, `check_settings` in `compiler/src/check.c`). The blocks are in the order their files compile, and every one's settings count. That the same value twice is still an error is Claude's pick, Provisional in the spec. A package's files still have none. Editors' completion in a block leaves out what any of the game's blocks sets (`complete_settings` in `compiler/lsp/analysis.c`). Nothing in codegen changed. Tests: `compiler/tests/e2e/settings` (three blocks in two files), `compiler/tests/errors/settings_set_twice_blocks` and `settings_set_twice_files`, `lsp_settings`.
- A plain name means what's nearest, as in C# (agreed 2026-10-05; `docs/spec.md`, Namespaces): the file's namespace, then the namespaces around it out to the global one, then the `using` namespaces, where two that both have the name are ambiguous (`lookup` in `compiler/src/check.c`). So what a game declares itself wins over what a namespace it imports has by that name. It was the other way round, `using` before the global namespace, until a game with a `Body` of its own said `using Box2D;` and got the package's, with no error. `compiler/tests/e2e/using_own` checks it, a file in a namespace of the game's own included; no other game in the repo generates other C for it (old and new tidec over every source list).
- **Inside a namespace its own names win; a package doesn't see the game's globals** (2026-10-30, from the Bannerlord duel). First a campaign's global `void Side(...)` made `Side(i)` in the combat package's `namespace Combat`, its own enum's conversion, a call of the game's function (`'Side' takes 7 arguments, not 1`): `lookup` looked for one kind at a time out to the global namespace, and a call tries a function before a type. The first fix (nightly.62) stopped the walk at any namespace with a declaration of the name that couldn't share it with the kind asked for, the global one included, which broke the duel three other ways: the game's global `void Box(...)` hid Box3D's component `Box` (through `using`) from Combat's `Spawn(..., Box { ... })`; the game's `command(...) Shake(...)` handler hid Combat's function `Shake` from the game's own call; and its global `Color Lit(...)` hid Combat's frag `Lit` from `Draw.SkinnedMesh(..., Lit, ...)` (the frag lookup came back empty and the name was read as the function, `CallableÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦`). What's built now, in `lookup` (`compiler/src/check.c`): in a namespace other than the global one, a declaration of the name in the *role* asked for (`same_role`: types with prefabs, scenes and aliases; systems; values, which are functions, constants, assets and frags/verts; and for a function's lookup, an enum, since a call is a conversion too) hides the name further out (`hides_kind`); the global namespace has a name only of the kind asked for, as before; and code in a package's file (`source.package`) looks in its `using` namespaces before the game's global declarations (`games_own`: not built in, not a prelude's `<tide>/` file, from a file of no package; packages declare nothing global, and an override in place counts as its package's through `decl_home`). Skipping the game's globals altogether in package code broke render3d: a game's function handed to its frag as a `Func` (`material.coverage = SkinningCoverage`) is looked up by name in the frag's own code, and the preludes' declarations (`WebResponse`) carry no `builtin`. The callers that try kinds in turn (a call: function, then type; a name: constant, asset, function, shader) find the nearer one. A global declaration can't be named from code in a namespace that hides it (there's no `global::`). The tide-editor's startup check follows the type role (`startup_name_visible`, `notes/editors.md`). `compiler/tests/e2e/package_own`: packages Shapes (component `Box`) and Combat (enum `Side`, function `Shake`, frag `Lit`, `using Shapes;`, spawning a `Box`), Shapes also has a component `Wheel` that Combat spawns, which nightly.59 got wrong too; a game with global functions `Side`, `Box` and `Lit`, a component `Wheel` and a command handler `Shake` that calls and draws Combat's; nightly.62's tidec gives the duel's three errors on it. The duel's campaign before it renamed round .62 (bannerlord-duel 1990651) builds with no error.
- A namespace can be a block, `namespace Combat { ... }`, for some of a file's declarations (the owner, 2026-10-07: "we should probably allow scoped namespaces, including on the same file... handy to separate concerns", then "yes build it"; `docs/spec.md`, Namespaces, where the rules beyond that are Provisional). A file can have several, the same one twice, and one inside another, whose name is inside the namespace it's written in (a file's `namespace Game;` too). What's built, and what code relies on:
  - **A block is a `unit` of its own** (`compiler/src/ast.h`), which is what kept the change small: declarations get their namespace from their unit and their code reads names through it (`decl.unit`, `decl_home`, `lookup` in `check.c`), so the checker's name index, generated C's names, the schedule's names and overrides have no rule for blocks. A block's unit has its file's `src`, a copy of its file's `usings` (complete by then: `using` comes before any declaration, and a block counts as one), `outer` (the file's unit or the block it's in), `ns` (the whole namespace), `ns_written` (the name as written at `ns_at`), and where its word and braces are (`block_at`, `open_at`, `close_at`).
  - **`program.units` has files and blocks**, a file's before its blocks', a block before those inside it. What goes through it for the namespaces there are needs nothing (`is_namespace`, the editors' completion and rename). What means a file skips a unit with `outer`: `check_units` for the `using` lines, which a block only shares. The first unit whose `src` is a file's is that file's (`doc_unit` in `compiler/lsp/analysis.c`). Nothing compares `decl.unit` to tell whether two declarations are in one file: compare `unit->src`.
  - **The parser** (`parse_file_header`, and the loop in `parse_file`): `namespace Name {` opens a block and makes its unit the parser's (`parser.unit`), a `}` where a declaration could start closes it while one is open, and the end of the file with one open is an error that names it. `namespace Name;` after any declaration, `using` in a block, and attributes, `local`, `virtual` or `override` before `namespace` are errors, each with what to write.
  - **Where a declaration starts is a column, in recovery and in the editors,** and it was always column 1. It's `unit.decl_col` now: 1 for a file, and for a block the column of its first line after the `{`, or four past its `namespace` word (what the formatter makes of it). `at_decl_start_or_function` in the parser goes by the unit being read (only with `recover`: a program that compiles never depends on a column), `skip_declaration` also stops at a `}` in the block's own column, and tidels asks `decl_col_at(loc)`, through `block_at` (the innermost block a position is in, from `A.blocks`). A check of a column that's added in either goes by those, never by 1.
  - **tidels:** a block's braces are no body: completion's context scan and the formatter's "does this line go on" both treat the inside of one as a file's top (`namespace_brace`; `top` in `analysis_format`), so an attribute's line in a block doesn't indent the declaration after it. What a request can name plainly goes by where it is (`A.from`, `from_unit`, `visible_by_name`): completion sets it to the cursor and the namespace quick fix to its diagnostic, and both clear it. A block's name is an occurrence of its whole namespace at the part written (`namespace_parts_from`), so hover, rename and references are the ones a file's namespace has. Moving a declaration to a file of its own writes the block's whole namespace as the new file's line and takes the block's indentation off.
  - A type nothing resolved is shown by the editors as the declaration of that name in any namespace (`type_written`), which used to count as the name being known and hid the "write it with its namespace" fix for a type: it's known there only when that declaration can be named plainly from where the error is.
  - A program with no block generates the C it did, byte for byte: old and new tidec over every game's source list, with `--layout` and without (249 games).
  - Tests: `compiler/tests/e2e/namespace_blocks` (three files: blocks beside the global namespace, one opened twice, a block in a block, a dotted one that another file's block in its own namespace adds to, `using` shared, `[After]` by a block's plain name and by a qualified one, a handler in its event's block, the names in C), natively and on the web; `compiler/tests/errors/namespace_block_*.tide`, a file a diagnostic; `lsp_namespace_blocks`; the grammar's probe, whose test reads a block's declarations a step in.
  - Not built: `using` inside a block, and a qualified name read from the namespaces around the code (`Rules.Cap` inside `Combat`), which C# has.
- Default parameter values, named arguments and overloads follow C# (agreed; `docs/spec.md`, Default values, named arguments and overloads). What's built, and what code relies on:
  - A function's or method's last parameters can have defaults, constants like a field's (`param.default_value`, checked in `check_param_default`). A call passes arguments by name with `:` (`expr.arg_names`), unnamed ones first. Functions can share a name, and so can a type's methods, and systems, views and handlers, and frags and verts, when their parameters' types differ, a system's filters and a view's `verified` among them (`decl.shares_name`, `same_param_lists`): names, `mut` and defaults tell nothing apart.
  - Where nothing calls (`[Before]`, `[After]`, a mesh's vert and frag), a shared name is written with its parameters' types, `Move(Position, Velocity, with Player)` (agreed: explicit, never just enough to tell them apart, and it has to be exactly one declaration's; anything else is an error that lists them). A name alone stays fine while one declaration has it. `named_decl` in `compiler/src/check.c` resolves both; the parser reads the list in `parse_signature`, and a mesh's as a call's arguments (`named_shader`).
  - A call's arguments are bound in order, then by name (`bind_args`), and the checker then makes `expr.args` what each parameter gets, in the parameters' order, with the defaults of those left out (`settle_args`): the default is the parameter's own expression, the same at every call. So codegen and the shader writer pass arguments as they always did. What the call wrote stays in `expr.written` (`expr.settled`), which the language server walks, and names out of the parameters' order leave `expr.arg_order`, the order they're worked out in (`arg_in_turn` in `compiler/src/codegen.c`): as written, like everything else (see Evaluation order).
  - A call of a shared name picks as C# does (`check_overloaded_args`): its arguments are checked once, without a type to take (`default`, `null`, `[a, b]` wait for the one picked), each candidate that binds and fits is compared by `better_candidate`, and none or a tie is an error listing them. A context-typed list's ordinary elements are checked in written order before choosing (`check_untyped_items`), so nested calls' `out` locals are in scope for later elements and arguments. The selected element types are applied afterwards without checking the calls again (`check_expr_want_checked`); lists still don't distinguish overloads. `compiler/tests/e2e/overloads` checks positional and reordered named calls, nested lists, arrays, sets, deferred defaults and byte constants, and that each call runs once; `errors/overload_list_out_*` keep ambiguity, wrong element types and reads before a declaration rejected. A name that isn't shared goes through the code it always did (`check_method_args`).
  - In generated C, a declaration that shares its name goes on with its parameters' types (`decl.c_suffix`: `tide_function_Damage_float_Weapon`), and tools show it with them (`decl.signature`: the schedule, the profiler's rows). One alone keeps its name, so a game that shares none generates the C it did, byte for byte: checked by running old and new tidec over every game's source list. `extern` functions that share a name each need a `[NativeName]`.
  - The engine's functions use the same things: a parameter a call can leave out is a default in the signature table (`signature.defaults` in `compiler/src/builtins.c`: `bool overwrite = false`, `Filter filter = Filter.Bilinear`, `string message = ""`), which editors show, and the rest are overloads (the shapes with a rotation or a width in the middle, `Math.Dot`). Their arguments take names where their parameters have them: the table's through `bind`, and the ones the checker takes by hand (`Session`, `Scene`, `Wait`, `Clipboard.Copy`, `Sample`) through `order_named_args`. Constructors, `Spawn`, `Send`, lists', maps' and the `World`'s methods, the component-wise `Math` functions and `Mesh` and `Instanced` take theirs in order (`refuse_arg_names`).
  - Provisional, awaiting the owner: what a default can be and which parameters take one; `default` as an argument staying the type's default; `[NativeName]` on externs that share a name; the names in generated C; a handler's trigger not being among the parameters that tell handlers apart.
- `out` parameters follow C# (agreed 2026-10-05: "if it's like C#'s", for the pattern of returning a bool and giving a result or the default; `docs/spec.md`, Out parameters). What's built, and what code relies on:
  - Functions, methods and extern functions declare them (`param.is_out`, with `mode` `PARAM_MUT`, so generated C, the schedule and evaluation order take one as the `mut` parameter it is underneath: a pointer to the caller's variable). What the engine calls itself (systems, views, handlers) is refused where it's parsed (`parse_query_params`), and operators, async functions, the devices, an `Action` and a default where signatures are checked (`check_signature`, `check_async_decl`, `check_param_default`). A frag and a vert have them for what the GPU takes (see Rendering and platform, What a frag and a vert write).
  - The call says `out` (`parse_out_arg`, from `parse_args`: the word then a name, `var` or `mut` is no expression, so `out` stays a name everywhere else). The argument is an ordinary expression with `expr.is_out`: the variable itself for `out health`, and for `out var health`, `out Health health` and `out mut var health` an `E_NAME` of the local it declares (`expr.out_local`, an `S_VAR` with no value and `stmt.out_decl`), which the checker binds like any local (`begin_out_arg`, `finish_out_arg`). So everything that takes a `mut` argument by address takes these with no code of its own. `out _`, where nothing is named `_`, is a local nothing names (`stmt.discard`), called `tide_out_<line>_<column>` in generated C. An `S_VAR` with no value used to mean the name after `is`: `out_decl` tells them apart.
  - An argument and its parameter have to agree about the word (`check_out_param`, `out_mismatch`), for an extern's `out List<T>` too, which took none before. The argument's type is the parameter's exactly, a copy can't be one (a list's element, and a swizzle of several components, which a `mut` parameter refuses too since then: `through_swizzle`; it used to compile and change a temporary), and an existing variable is checked as a `mut` argument's is (`check_writable`), which is what makes a system need `mut`, keeps views off the match and keeps a parallel loop's step and a sort's comparison to their own variables. `out` where no `out` parameter takes it is refused where the argument is checked (`refuse_out_arg`, from `check_expr_any`, by `checker.out_arg`).
  - A local an `out` argument declares is the enclosing block's, as in C#. The checker's scopes are what they were, but an `if`'s own, which hands its condition's to the block around it (`pop_scope_keeping_out`); a `while`'s and a `for`'s keep theirs. Generated C declares each before its statement, with its type's default (`declare_outs` at the top of `gen_stmt`; a loop's condition's in a block around the loop), and a task keeps them while it waits like any local (`task_declare`). `settled` in `codegen.c` counts such a local as one that changes, though it isn't `mut`, so reading it beside the call that makes it keeps its turn. A parallel loop's step and a sort's comparison count one declared inside them as their own (`declared_in_expr`).
  - Definite assignment is `compiler/src/assigned.c` (`check_assigned`), a pass over a body once it's checked with no error, and only for code that has `out` parameters or arguments (`checker.outs`): a byte per slot, a variable's or one for each field of a struct (which is assigned whole or a field at a time, as in C#), set where it's assigned on every path there, with C#'s rules for `&&`, `||`, `!`, `?:`, `??`, constant conditions, loops, breaks, continues, switches and returns. Assignments only add, so a loop's start is what's before it and one pass is enough. `out` parameters are assigned before they're read and at every `return` and a void function's end; locals `out` arguments declare are read only where their call ran. A block written after a call counts as code that may not run.
  - `fail` owes an `out` parameter nothing (a pick: C# has no equivalent). A function that `fails` assigns each its type's default as it starts, in generated C alone (`gen_routine`), so a failed call leaves what was assigned before it failed, or the default, and never what the variable held.
  - `Map<K, V>.TryGet(key, out value)` is the engine's own (`check_map_method`, with names through `order_named_args`): `tide_map<n>_tryget_out`, only in the C of a game that calls it (`decl.tries`), giving the value or its type's `default`.
  - Overloads: `out` tells none apart (`same_param_lists` goes by types). A call of a shared name fits an `out` argument to an `out` parameter of its own type only (`arg_fits`), and `out var` waits for the one picked, as `default` does (`untyped_arg`).
  - Code the GPU runs has them through the `mut` path (`inout` in GLSL, a pointer in WGSL), with the locals declared before their statement (`st_outs` in `compiler/src/shader.c`), and not on a counting loop's line.
  - A local an `out` argument declares that nothing reads is the unused-local warning, with `out _` as its fix (`FIX_DISCARD_OUT`); the others are `FIX_ADD_OUT`, `FIX_REMOVE_OUT` and `FIX_ASSIGN_OUT` (`x = default;` before a return, or a function's end, that leaves one unassigned; a return that's an `if`'s body with no braces goes in braces with it) and `FIX_ASSIGN_FIRST` (one read before it's assigned: `x = default;` as the function starts, or the parameter as `mut` with the word gone from every call, in any file, which isn't offered where a call declares the variable there). Where a note already says what to write in the place of what's there, it's a `suggest_replacement` and needs no fix of its own: `mut out` as `out`, `out` on what the engine calls as `mut`, `out var x` as `out x` when `x` is declared already, and a written type that isn't the parameter's as `var`.
  - A program with no `out` generates the C it did, byte for byte, and the two games that had `out List<T>` generate the same C from the new spelling: checked by running old and new tidec over every game's source list.
  - `compiler/tests/e2e/out_params` runs every form, natively and on the web; `compiler/tests/errors/out_*.tide` has a file for each diagnostic.
  - Provisional, awaiting the owner: the word at every call, extern lists included; `out var` read-only and `out mut var`; `out _` only while nothing is named `_`; what `fail` owes; a struct a field at a time, one level deep (it was whole assignment only until 2026-10-07); a block after a call not counting; which types can be `out`; the GPU's loop restriction; `TryGet` giving `default` where `map[key]` gives zeros. The owner's `TryFind(Entity target, World world, out Health health)` compiles as written: functions take the World (below).
- Functions and methods take the `World`, as their caller's, passed on (owner, 2026-10-05: "we are just talking backend stuff, let's do it"; `docs/spec.md`, The World): `bool TryFind(Entity target, World world, out Health health)`, called as `TryFind(healer.patient, world, out var health)`. What's built, and what code relies on:
  - A parameter typed `World` where no type of the game's has the name is `TY_WORLD` (`check_signature`, `check_world_param`): one a function at most, `World` or `mut World`, never `out`, with no default; operators, `extern` functions and async functions take none (an async handler takes it itself). As a value it's still nothing: a field, a local or a return type of it is `world_misplaced`.
  - The World is named as a value in one place, a call's argument that a `World` parameter takes (`checker.world_arg`, `world_value_ok`, which `check_name` reads; `check_world_args`), and `mut World` takes a `mut World`, as any `mut` argument. Nothing is passed for it in C: the function gets the worlds it reaches as hidden parameters, where its other hidden ones go, `tide_w` when it reaches the match's components (`decl.world_match`, `takes_world` in `compiler/src/codegen.c`; `const` unless it sets, `decl.world_sets`) and `tide_l` when it reaches local ones (`decl.world_local`, through `takes_local`), which are the names its caller has them under. So `world.Get` in a function is the code it is in a system.
  - `check_world_call` checks a function's calls as a system's, but for the rules that depend on who calls (`helper`), which wait. `check_world_passing`, once every body is checked, adds what each function reaches (`decl.world_uses`) to its callers', over the checker's list of calls until nothing grows, so a system's `world_uses` are its own whether it calls the World or a function does: the schedule (`accesses_of`), `world_reads_own_writes`, `system_splits`, `tidec --schedule` and the language server's lens need no rule of their own. Then it checks each call a system, view or handler makes: a local component from the match, the match's from a local handler, a view that would change the match, a `Set` in a parallel loop's step or a sort's comparison, and a `Set` of a component the caller takes as a parameter, read or `mut`.
  - Read-only component parameters permit direct and helper `Set<T>` calls on any target and retain their invocation's value. Mutable overlap follows the owner-approved active-binding replacement above. Each row reads the current affected pages, including preceding writes.
  - `world.TryGet<T>(entity, out value)` is the engine's own beside `Get` and `Has` (`check_world_call`, its `out` through `check_out_param`): `tide_tryget_<Component>`, only in the C of a game that calls it (`decl.tried`), which gives whether the entity has one and assigns the variable its copy or the component's `default`. A component with a grid has none, as it can't be copied.
  - A program that passes no `World` to a function and calls no `TryGet` generates the C it did, byte for byte: checked by running old and new tidec over every game's source list.
  - `compiler/tests/e2e/world_functions` runs it (functions, methods, a World passed through two functions, `mut World`, local components in a view, `TryGet` of every form) natively and on the web; `compiler/tests/schedule/world_functions` pins that a function's reach is in its system's schedule; `compiler/tests/errors/world_function_*.tide` and `world_try_get_*.tide` have a file for each diagnostic; `lsp_world_in_functions` checks the editor's side.
  - Provisional implementation details: `mut World` in functions and methods; async functions and code the GPU runs taking none; `TryGet` giving the component's `default` where `Get` gives zeros. Read-only overlap and mutable active-binding replacement are owner-approved, as recorded above.
- **Functions and methods send, spawn and change entities as the code that calls them could** (the owner, 2026-10-08: "it should inherit their ability; if you say `Send` it should mean that what calls us can `Send` otherwise is a compiler error ONLY when its called from a place it can't"; `docs/spec.md`, Functions, with the picks made to build it Provisional under Functions and blocks). It was a recurring ask of the agent-written games (the 2026-10-06 trial's report, `GAME_TRIAL_FEEDBACK.md`, removed 2026-10-21), and Two Forks compared two copies of its board after a move to learn what to send. `Send`, `entity.Send`, `Spawn`, `Add`, `Remove` and `Destroy` are written in a function or a method as in a system. What's built, and what code relies on:
  - **A function records what it does, and nothing is wrong with it there** (`inherits`, `note_act` in `compiler/src/check.c`): `decl.acts[2]`, the match's ([0]) and this machine's ([1]), with where and what for the messages (`acts_at`, `acts_what`: "sends 'Hit'"), `acts_spawn[2]` and `acts_text`. Which world is told by what's written, as an async function's is: an event's own (a command is this machine's), the entity's type (`Entity`, `LocalEntity`), the components'; `same_world` is the one error in the function, a `Spawn`'s, an `Add`'s or a `Remove`'s components of two worlds, and an event sent to an entity of the other. A `Spawn` with no components is the match's. `check_component_side` and `check_entity_side` let an inheriting function through, where they check a system's or a view's against its own world.
  - **`refuse_act`** is what still refuses where it's written: frags and verts (the old messages), a struct's operators and a component's `Interpolate` (messages of their own), and the input's code. `passes_acts` says which declarations inherit: plain functions and methods, not async ones (their world is what they do), not operators (an operator's call is handed its operands, the dice and the seed and nothing else: `gen_operator_call`), not `Interpolate`.
  - **`mark_act_callers`** carries it from a function to the functions and methods that call it, over the checker's list of calls until nothing grows. It runs twice: once every function's body is checked and before any system's, so a foreach over a grid whose step calls one goes in order (`own_cell_only_expr`), and again in `check_acts`.
  - **`check_acts`**, after `check_sends` and before `resolve_tasks`, is where the errors are, at each call from code that has abilities of its own: a view or a local handler calling what's the match's, the match calling what's this machine's (a command's message says who sends commands), `Sample` and `Sanitize`, a frag or a vert, an operator or `Interpolate`, and any call in a parallel loop's step or a comparison (`call_site.parallel`, `comparing`). An async function that calls one gets its world from it (`note_side`), which is why it comes before `resolve_tasks`. A function's own callers answer for it. An `audio` declaration that does is `check_audio_bodies`'s, with the rest of what the audio thread can't.
  - **It's the calling system's in the schedule:** `check_acts` sets `decl.spawns` on a system, view or handler that calls a function that spawns, and `decl.writes_text` on one whose function records text, as `note_spawn` and `note_text_write` do for its own. So `analyze_parallelism`, `system_splits` and `system_settles` need no rule: a system that splits and calls a function that spawns gets temporary handles and settles them, in its queue and in the entity fields of its `mut` components, which is everything a function could have written one to. A function that sends keeps a system splitting.
  - **In generated C the function is handed what it records in**, where its other hidden parameters go (`gen_routine_signature`, `gen_routine_call` in `compiler/src/codegen.c`): `tide_world *tide_w`, not const (`takes_world`, `changes_world`), `tide_local *tide_l` (`takes_local`), and `tide_entity tide_scene` when it spawns in a world that has scenes (`takes_scene`, `scene_is_local`), which a call gives its own `tide_scene` when that's of the same world and the null entity otherwise. The `Send` and the `Spawn` in it are the lines a system has (`gen_send`, `gen_spawn`, `gen_method`), so they record through `tide_recording` into the queue of whatever task runs the caller, and `tide_new_entity` gives a temporary handle there. A function nothing could call (both worlds) still generates C that compiles.
  - **A call of one keeps its order** (`call_keeps_order`): one that gives a value runs before its statement when anything does, like a call to C. `call_acts` counts it as a call that does something, so the unused-local warning says to keep the call as a statement.
  - **A system whose whole body is one `Send`** still writes its events as a run (`batch_event`; since 2026-10-20 one queue item a run, Events in runs at the top); through a function it takes the ordinary push, one event at a time.
  - A program with no such function generates the C it did, byte for byte: old and new tidec over every game's source list, with `--layout` and without (234 games).
  - Tests: `compiler/tests/e2e/function_acts` (the order among a system's own sends, a sum's calls, a block's; a struct's and a component's methods, a task and a command's handler; `Add`, `Remove` and `Destroy`; a spawn joining its caller's scene and going with it; one thread against a pool that says it has four, tick by tick, with events sent to entities spawned there; a view's functions sending a local event and a command and spawning and destroying local entities), natively and on the web; `compiler/tests/errors/function_acts_*.tide`, a file a diagnostic. `event_send_in_function` and `function_spawn`, which pinned the refusals, are gone.
  - **Editors:** completion offers `Spawn` and `Send` in a function or a method, with the events of both worlds, and an entity's `Add`, `Remove`, `Destroy` and `Send` after its dot there (`passed` in `list_members`, and the routine's branch of `complete_expression`, `compiler/lsp/analysis.c`), not in an operator, an `Interpolate` or an `audio` declaration, and never `Snap`. They were hidden in every function, async ones too, which could always send. `lsp_functions_send_and_spawn` checks them, and the diagnostic at a view's call.
  - **A dropped value warns, and `_ = value;` drops one on purpose** (built 2026-10-11, both the owner's, from `request.SetHeader(...)` written as a statement, which gave a request nobody kept). `check_stmt`'s `S_EXPR` notes a function's or method's call whose type isn't void, an error or failable (`checker.dropped`), and `warn_dropped_values`, after `warn_unused_locals`, warns for those `call_acts` says do nothing: it has to wait, as whether a function draws, calls C or acts is known once every body is checked. `_ = value;` is the parser's (`parse_simple`): a `var` named `_dropped_<line>_<column>`, marked `discard` and read, so a value dropped goes through everything a variable's does (a call's order, an `await`, text and lists) and generated C needed nothing. No game in the repository had such a call. Tests: `compiler/tests/warnings/dropped_value.tide`.
  - **Session calls and `Clipboard.Copy` in a function or a method** (built 2026-10-11; the owner, asked whether to lift "functions can't call Session yet": "yes lets improve the session stuff on Tide"). They're this machine's acts: `check_session_call` and the clipboard's check let an inheriting function through and `note_act(c, true, ...)` with "calls Session.Open" or "calls Clipboard.Copy", as a command's send does, so `mark_act_callers` and `check_acts` need no rule for them and the errors are theirs (the match, `Sample`, a frag, a parallel loop's step, a comparison); `check_acts` words the match's as "the match runs the same on every machine" for a `what` that starts with "calls ". An operator and `Interpolate` are refused where written. Generated C needed nothing: `takes_local` is true of `acts[1]`, so the function is handed `tide_l`, which `gen_session_call` and `tide_request_copy` already name. "A statement of its own" still holds in a function. `session.room` (and `session.invite`, 2026-10-21: the same branch of `check_member`, its own message, `singleton_param_session_invite`) and a whole `Session` as text stay refused in functions and methods (`singleton_param_session_room`, `_text`, `_append`): the room is beside the `Session` value, in the local state, and a helper gains no implicit lookup; making the room part of the value is the runtime's side and wasn't done. tidels offers `Session.` and `Clipboard.` there (`decides_session`). Tests: `tidec_e2e_session_main` (a function a function calls, a struct's method, the clipboard, a local handler's function), `compiler/tests/errors/session_in_function`, `clipboard_in_function`, `session_function_in_sample`, `session_in_operator`; `singleton_param_session_operation`, which pinned the refusal, is gone; `lsp_functions_send_and_spawn`.
  - Not built: `Snap` in a function (scene loads are built since: Scene.Switch, at the top); operators that send; a hover or a lens saying what a function sends. Two Forks still compares its boards. Starting tasks in a function is built since: Functions and methods start tasks, at the top.
  - Provisional, awaiting the owner: everything under Functions and blocks in the spec. The owner's own words cover that it's bare, inherited from the caller, and an error only at a call from a place that can't; that it's all six operations and methods too is my reading of "there are depend on who calls them", said of `Spawn` and `Destroy`.
- `virtual` and `override` follow C# (agreed 2026-10-05; `docs/spec.md`, Mods: Decided for what's agreed, Provisional for the picks made to build them). `virtual` before a declaration with code says another package can replace it, and `override` before one replaces the virtual declaration of that name and those parameters, while compiling. They're the first step of modding, and for any package. What's built, and what code relies on:
  - **The words** are read where `local` and `async` are (`at_replace_word` in `compiler/src/parser.c`): before a declaration's word or a function's type, and `virtual` before a method in a type's body. Data, constants, `extern` and the settings are refused before the declaration is read (`replace_refusal`), which then goes as it would without the word. After `override` a declaration's name can be qualified (`new_named_decl`, `parser.overriding`): `decl.override_name` is what's written, and `name` and `at` its last part.
  - **An override declares no name.** Until it's in place (`unplaced_override` in `compiler/src/check.c`), the index of names leaves it out (`decls_by`) and it clashes with nothing (`collect_decls`). One that found nothing to replace stays so.
  - **Matching** (`match_override`) is by name and by parameters: the name looked up from the override's file as any reference is (`lookup`), a method's through its type first (`override_owner`, which makes the declaration a `DECL_METHOD` with its `owner` before its signature is checked), then `same_param_lists` among the declarations that share the name. It needs every candidate's parameters' types, and has to come before the code that names what's replaced: for functions, methods, frags and verts, after every signature and before any body; for systems, views and handlers, before any of their bodies, with every one's `check_params` run first (`decl.params_checked`). A game with no override of a system has each system's parameters checked with its body, as ever, so its diagnostics come in the order they did.
  - **In place** (`place_overrides`, `replace_in`): the override goes where the replaced declaration was in `program.decls`, `systems`, `views` and `handlers`, or in its type's `methods`, and leaves where it was written. It takes the other's `qualified`, `shares_name`, `c_suffix` and `signature`, and shares its `attributes` (the same items). `decl.named_in` is the replaced declaration's file: `decl_home` (`compiler/src/ast.h`) is the file whose namespace a declaration's name is in, which the index of names, `make_cname` in `codegen.c`, `put_decl_name` and `check_attributes` go by (attributes read names as the file that wrote them), while `decl.unit` stays the override's own file, which its code reads names through. From there every lookup by name finds the override, so nothing after it has a rule for overrides: the schedule, the archetypes, the shaders and generated C have the override as the declaration.
  - **What was replaced** is in `program.replaced` and in no other list (`decl.replaced_by`; the override's `decl.replaces`). `check_replaced` checks its body against a copy of the program and of the checker (`program.dry`): what the body would add (spawns, sends, calls, Adds and Removes, mesh draws, the program's flags) goes to the copies and is dropped, and what it would mark on declarations it shares with built code is behind `builds(prog)`: a type's helpers (`shown`, `resized`, `tries`, `tried`, `optional`), a singleton's `snapped`, `Random`'s `named`, and the one warning a body gives. **A mark a body's check gains on another declaration needs that guard**, or replaced code changes the build. The quick fixes its errors offer are kept. The checks made over the whole program's calls afterwards (`check_drawing_calls` and the like) don't see it.
  - `warn_unused_params` leaves alone a parameter nothing reads in a virtual declaration or an override, whose list is the other's too, and still says `mut` that's never written.
  - **Packages.** `package_of` (`unit->src->package`) is a declaration's package, NULL for the game's own, and `same_package` compares two. `tide` and tidels give each file its package (`compile_inputs`, `analysis_file`). tidec's own command line takes `--package <Name>` before a package's files, and so does a line of an `@list` (`compiler/src/main.c`): packages' files compile first, in the order the packages are named, each by path, then the game's. `tide_add_game(... PACKAGES <Name> <file>...)` writes those lines, for tests, and lists such a file in the games' manifest with its package after it (`<game>\t<path>\t<package>`), which tidels reads (`add_manifest_game` in `compiler/lsp/server.c`).
  - **tidels** keeps both. `A.written` (`compiler/lsp/analysis.c`) is every declaration as files write them: the program's, what was replaced, and overrides of methods, which the program keeps in the method's type; what goes by positions walks it, and `method_written` is a type's method as its body has it. An override and what it replaced are one symbol (`replaced_or_self`, in `same_symbol`), and the words are `OCC_REPLACE`.
  - A program with neither word generates the C it did, byte for byte: checked by running old and new tidec over every game's source list.
  - Tests: `compiler/tests/e2e/overrides` (a package that replaces the game's systems, a function among those that share its name, a struct's and a component's method, an event's, a command's and a local handler, a view, a frag, a vert and an async function, and the game replacing the package's), natively and on the web; `compiler/tests/schedule/overrides`, `shaders/overrides` and `warnings/overrides`; `compiler/tests/errors/override_*` and `virtual_*`, one for each diagnostic; `lsp_virtual_and_override` and its neighbors for the editors' side; the grammar's probe.
  - Provisional, awaiting the owner (`docs/spec.md`, Mods, Provisional): where the words go and what refuses them; how an override names what it replaces, a method's with its type before it; what has to match beyond the parameters, and what can differ; no attributes on an override; another package, the game counting as one; what's checked of replaced code, and that it warns about nothing; no warning for a parameter a virtual declaration or an override doesn't use; no override of an override.
- A type is read as a tree (`type_ref`, `compiler/src/ast.h`), the first of three steps the owner decided generics take (2026-10-06: "we clearly need generics and I don't like making them just an engine thing that you can't touch"): a type tree, then nested containers by one rule, then user-defined generics. What's built, and what code relies on:
  - The parser builds one for every place a type is written (`parse_type` and `parse_decl_type` in `compiler/src/parser.c`): a name, maybe qualified, what it takes in `<>` as trees of their own, and `?` after it. Every field, parameter, local, constant, asset, return type, `fails` type, `is` pattern, `world.Get<T>` argument and a signature's item keeps its tree beside its text (`field.type_ref`, `param.type_ref`, `stmt.type_ref`, `decl.return_type_ref`, `decl.fails_ref`, `expr.pattern_ref`, `expr.type_arg_ref`, `sig_item.type_ref`). The text stays, as what messages and editors write (`type_name` and the rest: "Map<K, V>" with that comma and space), and nothing parses it any more. A type the checker names itself has only its text (`type_ref_or_text`).
  - `>>` and `>>=` are read where a type's `>` is (`close_angle`): the first `>` closes the inner type, and what's left of the token is the next one (`parser.rest`), so no token is split in place and the lexer stays as it is. The lookaheads that tell a declaration from an expression skip a type the same way (`skip_type`), and a syntax error inside a type's `<>` says what the type takes there (`generic_forms`).
  - The parser refuses no nesting. What a built-in generic type takes in its `<>`, and where one can be inside another, is the checker's: `resolve_type` in `compiler/src/check.c` is the one resolver for every place a type is written (`type_place`), `resolve_generic` makes the list, map, set and grid types through `list_of`, `map_of` and `grid_of` (one declaration per instantiation, as before), `refuse_nested` says what nothing holds yet, and `unknown_type` is the one path for a name no type has, whose suggestions and quick fix go by the place. What a place can't hold once the type is known (a field no component, a local no grid, a function no grid) is each place's own check after the resolver, with the messages there were. An asset's type is read off the tree too (`asset_type`), the one place a `List<Grid2<Color>>` or a `Map<string, List<byte>>` is taken.
  - tidels places type references from the tree (`type_tree` in `compiler/lsp/analysis.c`): each generic name and each type in its `<>` where it's written, however the `<>` are spaced; `type_written` stays for the names the parser keeps as text (an override's, an enum's in an attribute). `lsp_nested_types_are_placed_from_the_tree` checks it through a `>>`.
  - Nothing a game sees changed: old and new tidec over every game's source list generate the same C, byte for byte (178 games), and every error test says what it said.
- Fixed-length arrays are built (2026-10-06, the owner's `int[32]` spelling and values side by side; the remaining picks are Provisional in `docs/spec.md`, Arrays). What's built, and what code relies on:
  - A type tree keeps each `[N]` as a length expression, and `array_type` in `compiler/src/check.c` resolves its constant length. `array_of` makes one `DECL_ARRAY` per element type and length (`program.arrays`), with the element as its one field and `array_length` as the count. Elements are plain values; lengths and their product are at most 4096 (`TIDE_ARRAY_MOST`, `types.h`), but in an `audio` declaration's state, where an array can be a delay line of up to a megabyte's worth, which nothing copies (see Rendering and platform, Audio, A state can be big). Forward-declared struct elements are ordered with their arrays and checked after their fields resolve, including infinite-size cycles and fields that need the heap.
  - Generated C declares a struct of `N` elements per array type (`gen_array_types` in `compiler/src/codegen.c`), with get, set, slot and reference helpers (`gen_array_helpers`). An array is bytes of what holds it, with no engine allocation or new runtime API: snapshots, hashes, packing and layout migration use the existing plain-field paths. Indexes past the end read zero and writes do nothing. Copies, literals of exactly `N` elements, `foreach` copies, `count` and text are built; arrays go in components, structs, inputs and containers of plain values.
  - An input's arrays pack and repair element by element, with bounds and padding followed through structs and nested arrays (`needs_repair`, `gen_repair_value`, `gen_bounds`, `gen_clear_padding`). The padding and bounds loops keep distinct indices at each depth. `compiler/tests/e2e/arrays` pins the world's hash and checks copies, nested indexes, fields changed in place, text, input repair, snapshots and pack/unpack; `arrays_plain_input` checks repair is generated for integer-only struct arrays, and `arrays_forward` checks a struct element declared later. `compiler/tests/errors/array_*.tide` pin the refusals.
  - A plain field of a struct element is read through a pointer and changed at the element's slot (`element_in_place`, `element_path_in_place` in the checker): `rings[b].cells[j] = v` and `rows[i].x += 1`, in a list, map or array. A field that needs the heap still copies; the rule remains Provisional in the spec. Any member read off an indexed element marks its list or map as reached into (`decl.paths`, set in `check_expr_any`), a text's `.length` too, so the helpers that point at an element are written for types nothing reaches into that way: a map's (`tide_map<n>_at`, `_slot`) point at a value as its entry keeps it (`elem_ctype`: text as its handle), as a list's always did. They were written as the value's view type until 2026-10-08, and `names[key].length` on a `Map<string, string>` generated C that didn't compile (`compiler/tests/e2e/assets` reads one). tidels places an array's element type from its tree and offers `count` with its hover (`lsp_arrays_hover_and_count`, including `int[CAP]`).
  - **Measured** (`bench/versus/buckets`, saved as `arrays-final` and `arrays-final-kept` in `bench/results/versus.jsonl`, with the revision, binary hash and protocol in `arrays-metadata.json`): 4,096 rings of 32 values, release on Windows, one thread, three alternating rounds on a reasonably idle Ryzen 9 7900X (12 cores; CPU sampled at 0% before, 5% after), under the shared benchmark gate. Medians range from 0.04365 to 0.04420 ms a tick for nested lists, 0.01870 to 0.01880 for the flat list, 0.02030 to 0.02040 for arrays and 0.00720 to 0.00730 for C. With each tick's previous state retained, 0.06580 to 0.06600, 0.02850 to 0.02890, 0.02950 to 0.02990 and 0.01530 to 0.01700 respectively. Arrays write the ring's fields where they are, without copying the ring to a local: about 2.2 times as fast as nested lists, close to the flat list and still about 2.8 times C without snapshots, as the rings remain in an outer `List<Ring>`. Every way agrees, with and without the retained state, on one and twelve offered threads. The earlier `arrays-in-place` record was under load and is kept as history, not used as the final comparison; the twelve-thread C timings vary more than the one-thread ones.
  - Still Provisional: `count`, the 4096 cap, the plain-field write rule, no array constants, and arrays taking the latest tick's values in views without blending. The owner's approved spelling and storage are the Arrays section's Decided points.
- Containers nest, by one rule (the second step of generics, built 2026-10-06; `docs/spec.md`, Lists and Maps and sets, where the picks beyond "containers nest" are Provisional). A list's elements and a map's values can be lists, maps and sets, and structs that hold them, at any depth; a key and a grid's cell stay plain, and a grid goes inside nothing but an asset's list or map, which is never written. What's built, and what code relies on:
  - **The table** is `generic_forms` in `compiler/src/types.c` (`generic_form`, `generic_arg` in `types.h`): for each of `List`, `Map`, `Set`, `Grid2` and `Grid3`, what each type in its `<>` is (`GENERIC_ELEMENT`, `GENERIC_KEY`, `GENERIC_CELL`) and what a syntax error says of it; `generic_optional` and `generic_fails` are the forms around a type. The parser reads it for the `<>` (`parse_type`), the checker for what may go there: `resolve_generic` resolves each argument at its kind's place (`ARG_ELEMENT`, `ARG_KEY`, `ARG_CELL`) and `resolve_arg` checks it with that kind's rule (`element_ok`, `map_key_ok`, `grid_cell_ok`). `element_ok` takes containers and structs that hold them, and a grid only where the type is an asset's (`PLACE_ASSET`, which `asset_type` resolves through and then reads the shape of). `refuse_held`, `first_held`, the parser's `refuse_nested` and the fields' second look at their elements are gone, with the nine error tests that pinned what they said.
  - **An element that's a container is changed where it is** (`element_in_place` in `check.c`; `gen_slot` in `codegen.c`): `rows[i].Add(x)`, `rows[i][j] = v`, `buckets[key].Add(e)`, through any number of indexes, each a `tide_list%d_slot(l, i)` (a pointer to the element, or NULL past the end) or a `tide_map%d_slot(m, key, where)` (which adds the key). In a program that has such a type (`program_has_slots`), what changes a list or a map takes NULL for one that isn't there and does nothing; a program with none generates the helpers it did. Not through a struct element's field, and not `Sort`: both say to take the element out and put it back. A `parallel` loop's list refuses elements that hold lists as it refuses text, and C takes none (`c_refuses`).
  - **Ownership goes through the helpers there were:** a list's `put`, `drop` and `take` of an element that's a container call that container's `assign`, `release` and `own` (`gen_list_helpers`), and a map's value the same (`gen_map_slot`), so a world's inner lists are blocks of its own heap, released as the outer lets go of them (`Clear`, `RemoveAt`, `Resize`, a release), and made its own as a value comes in. Snapshots, hashes, deltas, the world as bytes and hot reloading see nothing new: an inner list is a block with pages of its own. `nested_lists_reuse_their_memory` checks the heap's use stays flat through 400 ticks of churn.
  - **A copy is deep where it has to be:** `tide_list%d_copy` and `tide_map%d_copy` of elements that hold lists copy each element's own (`element_copy_open`), as do a map's `Get` and `TryGet`, a foreach's variable (unless its body can't change the list: see Read-only list foreach borrows its elements, 2026-11-04) and `gen_value_of`'s copies, so no scratch copy ever holds a handle into a world's heap, which a later change to the outer list would leave dangling. An element with a list in it goes into a list or a map as a copy of its own (`gen_value_of` at `Add`, `Insert` and `items[i] = x`), as `scores[k] = x` always did. Reading `rows[i][j]` and `rows[i].count` goes through the handles where they are.
  - **A `verified` value's elements say which heap they're in through every level** (`gen_confirm_value`, `gen_confirm_decl`): a list or a map whose elements hold text or containers is copied to the scratch area and each element retagged, inner lists and maps included, with `tide_e<depth>` and `tide_k<depth>` for the loops, which is the one change to the C of games that had `verified` lists of text (`tidec_e2e_verified_heap`, `view_queries`); every other game's C is byte for byte what it was (175 of 178).
  - **Measured** (`bench/versus/buckets`, `versus_buckets`, saved as `nested-lists` in `bench/results/versus.jsonl`; `nested-lists-removeat` is the same with `RemoveAt(0)` where the ring is): 4,096 buckets of 32 values each, a value a tick into each, as a `List<List<int>>` of rings, as one flat `List<int>` of rings, and in C. Release, one thread, with the run caches that write (`list-caches`, built the same day: see A world's list, under ECS and simulation state): 0.043 ms a tick nested, 0.019 flat (2.2x), 0.007 C; before them (`nested-lists`), 0.165, 0.082 and 0.009. What's left of the difference is one `tide_list_at_mut` for each inner list written, a page table lookup and the page made the world's own, as each bucket's is another list and a cache holds one run; the flat list's writes all go through its one cache.
  - Tests: `compiler/tests/e2e/nested` (every shape in a component, a singleton, an event, a local singleton and a view, changes in place through two and three indexes, copies that change nothing, text, a map's key added by `Add`, the heap's use, snapshots, the world as bytes, a pinned hash the web shares, and a `verified` view through the confirmed copy), `compiler/tests/errors/nested_*.tide` (a grid in a map, a map in a grid's cells and as a set's key, an element changed through a struct's field, `Sort` of an element, an extern's list of lists, a parallel loop over one), and the docs' Lists inside lists (`docs/language/text-and-lists.md`).
- User-defined generics, the third step: generic functions, inference and `has` (2026-11-02, see Generic functions and `has`, above), then generic structs and methods, `where`, uncalled generics, Func values and editors (2026-11-24, Generics closed, at the top).
- **Skinned model types and CPU operations** (2026-10-08; `docs/spec.md`, Skinned meshes and animation). `skinned_types.inc` builds ordinary generated structs for `SkinnedMesh<V, Contract>`, its animation and bone catalogs, `Skeleton`, `Animation`, `Bone`, `Pose` and `BoneTransform`, with internal `decl.skin_kind` markers. `Playback` is an ordinary enum. The parser's `SkinnedMesh` generic form takes the vertex struct and an optional ordinary struct contract; contract fields are required `Animation` or `Bone` values, with `[Name("source")]` for an exact source alias. `skinned_contract_catalogs` finalizes both asset contracts and generic helper types after their field types resolve. A plain generic parameter has the dynamic catalog; an uncontracted single imported asset has a distinct inferred catalog and `var` preserves it. Inference cleans exporter separators into writable identifiers, prefixes leading digits/keywords/reserved names, and disambiguates collisions with source ordinals; combined animation sources first use filename prefixes. Checked metadata lives on `decl.skin_catalog`; the editor reads it instead of guessing its own names.
  - **Scratch cleanup follows owned struct fields** (2026-10-10): `check_expr` marks temporary scratch use through the existing recursive `holds_heap` predicate, including `SkinnedMesh`, `Pose` and other structs holding text/lists. Previously only a direct string/list/map/set expression enabled the generated cleanup; a skinned-only view could copy a model's hidden lists without reclaiming them after its entity, leaking scratch across frames. String literals retain their exemption. Generated cleanup boundaries and runtime ownership are unchanged. `tidec_e2e_skinned_scratch` uses an omitted-pose model draw with no direct container/text expressions, checks the exact scratch mark before every entity and after each of sixteen frames, and verifies all thirty-two instances still reach the draw list.
  - **Skinned draws borrow stable operands** (2026-10-10): the existing once-only, written-order captures in `collect_ordered` keep model/Pose list handles without an owned copy when none of the later written operands has an ordered effect. The draw adapter reads these handles synchronously and captures the mesh, pose bytes and model dependencies before returning. Deferred atlas preparation reads that owned capture, never the borrowed operand handles (see `notes/shaders.md`). Later Tide writes, extern/C calls, nested effects or suspensions keep the ordinary owned snapshot, including effects in shader values and targeted draws. This changes no runtime signature, ordinary assignment/copy rule, persistent ownership or COW behavior. `tidec_e2e_skinned_draw_borrow` checks zero retained scratch allocation after asset and owned-model/shared-pose draws, a later operand releasing the model's lists, later Tide/C pose edits, and palette stability after a following statement edits the borrowed pose. The scratch-cleanup regression explicitly creates an owned local model before drawing, so it continues to pin per-entity reclamation independently of this draw-only optimization.
  - **Omitted skinned poses retain their rest identity** (2026-10-10): generated draw adapters pass omitted poses directly to `tide_draw_skinned_rest_atlas` or, when the instance attribute layout is full, `tide_draw_skinned_rest_data`. The existing literal default-pose flag selects this path without constructing a temporary editable Pose. Explicit Poses keep the same strict compatibility check, separate-file binding and generic capture calls; `model.defaultPose` and `Skeleton.RestPose()` still construct independently editable values. Written operands still evaluate once in order, and scratch marks still bound any temporary separate-rig binding. `tidec_e2e_skinned_rest` covers omission beside an edited explicit default Pose, subsequent edits, repeated authored palette bits, invalid explicit poses, operand order, textures, custom stages, targets and separate exports. `tidec_e2e_skinned_attribute_limit` covers omitted rest on both atlas and full-layout immediate paths. No syntax, pose arithmetic or shader layout changes.
  - `Animations` is also a lazy builtin value type (2026-10-10), holding an immutable list of source model-data lists. `asset Animations` imports a standalone clip catalog; a single asset receives its own inferred `SKIN_ANIMATIONS` declaration and direct dot members. `var` retains inference, while an `Animations` annotation erases it to dynamic lookup. Conversion into a checked catalog requires proof of its names, so an erased catalog cannot gain guarantees through assignment. Generated per-catalog adapters evaluate the source once and preserve the ordinary copy/ownership rules. List/map animation assets use the dynamic value type. The compiler shares normal model metadata inspection, format diagnostics, cache invalidation and content identity; no animation contract generic or runtime `Animations.Decode` method is added. `animations` E2E, `animations_*` error fixtures and `tidec_animations_identity` record coverage in `notes/assets-and-files.md`.
  - `Name` aliases must be nonempty: `skinned_contract_catalogs` diagnoses an empty alias even for a contracted helper parameter without an imported model. `skinned_source_find` skips empty exported names to agree with runtime `Find`; unnamed entries remain available through `At` only. `skinned_contract_empty_alias` pins the standalone helper diagnostic.
  - `skinned_ops.inc` checks catalog/member reads, `Find`/`At` returning optional values, `count`, animation `name`/`duration`, `Skeleton.RestPose`, `Animation.Sample(seconds[, playback])`, mutable `Pose.Sample(animation, seconds[, playback])`, `Pose.Blend(other, weight)`, `Pose.Model(bone)` and `pose[bone]` as a `BoneTransform`. Named arguments retain source evaluation order and an omitted Playback is Clamp. Pose changes use ordinary writable and copy rules; model geometry and hidden backing data stay read-only. These operations run on the CPU in systems and views; the numeric fields of `BoneTransform` remain ordinary GPU-plain fields. `SkinnedMesh<V, Contract>.Decode(List<byte>)` returns a model failing with `IOError`; generated adapters validate self-contained GLB data and the requested contract.
  - `program.asset_metadata_only` selects catalog-only inspection for the language server, with cached metadata from `model_metadata.c` (glTF JSON, or FBX without geometry and animation curves). Invalid versus unavailable catalogs stay distinct from a proven missing member; import diagnostics use ERROR versus informational `DIAG_INFO`, and dynamic lookup or a declared contract remains available. Normal builds still perform full import validation. Details, invalidation, measurements and language-server tests are in `notes/editors.md`.
  - Skinned vertex defaults can read assets whose values become owned match geometry, including defaults applied by runtime `Decode`. Codegen follows their checked expressions through constants, omitted struct and parameter defaults, user operators and helper bodies, implicit `TryGet`/out/binding defaults, and defaults of referenced static meshes; one pointer set visits shared or recursive nodes once. Only this dependency closure contributes logical pack fingerprints and its checked layout descriptors to the generated header. The same private fingerprint implementation checks incoming dependency payloads before loading the pack, preserving the old pack and globals on rejection. Compiler hashing and generated preflight each submit one batch: selected names are indexed once, the pack directory is scanned once, and the private index is released before returning. Payload digests and header identity remain identical to the scalar implementation; generated preflight compares static expected hashes without an array of digests on the stack. Imported skinned declarations submit a separate logical fingerprint batch covering canonical models, typed source vertices and indices, counts, layouts and map keys/index metadata. Those expected hashes remain private to generated C and leave the existing header identity unchanged; changing typed source geometry alone no longer passes the canonical-model check. Model-only programs also build the pack once early and embed the private checker. Defaults still fill after successful loading, and no checker adds an engine API. Unrelated visual assets do not affect this identity. JSON-only editor navigation skips this executable-pack step. A selected dependency also makes watched asset edits rebuild the game for Decode-only programs. Ordinary routine signatures follow result-type declarations and precede asset/container/Decode initializers, so operator defaults have their C declarations before use. `tidec_skinned_default_identity` covers direct and transitive dependency families, and `skinned_defaults` checks changed dependency rejection, retained values and accepted unrelated visual reloads.
  - A known inferred model converts to a contracted type only when all required animations and bones occur uniquely in its original catalog. `skin_sources` retains even invalid dot names for exact aliases; a dynamic uncontracted value cannot gain these guarantees through a conversion. Type adapters evaluate the source once, copy owned lists through the ordinary value path, then carry the same three model lists into the destination type. Built-in names are lazy fallbacks, so existing user structs such as `Pose` still resolve first. `BoneTransform` literal/default values have position zero, identity rotation and unit scale, including on the GPU and in migration layout defaults.
  - Focused checker error tests: `skinned_pose_index`, `skinned_pose_readonly`, `skinned_pose_element`, `skinned_sample_playback`, `skinned_hidden_data`, `skinned_generic_member`, `skinned_geometry_readonly`, `skinned_decode_bytes`, `skinned_decode_vertex`, `skinned_contract_conversion` and `skinned_static_method`. They pin Bone indexing, writable Pose receivers, copied list elements, argument types, hidden storage, erased helper catalogs, immutable geometry, byte decoding, validated vertex layouts, refused conversion to an unmet contract and the static method boundary.
  - `compiler/tests/e2e/skinned` has 38 Tide assertions over inferred/contracted access, two collection assets, normalized and aliased names, typed helpers and explicit conversions, dynamic enumeration, negative Loop/Clamp time, blend, scalar/swizzle/whole-transform edits, sockets and runtime GLB contract failures. Its C harness checks persistent decoded model and Animation/Pose ownership, unchanged snapshots while another world samples, replay and packed-world round trips, constant heap use, and rejection of structurally valid changed canonical data without replacing the old asset pack. The match hash after the round trip and replay is `7267824136268331061`, shared by native and web-debug. Codegen routes `CALL_SKINNED` statements through expression emission rather than entity mutations; numeric fields and swizzles after `pose[bone]` follow the element slot, and BoneTransform defaults use valid identity/scale AST values. All four E2E tests and all eleven errors passed on native and web-debug.
- Diagnostics printed to a terminal are colored (`report` in `compiler/src/common.c`: the place bold, `error` red, `warning` yellow, `note` cyan, the excerpt's gutter dim, the caret its diagnostic's color), and never to a pipe or a file, nor with `NO_COLOR` set, so tests, editors and CI read the text they did. A file under the folder the compiler was run in is named from there (`Game.tide:32:47`), and whole otherwise; the JetBrains plugin's filter resolves such a path against the game's folder.
- A local that's declared and never read is a warning (assigned but never read counts), with a note on what to do: remove it or use it, or keep its call as a statement of its own when the call does something (`warn_unused_locals` in `compiler/src/check.c`). Warnings fail this repo's builds, so its `.tide` files have none; the language server fades the local and offers both fixes.
- **`#if` reads symbols beyond tide's versions** (the owner asked for `#define`, defines from the command line, `#if DEBUG` and knowing whether a package is installed, 2026-10-07; the rules are Claude's picks, Provisional in `docs/spec.md`, Conditional compilation; `docs/language/namespaces.md`, Symbols of your own, is the users' page). What's built, and what code relies on:
  - **It's all the lexer's** (`compiler/src/lexer.c`). A symbol is defined or not; one nothing defines is false, but a `TIDE_` name that's no version, which is still the error it was. `#define` and `#undef` are a file's own (`file_symbols` in `lex_impl`, the last word standing), and only before the file's first token (`toks.count == 0`), as in C#.
  - **A build's symbols are the lexer's statics** (`build_symbols`): `lex_symbols_reset`, then `lex_define` and `lex_define_package` (`PACKAGE_BOX2D` for `Box2D`), before a game's files are lexed. `compile_inputs` does it from `codegen_options.defines` and its inputs' packages; `analysis_run` (tidels) defines `DEBUG` and the game's packages, as it can't know a command line's. Their arrays are the arena's, so the reset zeroes them whole: whoever resets the arena resets the symbols before it lexes again.
  - **Where they come from:** tidec's `--define <S>` (and a `--define <S>` line of an `@list`), `tide`'s `--define` on `run`, `build`, `schedule` and `shaders` (`build_options.defines`, with `DEBUG` added in `compiler/cli/main.c` unless `--release`), and `tide_add_game(... DEFINES ...)`, which also defines `DEBUG` when `CMAKE_BUILD_TYPE` is Debug. `lex_symbol_ok` is what both command lines check a name with: `TIDE_`, `PACKAGE_`, `true` and `false` are refused, as `#define` refuses them.
  - **A build's symbol that a condition read is in the game's hash:** `read_build_symbol` notes each, by name, with whether it was defined (`lex_symbols_read`, in order of the names), and `gen_header` writes them as a comment after `#pragma once`, only when there are any. So builds that read one differently are different games, which no session connects, and a game whose conditions read none (or only versions and their files' own) generates the header it did. A hot reload that adds the first `#if DEBUG` changes the hash once, and migrates by name.
  - **Editors:** `#define` and `#undef` lines are directive lines (`LINE_DIRECTIVE`), which the formatter leaves and the folding of `#if` branches passes by; the grammar has both words.
  - **Tests:** `compiler/tests/e2e/defines` (a file's own, `#undef` of a build's, a build's in another file, `DEBUG` by the build's configuration, a package that's there and one that isn't), `compiler/tests/errors/directive_define_*` and `directive_undef_package`, and `lsp_directives`.
  - **Not built:** values (built 2026-11-14 for code, `define(NAME, default)`: the section at the top), package versions as symbols, a place in the game's folder to list defines (so an editor knows them), `DEBUG` for a game's C.

- **Combined animation imports and writable names** (2026-10-11): `check_asset_decl` records resolved constant path expressions in `decl.asset_paths`; only plain `Animations` accepts a literal file list or a glob as one combined inferred catalog. `[Name("source")]` on singular `Animation` selects a unique original clip; implicit selection requires exactly one clip. The checker, codegen and editor share cleaned members and flattened source ordinals, with filename prefixes for cross-source alias collisions. Contract matching remains first-letter-only or exact `[Name]`; dynamic `Find` remains exact and ambiguity-sensitive. `Animation` retains its existing raw model data/index ABI. `Animations.data` is now a nested source-byte list; the generated private catalog adapters borrow a model blob for direct operations and wrap it only when a catalog escapes. Ordinary nested-list ownership supplies snapshots/serialization without engine changes. Inferred conversions check source ordinals before carrying indexed members to a different catalog type. See `notes/assets-and-files.md` for fixtures and validation.

## Confirmed interpolation and singleton methods (2026-10-11)

The owner approved singleton methods. Structs, components and singletons now support ordinary readonly/mut methods, overloads and sibling calls, preserving caller capabilities and explicit singleton parameters. Singleton methods have no entity `this`; custom `Interpolate` still belongs to structs/components. Readonly receiver snapshots preserve container aliases through calls that also mutate the receiver. `methods`, `singleton_params`, readonly-error fixtures and LSP completion/hover tests cover these contracts.

Verified view parameters, mixed joins and query bindings interpolate against confirmed previous/current endpoints and their own fraction. Membership/discrete fields use the upper endpoint; Snap, birth identity and custom interpolation apply, without prediction correction smoothing. Verified handlers remain exact. Custom interpolators reading heap values get independent endpoint snapshots, including nested text/list/map/set values and readonly grid chunks. Scratch cleanup and both world hashes are pinned by `verified_heap`; ordinary numeric interpolation keeps its existing path. `tide_confirmed` retags only match offsets, preserving scratch/local values returned by custom interpolation.

`settings.maxRewind` is finite nonnegative constant seconds, default zero; positive values reserve the input field `ViewTime viewTime`. The checker blocks explicit/member and Sample/Sanitize field writes. ViewTime contains upper tick, fraction and validity. Input repair invalidates malformed timestamps before ordinary float repair. `Time.maxRewind` is retained only when used. Constant, negative/nonfinite/dynamic, reserved-name and readonly diagnostics are covered.

## Shared component placement and Transform foundation (2026-10-12)

The owner approved one component definition usable in match or local placement,
a built-in Transform, checked Unity-style parenting, descendant destruction,
and placement-specialized component methods. The prefab/editor design remains
future work; this change implements its entity foundation only.

`component` defines values/defaults. `Spawn(...)` places match entities and
`local Spawn(...)` places local entities. Access bindings use `local`, including
`mut local Marker marker` and `query (local Marker marker) markers`. Entity and
LocalEntity handles choose placement for Add/Remove and World Get/Has/TryGet/Set.
Local component declarations are rejected with the replacement spelling. Local
singletons/scenes/events and attached local fields keep their existing rules.
Rendering resources and LocalEntity fields (including optional/container shapes)
are rejected at match placement/access. Attached local fields currently restrict
a definition to match placement; local placement of that shape remains open.

Private local storage specializations share the source component's C value type
and ownership helpers. Components remain one public type; masks/storage retain
separate world identities. Component methods get independent parsed syntax trees
for local placement, instantiated on calls, with typed implicit this and ordinary
caller capability propagation. Calls through methods, overloads, mut methods,
World helpers and task starts retain their effects. Explicit Entity/LocalEntity
parameter and return types keep their meanings. Unused methods are checked once
in match placement; a method called only locally is checked in local placement.

Transform has zero localPosition, identity localRotation and unit localScale.
SetParent(parent, worldPositionStays = true) records an ordered deferred command;
null detaches. World.LocalToWorld(entity) reads stored TRS root to leaf and
World.Parent(entity) reads the typed parent. Reads contribute Transform-wide
scheduler dependencies and helper callers keep their capabilities. View reads
use stored state, as existing World.Get does, not interpolated parameter copies.
Parentless reads avoid scratch allocation; deeper reads use bounded scratch
ancestor chains. No cached world matrices or timing improvement is claimed.

Links live in private per-world Map<Entity, node> singleton state, using existing
heap ownership, snapshot/hash/packing/layout machinery. Parent commands settle
both temporary handles, reject cycles/dead handles at application time, and
leave links/local values unchanged on failed keep-world conversion. Keeping
world placement needs the child's Transform and an invertible finite parent;
TRS cannot preserve general shear from rotated nonuniform scales exactly.
Destroy walks descendants iteratively before each parent, with Destroyed while
that entity is still readable. Loaded scenes remain independent roots; parenting
an ordinary subtree into another scene transfers its membership, while detaching
retains ownership. No engine runtime API or global type registry was added.

Validation: focused Transform tests cover match/local storage and hash isolation,
implicit-this specialization, method chains/overloads/mut methods/task starts,
rotation/scale, cycle/dead/singular rejection, ordered deferred changes,
descendant destruction, COW snapshots and packed world restoration. Compiler
fixtures preserve access restrictions and cover cross-world parents, local
component declaration replacement, local-field placement and nested local handles.
Final Windows debug validation passes all 2,241 native and 2,209 web CTests,
including native GPU and WebGL/WebGPU coverage, the exact existing determinism
pins and all 224 language-server checks. All 228 shared grammar checks and the
production docs build pass with Node 24.16.0. Two initial full-suite failures
were stale schedule text after renaming old fixture Transform types; those pins
were corrected before both final full runs. A final diagnostic-only wording
cleanup is checked with the LSP suite and replacement/unknown-World fixtures.
No CI, sanitizers, Android, Linux, macOS or MinGW coverage was requested/run.

Remaining work: prefab text/editor authoring, hierarchy presentation interpolation,
world-matrix caching/deep-hierarchy performance measurements, richer hierarchy
inspection, and broader platform CI (not requested for this Windows task).

Integration through origin/dev 9ae734b8 merges cleanly. Incoming CLI development
optimization/cache changes rebuild warning-free and pass all 10 native CLI CTests;
the production docs build passes again. Other incoming work is prototype content
and benchmark evidence, with no compiler/runtime overlap requiring full repeats.

## First authored prefab compiler build (2026-10-12)

The owner chose ordinary root components for settings and complete-tree
construction before root-first Spawned handlers. The parser accepts named prefab
trees, ordinary component entries, named child blocks and nested prefab roots.
The provisional spelling and limits are in the spec's Prefabs and authored scenes
section; .tprefab files accept composition and namespace/using directives only.

prefab_check.inc expands a tree at each spawn/load site and separately validates
unused declarations. Copied expressions retain their source namespace and nested
instance scope. Named paths support forward references; this denotes the current
entity block. Component/default/placement checks remain ordinary typed checks.
Recursive inclusion, duplicate components/fields/child paths, missing symbols,
nonconstant authored expressions and absent SceneRequired references are errors.
SceneRequired initially applies to direct Entity/LocalEntity component fields,
including nullable ones, without constraining ordinary code-driven construction.

Spawn(Prefab, Component { fields }) and local Spawn return ordinary typed handles;
component literals replace only named root fields, bare components reset their
defaults, and absent root components can be added. Runtime argument expressions
evaluate once in written order before recording the tree. Scene.Load accepts the
same root component arguments, with optional named visibility last. A private
per-placement scene marker distinguishes loaded roots without a wrapper entity
or implicit public prefab component. Existing scene Main startup stays in .tide.

prefab_codegen.inc emits specialized private recorders using existing entity,
queue, text ownership and parenting functions; no runtime API was added. All
handles are reserved, then rows and parents recorded, then root-first ready
commands. Pending spawn commands suppress initialization until those ready
commands; normal spawns retain their ordering. Temporary handle settlement still
uses ordinary spawn/reference/parent machinery. Composition is bounded at compile
time to 1024 entities and 128 nesting levels; no game-controlled tree allocation
or recursive runtime factory is introduced.

Coverage: prefabs e2e checks nested inherited defaults, nullable required paths,
dynamic overrides evaluated once, root settings additions, complete parenting
before initialization, root-first order, match/local isolation, subtree destroy,
scene unload, snapshots/raw packing, and identical split-job versus serial ticks.
Eight negative fixtures cover invalid/removed components, missing/required paths,
recursive inclusion, duplicate children/override fields, runtime expressions and
placement mismatch. Project discovery/editor coverage is in their notes.

Remaining: native scene-editor UI, authored child-name rename/completion, inherited
child removal/replacement, prefab startup/identity conventions, authored local
visual fields on match entities, and live-instance defaults/override reconciliation.
No native editor or tide open command is built. Dedicated portable-wire migration,
prefab queued hot-reload and performance measurements remain untested.

Validation: warning-free complete native/web debug builds and all 2250 native
and 2218 web CTests passed on Windows with Clang 23.1.2/Node 24.16.0, including
OpenGL, WebGL and WebGPU. Final neutral-binding correction for authored local
entity lists and local scene-load coverage passed the 14 affected native checks
and all 9 web prefab checks. Local reference elements retain their declared type
in neutral validation; actual spawns still check every reference's placement.
The correction's valid List<LocalEntity> fixture fails against the earlier binder.
The final editor completion adjustment passes all 225 LSP tests and stdio/pipe
checks. Docs production build, 230 grammar checks, 24 VS Code tests/build and
JetBrains plugin build plus 7 headless adapter/platform tests pass. No CI, other
operating systems, Android or sanitizers were run; opted-in JCEF/client integration
was not run. Source/whitespace review passes.

## Profiling source attribution (2026-11-02)

The owner approved useful agent-facing profiling, including engine costs attributed
to the views that request them. Generated ticks register a static
`tide_profile_source` table with `tide_profile_sources` before scheduler dispatch;
generated frames register the corresponding table for every view, including
package views. Entries preserve the complete qualified/overloaded diagnostic name
and the declaration's source file, line and column. Distribution name stripping
keeps the existing numbered system/view identity and omits the file and location;
the private `.names` map remains the way to resolve stripped identities.

While drawing diagnostics are attached, each generated view sets
`draw->profile_source` to its static entry, including all of that view's entities
and additional shard worlds. The prior pointer is restored before local command
application and local tasks, so those operations do not inherit the last view's
attribution. The pointer is borrowed only during the call; retained diagnostics
copy its strings. No per-entity source timer or simulation state was added.
Unmeasured execution still reads no profiling clock. A build with no systems or
views clears the corresponding old timing rows when given a profile.

`compiler/tests/e2e/profile*` checks declaration locations, a qualified name longer
than the panel label, view attribution/restoration, measured/unmeasured world hash
equivalence and unchanged draw counts. The release diagnostic-name fixture checks
normal source metadata and stripped identities without locations. Runtime copying,
same-prefix name changes, source relocation and count changes are covered by
`tests/test_profile.c`. Validation is recorded with the coordinated profiler work
in `notes/standard-host.md`.

Worker-constant fix integration: merged origin/dev bda29c5c9 cleanly. Rebuilt
the affected targets after incoming compiler/runtime changes; the same four
Windows ASan and three WASI checks pass again.
