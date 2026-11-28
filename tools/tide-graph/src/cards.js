// A card: a declaration of data on the board, edited where it's drawn. Its kind in plain words, its name (renamed by
// a double click), a "+" on its title for another row, a row per field (name, type, starting value), and the one
// menu (menus.js) for what else its kind can have. What a card shows comes from its kind's keys in the schema:
// members, entries, a type and a value, a prefab's entities, text. Its options are in Details (panels.js).
(function (G) {
    'use strict';
    const { el, field, button, menu, popup, typeColor } = G.ui;
    const { set } = G.json;

    const w = (key, vars) => G.w(key, vars);
    const NAME = /^[A-Za-z_][A-Za-z0-9_]*$/;
    const checkName = v => (NAME.test(v) ? null : v === '' ? w('check.nameNeeded') : w('check.nameLetters'));
    // What's typed for a name, made one: words joined with each after the first capitalised ("my speed" is mySpeed),
    // anything else left out, and _ before a digit it would start with ("2nd" is _2nd)
    const cleanName = text => {
        const words = String(text).trim().split(/[^A-Za-z0-9_]+/).filter(Boolean);
        const joined = words.map((word, i) => (i ? word[0].toUpperCase() + word.slice(1) : word)).join('');
        return /^[0-9]/.test(joined) ? '_' + joined : joined;
    };
    const checkPath = v => (/^[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*$/.test(v) ? null : w('check.namespace'));

    // A type, shown as a chip and changed by the type picker: never typed free. Typing a letter on it opens the
    // picker with that letter.
    function typeChip(app, { type, at = 0, onPick, allow, own, fk, kinds, details, ask, title, placeholder = w('node.pickType'), plain }) {
        const b = el('button.tg-type' + (type ? '' : '.tg-unset'), { type: 'button', title: title ?? (type ? w('type.change', { type }) : w('type.pick')) },
            type ? el('span.tg-type-dot', { style: { background: typeColor(type) } }) : null,
            el('span.tg-type-name', { text: type || placeholder }));
        if (fk) b.dataset.fk = fk;
        const open = typed => G.pickers.typePicker(app, {
            anchor: b, at, current: type, own, allow, kinds, details, ask, typed, plain,
            onPick: t => { if (fk) app.board.focusSoon(fk); onPick(t); },
        });
        b.addEventListener('click', e => { e.stopPropagation(); open(''); });
        b.addEventListener('pointerdown', e => e.stopPropagation());
        b.addEventListener('keydown', e => {
            e.stopPropagation();
            if (e.key.length === 1 && /[A-Za-z]/.test(e.key) && !e.ctrlKey && !e.metaKey && !e.altKey) {
                e.preventDefault();
                open(e.key);
            }
        });
        return b;
    }

    // -----------------------------------------------------------------------------------------------------------
    // Small forms the "…" menus open: a text, a list of names, attributes, a generic's rules

    function form(title, body, { x, y, anchor, done, help }) {
        let p = null;
        const ok = button(w('value.done'), () => p.close(), null, 'tg-button.tg-primary');
        p = popup({
            x, y, anchor, className: 'tg-popup tg-form',
            content: [el('div.tg-form-title', { text: title }), help ? el('div.tg-form-help', { text: help }) : null, body, el('div.tg-form-actions', null, ok)],
            onClose: done,
        });
        ((body.matches('input, textarea') ? body : body.querySelector('input, textarea')) || ok).focus();
        return p;
    }

    function promptText({ title, help, value, multiline = false, placeholder, check, mono, onDone, x, y, anchor }) {
        let text = value ?? '';
        const input = field(text, v => { text = v; }, { multiline, rows: multiline ? Math.max(3, Math.min(14, String(text).split('\n').length + 1)) : 1, placeholder, check, mono, className: 'tg-input.tg-form-input', onEnter: i => { i.blur(); p.close(); } });
        input.addEventListener('input', () => { if (!check || !check(input.value)) text = input.value; });
        const p = form(title, input, { x, y, anchor, help, done: () => { if (text !== (value ?? '')) onDone(text); } });
        return p;
    }

    // Rows of small inputs with a way to add and remove one: `columns` [{ key, placeholder, check, mono, width }];
    // `rows` are objects of those keys
    function promptRows({ title, help, rows, columns, addLabel, blank, onDone, x, y, anchor }) {
        const state = rows.map(r => ({ ...r }));
        const before = JSON.stringify(state);
        const list = el('div.tg-form-rows');
        const draw = focus => {
            list.replaceChildren(...state.map((row, i) => el('div.tg-form-row', null,
                columns.map(c => {
                    const input = field(row[c.key] ?? '', v => { row[c.key] = v; }, { placeholder: c.placeholder, check: c.check, mono: c.mono, className: 'tg-input.tg-form-input' });
                    input.addEventListener('input', () => { if (!c.check || !c.check(input.value)) row[c.key] = input.value; });
                    if (c.width) input.style.width = c.width;
                    return input;
                }),
                button(w('close'), () => { state.splice(i, 1); draw(); }, w('form.delete'), 'tg-icon'))),
                button('+ ' + addLabel, () => { state.push(blank()); draw(state.length - 1); }, null, 'tg-add-row'));
            if (focus !== undefined) list.children[focus]?.querySelector('input')?.focus();
        };
        draw();
        return form(title, list, { x, y, anchor, help, done: () => { if (JSON.stringify(state) !== before) onDone(state); } });
    }

    function attributeText(a) {
        return `[${a.name ?? ''}${a.args !== undefined ? `(${a.args})` : ''}]`;
    }

    function firstLine(text) {
        const i = String(text).indexOf('\n');
        return i < 0 ? String(text) : String(text).slice(0, i) + ' …';
    }

    function editAttributes(app, v, order, at) {
        const s = app.editor.schema;
        const old = v.attributes || [];
        promptRows({
            ...at, title: s.keyLabel('attributes'), help: s.keyHelp('attributes'),
            rows: old.map(a => ({ id: a.id, name: a.name, args: a.args ?? '' })),
            columns: [{ key: 'name', placeholder: 'Stage', width: '8em', check: checkName }, { key: 'args', placeholder: w('attributes.args'), mono: true }],
            addLabel: w('attributes.row'), blank: () => ({ name: 'Sparse', args: '' }),
            onDone: rows => app.edit(doc => {
                const next = rows.map(r => {
                    const a = {};
                    set(a, 'id', r.id || doc.newId(), s.element('attribute'));
                    set(a, 'name', r.name, s.element('attribute'));
                    if (r.args !== '') set(a, 'args', r.args, s.element('attribute'));
                    return a;
                });
                set(v, 'attributes', next.length ? next : undefined, order);
            }),
        });
    }

    function editNote(app, v, order, at) {
        const s = app.editor.schema;
        promptText({ ...at, title: s.keyLabel('comment'), help: s.keyHelp('comment'), value: v.comment, multiline: true, placeholder: w('note.placeholder'),
            onDone: text => app.edit(() => set(v, 'comment', text.trim() ? text : undefined, order)) });
    }

    // The tags under a title: its options in words and its attributes, to read (Details changes them)
    function tagsOf(app, item) {
        const s = app.editor.schema;
        const v = item.value;
        const out = [];
        for (const m of v.modifiers || []) out.push(el('span.tg-tag', { text: s.modifierLabel(m), title: s.modifierHelp(m) }));
        if (v.local === true) out.push(el('span.tg-tag', { text: s.keyLabel('local'), title: s.keyHelp('local') }));
        if (v.extern === true) out.push(el('span.tg-tag', { text: s.keyLabel('extern') }));
        if (v.typeParams?.length) out.push(el('span.tg-tag', { text: `${s.keyLabel('typeParams')} ${v.typeParams.join(', ')}`, title: s.keyHelp('typeParams') }));
        if (v.fails) out.push(el('span.tg-tag', { text: `${s.keyLabel('fails')} ${v.fails}`, title: s.keyHelp('fails') }));
        if (v.backing) out.push(el('span.tg-tag', { text: `${s.keyLabel('backing')} ${v.backing}` }));
        for (const a of v.attributes || []) out.push(el('span.tg-tag.tg-tag-attribute', { text: attributeText(a), title: s.keyHelp('attributes') }));
        return out;
    }

    function noteOf(app, item) {
        const v = item.value;
        if (!v.comment) return null;
        return el('div.tg-comment', { text: v.comment, title: v.comment });
    }

    // What a card's rows are: { key, kind: 'member' | 'enum' | 'entry' }, or null for a card with none
    function rowsKind(item) {
        const keys = item.spec?.keys || [];
        if (keys.includes('entries')) return { key: 'entries', kind: 'entry' };
        if (keys.includes('members')) return { key: 'members', kind: item.spec?.members ? 'member' : 'enum' };
        return null;
    }

    // The row made last, until its name is first left: Escape there takes it away again, as nothing was typed
    let fresh = 0;

    // A new row of a card after `after` (at the end for null): a field, a choice, a setting; its name to type
    function addRowTo(app, item, after, anchor = null) {
        const v = item.value;
        const rk = rowsKind(item);
        if (!rk) return null;
        // A setting is one of the engine's, picked by name, when tidels has said which there are
        if (rk.kind === 'entry' && Object.keys(app.lang.names.settings || {}).length) {
            pickSetting(app, item, anchor, null);
            return null;
        }
        let made;
        app.edit(d => {
            if (!Array.isArray(v[rk.key])) set(v, rk.key, [], item.spec?.keys);
            const list = v[rk.key];
            if (rk.kind === 'entry') made = d.newNamed(d.uniqueName(list, 'name'), 'int', '0');
            else if (rk.kind === 'enum') made = { id: d.newId(), name: d.uniqueName(list, 'Choice') };
            else {
                // A new field takes the type of the one before it, as fields of one kind come together
                made = d.newElement('field', true, d.uniqueName(list, 'value'));
                const before = after?.kind === 'field' ? after : [...list].reverse().find(m => m?.kind === 'field');
                if (before?.type) set(made, 'type', before.type, d.schema.memberOrder('field'));
            }
            const at = after ? list.indexOf(after) : -1;
            list.splice(at < 0 ? list.length : at + 1, 0, made);
        });
        if (made) {
            fresh = made.id;
            app.editor.selectRow(item.id, made.id);
            app.board.focusSoon(`${made.id}:name`, true);
        }
        return made;
    }

    // -----------------------------------------------------------------------------------------------------------
    // A card

    function render(board, item) {
        const app = board.app;
        const ed = app.editor;
        const s = ed.schema;
        const doc = ed.doc;
        const v = item.value;
        const spec = item.spec;
        const keys = spec?.keys || Object.keys(v);
        const has = key => keys.includes(key);
        const edit = change => app.edit(change);
        const own = v.typeParams || [];
        const card = el('div.tg-card-in');
        const rk = rowsKind(item);
        const listKey = rk?.key;
        const isEnum = rk?.kind === 'enum';
        const rowsOf = () => (listKey && Array.isArray(v[listKey]) ? v[listKey] : []);
        const addRow = after => addRowTo(app, item, after);
        // What the "+" on its title adds: a field, a choice, a setting
        const plus = rk ? (rk.kind === 'member' ? G.menus.addMember(s.memberSpec('field')) : G.menus.addRow(s, v.kind, false)) : null;

        // The head: what it is, its name, a + for another row, its menu. All of it but its buttons moves the card.
        const head = el('div.tg-card-head', { dataset: { handle: item.id } }, el('span.tg-chip.tg-chip-' + (spec?.group || 'More').toLowerCase(), { text: spec?.title || v.kind, title: spec?.summary }));
        if (has('name')) {
            G.ui.put(head, G.ui.nameText(v.name, x => app.renameDecl(item, x), {
                className: 'tg-name', placeholder: w('placeholder.name'), check: checkName, fk: `${v.id}:name`,
                // A new card's first Enter goes on to its first row
                onEnter: () => { if (rk && !rowsOf().length) addRow(null); },
            }));
        } else {
            // (no name: its chip says what it is, and its summary is the chip's tooltip)
            G.ui.put(head, el('span.tg-name.tg-name-fixed', { text: '' }));
        }
        G.ui.put(head, el('span.tg-badge', { dataset: { badge: item.id } }),
            plus ? button('+', e => addRowTo(app, item, rowsOf().at(-1) || null, e.currentTarget), plus, 'tg-icon.tg-card-add') : null,
            button(w('more'), e => G.menus.contextMenu(app, { kind: 'card', item }, e.clientX, e.clientY, { anchor: e.currentTarget }), w('more.tip'), 'tg-more'));
        G.ui.put(card, head);
        const tags = tagsOf(app, item);
        if (tags.length) G.ui.put(card, el('div.tg-tags', null, tags));
        const note = noteOf(app, item);
        if (note) G.ui.put(card, note);

        // A card's members, its choices or its settings line up: name | type | value
        const rows = el('div.tg-rows' + (rk ? '.tg-cols' : ''));
        // Enter in a row goes to the next one, and makes it after the last
        const nextRow = m => () => {
            const list = rowsOf();
            const next = list.slice(list.indexOf(m) + 1).find(x => x.kind === undefined || x.kind === 'field' || x.kind === 'tweak');
            if (next) { ed.selectRow(item.id, next.id); board.focusSoon(`${next.id}:name`, true); }
            else addRow(m);
        };
        const rowOf = (m, ...parts) => el('div.tg-row.tg-colrow', { dataset: { id: m.id }, title: m.comment || undefined }, parts);
        const cell = G.ui.cell;
        const name = (m, placeholder, extra = {}) => G.ui.nameText(m.name, x => { fresh = 0; edit(() => { m.name = x; }); }, {
            className: 'tg-row-name', placeholder, check: checkName, fk: `${m.id}:name`, ...extra,
            // A row Enter has just made, left with Escape before anything was typed, goes again
            onEscape: () => {
                if (fresh !== m.id) return;
                fresh = 0;
                edit(() => { const list = rowsOf(); if (list.includes(m)) list.splice(list.indexOf(m), 1); });
            },
        });

        if (rk?.kind === 'member') {
            // A type's members: a row for each field, and a line for each member with code, which is a frame
            for (const m of rowsOf()) {
                const mspec = s.memberSpec(m.kind);
                const order = mspec?.keys || [];
                if (m.kind === 'field' || m.kind === 'tweak') {
                    const valueKey = m.kind === 'tweak' ? 'value' : 'default';
                    // (What it is besides a field, a tweak or local, follows its name)
                    G.ui.put(rows, rowOf(m,
                        cell(1, name(m, w('placeholder.lower'), { onEnter: nextRow(m) }),
                            m.kind === 'tweak' ? el('span.tg-row-tag', { text: mspec.title.toLowerCase(), title: mspec.summary }) : null,
                            m.local ? el('span.tg-row-tag', { text: 'local', title: `${s.keyLabel('local')}: ${s.keyHelp('local')}` }) : null),
                        cell(2, typeChip(app, { type: m.type, at: m.id, own, fk: `${m.id}:type`, onPick: t => edit(d => { set(m, 'type', t, order); delete m[valueKey]; if (m.kind === 'tweak') set(m, 'value', defaultValue(app, d, t), order); }) })),
                        cell(3, G.values.control(app, { holder: m, key: valueKey, type: m.type, slot: { owner: m.id, key: valueKey }, order, fk: `${m.id}:value`, required: m.kind === 'tweak', label: s.keyLabel(valueKey), onEnter: nextRow(m) }))));
                } else if (m.kind === 'property') {
                    const accessors = Array.isArray(m.accessors) ? m.accessors : [];
                    // A property: its name, its type, and where a field's value is, what it is and its get and set
                    G.ui.put(rows, rowOf(m,
                        cell(1, name(m, w('placeholder.name'))),
                        cell(2, typeChip(app, { type: m.type, at: m.id, own, fk: `${m.id}:type`, onPick: t => edit(() => set(m, 'type', t, order)) })),
                        cell(3, el('span.tg-row-tag', { text: mspec.title.toLowerCase(), title: mspec.summary }), el('span.tg-row-links', null,
                            accessors.map(a => button(a.word, () => app.reveal(a.id), w('card.accessor.go', { word: a.word }), 'tg-link')),
                            ['get', 'set'].filter(w => !accessors.some(a => a.word === w)).map(w => button('+ ' + w, () => {
                                let made;
                                edit(d => { if (!Array.isArray(m.accessors)) set(m, 'accessors', [], order); made = d.newAccessor(w); m.accessors.push(made); });
                                if (made) app.reveal(made.id);
                            }, G.w('card.accessor.add', { word: w }), 'tg-link.tg-link-add'))))));
                } else if (mspec?.body) {
                    const title = m.kind === 'operator' ? `operator ${m.op ?? ''}` : m.name ?? mspec.title;
                    // A member with code: its name, going to its frame, and what it is where a field's type is
                    G.ui.put(rows, rowOf(m,
                        cell(1, button(title + ' →', () => app.reveal(m.id), w('card.code.go'), 'tg-link.tg-row-code')),
                        cell(2, el('span.tg-row-tag', { text: mspec.title.toLowerCase(), title: mspec.summary }))));
                } else {
                    // Text of its own (C): what it is, and its first line across the rest of the row
                    G.ui.put(rows, rowOf(m,
                        cell(1, el('span.tg-row-tag', { text: (mspec?.title || 'text').toLowerCase(), title: mspec?.summary })),
                        el('span.tg-cell.tg-cell-rest', null, button(firstLine(m.text || '') || w('card.text.empty'), e => promptText({ x: e.clientX, y: e.clientY, title: mspec?.title || w('card.text.title'), help: mspec?.summary, value: m.text, multiline: true, mono: true,
                            onDone: text => edit(() => { m.text = text; }) }), w('card.text.tip'), 'tg-link.tg-row-text.tg-mono'))));
                }
            }
        } else if (isEnum) {
            for (const m of rowsOf()) {
                G.ui.put(rows, rowOf(m,
                    cell(1, name(m, w('placeholder.name'), { onEnter: nextRow(m) })),
                    cell(3, G.values.control(app, { holder: m, key: 'value', type: 'int', slot: { owner: m.id, key: 'value' }, order: s.element('enumMember'), fk: `${m.id}:value`, label: w('card.enum.number'), onEnter: nextRow(m), none: 'auto' }))));
            }
        } else if (rk?.kind === 'entry') {
            const known = app.lang.names.settings || {};
            for (const m of rowsOf()) {
                // One of the engine's settings, by name (a click picks another), and its value by its type's control
                const info = known[m.name];
                const named = Object.keys(known).length
                    ? button(m.name || w('setting.pick'), e => pickSetting(app, item, e.currentTarget, m), info ? `${m.name}: ${info.doc}` : w('setting.change'), 'tg-link.tg-row-name.tg-setting-name')
                    : name(m, w('placeholder.lower'), { onEnter: nextRow(m) });
                if (Object.keys(known).length) named.dataset.fk = `${m.id}:name`;
                G.ui.put(rows, rowOf(m, cell(1, named), cell(3, settingValue(app, m, info, `${m.id}:value`))));
            }
        }
        // An empty card says what goes in it, and how
        if (rk && !rowsOf().length) G.ui.put(rows, el('div.tg-rows-empty', { text: w('card.rows.empty', { what: plus.replace(/…$/, '').toLowerCase() }) }));
        if (has('type')) {
            // One value: a constant, an asset, another name for a type
            G.ui.put(rows, el('div.tg-row.tg-row-single', { dataset: { id: v.id } },
                typeChip(app, { type: v.type, at: v.id, own, fk: `${v.id}:type`, onPick: t => edit(d => {
                    set(v, 'type', t, keys);
                    // A value its new type's control can't show starts again
                    if (has('value') && G.values.classify(v.value).kind !== 'graph' && !sameControl(app, doc, v.value, t)) set(v, 'value', defaultValue(app, d, t), keys);
                }) }),
                has('value') ? [el('span.tg-row-equals', { text: '=' }), G.values.control(app, { holder: v, key: 'value', type: v.kind === 'asset' ? 'string' : v.type, slot: { owner: v.id, key: 'value' }, order: keys, required: true, fk: `${v.id}:value`, label: s.keyLabel('value') })] : null));
        }
        if (has('root') && v.root && typeof v.root === 'object') {
            G.ui.put(rows, prefabRows(app, v, v.root, null, 0));
        }
        if (has('text') && !rk) {
            const lines = String(v.text ?? '').split('\n').length;
            const text = field(v.text ?? '', x => edit(() => { v.text = x; }), { multiline: true, rows: Math.max(2, Math.min(24, lines)), className: 'tg-input.tg-card-text', mono: true, placeholder: w('card.text.placeholder'), fk: `${v.id}:text` });
            G.ui.put(rows, text);
        }
        G.ui.put(card, rows);
        return card;
    }

    // A setting's value, by its type's control: a scene's name picked from the file's scenes and prefabs, the rest
    // as a field's (a number, text, a tick box, an enum's choices)
    function settingValue(app, m, info, fk) {
        const order = app.editor.schema.element('entry');
        if (info?.type === 'scene') {
            const doc = app.editor.doc;
            const current = G.values.classify(m.value).kind === 'word' ? G.values.classify(m.value).word : '';
            const names = doc.declared(['scene', 'prefab']).map(d => d.name).filter(Boolean);
            const s = G.ui.select(current, (current && !names.includes(current) ? [current, ...names] : names).map(n => [n, n]),
                v => app.edit(d => set(m, 'value', settingDefault(d, info, v), order)), w('setting.scene.tip'), 'tg-select.tg-value-enum');
            s.dataset.fk = fk;
            return el('span.tg-value', { dataset: { value: `${m.id}:value` } }, s);
        }
        return G.values.control(app, { holder: m, key: 'value', type: info?.type ?? null, slot: { owner: m.id, key: 'value' }, order, fk, required: true, label: info?.type });
    }

    // What a setting is set to when it's picked: a scene the file has, a bool turned on (it's set to be changed),
    // a number or a choice as it is when it isn't set, text empty to type
    function settingDefault(d, info, scene) {
        const t = info?.type;
        const otherwise = info?.otherwise || '';
        if (t === 'scene') {
            const name = scene || d.declared(['scene', 'prefab']).map(x => x.name).find(Boolean) || 'Main';
            const n = d.newNode('name', -180, 0, { name });
            return { root: n.id, nodes: [n] };
        }
        if (t === 'bool') return d.valueGraph('bool', otherwise === 'true' ? 'false' : 'true');
        if (t === 'string') return d.valueGraph('string', '');
        if (t === 'int' || t === 'float') return d.valueGraph(/^-?\d+$/.test(otherwise) || t === 'int' ? 'int' : 'float', /^-?\d+(\.\d+)?$/.test(otherwise) ? otherwise : '0');
        if (t && /^[A-Za-z_]\w*\.[A-Za-z_]\w*$/.test(otherwise)) return d.memberGraph(t, otherwise.split('.').pop());
        return d.valueGraph('int', '0');
    }

    // The engine's settings to pick one of for a settings card (all but those set already, in any settings of the
    // file): its name, its type on the right, what it does under it and all of it when the pointer's over it.
    // `replacing`: a row to change to another setting, else one is added; its value is then where focus goes.
    function pickSetting(app, item, anchor, replacing) {
        const known = app.lang.names.settings || {};
        const taken = new Set(app.editor.doc.items().filter(i => i.value?.kind === 'settings').flatMap(i => (Array.isArray(i.value.entries) ? i.value.entries : []).map(e => e.name)));
        if (replacing) taken.delete(replacing.name);
        const entries = Object.entries(known).filter(([n]) => !taken.has(n)).map(([n, info]) => ({
            title: n, key: n, detail: info.type === 'scene' ? w('setting.scene') : info.type,
            summary: firstSentence(info.doc), help: [info.doc, info.otherwise ? w('setting.otherwise', { value: info.otherwise }) : ''].filter(Boolean).join('\n\n'),
        }));
        const r = anchor?.getBoundingClientRect?.() || { left: innerWidth / 2 - 160, bottom: innerHeight / 3 };
        G.ui.picker({
            x: r.left, y: r.bottom + 4, anchor, className: 'tg-setting-picker', title: w('setting.pick'), placeholder: w('setting.search'),
            entries, empty: text => (entries.length ? w('setting.none', { text }) : w('setting.all')),
            onPick: entry => {
                const info = known[entry.key];
                let made = replacing;
                app.edit(d => {
                    const v = item.value;
                    if (replacing) {
                        replacing.name = entry.key;
                        set(replacing, 'value', settingDefault(d, info), d.schema.element('entry'));
                        return;
                    }
                    if (!Array.isArray(v.entries)) set(v, 'entries', [], item.spec?.keys);
                    made = { id: d.newId(), name: entry.key, value: settingDefault(d, info) };
                    v.entries.push(made);
                });
                if (made) {
                    app.editor.selectRow(item.id, made.id);
                    app.board.focusSoon(`${made.id}:value`, true);
                }
            },
        });
    }

    // The first sentence of a doc, short enough for a line under a title
    function firstSentence(doc) {
        const plain = String(doc || '').replace(/`/g, '').replace(/\s+/g, ' ').trim();
        const first = /^(.+?[.!?])(\s|$)/.exec(plain)?.[1] || plain;
        return first.length > 110 ? first.slice(0, 107).replace(/\s+\S*$/, '') + '…' : first || undefined;
    }

    // Whether a literal is what a type's control shows
    function sameControl(app, doc, g, type) {
        const what = G.values.classify(g);
        const tk = G.values.typeKind(type, doc, app.lang);
        if (what.kind === 'none') return false;
        return (tk.kind === 'number' && what.kind === 'number') || (tk.kind === what.kind) || (tk.kind === 'other');
    }

    // What a value that has to be there starts as, by its type
    function defaultValue(app, doc, type) {
        const tk = G.values.typeKind(type, doc, app.lang);
        switch (tk.kind) {
            case 'number': return doc.valueGraph(tk.whole ? 'int' : 'float', tk.whole ? '0' : '0.0');
            case 'bool': return doc.valueGraph('bool', 'false');
            case 'string': return doc.valueGraph('string', '');
            case 'char': return doc.valueGraph('char', "'a'");
            case 'vector': return doc.callGraph(tk.name, Array(tk.size).fill('0'));
            case 'color': return doc.callGraph('Color', ['1.0', '1.0', '1.0']);
            case 'enum': return tk.members.length ? doc.memberGraph(tk.name, tk.members[0]) : doc.valueGraph('default');
            default: return doc.valueGraph('default');
        }
    }

    // A prefab's entities: each with its components, which are values of their types, and its children
    function prefabRows(app, prefab, p, list, depth) {
        const s = app.editor.schema;
        const order = s.element('prefabNode');
        const edit = change => app.edit(change);
        const components = Array.isArray(p.components) ? p.components : [];
        const out = el('div.tg-prefab', { style: { marginLeft: depth ? '14px' : '0' } });
        G.ui.put(out, el('div.tg-row', { dataset: { id: p.id } },
            el('span.tg-row-tag', { text: list ? w('prefab.entity') : w('prefab.root') }),
            list ? G.ui.nameText(p.name ?? '', x => edit(() => set(p, 'name', x || undefined, order)), { className: 'tg-row-name', placeholder: w('placeholder.lower'), check: x => (x === '' ? null : checkName(x)), fk: `${p.id}:name` })
                : el('span.tg-row-name.tg-muted', { text: prefab.name ?? '' }),
            list ? button(w('close'), () => edit(() => { list.splice(list.indexOf(p), 1); }), w('prefab.entity.delete'), 'tg-icon.tg-row-remove') : null));
        const chips = el('div.tg-prefab-components');
        components.forEach((c, i) => {
            const root = G.Doc.nodeIn(c, c?.root);
            G.ui.put(chips, el('span.tg-prefab-component', null,
                button(root ? root.type || root.name || s.title(root.k) : w('prefab.component'), () => app.openValue({ owner: p.id, key: 'components', index: i }, null, null, null, null), w('prefab.component.open'), 'tg-value-graph'),
                button(w('close'), () => edit(() => { p.components.splice(i, 1); }), w('prefab.component.delete'), 'tg-icon')));
        });
        G.ui.put(chips, button(w('prefab.component.plus'), e => G.pickers.typePicker(app, {
            anchor: e.currentTarget, kinds: ['component'], details: ['component'], title: w('prefab.component.add'),
            onPick: type => edit(d => {
                if (!Array.isArray(p.components)) set(p, 'components', [], order);
                const g = d.valueGraph('literal');
                g.nodes[0].type = type;
                p.components.push(g);
            }),
        }), w('prefab.component.plus.tip'), 'tg-add-row'));
        G.ui.put(chips, button(w('prefab.child.plus'), () => {
            let made;
            edit(d => {
                if (!Array.isArray(p.children)) set(p, 'children', [], order);
                made = d.newPrefabNode(d.uniqueName(p.children, 'child'));
                p.children.push(made);
            });
            if (made) app.board.focusSoon(`${made.id}:name`, true);
        }, w('prefab.child.plus.tip'), 'tg-add-row'));
        G.ui.put(out, chips);
        for (const child of Array.isArray(p.children) ? p.children : []) {
            if (child && typeof child === 'object') G.ui.put(out, prefabRows(app, prefab, child, p.children, depth + 1));
        }
        return out;
    }

    G.cards = { render, typeChip, tagsOf, noteOf, promptText, promptRows, editNote, editAttributes, checkName, cleanName, checkPath, defaultValue, attributeText, addRowTo, rowsKind, firstLine, pickSetting, settingValue };
})(globalThis.TideGraph = globalThis.TideGraph || {});
