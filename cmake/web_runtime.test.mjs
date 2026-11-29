import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile, writeFile, mkdir, mkdtemp, rm } from 'node:fs/promises';
import { resolve, join, dirname, basename } from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';
import { gzipSync, gunzipSync } from 'node:zlib';
import vm from 'node:vm';

const root = fileURLToPath(new URL('../', import.meta.url));
const run = (path, args) => spawnSync(process.execPath, [resolve(root, path), ...args], { cwd: root, encoding: 'utf8' });
const release = await readFile(resolve(root, 'platform/web/tide.release.js'), 'utf8');
const context = vm.createContext({ location: { hash: '#download' } });
await vm.runInContext(release, context);

test('startup waits for background scene pipelines and a fresh drawn frame', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const pipelineBegin = source.indexOf('    function addPipeline(');
    const pipelineEnd = source.indexOf('\n    // A compute pipeline', pipelineBegin);
    const frameBegin = source.indexOf('    let waitReadFrames =');
    const frameEnd = source.indexOf('\n    // The audio device:', frameBegin);
    assert.ok(pipelineBegin >= 0 && pipelineEnd > pipelineBegin && frameBegin >= 0 && frameEnd > frameBegin);
    const pending = [];
    const progressEvents = [];
    let reveals = 0;
    let frames = 0;
    const make = () => new Promise((resolve, reject) => pending.push({ resolve, reject }));
    const sandbox = vm.createContext({
        device: { createRenderPipelineAsync: make, createComputePipelineAsync: make },
        backgroundPipelines: true, config: {}, printErr() {},
        stopped: false, heartbeat: null, looping: true, nextFrame: 0,
        fit() {}, audioPump() {}, scheduleFrame() {}, beat() {},
        fail(error) { throw error; }, Exit: class Exit {},
        shown() { reveals++; },
        stage: 'start',
        progress(stage, loaded, total) { sandbox.stage = stage; progressEvents.push({ stage, loaded, total }); },
        tick() { frames++; }, hostReady: false,
    });
    vm.runInContext(`
        let drew = false, drawThisFrame = true;
        const gpuTables = { pipeline: [null] };
        const gpuAdd = (kind, entry) => gpuTables[kind].push(entry) - 1;
        const exports = { tide_web_frame() { tick(); if (drawThisFrame) drew = true; return 0; },
            tide_web_startup_ready() { return hostReady; } };
        ${source.slice(pipelineBegin, pipelineEnd)}
        ${source.slice(frameBegin, frameEnd)}
    `, sandbox);
    const step = code => vm.runInContext(code, sandbox);
    // The controls draw immediately while the scene's render and compute pipelines lag.
    step(`addPipeline({ name: 'scene', storage: [] }, {}, {}, false);
        addPipeline({ name: 'scene compute', storage: [] }, {}, {}, true);
        addPipeline({ name: 'optional culling', storage: [], optional: true }, {}, {}, true);
        frame();`);
    assert.equal(reveals, 0, 'a controls-only draw must not reveal a black scene');
    assert.deepEqual(progressEvents.at(-1), { stage: 'shaders', loaded: 0, total: 2 });
    step('frame(); frame();');
    assert.equal(frames, 3, 'game frames keep running while compilation is pending');
    pending[0].resolve({});
    await Promise.resolve();
    step('frame();');
    assert.equal(reveals, 0, 'all required pipelines must settle');
    assert.deepEqual(progressEvents.at(-1), { stage: 'shaders', loaded: 1, total: 2 });
    pending[1].resolve({});
    await Promise.resolve();
    step('frame();');
    assert.equal(reveals, 0, 'controls cannot reveal a host still waiting for its initial match view');
    sandbox.hostReady = true;
    step('drawThisFrame = false; frame();');
    assert.equal(reveals, 0, 'an earlier draw is not proof the now-ready scene rendered');
    step('drawThisFrame = true; frame(); frame();');
    assert.equal(reveals, 1, 'a fresh draw reveals once, without waiting for optional culling');

    // Freed pipelines and old-device callbacks must not hold startup forever.
    for (const outcome of ['reject', 'free', 'device loss']) {
        step(`shown = () => { revealedAgain++; };`);
        sandbox.revealedAgain = 0;
        step(`const id${pending.length} = addPipeline({ name: 'later', storage: [] }, {}, {}, false);`);
        const id = step('gpuTables.pipeline.length - 1');
        const promise = pending.at(-1);
        if (outcome === 'reject') promise.reject(new Error('driver refused shader'));
        else {
            step(`gpuTables.pipeline[${id}] = null;`);
            if (outcome === 'device loss') step('device = {};');
            promise.resolve({});
        }
        await Promise.resolve();
        step('frame();');
        assert.equal(sandbox.revealedAgain, 1, outcome);
        if (outcome === 'device loss') sandbox.device = {
            createRenderPipelineAsync: make, createComputePipelineAsync: make,
        };
    }
});

