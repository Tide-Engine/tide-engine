// Games made from an empty file through the editor alone, as a person makes them: docs/examples/first-ball.tide,
// shaders.tide and events.tide, every declaration, need, node and value picked from what the page offers, with real
// pointer and key events. What each writes is that game (in equivalent spellings) and compiles with no problems. The other browser tests try each
// control; this one finds what nobody could make.
//
//   node --test tools/tide-graph/test/rebuild.test.mjs
//
// The browser is TIDE_BROWSER, else Chrome or Edge; tidels and tidec are TIDE_TIDELS and TIDE_TIDEC, else this
// checkout's build. With none of them, it's skipped.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { after, before, describe, test } from 'node:test';
import { findBrowser, launch, openEditor, watchDiagnostics } from './browser.mjs';
import { findProgram, repo } from './load.mjs';
import { fileUri, startServer } from './lsp.mjs';

const browser = findBrowser();
const tidec = findProgram('tidec', 'TIDE_TIDEC');
const tidels = findProgram('tidels', 'TIDE_TIDELS', path.dirname(tidec));
const schema = JSON.parse(fs.readFileSync(path.join(repo, 'compiler/src/graph_schema.json'), 'utf8'));
const EMPTY = '{"tidegraph": 1, "nextId": 1, "decls": []}\n';
const scratch = fs.mkdtempSync(path.join(os.tmpdir(), 'tide-graph-rebuild-'));
const skip = (!browser && 'no Chrome or Edge (set TIDE_BROWSER)') || (!tidels && 'no tidels built');
// (the folder the pictures and files made go in, when one is named: written to as the test goes, and when it fails)
if (process.env.TIDE_GRAPH_SHOTS) fs.mkdirSync(process.env.TIDE_GRAPH_SHOTS, { recursive: true });
const sleep = ms => new Promise(done => setTimeout(done, ms));
// Tide with its spaces and line breaks gone, to compare what was made with what was meant
const squeeze = text => text.replace(/\s+/g, '');

