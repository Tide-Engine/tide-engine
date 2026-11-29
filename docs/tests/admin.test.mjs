import assert from 'node:assert/strict';
import { once } from 'node:events';
import { createServer } from 'node:http';
import { mkdtemp, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { createAnalytics } from '../analytics.js';
import { createAdmin } from '../admin.js';
import { prototypePatterns, publicPrototypes, readPrototypes } from '../prototypes.js';

const prototypeIds = ['two-forks', 'paper-boat', 'lantern'];
const snake = (id) => id.replaceAll('-', '_');

async function site(t, options = {}) {
    const folder = await mkdtemp(path.join(os.tmpdir(), 'tide-admin-'));
    const analytics = createAnalytics({ file: path.join(folder, 'analytics.json'), knownPaths: ['/', '/guide'], now: options.now });
    const admin = createAdmin({ analytics, password: 'a-test-password', prototypes: prototypeIds, ...options });
    const server = createServer(async (req, res) => {
        try {
            const protocol = req.headers['x-forwarded-proto'] || 'http';
            const origin = `${protocol}://${req.headers.host}`;
            if (!await admin.handle(req, res, origin)) res.writeHead(200).end('protected page');
        } catch (error) { res.writeHead(500).end(error.message); }
    });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    const origin = `http://127.0.0.1:${server.address().port}`;
    t.after(async () => {
        await admin.stop();
        await new Promise((resolve) => server.close(resolve));
        await rm(folder, { recursive: true, force: true });
    });
    const get = (route, cookie) => fetch(`${origin}${route}`, { headers: cookie ? { cookie } : {}, redirect: 'manual' });
    const login = (password = 'a-test-password', extra = {}) => fetch(`${origin}/admin/login`, {
        method: 'POST', redirect: 'manual', headers: { origin, 'content-type': 'application/x-www-form-urlencoded', ...extra }, body: new URLSearchParams({ password }),
    });
    return { origin, analytics, admin, get, login };
}

test('admin page, API and SvelteKit data routes fail closed until signed in', async (t) => {
    const { get, login } = await site(t);
    for (const route of ['/admin', '/admin/__data.json', '/admin/anything', '/adm%69n', '/%61dmin/__data.json', '/admin%2fanything']) {
        const response = await get(route);
        assert.equal(response.status, 303);
        assert.equal(response.headers.get('location'), '/admin/login');
        assert.equal(response.headers.get('cache-control'), 'private, no-store');
        assert.equal(response.headers.get('x-robots-tag'), 'noindex, nofollow');
    }
    assert.equal((await get('/admin/api')).status, 401);
    const wrong = await login('wrong');
    assert.equal(wrong.status, 401);
    assert.equal(wrong.headers.get('set-cookie'), null);
    const signedIn = await login();
    assert.equal(signedIn.status, 303);
    const setCookie = signedIn.headers.get('set-cookie');
    assert.match(setCookie, /Path=\/admin; HttpOnly; SameSite=Strict; Max-Age=43200/);
    const cookie = setCookie.split(';')[0];
    assert.equal((await get('/admin', cookie)).status, 200);
    assert.equal((await get('/admin/__data.json', cookie)).status, 200);
    const data = await get('/admin/api?days=7', cookie);
    assert.equal(data.status, 200);
    assert.equal((await data.json()).days, 7);
    assert.equal((await get('/admin/api?days=999999', cookie)).status, 400);
    assert.equal((await get('/admin/api', cookie.slice(0, -1) + (cookie.endsWith('a') ? 'b' : 'a'))).status, 401);
});

test('sessions expire, password changes invalidate them, and HTTPS cookies are secure', async (t) => {
    let time = 1_800_000_000_000;
    const current = await site(t, { now: () => time });
    const response = await current.login(undefined, { 'x-forwarded-proto': 'https', origin: current.origin.replace('http:', 'https:') });
    assert.match(response.headers.get('set-cookie'), /; Secure$/);
    const cookie = response.headers.get('set-cookie').split(';')[0];
    assert.equal((await current.get('/admin/api', cookie)).status, 200);
    const changed = await site(t, { now: () => time, password: 'a-different-password' });
    assert.equal((await changed.get('/admin/api', cookie)).status, 401);
    for (const id of prototypeIds) assert.equal((await changed.get(`/prototypes/${id}/game.wasm`, cookie)).status, 200);
    time += 12 * 60 * 60 * 1000;
    assert.equal((await current.get('/admin/api', cookie)).status, 401);
    for (const id of prototypeIds) assert.equal((await current.get(`/prototypes/${id}/game.wasm`, cookie)).status, 200);
});

test('sign-in and logout reject cross-origin requests and sign-in attempts are bounded', async (t) => {
    let time = 1_800_000_000_000;
    const { origin, get, login } = await site(t, { now: () => time });
    assert.equal((await login(undefined, { origin: 'https://other.example' })).status, 403);
    const cookie = (await login()).headers.get('set-cookie').split(';')[0];
    assert.equal((await get('/admin/logout', cookie)).status, 405);
    const logout = (from) => fetch(`${origin}/admin/logout`, { method: 'POST', redirect: 'manual', headers: { origin: from, cookie } });
    assert.equal((await logout('https://other.example')).status, 403);
    const cleared = await logout(origin);
    assert.equal(cleared.status, 303);
    assert.match(cleared.headers.get('set-cookie'), /tide_admin=;.*Max-Age=0/);
    for (let i = 0; i < 5; i++) assert.equal((await login('wrong')).status, 401);
    assert.equal((await login()).status, 429);
    time += 15 * 60 * 1000;
    assert.equal((await login()).status, 303);
});

test('missing admin password refuses both page and API instead of exposing counts', async (t) => {
    const { get, login } = await site(t, { password: '' });
    assert.equal((await get('/admin')).status, 503);
    assert.equal((await get('/admin/api')).status, 503);
    assert.equal((await login('')).status, 503);
    assert.equal((await get('/admin/prototypes')).status, 503);
    assert.equal((await get('/admin/prototypes/__data.json')).status, 503);
    for (const id of prototypeIds) {
        assert.equal((await get(`/prototypes/${id}/`)).status, 200);
        assert.equal((await get(`/prototypes/${id}/game.wasm`)).status, 200);
    }
});

test('prototype files are public while the catalog and retired copies remain protected', async (t) => {
    const { get, login } = await site(t);
    const cookie = (await login()).headers.get('set-cookie').split(';')[0];
    for (const route of ['/admin/prototypes', '/admin/prototypes/', '/admin/prototypes/__data.json',
        '/adm%69n/prototypes', '/admin/prototypes/not-a-game/']) {
        const anonymous = await get(route);
        assert.equal(anonymous.status, 303, route);
        assert.match(anonymous.headers.get('location'), /^\/admin\/login\?next=/);
        assert.equal(anonymous.headers.get('cache-control'), 'private, no-store');
        assert.equal((await get(route, cookie)).status, 200);
    }
    for (const id of prototypeIds) {
        for (const file of ['', 'index.html', 'game.wasm', 'game.pack', 'sfx/steps.ogg', 'sfx/shot.wav', 'thumbnail.png']) {
            const route = `/prototypes/${id}/${file}`;
            const response = await get(route);
            assert.equal(response.status, 200, route);
            assert.equal(response.headers.get('location'), null);
            assert.equal(response.headers.get('set-cookie'), null);
            assert.notEqual(response.headers.get('cache-control'), 'private, no-store');
        }
    }
    const retired = prototypeIds.flatMap((id) => [`/samples/${id}/`, `/samples/${id}/index.html`, `/samples/${id}/game.wasm`,
        `/samples/thumbnails/${id}.png`, `/examples/${id}/sfx/radio.ogg`, `/${id}/`, `/${snake(id)}.html`, `/sample_${snake(id)}.html`,
        `/samples/${id.replace(/./, (character) => `%${character.charCodeAt(0).toString(16)}`)}/index.html`]);
    for (const route of retired) {
        for (const session of [undefined, cookie]) {
            const response = await get(route, session);
            assert.equal(response.status, 404, route);
            assert.equal(response.headers.get('cache-control'), 'private, no-store');
            assert.equal(response.headers.get('x-robots-tag'), 'noindex, nofollow');
            assert.doesNotMatch(await response.text(), /protected page/);
        }
    }
});

test('sign-in returns to the catalog while refusing external or malformed destinations', async (t) => {
    const { get, origin } = await site(t);
    const next = '/admin/prototypes?from=link';
    const form = await (await get(`/admin/login?next=${encodeURIComponent(next)}`)).text();
    assert.match(form, /name="next" value="\/admin\/prototypes\?from=link"/);
    const signIn = (value) => fetch(`${origin}/admin/login`, {
        method: 'POST', redirect: 'manual', headers: { origin, 'content-type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({ password: 'a-test-password', next: value }),
    });
    const success = await signIn(next);
    assert.equal(success.headers.get('location'), next);
    for (const value of ['https://other.example/', '//other.example/', '/admin/prototypes/../logout', '/admin\\prototypes\\game', '/admin/prototypes/game/\r\nX-Test: evil']) {
        assert.equal((await signIn(value)).headers.get('location'), '/admin');
    }
    const html = await (await get('/admin/login?next=' + encodeURIComponent('/admin/prototypes?query="<script>'))).text();
    assert.doesNotMatch(html, /<script>/);
    assert.match(html, /&quot;&lt;script&gt;/);
});

test('pageviews accept only same-origin known pages and exclude probes, bots and oversized data', async (t) => {
    const { origin, analytics } = await site(t);
    const post = (data, headers = {}) => fetch(`${origin}/analytics/pageview`, { method: 'POST', headers: {
        origin, 'content-type': 'application/json', 'user-agent': 'Mozilla/5.0 Test browser', ...headers,
    }, body: JSON.stringify(data) });
    assert.equal((await post({ path: '/guide', referrer: 'https://search.example/path?private=query' })).status, 204);
    assert.equal((await post({ path: '/', referrer: '' })).status, 204);
    assert.equal((await post({ path: '/guide' }, { origin: 'https://other.example' })).status, 403);
    for (const route of ['/admin', '/not-a-page', '/guide?secret=x', '/examples/sample/']) assert.equal((await post({ path: route })).status, 400);
    assert.equal((await post({ path: '/guide' }, { 'user-agent': 'Googlebot' })).status, 204);
    assert.equal((await post({ path: '/guide', referrer: 'x'.repeat(3000) })).status, 400);
    const data = await analytics.summary(1);
    assert.equal(data.totals.pageviews, 2);
    assert.deepEqual(data.referrers.map((item) => item.hostname).sort(), ['(direct)', 'search.example']);
});

test('relay sampling preserves last known values during failure and never invents zero', async (t) => {
    let down = false;
    const { admin, get, login } = await site(t, { relayUrl: 'http://relay.internal/admin/stats', relayToken: 'private-relay-token',
        fetch: async (url, options) => {
            assert.equal(url, 'http://relay.internal/admin/stats');
            assert.equal(options.headers.authorization, 'Bearer private-relay-token');
            if (down) throw new Error('no active relay machine');
            return Response.json({ instance: 'relay-process-one', uptimeSeconds: 100, rooms: 2, connections: 4, pendingJoins: 1, totals: { roomsCreated: 3 } });
        } });
    const cookie = (await login()).headers.get('set-cookie').split(';')[0];
    await admin.sampleRelay();
    let data = await (await get('/admin/api', cookie)).json();
    assert.equal(data.relay.status, 'online');
    assert.equal(data.relay.latest.rooms, 2);
    assert.doesNotMatch(JSON.stringify(data), /private-relay-token/);
    down = true;
    await admin.sampleRelay();
    data = await (await get('/admin/api', cookie)).json();
    assert.equal(data.relay.status, 'unavailable');
    assert.equal(data.relay.latest.rooms, 2);
    assert.equal(data.daily.at(-1).relay.samples, 1);
});

test('oversized relay snapshots are rejected before buffering arbitrary data', async (t) => {
    const { admin, get, login } = await site(t, { relayUrl: 'http://relay.internal/admin/stats', relayToken: 'token',
        fetch: async () => new Response('x'.repeat(20_000)) });
    await admin.sampleRelay();
    const cookie = (await login()).headers.get('set-cookie').split(';')[0];
    const data = await (await get('/admin/api', cookie)).json();
    assert.equal(data.relay.status, 'unavailable');
    assert.equal(data.relay.latest, null);
});

test('the catalog comes from the staged file, and without one no address is a prototype', async (t) => {
    const folder = await mkdtemp(path.join(os.tmpdir(), 'tide-catalog-'));
    t.after(() => rm(folder, { recursive: true, force: true }));
    const file = path.join(folder, 'prototypes.json');
    assert.deepEqual(readPrototypes(file), []);
    const card = { id: 'paper-boat', title: 'PAPER BOAT', kind: 'Puzzle', players: '1 player', description: 'A card.' };
    await writeFile(file, JSON.stringify([card]));
    assert.deepEqual(readPrototypes(file), [card]);
    for (const id of ['Paper', 'paper_boat', '../up', '', 'two--words', 'trailing-']) {
        await writeFile(file, JSON.stringify([{ ...card, id }]));
        assert.throws(() => readPrototypes(file), /lowercase words/, id);
    }
    await writeFile(file, JSON.stringify([{ ...card, title: undefined }]));
    assert.throws(() => readPrototypes(file), /no title/);
    // A public card is the Samples gallery's too, and may say where its source is
    const demo = { ...card, id: 'lantern', public: true, source: 'https://github.com/Tide-Engine/tide-engine/tree/dev/examples/samples/lantern' };
    await writeFile(file, JSON.stringify([card, demo, { ...card, id: 'kept-back', public: false }]));
    assert.deepEqual(publicPrototypes(file), [demo]);
    assert.equal(readPrototypes(file).length, 3);
    await writeFile(file, JSON.stringify([{ ...card, public: 'yes' }]));
    assert.throws(() => readPrototypes(file), /public must be true or false/);
    for (const source of ['http://example.org/game', 'javascript:alert(1)', 'https://example.org/a"b', 7]) {
        await writeFile(file, JSON.stringify([{ ...card, public: true, source }]));
        assert.throws(() => readPrototypes(file), /source must be an https address/, String(source));
    }
    await writeFile(file, JSON.stringify([{ ...card, source: demo.source }]));
    assert.throws(() => readPrototypes(file), /isn't public/);
    const none = prototypePatterns([]);
    assert.ok(!none.path.test('/prototypes/paper-boat/') && !none.retired.test('/samples/paper-boat/'));
    const { path: root, retired } = prototypePatterns(['paper-boat']);
    assert.ok(root.test('/prototypes/paper-boat/index.html') && !root.test('/prototypes/paper-boats/'));
    assert.ok(retired.test('/paper_boat.html') && retired.test('/samples/Paper-Boat/') && !retired.test('/paper-boats/'));
});