test('startup waits only for the pipelines a frame left draws out for, where the program counts them', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const pipelineBegin = source.indexOf('    function addPipeline(');
    const pipelineEnd = source.indexOf('\n    // A compute pipeline', pipelineBegin);
    const frameBegin = source.indexOf('    let waitReadFrames =');
    const frameEnd = source.indexOf('\n    // The audio device:', frameBegin);
    const pending = [];
    const progressEvents = [];
    let reveals = 0;
    const make = () => new Promise(resolve => pending.push(resolve));
    const sandbox = vm.createContext({
        device: { createRenderPipelineAsync: make, createComputePipelineAsync: make },
        backgroundPipelines: true, config: {}, printErr() {},
        stopped: false, heartbeat: null, looping: true, nextFrame: 0,
        fit() {}, audioPump() {}, scheduleFrame() {}, beat() {},
        fail(error) { throw error; }, Exit: class Exit {},
        shown() { reveals++; },
        stage: 'start',
        progress(stage, loaded, total) { sandbox.stage = stage; progressEvents.push({ stage, loaded, total }); },
        leftOut: 0,
    });
    vm.runInContext(`
        let drew = false;
        const gpuTables = { pipeline: [null] };
        const gpuAdd = (kind, entry) => gpuTables[kind].push(entry) - 1;
        const exports = { tide_web_frame() { drew = true; return 0; }, tide_web_startup_ready() { return true; },
            tide_web_frame_left_out() { return leftOut; } };
        ${source.slice(pipelineBegin, pipelineEnd)}
        ${source.slice(frameBegin, frameEnd)}
    `, sandbox);
    const step = code => vm.runInContext(code, sandbox);
    // The scene's pipeline and two guesses for shaders nothing has drawn with: the scene's draw is left out
    step(`addPipeline({ name: 'scene', storage: [] }, {}, {}, false);
        addPipeline({ name: 'guess', storage: [] }, {}, {}, false);
        addPipeline({ name: 'guessed kernel', storage: [] }, {}, {}, true);`);
    sandbox.leftOut = 1;
    step('frame();');
    assert.equal(reveals, 0, 'a frame that left a draw out for its pipeline is not revealed');
    assert.deepEqual(progressEvents.at(-1), { stage: 'shaders', loaded: 0, total: 3 });
    pending[0]({});
    await Promise.resolve();
    sandbox.leftOut = 0;
    step('frame();');
    assert.equal(reveals, 1, 'once the frame drew all it drew with, the guesses still compiling do not hold it');
    assert.equal(sandbox.stage, 'start');
    assert.equal(step('gpuTables.pipeline.filter(p => p && !p.pipeline).length'), 2, 'the guesses go on compiling');
});

test('WebGPU shares exact shader sources across live pipelines and releases them on free or device loss', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('    function shaderModule(');
    const end = source.indexOf('\n    // A pipeline described', begin);
    assert.ok(begin >= 0 && end > begin);
    let made = 0, checked = 0;
    const sandbox = vm.createContext({
        device: { createShaderModule: descriptor => ({ ...descriptor, id: ++made }) },
        checkShader() { checked++; },
    });
    vm.runInContext(`
        let reversed = true;
        const reversedDepth = () => reversed;
        const shaderModules = new Map(), gpuTables = { pipeline: [null] };
        function gpuRemove(kind, id) { gpuTables[kind][id] = null; }
        ${source.slice(begin, end)}
        function make(code, name = 'shader', failing = false) {
            const shader = shaderModule({ code, name, failing });
            return gpuTables.pipeline.push({ shader }) - 1;
        }
    `, sandbox);
    const step = code => vm.runInContext(code, sandbox);
    step("make('same WGSL', 'depth'); make('same WGSL', 'HDR');");
    assert.equal(made, 1, 'target/state variants share one module');
    assert.equal(checked, 1, 'diagnostics are checked once for the shared source');
    step("freePipeline(1); make('same WGSL');");
    assert.equal(made, 1, 'freeing one variant retains the others module');
    step("make('changed WGSL');");
    assert.equal(made, 2, 'hot reload cannot reuse a different source');
    step('freePipeline(2); freePipeline(3);');
    assert.equal(step('shaderModules.size'), 1, 'unused source is released');
    step("make('same WGSL'); make('same WGSL', 'injected failure', true);");
    assert.equal(made, 4, 'freed sources are remade and injected failures stay separate');
    step('shaderModules.clear();'); // deviceLost clears this device-owned cache
    step("make('same WGSL');");
    assert.equal(made, 5, 'a replacement device gets its own module');
    step("make('const tide_reversed_depth = true;');");
    assert.equal(step('gpuTables.pipeline.at(-1).shader.code'), 'const tide_reversed_depth = true;');
    step("reversed = false; shaderModules.clear(); make('const tide_reversed_depth = true;');");
    assert.equal(step('gpuTables.pipeline.at(-1).shader.code'), 'const tide_reversed_depth = false;',
        'a fallback replacement device compiles forward shaders');
});

test('WebGPU requests float depth whenever an adapter offers it, including forced fallback tests', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('            const optional = adapter =>');
    const end = source.indexOf('            const requiredFeatures', begin);
    assert.ok(begin >= 0 && end > begin);
    const context = vm.createContext({ config: { depthFallback: true } });
    vm.runInContext(source.slice(begin, end), context);
    assert.equal(vm.runInContext("optional({features: new Set(['depth32float-stencil8'])}).includes('depth32float-stencil8')", context), true);
    assert.equal(vm.runInContext("optional({features: new Set()}).includes('depth32float-stencil8')", context), false);
});

test('web loader reports shader counts without repeating unchanged progress', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf("    const loader = document.getElementById('tide-loading');");
    const end = source.indexOf('\n    // A program that ended', begin);
    assert.ok(begin >= 0 && end > begin);
    const text = {}, bar = { classList: { toggle() {} }, firstElementChild: { style: {} } };
    const events = [];
    const progress = vm.runInNewContext(`(() => { ${source.slice(begin, end)}; return progress; })()`, {
        document: { getElementById: () => ({
            querySelector: id => id === '#tide-loading-text' ? text : bar,
            classList: { add() {} }, remove() {},
        }) },
        config: { onProgress: event => events.push(event) }, printErr() {}, setTimeout() {},
    });
    progress('shaders', 2, 8);
    assert.equal(text.textContent, 'Compiling shaders 2 / 8');
    assert.equal(bar.firstElementChild.style.width, '25%');
    progress('shaders', 2, 8);
    assert.equal(events.length, 1, 'unchanged counts do not keep announcing a status');
    progress('shaders', 5, 8);
    assert.equal(text.textContent, 'Compiling shaders 5 / 8');
    progress('start');
    assert.equal(text.textContent, 'Starting');
    progress('done');
    progress('shaders', 0, 3);
    assert.equal(events.at(-1).stage, 'done', 'later pipelines do not reopen initial loading');
});