describe('a game made in the editor alone', { skip }, () => {
    let b;
    before(async () => { b = await launch(browser); });
    after(async () => {
        await b?.close();
        fs.rmSync(scratch, { recursive: true, force: true });
    });

    // A game made in a file of its own, `name`.tidegraph: `steps` with the page and its tools, as a person uses them
    async function make(name, steps) {
        const game = path.join(scratch, name);
        fs.mkdirSync(game, { recursive: true });
        const file = path.join(game, name + '.tidegraph');
        fs.writeFileSync(file, EMPTY);
        const server = startServer(tidels, game);
        const uri = fileUri(file);
        const stop = watchDiagnostics(server, uri);
        try {
            await server.ready;
            const p = await openEditor(b, { text: EMPTY, schema, server, uri, scratch });
            // (as long as CI's sanitizer builds of tidels take to answer: a wait that's met goes on at once)
            const until = (cond, what, ms = 30000) => p.until(cond, what, ms);
            const text = () => p.evaluate('app.lang.text');
            const checked = () => until(`/^(Checked|.*(problem|warning).*)$/.test(document.querySelector('.tg-status').textContent)`, 'checked', 20000);
            const says = async (pattern, what) => {
                await until(`${pattern}.test(app.lang.text ?? '')`, what).catch(() => {});
                assert.match(await text(), pattern, what);
            };
            const focused = s => until(`document.activeElement?.dataset?.fk?.endsWith(${JSON.stringify(s)})`, `the focus on a ${s}`);
            const frame = name => `[...document.querySelectorAll('.tg-frame')].find(f => f.querySelector('.tg-frame-name, .tg-name')?.textContent === ${JSON.stringify(name)})`;
            const inputs = name => `[...${frame(name)}.querySelectorAll('.tg-node:not(.tg-entry) .tg-port.tg-in')]`;
            // The empty input of a frame's nodes called `label` (the first, or what `which` picks of them)
            const empty = (name, label) => `${inputs(name)}.filter(x => x.querySelector('.tg-port-label')?.textContent === ${JSON.stringify(label)} && x.querySelector('.tg-pick'))[0]`;
            const center = expression => p.evaluate(`(() => { const r = ${expression}.getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()`);
            const pickIn = async (selector, name) => {
                await until(`[...document.querySelectorAll('${selector} .tg-picker-item')].some(i => i.querySelector('.tg-picker-name').textContent === ${JSON.stringify(name)})`, `"${name}" offered`);
                await p.evaluate(`[...document.querySelectorAll('${selector} .tg-picker-item')].find(i => i.querySelector('.tg-picker-name').textContent === ${JSON.stringify(name)}).click()`);
                await sleep(400);
            };

            // A card's field: its name, its type picked, its value typed; Enter goes on to the next
            async function field(name, type, value, last) {
                await until(`document.activeElement?.classList.contains('tg-row-name')`, 'a field name to type');
                await p.type(name);
                await p.key('Tab');
                await focused(':type');
                await p.key(type[0]);
                await until(`!!document.querySelector('.tg-type-picker')`, 'the type picker');
                await p.type(type.slice(1));
                await until(`document.querySelector('.tg-type-picker .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(type)}`, `${type} first`);
                await p.key('Enter');
                await focused(':type');
                await p.key('Tab');
                if (value != null) await p.type(value);
                await p.key(last ? 'Tab' : 'Enter');
            }
            async function add(kind, name) {
                await p.clickOn('.tg-add');
                await until(`!!document.querySelector('.tg-add-menu')`, 'the Add menu');
                await p.type(kind);
                await until(`(document.querySelector('.tg-add-menu .tg-chosen .tg-picker-name')?.textContent ?? '').toLowerCase().includes(${JSON.stringify(kind.toLowerCase())})`, `${kind} in the Add menu`);
                await p.key('Enter');
                await focused(':name');
                await p.type(name);
                await p.key('Enter');
            }
            // What a frame needs, picked from "+ needs…", taken the way `mode` says
            async function need(name, type, mode) {
                await p.evaluate(`[...${frame(name)}.querySelectorAll('*')].find(e => e.children.length === 0 && /needs/.test(e.textContent)).click()`);
                await until(`!!document.querySelector('.tg-needs-picker')`, 'the needs picker');
                await p.type(type);
                await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(type)}`, `${type} offered`);
                await p.key('Enter');
                await sleep(300);
                await p.key('Enter'); // Its name, as it's given
                await sleep(300);
                if (!mode) return;
                await p.evaluate(`[...${frame(name)}.querySelectorAll('.tg-entry-row')].find(r => r.textContent.includes(${JSON.stringify(type)})).querySelector('.tg-mode').click()`);
                await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
                await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith(${JSON.stringify(mode)})).click()`);
                await sleep(300);
            }
            async function frameOf(kind, name, type, filter) {
                await add(kind, name);
                await until(`!!document.querySelector('.tg-needs-picker')`, 'what it needs');
                await p.type(type);
                await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(type)}`, `${type} offered`);
                await p.key('Enter');
                await sleep(300);
                await p.key('Escape');
                if (kind === 'system') {
                    await p.evaluate(`[...${frame(name)}.querySelectorAll('.tg-entry-row')][0].querySelector('.tg-mode').click()`);
                    await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
                    await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith('changes')).click()`);
                    await sleep(300);
                }
                await need(name, filter[0], filter[1]);
            }
            // From an arrow (a dot's place) dropped in the frame, a node found by what's typed
            async function step(from, query, wanted) {
                // Right of the arrow and a little down, as code reads, where nothing is in its frame (as a person
                // drops it), as far on the board whatever the zoom (a frame shown whole can be zoomed out)
                const to = await p.evaluate(`(() => {
                    const x = ${from.x}, y = ${from.y}, b = app.board, z = b.zoom;
                    const f = [...b.frames.values()].find(f => { const r = f.body.getBoundingClientRect(); return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom; });
                    if (!f) return { x: x + 60 * z, y: y + 40 * z };
                    const at = f.toLocal(x + 60 * z, y + 30 * z);
                    const spot = f.freeSpot(at, { w: 240, h: 96 });
                    const r = f.body.getBoundingClientRect();
                    const to = { x: r.left + (spot.x + f.nodeX - f.origin.x + 20) * z, y: r.top + (spot.y + 16 - f.origin.y + 14) * z };
                    // (on nothing in the frame: right of a node it would land on, the entry's arrow's own)
                    for (let i = 0; i < 20; i++) {
                        const under = document.elementFromPoint(to.x, to.y);
                        if (!under?.closest?.('.tg-node, .tg-note, .tg-port, .tg-entry')) break;
                        to.x += 60 * z;
                    }
                    // (where it's hidden, under a panel or off the board, the board is moved to show it first, as
                    // a person scrolls to it)
                    const board = b.el.getBoundingClientRect();
                    const dx = Math.max(0, to.x - (board.right - 80)), dy = Math.max(0, to.y - (board.bottom - 80));
                    if (dx || dy) { b.pan = { x: b.pan.x - dx, y: b.pan.y - dy }; b.applyTransform(); }
                    return { x: to.x - dx, y: to.y - dy, dx, dy };
                })()`);
                from = { x: from.x - (to.dx || 0), y: from.y - (to.dy || 0) };
                await sleep(100);
                await p.drag(from, to);
                await until(`!!document.querySelector('.tg-node-search')`, 'the node search');
                await p.type(query);
                await pickIn('.tg-node-search', wanted);
            }
            const arrow = name => center(`${frame(name)}.querySelector('.tg-entry-start .tg-dot')`);
            // An input's value picker: from its pick…, or from its pin's menu when something's in it
            async function picker(input) {
                // (an input of a node just made is there once it's drawn)
                await until(`!!${input}`, 'the input');
                if (await p.evaluate(`!!${input}.querySelector('.tg-pick')`)) await p.evaluate(`${input}.querySelector('.tg-pick').click()`);
                else {
                    await p.evaluate(`${input}.querySelector('.tg-dot').dispatchEvent(new MouseEvent('contextmenu', { bubbles: true, clientX: 300, clientY: 300 }))`);
                    await until(`!!document.querySelector('.tg-context [data-name="pick"]')`, "the pin's menu");
                    await p.evaluate(`document.querySelector('.tg-context [data-name="pick"]').click()`);
                }
                // (with what tidels says this code has: its status line goes once that's there)
                await until(`document.querySelector('.tg-value-picker .tg-picker-status')?.style.display === 'none'`, 'the value picker, with what tidels says');
            }
            // How a Set changes what it sets, from its sign's menu (which opens under the sign drawn anew when a check
            // redraws the node while tidels is asked what it takes)
            async function pickOp(sign, op) {
                const item = `document.querySelector('.tg-menu-item[data-name="op:${op}"]')`;
                await p.evaluate(`${sign}.click()`);
                await until(`!!${item}`, 'the ways to change it');
                await p.evaluate(`${item}.click()`);
            }
            // What this code has, a dot going into what each part has: body. velocity. x
            async function read(input, parts) {
                await until(`!!${input} && !document.querySelector('.tg-popup')`, 'the input');
                await picker(input);
                // (each part's dot goes into what it has once tidels has said it: the next part is typed there)
                let into = '';
                for (const part of parts) {
                    await p.type(part);
                    if (part.endsWith('.')) {
                        into += part.slice(0, -1);
                        await until(`(document.querySelector('.tg-value-picker .tg-picker-title')?.textContent ?? '').startsWith(${JSON.stringify(into + ':')}) && !!document.querySelector('.tg-value-picker .tg-picker-item')`, `what ${into} has`);
                        into += '.';
                    }
                    await sleep(200);
                }
                await pickIn('.tg-value-picker', parts.at(-1));
            }
            // Something worked out, found by what's typed: an operator, a function
            async function work(input, typed, name) {
                await until(`!!${input} && !document.querySelector('.tg-popup')`, 'the input');
                await picker(input);
                await p.type(typed);
                await pickIn('.tg-value-picker', name);
            }
            async function number(input, n) {
                await until(`!!${input} && !document.querySelector('.tg-popup')`, 'the input');
                await picker(input);
                await p.type(n);
                await p.key('Enter');
                await sleep(400);
            }
            try {
                await steps({ p, until, text, checked, says, focused, frame, inputs, empty, center, pickIn, field, add, need, frameOf, step, arrow, picker, read, work, number, game, pickOp });
            } catch (e) {
                // (the file as it was made so far, beside the pictures, to look at: TIDE_GRAPH_SHOTS)
                if (process.env.TIDE_GRAPH_SHOTS) fs.writeFileSync(path.join(process.env.TIDE_GRAPH_SHOTS, `${name}-failed.tidegraph`), p.text);
                throw e;
            }
        } finally {
            stop?.();
            server.child.kill();
        }
    }

    test('first-ball: data, a handler, systems and a view, from an empty file to a game that compiles', () => make('ball', async ({ p, until, text, checked, says, focused, frame, inputs, empty, center, pickIn, field, add, need, frameOf, step, arrow, picker, read, work, number, game, pickOp }) => {
        // component Body { float2 position; float2 velocity; float radius = 20; }: the card, Enter from field to field
        await p.clickOn('.tg-start-choice[data-kind="component"]');
        await focused(':name');
        await p.type('Body');
        await p.key('Enter');
        await field('position', 'float2', null);
        await field('velocity', 'float2', null);
        await field('radius', 'float', '20', true);
        assert.deepEqual((await p.evaluate('app.editor.doc.root.decls[0].members')).map(m => [m.type, m.name]), [['float2', 'position'], ['float2', 'velocity'], ['float', 'radius']]);
        // component Ball { }, scene Main { }: the row Enter makes after the name goes again with Escape
        for (const [kind, name] of [['component', 'Ball'], ['scene', 'Main']]) {
            await add(kind, name);
            await until(`document.activeElement?.classList.contains('tg-row-name')`, 'its first row');
            await p.key('Escape');
            await until(`!(app.editor.doc.root.decls.find(d => d.name === ${JSON.stringify(name)}).members?.length)`, 'the row nothing was typed in gone');
        }

        // event(Spawned) Setup(with Main) { Spawn(Body { velocity = float2(160, 120) }, Ball); }
        await add('handler', 'Setup');
        await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the events');
        await p.type('Spawned');
        await p.key('Enter');
        await need('Setup', 'Main', 'only with');
        await says(/Setup\(with Main\)/, 'the handler only with Main');
        await step(await arrow('Setup'), 'Spawn', 'Spawn(components)');
        await picker(`${frame('Setup')}.querySelector('.tg-node:not(.tg-entry) .tg-port.tg-in:has(.tg-pick)')`);
        await p.type('Body');
        await pickIn('.tg-value-picker', 'Body { … }');
        const literal = `[...${frame('Setup')}.querySelectorAll('.tg-node')].find(n => n.textContent.includes('Value of a type'))`;
        await p.evaluate(`${literal}.querySelector('.tg-port-add').click()`);
        await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the fields');
        assert.deepEqual(await p.evaluate(`[...document.querySelectorAll('.tg-popup .tg-picker-name')].map(n => n.textContent)`), ['position', 'velocity', 'radius']);
        // What's typed finds the field; it makes none of its own for a type whose fields are known
        await p.type('velo');
        await until(`[...document.querySelectorAll('.tg-popup .tg-picker-name')].map(n => n.textContent).join() === 'velocity'`, 'only velocity');
        await p.key('Enter');
        await work(`${literal}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, 'float2', 'float2(…)');
        for (const [i, n] of ['160', '120'].entries()) {
            const box = `${literal}.querySelectorAll('.tg-inline-axis')[${i}]`;
            await p.evaluate(`${box}.focus(); ${box}.select()`);
            await p.type(n);
            await p.key('Enter');
            await sleep(200);
        }
        const spawn = `[...${frame('Setup')}.querySelectorAll('.tg-node:not(.tg-entry)')].find(n => n.querySelector('.tg-node-name')?.textContent === 'Spawn')`;
        await p.evaluate(`${spawn}.querySelector('.tg-port-add').click()`);
        await sleep(300);
        await picker(`[...${spawn}.querySelectorAll('.tg-port.tg-in:has(.tg-pick)')].at(-1)`);
        await p.type('Ball');
        await pickIn('.tg-value-picker', 'Ball { … }');
        await says(/Spawn\(Body \{ velocity = float2\(160, 120\) \}, Ball \{ \}\);/, 'Spawn of a Body and a Ball');

        // system Move(mut Body body, Time time) { body.position += body.velocity * time.dt; }
        await frameOf('system', 'Move', 'Body', ['Time']);
        await says(/system Move\(mut Body body, Time time\)/, 'Move takes the body to change and the time');
        await step(await arrow('Move'), 'Set', 'Set');
        await read(empty('Move', 'what'), ['body.', 'position']);
        await pickOp(`${frame('Move')}.querySelector('.tg-node.tg-exec .tg-op')`, `+=`);
        await read(`${frame('Move')}.querySelector('.tg-node.tg-exec .tg-port.tg-in:has(.tg-op)')`, ['body.', 'velocity']);
        await work(`${frame('Move')}.querySelector('.tg-node.tg-exec .tg-port.tg-in:has(.tg-op)')`, 'Multiply', 'Multiply');
        await read(empty('Move', 'b'), ['time.', 'dt']);
        await says(/body\.position \+= body\.velocity \* time\.dt;/, 'Move');

        // system Bounce(mut Body body, with Ball): an If for each axis, a Set in its then
        await frameOf('system', 'Bounce', 'Body', ['Ball', 'only with']);
        await says(/system Bounce\(mut Body body, with Ball\)/, 'Bounce only with Ball');
        for (const axis of ['x', 'y']) {
            const ifs = `[...${frame('Bounce')}.querySelectorAll('.tg-node.tg-exec')].filter(n => n.querySelector('.tg-node-title, .tg-node-name')?.textContent.trim() === 'If')`;
            await step(axis === 'x' ? await arrow('Bounce') : await center(`${ifs}[0].querySelector('.tg-port.tg-out.tg-head-port.tg-port-exec .tg-dot')`), 'If', 'If');
            // A condition is worked out from things compared, and a namespace's function is found by its name
            await work(empty('Bounce', 'condition'), 'Greater', 'Greater than');
            await work(empty('Bounce', 'a'), 'Abs', 'Math.Abs(x)');
            await read(empty('Bounce', 'x'), ['body.', 'position.', axis]);
            await number(empty('Bounce', 'b'), '160');
            const then = `[...${frame('Bounce')}.querySelectorAll('.tg-node.tg-exec .tg-port.tg-out')].filter(x => x.querySelector('.tg-port-label')?.textContent === 'then').at(-1).querySelector('.tg-dot')`;
            await step(await center(then), 'Set', 'Set');
            await read(empty('Bounce', 'what'), ['body.', 'velocity.', axis]);
            await work(`${inputs('Bounce')}.filter(x => x.querySelector('.tg-op') && x.querySelector('.tg-pick'))[0]`, 'Negate', 'Negate');
            await read(empty('Bounce', 'value'), ['body.', 'velocity.', axis]);
            await says(new RegExp(`if \\(Math\\.Abs\\(body\\.position\\.${axis}\\) > 160\\) \\{\\s*body\\.velocity\\.${axis} = -body\\.velocity\\.${axis};`), `Bounce on ${axis}`);
        }
        // What's worked out goes left of what reads it, at its height, as the code reads: Abs then >, then the
        // If, not a staircase down the frame
        if (process.env.TIDE_GRAPH_SHOTS) await p.shot(path.join(process.env.TIDE_GRAPH_SHOTS, 'rebuild-bounce.png'));
        const placed = await p.evaluate(`(() => {
            const g = app.editor.doc.declared(['system']).map(d => app.editor.doc.get(d.id)).find(d => d.name === 'Bounce').body;
            const at = id => g.nodes.find(n => n.id === id);
            return g.nodes.filter(n => n.k === 'binary' && n.op === '>').map(b => ({ b, a: at(b.lhs), i: g.nodes.find(n => n.k === 'if' && n.cond === b.id) }));
        })()`);
        assert.equal(placed.length, 2);
        for (const { a, b, i } of placed) {
            assert.ok(a.x < b.x && Math.abs(a.y - b.y) < 80, `Abs at ${a.x},${a.y} is left of > at ${b.x},${b.y}, at its height`);
            assert.ok(b.x < i.x && Math.abs(b.y - i.y) < 120, `> at ${b.x},${b.y} is left of the If at ${i.x},${i.y}, at its height`);
        }

        // view DrawBalls(Body body, with Ball) { Draw.Circle(body.position, body.radius, Color.red); }
        await frameOf('view', 'DrawBalls', 'Body', ['Ball', 'only with']);
        await says(/view DrawBalls\(Body body, with Ball\)/, 'the view only with Ball');
        // A namespace's function is found by its own name where a step goes
        await step(await arrow('DrawBalls'), 'Circle', 'Draw.Circle(center, radius, color)');
        await read(empty('DrawBalls', 'center'), ['body.', 'position']);
        await read(empty('DrawBalls', 'radius'), ['body.', 'radius']);
        // A type's own constant is found by its name
        await work(empty('DrawBalls', 'color'), 'red', 'Color.red');
        await says(/Draw\.Circle\(body\.position, body\.radius, Color\.red\);/, 'the view');

        await checked();
        assert.equal(await p.evaluate(`document.querySelector('.tg-status').textContent`), 'Checked', 'no problems');
        const made = await text();
        const meant = squeeze(fs.readFileSync(path.join(repo, 'docs/examples/first-ball.tide'), 'utf8'))
            .replace('event(Spawned)', 'event(Spawnedspawned)').replace('},Ball)', '},Ball{})')
            .replace(/if\((Math\.Abs\(body\.position\.[xy]\)>160)\)(body\.velocity\.[xy]=-body\.velocity\.[xy];)/g, 'if($1){$2}');
        assert.equal(squeeze(made), meant, made);
        // ...and it compiles as a game
        const source = path.join(scratch, 'made');
        fs.mkdirSync(path.join(source, 'out'), { recursive: true });
        fs.writeFileSync(path.join(source, 'main.tide'), made);
        execFileSync(tidec, [path.join(source, 'main.tide'), '-o', path.join(source, 'out')], { stdio: 'pipe', env: { ...process.env, TIDE_HIDDEN: '1' } });
        // (the file made, beside the pictures, to look at: TIDE_GRAPH_SHOTS)
        if (process.env.TIDE_GRAPH_SHOTS) fs.writeFileSync(path.join(process.env.TIDE_GRAPH_SHOTS, 'first-ball.tidegraph'), p.text);
        assert.deepEqual(b.errors, []);
    }));

    // docs/examples/shaders.tide: a struct of vertices, a local singleton with lists and sliders' values, a vert that
    // bends each vertex and a frag that colours each pixel, and a view that fills the lists in a loop, has GUILayout's
    // sliders in an area, and draws the mesh with the two shaders
    test('shaders: a vert, a frag and the view that draws with them, from an empty file to a game that compiles', () => make('ribbon', async ({ p, until, text, checked, says, focused, frame, inputs, empty, center, pickIn, field, add, need, step, arrow, picker, read, work, number, pickOp }) => {
        const shot = name => process.env.TIDE_GRAPH_SHOTS && p.shot(path.join(process.env.TIDE_GRAPH_SHOTS, `shaders-${name}.png`));
        // A card's type picked from the picker, `chain` of picks (List of…, then what it holds)
        async function typed(chain) {
            for (const t of chain) {
                await until(`!!document.querySelector('.tg-type-picker')`, 'the type picker');
                await p.type(t);
                await sleep(300);
                await p.key('Enter');
                await sleep(300);
            }
        }
        // What code takes, by its "+ input…" (a shader's) and how it's taken
        async function param(name, type, mode) {
            // (a frame just named opens it by itself; else its "+ input…")
            const named = await p.evaluate(`!(${frame(name)}?.querySelectorAll('.tg-entry-row').length)`);
            if (named) await until(`!!document.querySelector('.tg-needs-picker')`, 'what it takes, by itself');
            else await p.evaluate(`[...${frame(name)}.querySelectorAll('.tg-entry .tg-add-row')].at(-1).click()`);
            await until(`!!document.querySelector('.tg-needs-picker .tg-picker-input')`, 'what it takes');
            await p.evaluate(`document.querySelector('.tg-needs-picker .tg-picker-input').focus()`);
            await p.type(type);
            await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(type)}`, `${type} offered`);
            await p.key('Enter');
            // Its name, as it's given
            await until(`!document.querySelector('.tg-needs-picker') && document.activeElement?.dataset?.fk?.endsWith(':name')`, 'its name to keep');
            await p.key('Enter');
            await sleep(300);
            if (!mode) return;
            await p.evaluate(`[...${frame(name)}.querySelectorAll('.tg-entry-row')].filter(r => r.textContent.includes(${JSON.stringify(type)})).at(-1).querySelector('.tg-mode').click()`);
            await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
            await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith(${JSON.stringify(mode)})).click()`);
            await sleep(300);
        }

        await add('scene', 'Main');
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'its first row');
        await p.key('Escape');
        // struct RibbonVertex { float2 position; float2 uv; }
        await add('struct', 'RibbonVertex');
        await field('position', 'float2', null);
        await field('uv', 'float2', null, true);
        // local singleton Ribbon { List<RibbonVertex> vertices; List<int> indices; float amplitude = 0.3; ... }
        await add('singleton', 'Ribbon');
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'a field name to type');
        await p.type('vertices');
        await p.key('Tab');
        await focused(':type');
        await p.key('L');
        await typed(['ist', 'RibbonVertex']);
        await shot('01-list');
        await says(/List<RibbonVertex> vertices;/, 'a list of the struct');
        await p.evaluate(`[...document.querySelectorAll('.tg-card')].find(c => c.textContent.includes('vertices')).querySelector('.tg-card-add').click()`); // The card's +
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'a field name to type');
        await p.type('indices');
        await p.key('Tab');
        await focused(':type');
        await p.key('L');
        await typed(['ist', 'int']);
        await says(/List<int> indices;/, 'a list of ints');
        await p.evaluate(`[...document.querySelectorAll('.tg-card')].find(c => c.textContent.includes('vertices')).querySelector('.tg-card-add').click()`); // The card's +
        await field('amplitude', 'float', '0.3');
        await field('speed', 'float', '1.5');
        await field('bands', 'float', '6');
        await field('phase', 'float', null);
        // A bool's tick box, ticked from the keyboard
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'a field name to type');
        await p.type('animate');
        await p.key('Tab');
        await focused(':type');
        await p.key('b');
        await typed(['ool']);
        await focused(':type');
        await p.key('Tab');
        await until(`document.activeElement?.type === 'checkbox'`, 'its tick box');
        await p.key(' ');
        await shot('02-ribbon');
        await says(/float amplitude = 0\.3;\s*float speed = 1\.5;\s*float bands = 6;\s*float phase;\s*bool animate = true;/, 'the sliders\' values');
        // ...on this machine only: local, in its Details
        const head = await p.evaluate(`(() => { const r = [...document.querySelectorAll('.tg-card')].find(c => c.textContent.includes('vertices')).getBoundingClientRect(); return { x: r.left + 30, y: r.top + 12 }; })()`);
        await p.click(head.x, head.y);
        await until(`!!document.querySelector('.tg-details [data-option="mod-local"] input')`, 'its Details');
        await p.evaluate(`document.querySelector('.tg-details [data-option="mod-local"] input').click()`);
        await says(/local singleton Ribbon/, 'a local singleton');

        // vert Wave(mut RibbonVertex vertex, Ribbon ribbon) { vertex.position.y += Math.Sin(vertex.uv.x * 6.283185 + ribbon.phase) * ribbon.amplitude; }
        await add('vert', 'Wave');
        await param('Wave', 'RibbonVertex');
        await param('Wave', 'Ribbon');
        await shot('03-vert');
        await says(/vert Wave\(mut RibbonVertex vertex, Ribbon ribbon\)/, 'the vertex it changes, then what it reads');
        await step(await arrow('Wave'), 'Set', 'Set');
        await read(empty('Wave', 'what'), ['vertex.', 'position.', 'y']);
        await pickOp(`${frame('Wave')}.querySelector('.tg-node.tg-exec .tg-op')`, `+=`);
        const value = `${frame('Wave')}.querySelector('.tg-node.tg-exec .tg-port.tg-in:has(.tg-op)')`;
        await work(value, 'Multiply', 'Multiply');
        await read(empty('Wave', 'b'), ['ribbon.', 'amplitude']);
        await work(empty('Wave', 'a'), 'Sin', 'Math.Sin(x)');
        await work(empty('Wave', 'x'), 'Add', 'Add');
        await read(empty('Wave', 'b'), ['ribbon.', 'phase']);
        await work(empty('Wave', 'a'), 'Multiply', 'Multiply');
        await read(empty('Wave', 'a'), ['vertex.', 'uv.', 'x']);
        await number(empty('Wave', 'b'), '6.283185');
        await shot('04-wave');
        await says(/vertex\.position\.y \+= Math\.Sin\(vertex\.uv\.x \* 6\.283185 \+ ribbon\.phase\) \* ribbon\.amplitude;/, 'the wave');

        // frag Stripes(RibbonVertex vertex, out Color color, Ribbon ribbon)
        await add('frag', 'Stripes');
        await param('Stripes', 'RibbonVertex');
        await param('Stripes', 'Color');
        await param('Stripes', 'Ribbon');
        await shot('05-frag');
        await says(/frag Stripes\(RibbonVertex vertex, out Color color, Ribbon ribbon\)/, 'the vertex, the colour it gives, what it reads');
        await checked();

        // float stripe = 0.5 + 0.5 * Math.Sin(vertex.uv.x * ribbon.bands * 6.283185);
        // The nth input of a frame's called `label`, whatever's in it
        const port = (name, label, test = '') => `${inputs(name)}.filter(x => x.querySelector('.tg-port-label')?.textContent === ${JSON.stringify(label)}${test})[0]`;
        const holding = (name, label, text) => port(name, label, ` && [...x.querySelectorAll('input')].some(i => i.value === ${JSON.stringify(text)})`);
        await step(await arrow('Stripes'), 'Local', 'Local');
        await focused(':name');
        await p.type('stripe');
        await p.key('Enter');
        const local = empty('Stripes', 'value');
        await work(local, 'Add', 'Add');
        await number(empty('Stripes', 'a'), '0.5');
        await work(empty('Stripes', 'b'), 'Multiply', 'Multiply');
        await number(empty('Stripes', 'a'), '0.5');
        await work(empty('Stripes', 'b'), 'Sin', 'Math.Sin(x)');
        await work(empty('Stripes', 'x'), 'Multiply', 'Multiply');
        await number(empty('Stripes', 'b'), '6.283185');
        await work(empty('Stripes', 'a'), 'Multiply', 'Multiply');
        await read(empty('Stripes', 'a'), ['vertex.', 'uv.', 'x']);
        await read(empty('Stripes', 'b'), ['ribbon.', 'bands']);
        await says(/var stripe = 0\.5 \+ 0\.5 \* Math\.Sin\(vertex\.uv\.x \* ribbon\.bands \* 6\.283185\);/, 'the stripe');

        // color = Color(0.18 + stripe * 0.8, 0.83 - stripe * 0.08, 0.75 - stripe * 0.61);
        const statements = `[...${frame('Stripes')}.querySelectorAll('.tg-node.tg-exec')]`;
        // What's on screen is what was worked out last, to the left: the Local brought back into view, as Find does
        await p.evaluate(`(() => { const b = app.board; const f = [...b.frames.values()].find(f => f.item?.value?.name === 'Stripes'); b.showNode(f, f.graph.nodes.find(n => n.k === 'var').id); })()`);
        await sleep(500);
        await step(await center(`${statements}.at(-1).querySelector('.tg-port.tg-out.tg-port-exec .tg-dot')`), 'Set', 'Set');
        await read(empty('Stripes', 'what'), ['color']);
        const colour = `${frame('Stripes')}.querySelector('.tg-node.tg-exec .tg-port.tg-in:has(.tg-op)')`;
        await work(colour, 'Color', 'Color(r, g, b)');
        await shot('06-colour');
        // Each channel worked out (b first: what works one out has an input called b too)
        for (const [channel, op, start, by] of [['b', 'Subtract', '0.75', '0.61'], ['g', 'Subtract', '0.83', '0.08'], ['r', 'Add', '0.18', '0.8']]) {
            await work(empty('Stripes', channel), op, op);
            await number(empty('Stripes', 'a'), start);
            await work(empty('Stripes', 'b'), 'Multiply', 'Multiply');
            await read(empty('Stripes', 'a'), ['stripe']);
            await number(empty('Stripes', 'b'), by);
        }
        await shot('07-stripes');
        await says(/color = Color\(0\.18 \+ stripe \* 0\.8, 0\.83 - stripe \* 0\.08, 0\.75 - stripe \* 0\.61\);/, 'the colour');
        await checked();

        // view Preview(mut Ribbon ribbon)
        await add('view', 'Preview');
        await param('Preview', 'Ribbon', 'changes');
        await says(/view Preview\(mut Ribbon ribbon\)/, 'the view that changes the ribbon');
        // if (ribbon.vertices.count == 0) { for (int i = 0; i <= 48; i++) { ... } }
        await step(await arrow('Preview'), 'If', 'If');
        await work(empty('Preview', 'condition'), 'Equal', 'Equal');
        await read(empty('Preview', 'a'), ['ribbon.', 'vertices.', 'count']);
        await number(empty('Preview', 'b'), '0');
        await says(/if \(ribbon\.vertices\.count == 0\)/, 'only once');
        const way = (label, nth = 0) => center(`[...${frame('Preview')}.querySelectorAll('.tg-node.tg-exec .tg-port.tg-out.tg-port-exec')].filter(x => x.querySelector('.tg-port-label')?.textContent === ${JSON.stringify(label)})[${nth}].querySelector('.tg-dot')`);
        await step(await way('then'), 'For', 'For');
        await shot('08-for');
        await checked();

        // for (var i = 0; i <= 48; i++)
        await step(await way('first'), 'Local', 'Local');
        await focused(':name');
        await p.type('i');
        await p.key('Enter');
        await number(empty('Preview', 'value'), '0');
        await work(empty('Preview', 'condition'), 'Less or equal', 'Less or equal');
        await read(empty('Preview', 'a'), ['i']);
        await number(empty('Preview', 'b'), '48');
        await step(await way('after each'), 'Set', 'Set');
        await read(empty('Preview', 'what'), ['i']);
        await pickOp(`[...${frame('Preview')}.querySelectorAll('.tg-node.tg-exec')].at(-1).querySelector('.tg-op')`, `++`);
        await says(/for \(var i = 0; i <= 48; i\+\+\)/, 'the loop');
        // var u = i / 48.0; var x = (u - 0.5) * 3;
        await step(await way('do'), 'Local', 'Local');
        await focused(':name');
        await p.type('u');
        await p.key('Enter');
        await work(empty('Preview', 'value'), 'Divide', 'Divide');
        await read(empty('Preview', 'a'), ['i']);
        await number(empty('Preview', 'b'), '48.0');
        // A node of the view's, the last of those `test` takes, where it's drawn; and its way on
        const view = test => `(() => { const f = [...app.board.frames.values()].find(f => f.item?.value?.name === 'Preview'); return f.views.get(f.graph.nodes.findLast(${test}).id).el; })()`;
        const after = test => center(`${view(test)}.querySelector('.tg-port.tg-out.tg-port-exec .tg-dot')`);
        const declares = name => `n => n.k === 'var' && n.name === ${JSON.stringify(name)}`;
        const call = name => `n => n.k === 'eval' && f.graph.nodes.find(m => m.id === n.value)?.name?.split('.').pop() === ${JSON.stringify(name)}`;
        await step(await after(declares('u')), 'Local', 'Local');
        await focused(':name');
        await p.type('x');
        await p.key('Enter');
        await work(empty('Preview', 'value'), 'Multiply', 'Multiply');
        await number(empty('Preview', 'b'), '3');
        await work(empty('Preview', 'a'), 'Subtract', 'Subtract');
        await read(empty('Preview', 'a'), ['u']);
        await number(empty('Preview', 'b'), '0.5');
        await says(/var u = i \/ 48\.0;\s*var x = \(u - 0\.5\) \* 3;/, 'u and x');

        // ribbon.vertices.Add(RibbonVertex { position = float2(x, -0.2), uv = float2(u, 0) }); and (x, -0.9), (u, 1)
        // A method of what the code has is found by its name where a step goes
        let last = declares('x');
        for (const [y, v] of [['-0.2', '0'], ['-0.9', '1']]) {
            await step(await after(last), 'Add', 'ribbon.vertices.Add(item)');
            last = call('Add');
            await work(empty('Preview', 'item'), 'RibbonVertex', 'RibbonVertex { … }');
            for (const [field, a, b] of [['position', 'x', y], ['uv', 'u', v]]) {
                await p.evaluate(`${view(`n => n.k === 'literal'`)}.querySelector('.tg-port-add').click()`);
                await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the fields');
                await p.type(field);
                await until(`[...document.querySelectorAll('.tg-popup .tg-picker-name')].map(n => n.textContent).join() === ${JSON.stringify(field)}`, `only ${field}`);
                await p.key('Enter');
                // Its parts each worked out: float2(x, y)
                await work(empty('Preview', field), 'float2', 'float2(x, y)');
                await read(empty('Preview', 'x'), [a]);
                await number(empty('Preview', 'y'), b);
            }
        }
        await shot('09-vertices');
        await says(/ribbon\.vertices\.Add\(RibbonVertex \{ position = float2\(x, -0\.2\), uv = float2\(u, 0\) \}\);\s*ribbon\.vertices\.Add\(RibbonVertex \{ position = float2\(x, -0\.9\), uv = float2\(u, 1\) \}\);/, 'two vertices');

        // if (i < 48) { var start = i * 2; ribbon.indices.Add(start); ...(start + 1, + 2, + 2, + 1, + 3) }
        await step(await after(last), 'If', 'If');
        last = `n => n.k === 'if'`;
        await work(empty('Preview', 'condition'), 'Less than', 'Less than');
        await read(empty('Preview', 'a'), ['i']);
        await number(empty('Preview', 'b'), '48');
        const then = await center(`[...${view(last)}.querySelectorAll('.tg-port.tg-out.tg-port-exec')].find(x => x.querySelector('.tg-port-label')?.textContent === 'then').querySelector('.tg-dot')`);
        await step(then, 'Local', 'Local');
        await focused(':name');
        await p.type('start');
        await p.key('Enter');
        await work(empty('Preview', 'value'), 'Multiply', 'Multiply');
        await read(empty('Preview', 'a'), ['i']);
        await number(empty('Preview', 'b'), '2');
        last = declares('start');
        for (const k of ['0', '1', '2', '2', '1', '3']) {
            await step(await after(last), 'Add', 'ribbon.indices.Add(item)');
            last = call('Add');
            if (k === '0') await read(empty('Preview', 'item'), ['start']);
            else {
                await work(empty('Preview', 'item'), 'Add', 'Add');
                await read(empty('Preview', 'a'), ['start']);
                await number(empty('Preview', 'b'), k);
            }
        }
        await shot('10-indices');
        await says(/if \(i < 48\) \{\s*var start = i \* 2;\s*ribbon\.indices\.Add\(start\);\s*ribbon\.indices\.Add\(start \+ 1\);\s*ribbon\.indices\.Add\(start \+ 2\);\s*ribbon\.indices\.Add\(start \+ 2\);\s*ribbon\.indices\.Add\(start \+ 1\);\s*ribbon\.indices\.Add\(start \+ 3\);/, 'six indices');
        await checked();

        // GUI.SetTheme(GUITheme { radius = 6 }); after the first If
        const outer = `n => n.k === 'if' && f.graph.nodes.find(c => c.id === n.cond)?.op === '=='`;
        // A node brought into view first, as Find does: what's on screen is what was made last
        const see = async test => {
            await p.evaluate(`(() => { const b = app.board; const f = [...b.frames.values()].find(f => f.item?.value?.name === 'Preview'); b.showNode(f, f.graph.nodes.findLast(${test}).id); })()`);
            await sleep(400);
        };
        const headOf = async test => { await see(test); return center(`${view(test)}.querySelector('.tg-port.tg-out.tg-head-port.tg-port-exec .tg-dot')`); };
        const setField = async (literal, name) => {
            await p.evaluate(`${view(literal)}.querySelector('.tg-port-add').click()`);
            await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the fields');
            await p.type(name);
            await until(`[...document.querySelectorAll('.tg-popup .tg-picker-name')].map(n => n.textContent).join() === ${JSON.stringify(name)}`, `only ${name}`);
            await p.key('Enter');
        };
        await step(await headOf(outer), 'SetTheme', 'GUI.SetTheme(theme)');
        await work(empty('Preview', 'theme'), 'GUITheme', 'GUITheme { … }');
        await setField(`n => n.k === 'literal' && n.type === 'GUITheme'`, 'radius');
        await number(empty('Preview', 'radius'), '6');
        await says(/GUI\.SetTheme\(GUITheme \{ radius = 6 \}\);/, 'the theme');
        // GUILayout.Area(Anchor.UpperLeft) { ... }
        await step(await after(call('SetTheme')), 'Area', 'GUILayout.Area(anchor) { }');
        await shot('11-area');
        await work(empty('Preview', 'anchor'), 'UpperLeft', 'Anchor.UpperLeft');
        await says(/GUILayout\.Area\(Anchor\.UpperLeft\)/, 'the area');
        await checked();

        // Inside it: GUILayout.Slider("Wave height", ribbon.amplitude, 0, 0.6); ... GUILayout.Toggle("Animate", ribbon.animate);
        const area = call('Area');
        await see(area);
        const inside = await center(`[...${view(area)}.querySelectorAll('.tg-port.tg-out.tg-port-exec')].find(x => x.querySelector('.tg-port-label')?.textContent === 'inside').querySelector('.tg-dot')`);
        let control = null;
        for (const [title, label, field, min, max] of [['Slider', 'Wave height', 'amplitude', '0', '0.6'], ['Slider', 'Speed', 'speed', '0', '4'], ['Slider', 'Stripes', 'bands', '1', '12'], ['Toggle', 'Animate', 'animate']]) {
            const named = title === 'Slider' ? 'GUILayout.Slider(label, value, min, max)' : 'GUILayout.Toggle(text, value)';
            await step(control ? await after(control) : inside, title, named);
            control = `n => n.k === 'eval' && n.id === Math.max(...f.graph.nodes.filter(e => e.k === 'eval').map(e => e.id))`;
            await number(empty('Preview', title === 'Slider' ? 'label' : 'text'), label);
            await read(empty('Preview', 'value'), ['ribbon.', field]);
            if (min) {
                await number(empty('Preview', 'min'), min);
                await number(empty('Preview', 'max'), max);
            }
        }
        await says(/GUILayout\.Area\(Anchor\.UpperLeft\)\s*\{\s*GUILayout\.Slider\("Wave height", ribbon\.amplitude, 0, 0\.6\);\s*GUILayout\.Slider\("Speed", ribbon\.speed, 0, 4\);\s*GUILayout\.Slider\("Stripes", ribbon\.bands, 1, 12\);\s*GUILayout\.Toggle\("Animate", ribbon\.animate\);\s*\}/, 'the sliders');
        await shot('12-sliders');

        // if (ribbon.animate) { ribbon.phase += Math.Min(Frame.dt, 0.05) * ribbon.speed; if (ribbon.phase > 6.283185) ribbon.phase -= 6.283185; }
        await step(await headOf(area), 'If', 'If');
        const animate = `n => n.k === 'if' && f.graph.nodes.find(c => c.id === n.cond)?.k === 'member'`;
        await read(empty('Preview', 'condition'), ['ribbon.', 'animate']);
        await see(animate);
        const thenOf = async test => center(`[...${view(test)}.querySelectorAll('.tg-port.tg-out.tg-port-exec')].find(x => x.querySelector('.tg-port-label')?.textContent === 'then').querySelector('.tg-dot')`);
        const setOp = async op => {
            await pickOp(`${view(`n => n.k === 'assign' && n.id === Math.max(...f.graph.nodes.filter(e => e.k === 'assign').map(e => e.id))`)}.querySelector('.tg-op')`, `${op}`);
        };
        await step(await thenOf(animate), 'Set', 'Set');
        await read(empty('Preview', 'what'), ['ribbon.', 'phase']);
        await setOp('+=');
        const lastSet = `n => n.k === 'assign' && n.id === Math.max(...f.graph.nodes.filter(e => e.k === 'assign').map(e => e.id))`;
        await work(`${view(lastSet)}.querySelector('.tg-port.tg-in:has(.tg-op)')`, 'Multiply', 'Multiply');
        await read(empty('Preview', 'b'), ['ribbon.', 'speed']);
        await work(empty('Preview', 'a'), 'Min', 'Math.Min(a, b)');
        await read(empty('Preview', 'a'), ['Frame.', 'dt']);
        await number(empty('Preview', 'b'), '0.05');
        await step(await after(lastSet), 'If', 'If');
        const wrap = `n => n.k === 'if' && f.graph.nodes.find(c => c.id === n.cond)?.op === '>'`;
        await work(empty('Preview', 'condition'), 'Greater', 'Greater than');
        await read(empty('Preview', 'a'), ['ribbon.', 'phase']);
        await number(empty('Preview', 'b'), '6.283185');
        await see(wrap);
        await step(await thenOf(wrap), 'Set', 'Set');
        await read(empty('Preview', 'what'), ['ribbon.', 'phase']);
        await setOp('-=');
        await number(`${view(lastSet)}.querySelector('.tg-port.tg-in:has(.tg-op)')`, '6.283185');
        await shot('13-animate');
        await says(/if \(ribbon\.animate\)\s*\{\s*ribbon\.phase \+= Math\.Min\(Frame\.dt, 0\.05\) \* ribbon\.speed;\s*if \(ribbon\.phase > 6\.283185\)\s*\{?\s*ribbon\.phase -= 6\.283185;/, 'the animation');
        await checked();

        // Draw.Clear(Color(0.086, 0.086, 0.094)); Draw.SetCamera(float2(0, 0.3), 2.2);
        await step(await headOf(animate), 'Clear', 'Draw.Clear(color)');
        await work(empty('Preview', 'color'), 'Color', 'Color(r, g, b)');
        for (const [part, n] of [['r', '0.086'], ['g', '0.086'], ['b', '0.094']]) await number(empty('Preview', part), n);
        await step(await after(call('Clear')), 'SetCamera', 'Draw.SetCamera(center, size)');
        await work(empty('Preview', 'center'), 'float2', 'float2(x, y)');
        await number(empty('Preview', 'x'), '0');
        await number(empty('Preview', 'y'), '0.3');
        await number(empty('Preview', 'size'), '2.2');
        // Draw.Mesh(ribbon.vertices, ribbon.indices, Wave, Stripes): the shaders by name, each in an input + adds
        await step(await after(call('SetCamera')), 'Mesh', 'Draw.Mesh(vertices, indices)');
        await read(empty('Preview', 'vertices'), ['ribbon.', 'vertices']);
        await read(empty('Preview', 'indices'), ['ribbon.', 'indices']);
        const mesh = call('Mesh');
        for (const shader of ['Wave', 'Stripes']) {
            await see(mesh);
            await p.evaluate(`[...${view(mesh)}.querySelectorAll('.tg-port-add')].at(-1).click()`);
            await sleep(400);
            await shot('14-mesh-' + shader);
            await work(`${view(mesh)}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, shader, shader);
        }
        await shot('15-drawn');
        await says(/Draw\.Clear\(Color\(0\.086, 0\.086, 0\.094\)\);\s*Draw\.SetCamera\(float2\(0, 0\.3\), 2\.2\);\s*Draw\.Mesh\(ribbon\.vertices, ribbon\.indices, Wave, Stripes\);/, 'the drawing');

        // That game, with no problems, in equivalent spellings (var for a local's type, braces round an if's
        // statement); and it compiles
        await checked();
        assert.equal(await p.evaluate(`document.querySelector('.tg-status').textContent`), 'Checked', 'no problems');
        const made = await text();
        const meant = squeeze(fs.readFileSync(path.join(repo, 'docs/examples/shaders.tide'), 'utf8').replace(/\/\/[^\n]*/g, ''))
            .replace(/(float|int)(stripe|i|u|x|start)=/g, 'var$2=')
            .replace('if(ribbon.phase>6.283185)ribbon.phase-=6.283185;', 'if(ribbon.phase>6.283185){ribbon.phase-=6.283185;}');
        assert.equal(squeeze(made), meant, made);
        const source = path.join(scratch, 'made-shaders');
        fs.mkdirSync(path.join(source, 'out'), { recursive: true });
        fs.writeFileSync(path.join(source, 'main.tide'), made);
        execFileSync(tidec, [path.join(source, 'main.tide'), '-o', path.join(source, 'out')], { stdio: 'pipe', env: { ...process.env, TIDE_HIDDEN: '1' } });
        // (the file made, beside the pictures, to look at: TIDE_GRAPH_SHOTS)
        if (process.env.TIDE_GRAPH_SHOTS) fs.writeFileSync(path.join(process.env.TIDE_GRAPH_SHOTS, 'shaders.tidegraph'), p.text);
        assert.deepEqual(b.errors, []);
    }));

    // docs/examples/events.tide: settings, events with fields sent to the world and to an entity, a command a tap
    // calls, a handler that destroys what it hears of and one that hears of what was destroyed, local fields, local
    // handlers and a local singleton of sparks, a while loop with continue, and the views that draw it
    test('events: events sent and heard, a command, local handlers and a while loop, from an empty file to a game that compiles', () => make('events', async ({ p, until, text, checked, says, focused, frame, inputs, empty, center, pickIn, field, add, need, step, arrow, picker, read, work, number, pickOp }) => {
        const shot = name => process.env.TIDE_GRAPH_SHOTS && p.shot(path.join(process.env.TIDE_GRAPH_SHOTS, `events-${name}.png`));

        // settings { title = "Events"; tickRate = 30; maxPlayers = 1; }: no name, so what to set is asked at once;
        // each picked from the engine's settings, its value typed in its type's control
        await p.clickOn('.tg-add');
        await until(`!!document.querySelector('.tg-add-menu')`, 'the Add menu');
        await p.type('settings');
        await until(`(document.querySelector('.tg-add-menu .tg-chosen .tg-picker-name')?.textContent ?? '') === 'Settings'`, 'Settings in the Add menu');
        await p.key('Enter');
        for (const [name, value] of [['title', 'Events'], ['tickRate', '30'], ['maxPlayers', '1']]) {
            if (name !== 'title') await p.evaluate(`document.querySelector('.tg-card .tg-card-add').click()`);
            await until(`!!document.querySelector('.tg-setting-picker')`, 'the settings to pick from');
            await p.type(name);
            await until(`document.querySelector('.tg-setting-picker .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(name)}`, `${name} offered`);
            if (name === 'title') await shot('01-settings');
            await p.key('Enter');
            await until(`document.activeElement?.dataset?.fk?.endsWith(':value')`, `${name}'s value to type`);
            await p.evaluate(`document.activeElement.select?.()`);
            await p.type(value);
            await p.key('Tab');
            await sleep(300);
        }
        await shot('02-settings');
        await says(/settings\s*\{\s*title = "Events";\s*tickRate = 30;\s*maxPlayers = 1;\s*\}/, 'the settings');

        // component Ball { float2 position; float2 velocity; int health = 3; local float flash; }
        await add('component', 'Ball');
        await field('position', 'float2', null);
        await field('velocity', 'float2', null);
        await field('health', 'int', '3');
        await field('flash', 'float', null, true);
        // ...its flash on this machine only: in the row's Details, with what it is
        const flash = await center(`[...document.querySelectorAll('.tg-card .tg-row')].find(r => r.querySelector('.tg-row-name')?.value === 'flash' || r.querySelector('.tg-row-name')?.textContent === 'flash').querySelector('.tg-row-name')`);
        await p.click(flash.x, flash.y);
        await until(`!!document.querySelector('.tg-details [data-option="local"] input')`, "the flash's Details");
        await shot('03-local');
        await p.evaluate(`document.querySelector('.tg-details [data-option="local"] input').click()`);
        await says(/component Ball\s*\{\s*float2 position;\s*float2 velocity;\s*int health = 3;\s*local float flash;\s*\}/, 'the ball, its flash local');

        // event Hit { int damage; }  event Bounced { float2 at; }
        await add('event', 'Hit');
        await field('damage', 'int', null, true);
        await add('event', 'Bounced');
        await field('at', 'float2', null, true);
        await says(/event Hit\s*\{\s*int damage;\s*\}\s*event Bounced\s*\{\s*float2 at;\s*\}/, 'the events');
        // scene Main { }
        await add('scene', 'Main');
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'its first row');
        await p.key('Escape');
        await shot('04-data');
        await checked();

        // A frame's nodes, the last that `test` takes, where it's drawn, brought into view; and its ways on
        const view = (name, test) => `(() => { const f = [...app.board.frames.values()].find(f => f.item?.value?.name === ${JSON.stringify(name)}); return f.views.get(f.graph.nodes.findLast(${test}).id).el; })()`;
        const see = async (name, test) => {
            await p.evaluate(`(() => { const b = app.board; const f = [...b.frames.values()].find(f => f.item?.value?.name === ${JSON.stringify(name)}); b.showNode(f, f.graph.nodes.findLast(${test}).id); })()`);
            await sleep(400);
        };
        const after = async (name, test) => { await see(name, test); return center(`${view(name, test)}.querySelector('.tg-port.tg-out.tg-port-exec .tg-dot')`); };
        const way = async (name, test, label) => { await see(name, test); return center(`[...${view(name, test)}.querySelectorAll('.tg-port.tg-out.tg-port-exec')].find(x => x.querySelector('.tg-port-label')?.textContent === ${JSON.stringify(label)}).querySelector('.tg-dot')`); };
        const call = fn => `n => n.k === 'eval' && f.graph.nodes.find(m => m.id === n.value)?.name?.split('.').pop() === ${JSON.stringify(fn)}`;
        const kind = k => `n => n.k === ${JSON.stringify(k)}`;
        // A value of a type, Ball { … }, made in an input; then each field set, by its control
        async function literal(name, input, type, fields) {
            await picker(input);
            await p.type(type);
            await pickIn('.tg-value-picker', `${type} { … }`);
            const made = `(() => { const f = [...app.board.frames.values()].find(f => f.item?.value?.name === ${JSON.stringify(name)}); const n = f.graph.nodes.findLast(n => n.k === 'struct' || n.k === 'new' || n.k === 'literal'); return n && f.views.get(n.id)?.el; })()`;
            for (const [fieldName, fill] of fields) {
                await until(`!!${made}?.querySelector('.tg-port-add')`, `the ${type}'s fields`);
                await p.evaluate(`${made}.querySelector('.tg-port-add').click()`);
                await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the fields');
                await p.type(fieldName);
                await until(`[...document.querySelectorAll('.tg-popup .tg-picker-name')].map(n => n.textContent).join() === ${JSON.stringify(fieldName)}`, `only ${fieldName}`);
                await p.key('Enter');
                await sleep(300);
                await fill(`${made}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, made);
            }
        }
        // float2(x, y) typed in an input, its numbers in its own boxes
        const vector = (...ns) => async (input, made) => {
            await work(input, 'float2', 'float2(…)');
            for (const [i, n] of ns.entries()) {
                // (the boxes of the field set last: the last on the node)
                const box = `[...${made}.querySelectorAll('.tg-inline-axis')].at(${i - ns.length})`;
                await p.evaluate(`${box}.focus(); ${box}.select()`);
                await p.type(n);
                await p.key('Enter');
                await sleep(200);
            }
        };

        // event(Spawned) Setup(with Main) { Spawn(Ball { position = float2(-1, 0.5), velocity = float2(1.6, 1.1) }); ... }
        await add('handler', 'Setup');
        await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the events');
        await p.type('Spawned');
        await until(`document.querySelector('.tg-popup .tg-chosen .tg-picker-name')?.textContent === 'Spawned'`, 'Spawned offered, though the file has events of its own');
        await p.key('Enter');
        await need('Setup', 'Main', 'only with');
        const balls = [[['-1', '0.5'], ['1.6', '1.1']], [['0.8', '-0.4'], ['-1.2', '1.5']], [['0', '1'], ['0.9', '-1.7']]];
        for (const [i, [at, by]] of balls.entries()) {
            await step(i ? await after('Setup', kind('eval')) : await arrow('Setup'), 'Spawn', 'Spawn(components)');
            const spawn = view('Setup', kind('eval'));
            await literal('Setup', `${spawn}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, 'Ball', [['position', vector(...at)], ['velocity', vector(...by)]]);
        }
        await shot('05-setup');
        await says(/event\(Spawned spawned\) Setup\(with Main\)\s*\{\s*Spawn\(Ball \{ position = float2\(-1, 0\.5\), velocity = float2\(1\.6, 1\.1\) \}\);\s*Spawn\(Ball \{ position = float2\(0\.8, -0\.4\), velocity = float2\(-1\.2, 1\.5\) \}\);\s*Spawn\(Ball \{ position = float2\(0, 1\), velocity = float2\(0\.9, -1\.7\) \}\);/, 'three balls');
        await checked();

        // How a frame's last Set changes what it sets (+=, =)
        const setOp = async (name, op) => {
            await pickOp(`${view(name, `n => n.k === 'assign' && n.id === Math.max(...f.graph.nodes.filter(e => e.k === 'assign').map(e => e.id))`)}.querySelector('.tg-op')`, `${op}`);
            await sleep(300);
        };
        const lastSet = `n => n.k === 'assign' && n.id === Math.max(...f.graph.nodes.filter(e => e.k === 'assign').map(e => e.id))`;
        const valueOf = (name, test) => `${view(name, test)}.querySelector('.tg-port.tg-in:has(.tg-op)')`;

        // system Fly(mut Ball ball, Time time) { ball.position += ball.velocity * time.dt; ... }
        await add('system', 'Fly');
        await until(`!!document.querySelector('.tg-needs-picker')`, 'what it needs');
        await p.type('Ball');
        await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === 'Ball'`, 'Ball offered');
        await p.key('Enter');
        await sleep(300);
        await p.key('Escape');
        await p.evaluate(`[...${frame('Fly')}.querySelectorAll('.tg-entry-row')][0].querySelector('.tg-mode').click()`);
        await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
        await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith('changes')).click()`);
        await sleep(300);
        await need('Fly', 'Time');
        await says(/system Fly\(mut Ball ball, Time time\)/, 'Fly takes the ball it changes and the time');
        await step(await arrow('Fly'), 'Set', 'Set');
        await read(empty('Fly', 'what'), ['ball.', 'position']);
        await setOp('Fly', '+=');
        await work(valueOf('Fly', lastSet), 'Multiply', 'Multiply');
        await read(empty('Fly', 'a'), ['ball.', 'velocity']);
        await read(empty('Fly', 'b'), ['time.', 'dt']);
        await says(/ball\.position \+= ball\.velocity \* time\.dt;/, 'the ball flies');
        // if (Math.Abs(ball.position.x) > 1.5) { ball.position.x = Math.Sign(ball.position.x) * 1.5;
        //     ball.velocity.x = -ball.velocity.x; Send(Bounced { at = ball.position }); }
        for (const axis of ['x', 'y']) {
            const ifOf = `n => n.k === 'if'`;
            await step(axis === 'x' ? await after('Fly', lastSet) : await after('Fly', ifOf), 'If', 'If');
            await work(empty('Fly', 'condition'), 'Greater', 'Greater than');
            await work(empty('Fly', 'a'), 'Abs', 'Math.Abs(x)');
            await read(empty('Fly', 'x'), ['ball.', 'position.', axis]);
            await number(empty('Fly', 'b'), '1.5');
            await step(await way('Fly', ifOf, 'then'), 'Set', 'Set');
            await read(empty('Fly', 'what'), ['ball.', 'position.', axis]);
            await work(valueOf('Fly', lastSet), 'Multiply', 'Multiply');
            await number(empty('Fly', 'b'), '1.5');
            await work(empty('Fly', 'a'), 'Sign', 'Math.Sign(x)');
            await read(empty('Fly', 'x'), ['ball.', 'position.', axis]);
            await step(await after('Fly', lastSet), 'Set', 'Set');
            await read(empty('Fly', 'what'), ['ball.', 'velocity.', axis]);
            await work(valueOf('Fly', lastSet), 'Negate', 'Negate');
            await read(empty('Fly', 'value'), ['ball.', 'velocity.', axis]);
            await shot('06-fly-' + axis);
            // An event sent to the world: Send, and the event's value made in it
            await step(await after('Fly', lastSet), 'Send', 'Send(event)');
            await literal('Fly', `${view('Fly', call('Send'))}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, 'Bounced', [['at', input => read(input, ['ball.', 'position'])]]);
            await says(new RegExp(`if \\(Math\\.Abs\\(ball\\.position\\.${axis}\\) > 1\\.5\\)\\s*\\{\\s*ball\\.position\\.${axis} = Math\\.Sign\\(ball\\.position\\.${axis}\\) \\* 1\\.5;\\s*ball\\.velocity\\.${axis} = -ball\\.velocity\\.${axis};\\s*Send\\(Bounced \\{ at = ball\\.position \\}\\);\\s*\\}`), `the bounce on ${axis}`);
        }
        await shot('07-fly');
        await checked();

        // command() Poke(PlayerID sender, with Ball) { this.Send(Hit { damage = 1 }); }: who called it, from the
        // connection, and the ball it was called for, which an event is sent to
        // (it starts with who sent it, as every command takes)
        await add('command', 'Poke');
        await until(`!!document.querySelector('.tg-needs-picker')`, 'what it takes');
        await shot('08-command');
        await p.type('Ball');
        await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === 'Ball'`, 'Ball offered');
        await p.key('Enter');
        await sleep(300);
        await p.key('Enter'); // Its name, as it's given
        await sleep(300);
        await p.evaluate(`[...${frame('Poke')}.querySelectorAll('.tg-entry-row')].find(r => r.textContent.includes('Ball')).querySelector('.tg-mode').click()`);
        await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
        await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith('only with')).click()`);
        await sleep(300);
        await says(/command\(\) Poke\(PlayerID sender, with Ball\)/, 'the command, who calls it and its ball');
        await step(await arrow('Poke'), 'Send', 'this.Send(event)');
        // (its input says what it takes before anything's in it)
        await until(`[...${frame('Poke')}.querySelectorAll('.tg-node:not(.tg-entry) .tg-port.tg-in .tg-port-label')].some(l => l.textContent === 'event')`, "Send's input called event");
        await literal('Poke', empty('Poke', 'event'), 'Hit', [['damage', input => number(input, '1')]]);
        await shot('09-poke');
        await says(/command\(\) Poke\(PlayerID sender, with Ball\)\s*\{\s*this\.Send\(Hit \{ damage = 1 \}\);\s*\}/, 'the command sends a hit to its ball');
        await checked();

        // A handler of an event, the event picked first, then what it needs
        async function handler(name, event, needs) {
            await add('handler', name);
            await until(`!!document.querySelector('.tg-popup .tg-picker-item')`, 'the events');
            await p.type(event);
            await until(`document.querySelector('.tg-popup .tg-chosen .tg-picker-name')?.textContent === ${JSON.stringify(event)}`, `${event} offered`);
            await p.key('Enter');
            await sleep(300);
            for (const [type, mode] of needs) await need(name, type, mode);
        }

        // event(Hit hit) TakeHit(mut Ball ball) { ball.health -= hit.damage; if (ball.health <= 0) this.Destroy(); }
        await handler('TakeHit', 'Hit', [['Ball', 'changes']]);
        await says(/event\(Hit hit\) TakeHit\(mut Ball ball\)/, 'the hit, heard by the ball it changes');
        await step(await arrow('TakeHit'), 'Set', 'Set');
        await read(empty('TakeHit', 'what'), ['ball.', 'health']);
        await setOp('TakeHit', '-=');
        await read(valueOf('TakeHit', lastSet), ['hit.', 'damage']);
        await step(await after('TakeHit', lastSet), 'If', 'If');
        await work(empty('TakeHit', 'condition'), 'Less or equal', 'Less or equal');
        await read(empty('TakeHit', 'a'), ['ball.', 'health']);
        await number(empty('TakeHit', 'b'), '0');
        await step(await way('TakeHit', kind('if'), 'then'), 'Destroy', 'this.Destroy()');
        await shot('10-take-hit');
        await says(/ball\.health -= hit\.damage;\s*if \(ball\.health <= 0\)\s*\{?\s*this\.Destroy\(\);/, 'the hit taken');
        await checked();

        // event(Destroyed) Replace(Ball ball) { Spawn(Ball { velocity = float2(-ball.velocity.y, ball.velocity.x) }); }
        await handler('Replace', 'Destroyed', [['Ball']]);
        await step(await arrow('Replace'), 'Spawn', 'Spawn(components)');
        await literal('Replace', `${view('Replace', kind('eval'))}.querySelector('.tg-port.tg-in:has(.tg-pick)')`, 'Ball', [['velocity', async input => {
            await work(input, 'float2', 'float2(x, y)');
            await work(empty('Replace', 'x'), 'Negate', 'Negate');
            await read(empty('Replace', 'value'), ['ball.', 'velocity.', 'y']);
            await read(empty('Replace', 'y'), ['ball.', 'velocity.', 'x']);
        }]]);
        await shot('11-replace');
        await says(/event\(Destroyed destroyed\) Replace\(Ball ball\)\s*\{\s*Spawn\(Ball \{ velocity = float2\(-ball\.velocity\.y, ball\.velocity\.x\) \}\);/, 'another ball for the one gone');
        await checked();

        // struct Spark { float2 position; float2 velocity; float age; }  local singleton Fx { List<Spark> sparks; }
        await add('struct', 'Spark');
        await field('position', 'float2', null);
        await field('velocity', 'float2', null);
        await field('age', 'float', null, true);
        await add('singleton', 'Fx');
        await until(`document.activeElement?.classList.contains('tg-row-name')`, 'a field name to type');
        await p.type('sparks');
        await p.key('Tab');
        await focused(':type');
        await p.key('L');
        for (const t of ['ist', 'Spark']) {
            await until(`!!document.querySelector('.tg-type-picker')`, 'the type picker');
            await p.type(t);
            await sleep(300);
            await p.key('Enter');
            await sleep(300);
        }
        await p.key('Escape');
        const fxHead = await p.evaluate(`(() => { const r = [...document.querySelectorAll('.tg-card')].find(c => c.textContent.includes('sparks')).getBoundingClientRect(); return { x: r.left + 30, y: r.top + 12 }; })()`);
        await p.click(fxHead.x, fxHead.y);
        await until(`!!document.querySelector('.tg-details [data-option="mod-local"] input')`, "the singleton's Details");
        await p.evaluate(`document.querySelector('.tg-details [data-option="mod-local"] input').click()`);
        await says(/struct Spark\s*\{\s*float2 position;\s*float2 velocity;\s*float age;\s*\}\s*local singleton Fx\s*\{\s*List<Spark> sparks;\s*\}/, 'the sparks, on this machine only');

        // A handler on this machine only, from its Details
        async function local(name) {
            const head = await center(`${frame(name)}.querySelector('.tg-frame-head')`);
            await p.click(head.x + 120, head.y);
            await until(`!!document.querySelector('.tg-details [data-option="mod-local"] input')`, `${name}'s Details`);
            await p.evaluate(`document.querySelector('.tg-details [data-option="mod-local"] input').click()`);
            await sleep(300);
        }

        // local event(Hit) ShowHit(mut Ball ball) { ball.flash = 0.25; }
        await handler('ShowHit', 'Hit', [['Ball', 'changes']]);
        await local('ShowHit');
        await step(await arrow('ShowHit'), 'Set', 'Set');
        await read(empty('ShowHit', 'what'), ['ball.', 'flash']);
        await number(valueOf('ShowHit', lastSet), '0.25');
        await says(/local event\(Hit hit\) ShowHit\(mut Ball ball\)\s*\{\s*ball\.flash = 0\.25;/, 'the flash, on this machine');
        await checked();

        // for (var i = 0; i < n; i++) { what `body` adds }, from an arrow
        async function loop(name, from, n, body) {
            await step(from, 'For', 'For');
            await step(await way(name, kind('for'), 'first'), 'Local', 'Local');
            await focused(':name');
            await p.type('i');
            await p.key('Enter');
            await number(empty(name, 'value'), '0');
            await work(empty(name, 'condition'), 'Less than', 'Less than');
            await read(empty(name, 'a'), ['i']);
            await number(empty(name, 'b'), String(n));
            await step(await way(name, kind('for'), 'after each'), 'Set', 'Set');
            await read(empty(name, 'what'), ['i']);
            await setOp(name, '++');
            await step(await way(name, kind('for'), 'do'), 'Add', 'fx.sparks.Add(item)');
            await body();
        }
        // float2(Math.Cos(i * by), Math.Sin(i * by)) in an input
        const turn = (name, by) => async input => {
            await work(input, 'float2', 'float2(x, y)');
            for (const [part, fn] of [['x', 'Cos'], ['y', 'Sin']]) {
                await work(empty(name, part), fn, `Math.${fn}(x)`);
                await work(empty(name, 'x'), 'Multiply', 'Multiply');
                await read(empty(name, 'a'), ['i']);
                await number(empty(name, 'b'), by);
            }
        };

        // local event(Bounced bounced) ShowBounce(mut Fx fx) { for (var i = 0; i < 6; i++) fx.sparks.Add(Spark { ... }); }
        await handler('ShowBounce', 'Bounced', [['Fx', 'changes']]);
        await local('ShowBounce');
        await loop('ShowBounce', await arrow('ShowBounce'), 6, () => literal('ShowBounce', empty('ShowBounce', 'item'), 'Spark', [
            ['position', input => read(input, ['bounced.', 'at'])],
            ['velocity', turn('ShowBounce', '1.05')],
        ]));
        await shot('12-show-bounce');
        await says(/local event\(Bounced bounced\) ShowBounce\(mut Fx fx\)\s*\{\s*for \(var i = 0; i < 6; i\+\+\)\s*\{?\s*fx\.sparks\.Add\(Spark \{ position = bounced\.at, velocity = float2\(Math\.Cos\(i \* 1\.05\), Math\.Sin\(i \* 1\.05\)\) \}\);/, 'six sparks where it bounced');
        await checked();

        // A node made last of those `test` takes (its id), and its input called `label`
        const lastId = (name, test) => p.evaluate(`(() => { const f = [...app.board.frames.values()].find(f => f.item?.value?.name === ${JSON.stringify(name)}); return f.graph.nodes.findLast(${test}).id; })()`);
        const inputOf = (name, id, label) => `[...${view(name, `n => n.id === ${id}`)}.querySelectorAll('.tg-port.tg-in')].find(x => x.querySelector('.tg-port-label')?.textContent === ${JSON.stringify(label)})`;

        // local event(Destroyed) Burst(Ball ball, mut Fx fx) { for (var i = 0; i < 24; i++)
        //     fx.sparks.Add(Spark { position = ball.position, velocity = float2(Math.Cos(i * 0.26), Math.Sin(i * 0.26)) * (1 + i % 3) }); }
        await handler('Burst', 'Destroyed', [['Ball'], ['Fx', 'changes']]);
        await local('Burst');
        await loop('Burst', await arrow('Burst'), 24, () => literal('Burst', empty('Burst', 'item'), 'Spark', [
            ['position', input => read(input, ['ball.', 'position'])],
            ['velocity', async input => {
                await work(input, 'Multiply', 'Multiply');
                const times = await lastId('Burst', `n => n.k === 'binary' && n.op === '*'`);
                await work(inputOf('Burst', times, 'b'), 'Add', 'Add');
                const plus = await lastId('Burst', `n => n.k === 'binary' && n.op === '+'`);
                await number(inputOf('Burst', plus, 'a'), '1');
                await work(inputOf('Burst', plus, 'b'), 'Remainder', 'Remainder');
                const rest = await lastId('Burst', `n => n.k === 'binary' && n.op === '%'`);
                await read(inputOf('Burst', rest, 'a'), ['i']);
                await number(inputOf('Burst', rest, 'b'), '3');
                await turn('Burst', '0.26')(inputOf('Burst', times, 'a'));
            }],
        ]));
        await shot('13-burst');
        await says(/local event\(Destroyed destroyed\) Burst\(Ball ball, mut Fx fx\)\s*\{\s*for \(var i = 0; i < 24; i\+\+\)\s*\{?\s*fx\.sparks\.Add\(Spark \{ position = ball\.position, velocity = float2\(Math\.Cos\(i \* 0\.26\), Math\.Sin\(i \* 0\.26\)\) \* \(1 \+ i % 3\) \}\);/, 'sparks where a ball went');
        await checked();

        // A colour of numbers in an input: Color(r, g, b), each part typed
        const colour = (name, ...ns) => async input => {
            await work(input, 'Color', 'Color(r, g, b)');
            for (const [part, n] of [['r', ns[0]], ['g', ns[1]], ['b', ns[2]]]) await number(empty(name, part), n);
        };
        const callOf = fn => call(fn);

        // view Arena() { Draw.Clear(Color(0.086, 0.086, 0.094)); Draw.SetCamera(float2(0, 0.15), 2.3);
        //     Draw.WireRect(float2(0), float2(3.8, 3.8), 0.03, Color(0.24, 0.25, 0.27)); }
        await add('view', 'Arena');
        await until(`!!document.querySelector('.tg-needs-picker')`, 'what it needs');
        await p.key('Escape');
        await until(`${frame('Arena')}.querySelector('.tg-entry-sentence')?.textContent === 'Every frame'`, 'a view of nothing runs once a frame, and says so');
        await step(await arrow('Arena'), 'Clear', 'Draw.Clear(color)');
        await colour('Arena', '0.086', '0.086', '0.094')(empty('Arena', 'color'));
        await step(await after('Arena', callOf('Clear')), 'SetCamera', 'Draw.SetCamera(center, size)');
        await work(empty('Arena', 'center'), 'float2', 'float2(x, y)');
        await number(empty('Arena', 'x'), '0');
        await number(empty('Arena', 'y'), '0.15');
        await number(empty('Arena', 'size'), '2.3');
        await step(await after('Arena', callOf('SetCamera')), 'WireRect', 'Draw.WireRect(center, size, width, color)');
        await work(empty('Arena', 'center'), 'float2', 'float2(x, y)');
        await number(empty('Arena', 'x'), '0');
        await number(empty('Arena', 'y'), '0');
        await work(empty('Arena', 'size'), 'float2', 'float2(x, y)');
        await number(empty('Arena', 'x'), '3.8');
        await number(empty('Arena', 'y'), '3.8');
        await number(empty('Arena', 'width'), '0.03');
        await colour('Arena', '0.24', '0.25', '0.27')(empty('Arena', 'color'));
        await shot('14-arena');
        await says(/view Arena\(\)\s*\{\s*Draw\.Clear\(Color\(0\.086, 0\.086, 0\.094\)\);\s*Draw\.SetCamera\(float2\(0, 0\.15\), 2\.3\);\s*Draw\.WireRect\(float2\(0, 0\), float2\(3\.8, 3\.8\), 0\.03, Color\(0\.24, 0\.25, 0\.27\)\);/, 'the arena');
        await checked();

        // view Balls(mut Ball ball, Devices devices) {
        //     ball.flash = Math.Max(0, ball.flash - Frame.dt);
        //     var pointer = Draw.ScreenToWorld(Screen.Flip(devices.pointer.position));
        //     if (devices.pointer.press.down && Math.Distance(pointer, ball.position) < 0.45) Poke();
        //     Draw.Circle(ball.position, 0.14 + ball.health * 0.07, ball.flash > 0 ? Color.white : Color(0.98, 0.75, 0.14)); }
        await add('view', 'Balls');
        await until(`!!document.querySelector('.tg-needs-picker')`, 'what it needs');
        await p.type('Ball');
        await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === 'Ball'`, 'Ball offered');
        await p.key('Enter');
        await sleep(300);
        await p.key('Escape');
        await p.evaluate(`[...${frame('Balls')}.querySelectorAll('.tg-entry-row')][0].querySelector('.tg-mode').click()`);
        await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
        await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith('changes')).click()`);
        await sleep(300);
        await need('Balls', 'Devices');
        await says(/view Balls\(mut Ball ball, Devices devices\)/, 'the ball, and the devices');
        await step(await arrow('Balls'), 'Set', 'Set');
        await read(empty('Balls', 'what'), ['ball.', 'flash']);
        await work(valueOf('Balls', lastSet), 'Max', 'Math.Max(a, b)');
        await number(empty('Balls', 'a'), '0');
        await work(empty('Balls', 'b'), 'Subtract', 'Subtract');
        await read(empty('Balls', 'a'), ['ball.', 'flash']);
        await read(empty('Balls', 'b'), ['Frame.', 'dt']);
        await says(/ball\.flash = Math\.Max\(0, ball\.flash - Frame\.dt\);/, 'the flash fades');
        await step(await after('Balls', lastSet), 'Local', 'Local');
        await focused(':name');
        await p.type('pointer');
        await p.key('Enter');
        await work(empty('Balls', 'value'), 'ScreenToWorld', 'Draw.ScreenToWorld(position)');
        await work(empty('Balls', 'position'), 'Flip', 'Screen.Flip(position)');
        await read(empty('Balls', 'position'), ['devices.', 'pointer.', 'position']);
        await says(/var pointer = Draw\.ScreenToWorld\(Screen\.Flip\(devices\.pointer\.position\)\);/, 'where the pointer is');
        await shot('15-pointer');
        const declared = `n => n.k === 'var'`;
        await step(await after('Balls', declared), 'If', 'If');
        await work(empty('Balls', 'condition'), 'And', 'And');
        await read(empty('Balls', 'a'), ['devices.', 'pointer.', 'press.', 'down']);
        await work(empty('Balls', 'b'), 'Less than', 'Less than');
        await number(empty('Balls', 'b'), '0.45');
        await work(empty('Balls', 'a'), 'Distance', 'Math.Distance(a, b)');
        await read(empty('Balls', 'a'), ['pointer']);
        await read(empty('Balls', 'b'), ['ball.', 'position']);
        await step(await way('Balls', kind('if'), 'then'), 'Poke', 'Poke()');
        await says(/if \(devices\.pointer\.press\.down && Math\.Distance\(pointer, ball\.position\) < 0\.45\)\s*\{?\s*Poke\(\);/, 'a tap pokes the ball');
        await checked();
        await step(await after('Balls', kind('if')), 'Circle', 'Draw.Circle(center, radius, color)');
        await read(empty('Balls', 'center'), ['ball.', 'position']);
        await work(empty('Balls', 'radius'), 'Add', 'Add');
        await number(empty('Balls', 'a'), '0.14');
        await work(empty('Balls', 'b'), 'Multiply', 'Multiply');
        await read(empty('Balls', 'a'), ['ball.', 'health']);
        await number(empty('Balls', 'b'), '0.07');
        await work(empty('Balls', 'color'), 'Conditional', 'Conditional');
        await shot('16-conditional');
        await work(empty('Balls', 'condition'), 'Greater than', 'Greater than');
        await read(empty('Balls', 'a'), ['ball.', 'flash']);
        await number(empty('Balls', 'b'), '0');
        await work(empty('Balls', 'then'), 'white', 'Color.white');
        await colour('Balls', '0.98', '0.75', '0.14')(empty('Balls', 'otherwise'));
        await shot('17-balls');
        await says(/Draw\.Circle\(ball\.position, 0\.14 \+ ball\.health \* 0\.07, ball\.flash > 0 \? Color\.white : Color\(0\.98, 0\.75, 0\.14\)\);/, 'the ball drawn');
        await checked();

        // view Sparks(mut Fx fx) { mut var i = 0; while (i < fx.sparks.count) { mut var spark = fx.sparks[i];
        //     spark.age += Frame.dt; if (spark.age >= 0.5) { fx.sparks.RemoveAt(i); continue; }
        //     spark.position += spark.velocity * Frame.dt; fx.sparks[i] = spark;
        //     Draw.Circle(spark.position, 0.04, Color(1, 0.9, 0.5, 1 - spark.age * 2)); i++; }
        //     Draw.SetScreen(); Draw.Text("Tap a ball three times", float2(16, 14), 18, Color.white); }
        await add('view', 'Sparks');
        await until(`!!document.querySelector('.tg-needs-picker')`, 'what it needs');
        await p.type('Fx');
        await until(`document.querySelector('.tg-needs-picker .tg-chosen .tg-picker-name')?.textContent === 'Fx'`, 'Fx offered');
        await p.key('Enter');
        await sleep(300);
        await p.key('Escape');
        await p.evaluate(`[...${frame('Sparks')}.querySelectorAll('.tg-entry-row')][0].querySelector('.tg-mode').click()`);
        await until(`!!document.querySelector('.tg-menu')`, 'the ways to take it');
        await p.evaluate(`[...document.querySelectorAll('.tg-menu-item')].find(i => i.textContent.startsWith('changes')).click()`);
        await sleep(300);
        await step(await arrow('Sparks'), 'Local', 'Local');
        await focused(':name');
        await p.type('i');
        await p.key('Enter');
        await number(empty('Sparks', 'value'), '0');
        const whileOf = kind('while');
        await step(await after('Sparks', `n => n.k === 'var'`), 'While', 'While');
        await work(empty('Sparks', 'condition'), 'Less than', 'Less than');
        await read(empty('Sparks', 'a'), ['i']);
        await read(empty('Sparks', 'b'), ['fx.', 'sparks.', 'count']);
        // mut var spark = fx.sparks[i]: an item of the list, by its number
        await step(await way('Sparks', whileOf, 'do'), 'Local', 'Local');
        await focused(':name');
        await p.type('spark');
        await p.key('Enter');
        await read(empty('Sparks', 'value'), ['fx.', 'sparks.', 'fx.sparks[…]']);
        await read(empty('Sparks', 'index'), ['i']);
        await shot('18-item');
        await says(/var spark = fx\.sparks\[i\];/, 'an item of the list');
        const sparkOf = `n => n.k === 'var' && n.name === 'spark'`;
        // spark.age += Frame.dt: the local becomes one that can be changed, as Set changes it
        await step(await after('Sparks', sparkOf), 'Set', 'Set');
        await read(empty('Sparks', 'what'), ['spark.', 'age']);
        await setOp('Sparks', '+=');
        await read(valueOf('Sparks', lastSet), ['Frame.', 'dt']);
        await says(/mut var spark = fx\.sparks\[i\];\s*spark\.age \+= Frame\.dt;/, 'the spark ages, changeable as Set changes it');
        // if (spark.age >= 0.5) { fx.sparks.RemoveAt(i); continue; }
        const ifOf = kind('if');
        await step(await after('Sparks', lastSet), 'If', 'If');
        await work(empty('Sparks', 'condition'), 'Greater or equal', 'Greater or equal');
        await read(empty('Sparks', 'a'), ['spark.', 'age']);
        await number(empty('Sparks', 'b'), '0.5');
        await step(await way('Sparks', ifOf, 'then'), 'RemoveAt', 'fx.sparks.RemoveAt(index)');
        await read(empty('Sparks', 'index'), ['i']);
        await step(await after('Sparks', `n => n.k === 'eval'`), 'Continue', 'Continue');
        await says(/if \(spark\.age >= 0\.5\)\s*\{\s*fx\.sparks\.RemoveAt\(i\);\s*continue;\s*\}/, 'an old spark goes');
        // spark.position += spark.velocity * Frame.dt; fx.sparks[i] = spark;
        await step(await after('Sparks', ifOf), 'Set', 'Set');
        await read(empty('Sparks', 'what'), ['spark.', 'position']);
        await setOp('Sparks', '+=');
        await work(valueOf('Sparks', lastSet), 'Multiply', 'Multiply');
        await read(empty('Sparks', 'a'), ['spark.', 'velocity']);
        await read(empty('Sparks', 'b'), ['Frame.', 'dt']);
        await step(await after('Sparks', lastSet), 'Set', 'Set');
        await read(empty('Sparks', 'what'), ['fx.', 'sparks.', 'fx.sparks[…]']);
        await read(empty('Sparks', 'index'), ['i']);
        await read(valueOf('Sparks', lastSet), ['spark']);
        await shot('19-put-back');
        await says(/spark\.position \+= spark\.velocity \* Frame\.dt;\s*fx\.sparks\[i\] = spark;/, 'the spark moves, and is put back');
        // Draw.Circle(spark.position, 0.04, Color(1, 0.9, 0.5, 1 - spark.age * 2)); i++;
        await step(await after('Sparks', lastSet), 'Circle', 'Draw.Circle(center, radius, color)');
        await read(empty('Sparks', 'center'), ['spark.', 'position']);
        await number(empty('Sparks', 'radius'), '0.04');
        await work(empty('Sparks', 'color'), 'Color', 'Color(r, g, b, a)');
        await number(empty('Sparks', 'r'), '1');
        await number(empty('Sparks', 'g'), '0.9');
        await number(empty('Sparks', 'b'), '0.5');
        await work(empty('Sparks', 'a'), 'Subtract', 'Subtract');
        await number(empty('Sparks', 'a'), '1');
        await work(empty('Sparks', 'b'), 'Multiply', 'Multiply');
        await read(empty('Sparks', 'a'), ['spark.', 'age']);
        await number(empty('Sparks', 'b'), '2');
        await step(await after('Sparks', call('Circle')), 'Set', 'Set');
        await read(empty('Sparks', 'what'), ['i']);
        await setOp('Sparks', '++');
        await says(/Draw\.Circle\(spark\.position, 0\.04, Color\(1, 0\.9, 0\.5, 1 - spark\.age \* 2\)\);\s*i\+\+;/, 'the spark drawn, and the next');
        await says(/mut var i = 0;/, 'i, changeable as Set changes it');
        // Draw.SetScreen(); Draw.Text("Tap a ball three times", float2(16, 14), 18, Color.white);
        await step(await after('Sparks', whileOf), 'SetScreen', 'Draw.SetScreen()');
        await step(await after('Sparks', call('SetScreen')), 'Text', 'Draw.Text(text, position, size, color)');
        await picker(empty('Sparks', 'text'));
        await p.type('"Tap a ball three times');
        await pickIn('.tg-value-picker', '“Tap a ball three times”');
        await work(empty('Sparks', 'position'), 'float2', 'float2(x, y)');
        await number(empty('Sparks', 'x'), '16');
        await number(empty('Sparks', 'y'), '14');
        await number(empty('Sparks', 'size'), '18');
        await work(empty('Sparks', 'color'), 'white', 'Color.white');
        await shot('20-sparks');
        await says(/Draw\.SetScreen\(\);\s*Draw\.Text\("Tap a ball three times", float2\(16, 14\), 18, Color\.white\);/, 'what to do, on the screen');

        // That game, with no problems, in equivalent spellings; and it compiles
        await checked();
        assert.equal(await p.evaluate(`document.querySelector('.tg-status').textContent`), 'Checked', 'no problems');
        const made = await text();
        const meant = squeeze(fs.readFileSync(path.join(repo, 'docs/examples/events.tide'), 'utf8').replace(/\/\/[^\n]*/g, ''))
            .replace('event(Spawned)', 'event(Spawnedspawned)').replace('event(Destroyed)Replace', 'event(Destroyeddestroyed)Replace')
            .replace('localevent(Hit)ShowHit', 'localevent(Hithit)ShowHit').replace('localevent(Destroyed)Burst', 'localevent(Destroyeddestroyed)Burst')
            .replace('Draw.WireRect(float2(0),', 'Draw.WireRect(float2(0,0),')
            .replace(/if\(([^{};]+)\)((?:this\.Destroy|Poke)\(\);)/g, 'if($1){$2}')
            .replace(/for\(vari=0;i<(\d+);i\+\+\)(fx\.sparks\.Add\([^;]*\);)/g, 'for(vari=0;i<$1;i++){$2}');
        assert.equal(squeeze(made), meant, made);
        const source = path.join(scratch, 'made-events');
        fs.mkdirSync(path.join(source, 'out'), { recursive: true });
        fs.writeFileSync(path.join(source, 'main.tide'), made);
        execFileSync(tidec, [path.join(source, 'main.tide'), '-o', path.join(source, 'out')], { stdio: 'pipe', env: { ...process.env, TIDE_HIDDEN: '1' } });
        if (process.env.TIDE_GRAPH_SHOTS) fs.writeFileSync(path.join(process.env.TIDE_GRAPH_SHOTS, 'events.tidegraph'), p.text);
        assert.deepEqual(b.errors, []);
    }));
});