test('web pages keep the canvas unseen until the first whole frame, and fade it in only on their own', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('    // The game is unseen until its first whole frame');
    const end = source.indexOf('    config.start = () =>', begin);
    assert.ok(begin >= 0 && end > begin);
    const run = (loader, embedded, search) => {
        const canvas = { style: {} };
        const reveal = vm.runInNewContext(`(() => { ${source.slice(begin, end)}; return reveal; })()`, {
            canvas, loader, config: { embedded }, address: new URLSearchParams(search),
        });
        return { canvas, reveal };
    };
    const own = run({ style: {} }, undefined, '');
    assert.equal(own.canvas.style.opacity, '0', 'unseen while the first frame is being made');
    own.reveal();
    assert.equal(own.canvas.style.opacity, '');
    assert.equal(own.canvas.style.transition, 'opacity .3s', 'a page of its own fades it in where its loader was');
    for (const [loader, embedded, search] of [[{ style: {} }, true, ''], [{ style: {} }, undefined, '?embedded'], [null, undefined, '']]) {
        const framed = run(loader, embedded, search);
        assert.equal(framed.canvas.style.opacity, '0');
        framed.reveal();
        assert.equal(framed.canvas.style.opacity, '');
        assert.equal(framed.canvas.style.transition, undefined, 'at once in a frame, or with no loader to go with');
    }
    const loader = { style: {} };
    run(loader, undefined, '').reveal();
    assert.equal(loader.style.transition, 'none', 'the loader goes at once: none of its words over the game');
    // Presses: heard before anything drew (a program that never draws takes them all), held back from the first draw
    // until the game is shown, and heard again from then
    const gate = vm.runInNewContext(`(() => { ${source.slice(begin, end)}; return { reveal, unseen, drew: () => { drawnOnce = true; } }; })()`, {
        canvas: { style: {} }, loader: null, config: {}, address: new URLSearchParams(''),
    });
    assert.equal(gate.unseen(), false, 'a program that has drawn nothing takes a press');
    gate.drew();
    assert.equal(gate.unseen(), true, "one that drew, and isn't shown yet, takes none");
    assert.equal(gate.unseen({ isTrusted: true }), true, "...from the player");
    assert.equal(gate.unseen({ isTrusted: false }), false, "but what the page's own script sends is heard");
    gate.reveal();
    assert.equal(gate.unseen(), false, 'shown, it takes them again');
});

test('docs embeds relay shader progress and restore the page callback', async () => {
    const source = await readFile(resolve(root, 'docs/src/lib/examples.ts'), 'utf8');
    const begin = source.indexOf('        async function show(');
    const end = source.indexOf('\n        // The code of the room', begin);
    assert.ok(begin >= 0 && end > begin);
    const messages = [], shown = [];
    const show = vm.runInNewContext(`(() => {
        ${source.slice(begin, end).replace('player: number, page: GamePage, current: AbortController', 'player, page, current')
            .replace('page.start!()', 'page.start()')}
        return show;
    })()`, { pair: false, say: message => messages.push(message),
        frames: [{ classList: { add: value => shown.push(value) } }] });
    let finish;
    const previousEvents = [];
    const previous = event => previousEvents.push(event);
    const page = { onProgress: previous, start: () => new Promise(resolve => { finish = resolve; }) };
    const current = new AbortController();
    const running = show(0, page, current);
    page.onProgress({ stage: 'shaders', loaded: 3, total: 9 });
    assert.equal(messages.at(-1), 'Compiling shaders 3 / 9…');
    assert.equal(previousEvents.length, 1);
    assert.equal(shown.length, 0);
    current.abort();
    page.onProgress({ stage: 'shaders', loaded: 6, total: 9 });
    assert.equal(messages.length, 1, 'a stopped example cannot overwrite its replacement status');
    finish();
    await running;
    assert.equal(page.onProgress, previous);
    assert.equal(shown.length, 0, 'a stopped frame stays hidden');
});

test('page stats query reaches WASI argv once and preserves other launch options', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('    const words = [...(config.arguments || [])];');
    const end = source.indexOf('\n    // `Tide.wait`', begin);
    assert.ok(begin >= 0 && end > begin, 'the production argument assembly is present');
    const block = source.slice(begin, end);
    const args = (search, configured = []) => {
        const config = { arguments: [...configured] };
        const encoded = vm.runInNewContext(`(() => { ${block}\nreturn args; })()`, {
            config, location: { search }, URLSearchParams, encoder: new TextEncoder(),
        });
        assert.deepEqual(config.arguments, configured, 'page-owned arguments remain unchanged');
        return Array.from(encoded, bytes => {
            assert.equal(bytes[bytes.length - 1], 0, 'each WASI argument is NUL terminated');
            return Buffer.from(bytes).subarray(0, bytes.length - 1).toString('utf8');
        });
    };
    assert.deepEqual(args(''), ['program']);
    assert.deepEqual(args('?statistics'), ['program'], 'an unrelated query does not enable stats');
    assert.deepEqual(args('?stats'), ['program', '--stats']);
    assert.deepEqual(args('?stats&stats'), ['program', '--stats'], 'repeated query keys add one flag');
    assert.deepEqual(args('?stats', ['--stats']), ['program', '--stats'], 'an explicit page argument is not duplicated');
    assert.deepEqual(args('?stats&debug-views&join=K7QF2M%2F0'),
        ['program', '--debug-views', '--stats', '--join', 'K7QF2M/0']);
    assert.deepEqual(args('?stats&host', ['--join', 'CUSTOM/0']),
        ['program', '--join', 'CUSTOM/0', '--stats'], 'stats coexist with the page-owned match selection');
});

test('checked-in runtime matches sources without loading minifier dependencies', () => {
    const result = run('cmake/web_runtime.mjs', ['--check']);
    assert.equal(result.status, 0, result.stderr);
    assert.match(release, /MIT License/);
    assert.match(release, /Copyright \(c\) 2026 Arjun Barrett/);
    assert.doesNotMatch(release, /<tide run>|EventSource|\/__tide\/build/);
});

test('WebGPU uploads use bounded views of large WASM heaps and only copy when shared writes are rejected', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('    let sharedWrites = null;');
    const end = source.indexOf('\n    // What every pipeline', begin);
    assert.ok(begin >= 0 && end > begin);
    for (const mode of ['ordinary', 'shared', 'shared-copy']) {
        const shared = mode !== 'ordinary';
        const memory = new WebAssembly.Memory({ initial: 32769, maximum: 65536, shared });
        let probes = 0, destroyed = 0;
        const upload = vm.runInNewContext(`(() => {
            ${source.slice(begin, end)}
            return memoryBytes;
        })()`, {
            memory, ArrayBuffer, Uint8Array,
            // Used by the old helper: the regression must reject its whole-heap view.
            u8: () => new Uint8Array(memory.buffer),
            GPUBufferUsage: { COPY_DST: 8 },
            device: {
                createBuffer: () => ({ destroy() { destroyed++; } }),
                queue: {
                    writeBuffer(buffer, offset, data, dataOffset, size) {
                        probes++;
                        assert.equal(data.byteLength, 4, 'the capability probe must also be bounded');
                        assert.equal(dataOffset, 0);
                        assert.equal(size, 4);
                        if (mode === 'shared-copy') throw new TypeError('shared writes unsupported');
                    },
                },
            },
        });
        const check = address => {
            const expected = Uint8Array.from([17, 29, 43, 59, 71, 89, 101, 127]);
            new Uint8Array(memory.buffer, address, expected.length).set(expected);
            // Imports carry an i32, so upper-half pointers arrive negative.
            const [data, offset] = upload(address | 0, expected.length);
            assert.equal(data.byteLength, expected.length);
            assert.equal(offset, 0);
            assert.deepEqual(Array.from(data), Array.from(expected));
            if (mode === 'shared-copy') {
                assert.ok(data.buffer instanceof ArrayBuffer);
                assert.notEqual(data.buffer, memory.buffer);
            } else {
                assert.equal(data.buffer, memory.buffer, 'supported uploads must not copy bytes');
                assert.equal(data.byteOffset, address);
            }
            new Uint8Array(memory.buffer, address, 1)[0] = 211;
            assert.equal(data[0], mode === 'shared-copy' ? expected[0] : 211);
        };
        for (const address of [32, 0x7ffffffc, 0x80000010]) check(address);
        memory.grow(1);
        check(memory.buffer.byteLength - 8);
        assert.equal(probes, shared ? 1 : 0, 'shared support is checked only once');
        assert.equal(destroyed, probes, 'the probe buffer is freed on either outcome');
    }
});

const numericReadBindings = {
    READ_NUMBER: 9, READ_INT: 10, READ_NUMBER_VOLUME: 11, READ_INT_VOLUME: 12, READ_NUMBER_ARRAY: 13, READ_INT_ARRAY: 14,
    numericVolume: read => read === 11 || read === 12,
    numericArray: read => read === 13 || read === 14,
    integerImage: read => read === 10 || read === 12 || read === 14,
};

test('WebGPU preserves every read kind in high texture slots and builds matching layouts', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_slot:', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    assert.ok(begin >= 0 && end > begin && layoutBegin >= 0 && layoutEnd > layoutBegin);
    const method = source.slice(begin, end);
    for (let highSlot = 8; highSlot < 16; highSlot++) {
        for (let kind = 0; kind < 5; kind++) {
            const wanted = Array.from({ length: 16 }, (_, i) => i % 5);
            wanted[highSlot] = kind;
            let low = 0, high = 0;
            wanted.forEach((read, i) => {
                if (i < 8) low |= read << (3 * i);
                else high |= read << (3 * (i - 8));
            });
            let entries;
            const sandbox = {
                low, high, string: () => '', stencilTests: ['always'], stencilOps: ['keep'],
                colorFormats: () => [], samplesOf: () => 1, layouts: new Map(),
                READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7, ...numericReadBindings, STORAGE_BINDING: 33, MAX_STORAGE: 4,
                readsDepth: read => read === 1 || read === 2,
                ownSamplers: reads => reads.map(read => read === 5 ? 4 : read === 6 ? 0 : read === 7 ? 1 : read),
                GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
                device: {
                    createBindGroupLayout: desc => { entries = desc.entries; return {}; },
                    createPipelineLayout: () => ({}),
                },
            };
            const reads = vm.runInNewContext(`(() => {
                let building;
                const backend = { ${method} };
                backend.gpu_pipeline_begin(0, 0, 0, 16, low, high, 0, 0, 0, 0, 1, 0, 0);
                ${source.slice(layoutBegin, layoutEnd)}
                layoutFor(building.reads, building.samplers);
                return building.reads;
            })()`, sandbox);
            assert.deepEqual(Array.from(reads), wanted);
            // The uniforms, every texture, and a sampler for each that isn't loaded
            assert.equal(entries.length, 1 + 16 + wanted.filter(read => read !== 4).length);
            const texture = entries.find(e => e.binding === 1 + 2 * highSlot);
            const sampler = entries.find(e => e.binding === 2 + 2 * highSlot);
            assert.equal(texture.texture.sampleType, ['float', 'depth', 'depth', 'float', 'sint'][kind]);
            assert.equal(texture.texture.viewDimension, kind === 3 ? 'cube' : undefined);
            if (kind === 4) assert.equal(sampler, undefined, 'ints are loaded, through no sampler');
            else assert.equal(sampler.sampler.type, kind === 2 ? 'comparison' : kind === 1 ? 'non-filtering' : 'filtering');
        }
    }
});

test('WebGPU samplers apart from textures: one texture read two ways, textures read alike sharing one', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_slot:', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    assert.ok(begin >= 0 && end > begin && layoutBegin >= 0 && layoutEnd > layoutBegin);
    const method = source.slice(begin, end);
    const made = [];
    const sandbox = {
        string: () => '', stencilTests: ['always'], stencilOps: ['keep'], colorFormats: () => [], samplesOf: () => 1,
        layouts: new Map(), READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7, ...numericReadBindings, STORAGE_BINDING: 33, MAX_STORAGE: 4,
        MAX_TEXTURES: 16, readsDepth: read => read === 1 || read === 2,
        ownSamplers: reads => reads.map(read => read === 5 ? 4 : read === 6 ? 0 : read === 7 ? 1 : read),
        GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
        device: {
            createBindGroupLayout: desc => { made.push(desc.entries); return {}; },
            createPipelineLayout: () => ({}),
        },
    };
    // 16 textures: 13 colors, a list, a depth and a cube. Samplers apart: one for the 13 colors, two for the depth (read
    // and compared), the cube's, and two more colors
    const reads = Array.from({ length: 16 }, (_, i) => i < 13 ? 0 : i === 13 ? 4 : i === 14 ? 1 : 3);
    const samplerReads = [0, 1, 2, 3, 0, 0];
    let readsLow = 0, readsHigh = 0, low = 0;
    reads.forEach((r, i) => { if (i < 8) readsLow |= r << (3 * i); else readsHigh |= r << (3 * (i - 8)); });
    samplerReads.forEach((r, j) => { low |= r << (3 * j); });
    const result = vm.runInNewContext(`(() => {
        let building;
        const backend = { ${method} };
        ${source.slice(layoutBegin, layoutEnd)}
        backend.gpu_pipeline_begin(0, 0, 0, 16, ${readsLow}, ${readsHigh}, 0, 0, 0, 0, 1, 0, 0);
        backend.gpu_pipeline_samplers(6, ${low >>> 0}, 0);
        const apart = layoutFor(building.reads, building.samplers);
        const samplers = Array.from(building.samplers);
        backend.gpu_pipeline_begin(0, 0, 0, 16, ${readsLow}, ${readsHigh}, 0, 0, 0, 0, 1, 0, 0);
        const own = layoutFor(building.reads, building.samplers);
        return { samplers, ownSamplers: Array.from(building.samplers), apart: apart.key, own: own.key };
    })()`, sandbox);
    assert.deepEqual(Array.from(result.samplers), samplerReads);
    assert.deepEqual(Array.from(result.ownSamplers), Array.from(reads), 'each sampled texture its own, unless the pipeline says');
    assert.notEqual(result.apart, result.own);
    assert.equal(made.length, 2);
    const [apart, own] = made;
    assert.deepEqual(Array.from(apart.filter(e => e.sampler), e => [e.binding, e.sampler.type]),
        [[2, 'filtering'], [4, 'non-filtering'], [6, 'comparison'], [8, 'filtering'], [10, 'filtering'], [12, 'filtering']]);
    assert.equal(apart.filter(e => e.texture).length, 16);
    assert.equal(own.filter(e => e.sampler).length, 15, 'the list has none');
});

test('WebGPU storage buffers get explicit layouts at binding 33 on, read-only outside compute', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_end()', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    assert.ok(begin >= 0 && end > begin && layoutBegin >= 0 && layoutEnd > layoutBegin);
    const method = source.slice(begin, end);
    const layoutsMade = [];
    const sandbox = {
        string: () => '', stencilTests: ['always'], stencilOps: ['keep'], colorFormats: () => [], samplesOf: () => 1,
        layouts: new Map(), READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7, ...numericReadBindings, STORAGE_BINDING: 33, MAX_STORAGE: 4,
        readsDepth: read => read === 1 || read === 2, ownSamplers: reads => reads.map(read => read === 5 ? 4 : read === 6 ? 0 : read === 7 ? 1 : read),
        GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
        device: {
            createBindGroupLayout: desc => { layoutsMade.push(desc.entries); return {}; },
            createPipelineLayout: () => ({}),
        },
    };
    const made = vm.runInNewContext(`(() => {
        let building;
        const backend = { ${method} };
        ${source.slice(layoutBegin, layoutEnd)}
        const made = [];
        for (const [count, writes, compute] of [[0, 0, 0], [3, 0b111, 0], [7, 0b1000101, 1], [0, 0, 1]]) {
            backend.gpu_pipeline_begin(0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0);
            if (count || compute) backend.gpu_pipeline_storage(count, writes, compute);
            made.push({ storage: building.storage, compute: building.compute,
                key: layoutFor(building.reads, building.samplers, building.storage, building.compute).key });
        }
        return made;
    })()`, sandbox);
    // Past MAX_STORAGE (4: GPU lists are ranges of two pools) a pipeline binds the first 4
    assert.deepEqual(Array.from(made, m => m.storage), ['', 'rrr', 'wrwr', '']);
    assert.deepEqual(Array.from(made, m => m.key), ['0/0', '0/0|rrr', '0/0|wrwr|compute', '0/0||compute']);
    assert.equal(layoutsMade.length, 4);
    const [plain, render, compute, bare] = layoutsMade;
    assert.equal(plain.length, 3, 'a pipeline without storage is laid out as before');
    assert.ok(plain.every(e => e.visibility === 3));
    // A render pipeline's storage is read by both its stages, whatever writes say: only compute writes
    assert.deepEqual(Array.from(render).filter(e => e.buffer && e.binding >= 33).map(e => [e.binding, e.buffer.type, e.visibility]),
        [[33, 'read-only-storage', 3], [34, 'read-only-storage', 3], [35, 'read-only-storage', 3]]);
    assert.deepEqual(Array.from(compute).filter(e => e.buffer && e.binding >= 33).map(e => [e.binding, e.buffer.type]),
        [[33, 'storage'], [34, 'read-only-storage'], [35, 'storage'], [36, 'read-only-storage']]);
    assert.ok(compute.every(e => e.visibility === 4), 'a compute pipeline binds everything to its compute stage');
    assert.equal(bare.length, 3);
    assert.ok(bare.every(e => e.visibility === 4));
});

test('synchronous release decoder preserves bytes and checks gzip corruption', () => {
    for (const input of [Buffer.alloc(0), Buffer.from('a'), Buffer.alloc(32768, 42),
        Buffer.from(Array.from({ length: 65537 }, (_, i) => (i * 17 + (i >>> 7)) & 255))]) {
        for (const level of [0, 1, 9]) {
            const gzip = gzipSync(input, { level });
            assert.deepEqual(Buffer.from(context.TideInflate.gunzip(gzip)), input);
            const wrongCRC = Buffer.from(gzip);
            wrongCRC[wrongCRC.length - 8] ^= 1;
            assert.throws(() => context.TideInflate.gunzip(wrongCRC), /checksum/);
            const wrongSize = Buffer.from(gzip);
            wrongSize.writeUInt32LE(input.length + 1, wrongSize.length - 4);
            assert.throws(() => context.TideInflate.gunzip(wrongSize), /length/);
            assert.throws(() => context.TideInflate.gunzip(gzip.subarray(0, 9)), /truncated/);
        }
    }
    const malformed = Buffer.alloc(18);
    malformed[0] = 31;
    malformed[1] = 139;
    assert.throws(() => context.TideInflate.gunzip(malformed), /gzip/);
});

test('page generation leaves debug payloads raw and compresses profitable release payloads', async () => {
    const base = resolve(root, 'build/web-runtime-tests');
    await mkdir(base, { recursive: true });
    const work = await mkdtemp(join(base, 'page-'));
    // Every removal is restricted to the fresh directory this test created.
    assert.equal(dirname(work), base);
    assert.ok(basename(work).startsWith('page-'));
    try {
        const wasm = Buffer.concat([Buffer.from([0, 97, 115, 109, 1, 0, 0, 0]), Buffer.alloc(4096, 23)]);
        const pack = Buffer.alloc(4096, 91);
        await writeFile(join(work, 'game.wasm'), wasm);
        await writeFile(join(work, 'game.pack'), pack);
        await writeFile(join(work, 'shell.html'), '<html><body>{{{ SCRIPT }}}</body></html>');
        for (const optimized of [false, true]) {
            const result = run('cmake/web_page.mjs', [join(work, 'game.wasm'), join(work, 'shell.html'),
                resolve(root, optimized ? 'platform/web/tide.release.js' : 'platform/web/tide.js'),
                join(work, 'game.html'), join(work, 'game.pack'), ...(optimized ? ['--release'] : [])]);
            assert.equal(result.status, 0, result.stderr);
            const page = await readFile(join(work, 'game.html'), 'utf8');
            for (const [name, expected] of [['TIDE_PROGRAM', wasm], ['TIDE_PACK', pack]]) {
                const encoded = page.match(new RegExp(`const ${name} = "([^"]+)";`));
                assert.ok(encoded);
                const bytes = Buffer.from(encoded[1], 'base64');
                assert.equal(bytes[0] === 31 && bytes[1] === 139, optimized);
                assert.deepEqual(optimized ? gunzipSync(bytes) : bytes, expected);
            }
            assert.equal(page.includes('MIT License'), optimized);
            assert.doesNotMatch(page, /<tide run>|\/__tide\/build/);
        }
        // An incompressible small payload stays raw, even in a release page.
        const small = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0]);
        await writeFile(join(work, 'game.wasm'), small);
        const result = run('cmake/web_page.mjs', [join(work, 'game.wasm'), join(work, 'shell.html'),
            resolve(root, 'platform/web/tide.release.js'), join(work, 'small.html'), '--release']);
        assert.equal(result.status, 0, result.stderr);
        const page = await readFile(join(work, 'small.html'), 'utf8');
        assert.deepEqual(Buffer.from(page.match(/const TIDE_PROGRAM = "([^"]+)";/)[1], 'base64'), small);
        assert.doesNotMatch(page, /const TIDE_PACK/);
    } finally {
        await rm(work, { recursive: true, force: true });
    }
});

test('WebGPU arrays: a layout reads them as 2d-array textures, through a color\'s sampler or a depth\'s', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_slot:', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    assert.ok(begin >= 0 && end > begin && layoutBegin >= 0 && layoutEnd > layoutBegin);
    const method = source.slice(begin, end);
    const made = [];
    const sandbox = {
        string: () => '', stencilTests: ['always'], stencilOps: ['keep'], colorFormats: () => [], samplesOf: () => 1,
        layouts: new Map(), READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7, ...numericReadBindings,
        STORAGE_BINDING: 33, MAX_STORAGE: 7, MAX_TEXTURES: 16,
        readsDepth: read => read === 1 || read === 2 || read === 5 || read === 7,
        ownSamplers: reads => reads.map(read => read === 5 ? 4 : read === 6 ? 0 : read === 7 ? 1 : read),
        GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
        device: {
            createBindGroupLayout: desc => { made.push(desc.entries); return {}; },
            createPipelineLayout: () => ({}),
        },
    };
    // A color array, then a depth array read as a number (its own sampler) and compared (sampler 2, apart)
    const result = vm.runInNewContext(`(() => {
        let building;
        const backend = { ${method} };
        ${source.slice(layoutBegin, layoutEnd)}
        backend.gpu_pipeline_begin(0, 0, 0, 2, ${6 | 7 << 3}, 0, 0, 0, 0, 0, 1, 0, 0);
        const own = Array.from(building.samplers);
        backend.gpu_pipeline_samplers(3, ${0 | 1 << 3 | 2 << 6}, 0);
        layoutFor(building.reads, building.samplers);
        return own;
    })()`, sandbox);
    assert.deepEqual(Array.from(result), [0, 1], 'an array is read through a color\'s sampler, its depth a depth\'s');
    const [entries] = made;
    const textures = Array.from(entries.filter(e => e.texture), e => [e.binding, e.texture.sampleType, e.texture.viewDimension]);
    assert.deepEqual(textures, [[1, 'float', '2d-array'], [3, 'depth', '2d-array']]);
    assert.deepEqual(Array.from(entries.filter(e => e.sampler), e => [e.binding, e.sampler.type]),
        [[2, 'filtering'], [4, 'non-filtering'], [6, 'comparison']]);
});


test('WebGPU volumes and write-only images keep their dimension, format and binding without a sampler', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_slot:', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    const snapshots = [];
    const sandbox = {
        string: () => '', stencilTests: ['always'], stencilOps: ['keep'], colorFormats: () => [], samplesOf: () => 1,
        layouts: new Map(), READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7, ...numericReadBindings,
        STORAGE_BINDING: 33, MAX_STORAGE: 4, readsDepth: read => read === 1 || read === 2,
        ownSamplers: reads => reads.map(read => read === 5 ? 4 : read === 6 || read === 8 ? 0 : read === 7 ? 1 : read),
        GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
        device: { createBindGroupLayout: desc => { snapshots.push(desc.entries); return {}; }, createPipelineLayout: () => ({}) },
    };
    const keys = vm.runInNewContext(`(() => {
        let building;
        const backend = { ${source.slice(begin, end)} };
        ${source.slice(layoutBegin, layoutEnd)}
        const keys = [];
        for (const read of [0, 8]) for (const format of [0, 4, 5, 6, 7]) {
            backend.gpu_pipeline_begin(0, 0, 16, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0);
            backend.gpu_pipeline_image_read(0, read);
            backend.gpu_pipeline_images(1, format, 0);
            keys.push(layoutFor(building.reads, building.samplers, '', true, building.imageWrites, building.imageFormats).key);
        }
        backend.gpu_pipeline_begin(0, 0, 16, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0);
        backend.gpu_pipeline_image_read(0, 8);
        layoutFor(building.reads, building.samplers);
        return keys;
    })()`, sandbox);
    assert.equal(new Set(keys).size, 10, 'dimension and storage format are part of the layout key');
    const formats = ['rgba8unorm', 'rgba16float', 'r32float', 'rgba32float', 'r32sint'];
    snapshots.slice(0, 10).forEach((entries, index) => {
        assert.equal(entries.length, 2, 'uniforms and one image, no sampler');
        const image = entries.find(entry => entry.binding === 1);
        assert.equal(image.storageTexture.access, 'write-only');
        assert.equal(image.storageTexture.format, formats[index % 5]);
        assert.equal(image.storageTexture.viewDimension, index < 5 ? '2d' : '3d');
        assert.equal(image.visibility, 4);
    });
    const sampled = snapshots[10];
    assert.equal(sampled.find(entry => entry.binding === 1).texture.viewDimension, '3d');
    assert.equal(sampled.find(entry => entry.binding === 2).sampler.type, 'filtering');
});

test('WebGPU volume limits, pending uploads and allocation errors stay bounded and private', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_volume(');
    const end = source.indexOf('        gpu_array_depth(', begin);
    const textures = [], writes = [], reads = [], scopes = [];
    const table = [];
    const sourceBytes = Uint8Array.from({ length: 128 }, (_, i) => i);
    let failAllocation = false;
    const sandbox = {
        GPUTextureUsage: { TEXTURE_BINDING: 1, COPY_DST: 2, COPY_SRC: 4, STORAGE_BINDING: 8 },
        gpuTables: { texture: table }, gpuAdd: (kind, value) => { table.push(value); return table.length - 1; },
        memoryBytes: (ptr, size) => { reads.push([ptr, size]); return [sourceBytes, ptr]; },
        device: { limits: { maxTextureDimension3D: 2048 },
            pushErrorScope: kind => scopes.push(kind),
            popErrorScope: () => Promise.resolve(failAllocation ? { message: 'out of memory' } : null),
            createTexture: desc => { textures.push(desc); return { createView: view => view }; },
            queue: { writeTexture: (...args) => writes.push(args) } },
    };
    const backend = vm.runInNewContext(`(() => {
        const backend = { ${source.slice(begin, end)} };
        for (const sizes of [[-1, 2, 2], [0, 1, 1], [2147483647, 2147483647, 2147483647], [2048, 2048, 2048]]) {
            if (backend.gpu_volume(0, ...sizes) !== 0) throw Error('invalid volume allocated');
        }
        const volume = backend.gpu_volume(0, 2, 2, 2);
        if (backend.gpu_texture_status(volume) !== 0) throw Error('pending allocation exposed');
        backend.gpu_volume_write(volume, 64, 1, 1, 1, 1, 1, 1);
        backend.gpu_volume_write(volume, 64, -1, 0, 0, 1, 1, 1);
        backend.gpu_volume_write(volume, 64, 0, 0, 2147483647, 1, 1, 1);
        backend.gpu_volume_write(volume, 64, 0, 0, 0, 3, 1, 1);
        return backend;
    })()`, sandbox);
    assert.equal(textures.length, 1);
    assert.equal(textures[0].dimension, '3d');
    assert.deepEqual(Array.from(textures[0].size), [2, 2, 2]);
    assert.equal(textures[0].usage, 15);
    assert.deepEqual(reads, [[92, 4]], 'whole source: z * 16 + y * 8 + x * 4');
    assert.equal(writes.length, 0, 'no upload into an unvalidated allocation');
    sourceBytes.fill(0); // What the game does next cannot change the pending copy.
    await new Promise(setImmediate);
    assert.equal(backend.gpu_texture_status(0), 1);
    assert.equal(writes.length, 1);
    assert.deepEqual(Array.from(writes[0][0].origin), [1, 1, 1]);
    assert.deepEqual(Array.from(writes[0][1]), [92, 93, 94, 95]);
    assert.equal(writes[0][2].bytesPerRow, 4, 'pending copy packs only the requested box');
    assert.equal(writes[0][2].rowsPerImage, 1);
    assert.deepEqual(Array.from(writes[0][3]), [1, 1, 1]);
    backend.gpu_volume_write(0, 64, 1, 1, 1, 1, 1, 1);
    assert.equal(writes[1][2].bytesPerRow, 8, 'a ready image reads the whole-volume row stride directly');
    assert.equal(writes[1][2].rowsPerImage, 2);
    failAllocation = true;
    const failed = backend.gpu_volume(0, 2, 2, 2);
    backend.gpu_volume_write(failed, 64, 0, 0, 0, 1, 1, 1);
    assert.equal(backend.gpu_texture_status(failed), 0);
    await new Promise(setImmediate);
    assert.equal(backend.gpu_texture_status(failed), -1, 'OOM is a failed image, never an exposed invalid view');
    assert.equal(writes.length, 2, 'failed allocations discard pending writes');
    backend.gpu_volume_write(failed, 64, 0, 0, 0, 1, 1, 1);
    assert.equal(writes.length, 2);
    assert.deepEqual(scopes, ['validation', 'out-of-memory', 'validation', 'out-of-memory']);
});

test('WebGPU numeric image layouts use loads without optional filtering or samplers', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_pipeline_begin(');
    const end = source.indexOf('\n        gpu_pipeline_slot:', begin);
    const layoutBegin = source.indexOf('    function layoutFor(');
    const layoutEnd = source.indexOf('\n    // A pass', layoutBegin);
    const ownBegin = source.indexOf('    const ownSamplers =');
    const ownEnd = source.indexOf(';', ownBegin) + 1;
    let entries;
    const sandbox = {
        string: () => '', stencilTests: ['always'], stencilOps: ['keep'], colorFormats: () => [], samplesOf: () => 1,
        layouts: new Map(), READ_CUBE: 3, READ_COMPARE: 2, READ_DATA: 4, READ_SAMPLES: 5, READ_ARRAY: 6, READ_DEPTH_ARRAY: 7,
        ...numericReadBindings, STORAGE_BINDING: 33, MAX_STORAGE: 4, MAX_TEXTURES: 16,
        readsDepth: read => read === 1 || read === 2 || read === 5 || read === 7,
        GPUShaderStage: { VERTEX: 1, FRAGMENT: 2, COMPUTE: 4 },
        device: { createBindGroupLayout: desc => { entries = desc.entries; return {}; }, createPipelineLayout: () => ({}) },
    };
    const result = vm.runInNewContext(`(() => {
        ${source.slice(ownBegin, ownEnd)}
        let building;
        const backend = { ${source.slice(begin, end)} };
        ${source.slice(layoutBegin, layoutEnd)}
        backend.gpu_pipeline_begin(0, 0, 16, 6, 0, 0, 0, 0, 0, 0, 1, 0, 0);
        [9, 10, 11, 12, 13, 14].forEach((read, slot) => backend.gpu_pipeline_image_read(slot, read));
        backend.gpu_pipeline_numbers(5);
        layoutFor(building.reads, building.samplers);
        return building.numericOutputs;
    })()`, sandbox);
    assert.equal(result, 5);
    assert.equal(entries.length, 7, 'one uniform and six images, no sampler');
    assert.deepEqual(Array.from(entries.filter(e => e.texture), e => [e.texture.sampleType, e.texture.viewDimension]),
        [['unfilterable-float', undefined], ['sint', undefined], ['unfilterable-float', '3d'], ['sint', '3d'],
         ['unfilterable-float', '2d-array'], ['sint', '2d-array']]);
});

test('WebGPU numeric uploaded textures retain their format and row byte count', async () => {
    const source = await readFile(resolve(root, 'platform/web/tide.js'), 'utf8');
    const begin = source.indexOf('        gpu_texture(format,');
    const end = source.indexOf('        gpu_texture_write(id,', begin);
    const descriptors = [], images = [];
    const sandbox = { GPUTextureUsage: { TEXTURE_BINDING: 1, COPY_DST: 2, COPY_SRC: 4 },
        device: { createTexture: desc => { descriptors.push(desc); return { createView: () => ({}) }; } },
        gpuAdd: (kind, image) => { images.push(image); return images.length; } };
    vm.runInNewContext(`(() => {
        const platform = { ${source.slice(begin, end)} };
        for (let format = 4; format <= 7; format++) platform.gpu_texture(format, 3, 2, 0);
    })()`, sandbox);
    assert.deepEqual(descriptors.map(d => d.format), ['rgba16float', 'r32float', 'rgba32float', 'r32sint']);
    assert.deepEqual(images.map(t => t.row), [24, 12, 48, 12]);
});
