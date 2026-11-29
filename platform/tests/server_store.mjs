// A sharded world's dedicated server whose match uses the store (Storage.Save, await Storage.Load), with
// --shard-journal: the store is the journal folder's own `store`, so the folder is all of the world; what the
// world's start and its ticks saved is there once the server has stopped, and again after a server killed
// outright once its saves were on the disk, with them removed, has gone on from its journal.
import { spawn } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { once } from 'node:events';
import { existsSync, mkdirSync, mkdtempSync, readdirSync, rmSync, statSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const [serverPath] = process.argv.slice(2);
const folder = mkdtempSync(join(tmpdir(), 'tide-shard-store-'));
const env = { ...process.env, TIDE_HIDDEN: '1' };
const socket = createSocket('udp4');
socket.bind(0, '127.0.0.1');
await once(socket, 'listening');
const port = socket.address().port;
await new Promise(resolve => socket.close(resolve));

let current = null;
let timedOut = null;
function serve(frames) {
  const server = spawn(serverPath, ['--anonymous', '--udp-only', '--port', String(port), '--frames', String(frames),
    '--shards', '2', '--shard-width', '40', '--shard-journal', folder], { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'], env });
  let output = '';
  server.stderr.on('data', chunk => { output += chunk; });
  const deadline = setTimeout(() => {
    timedOut = new Error(`the server didn't end within a minute: ${output}`);
    server.kill('SIGKILL');
  }, 60000);
  server.once('close', () => clearTimeout(deadline));
  return current = { server, output: () => output, ended: once(server, 'close') };
}

// What the world saved: its start's key, and each mover's, of its id + 1 bytes. The first that's missing, or nothing.
function missing() {
  const kept = join(folder, 'store', 'Tide', 'store');
  const size = name => existsSync(join(kept, name)) ? statSync(join(kept, name)).size : -1;
  if (size('started.bin') !== 4) return `the start's save isn't in ${kept}: ${existsSync(kept) ? readdirSync(kept) : 'no folder'}`;
  for (let id = 0; id < 8; id++) {
    if (size(join('mover', `${id}.bin`)) !== id + 1)
      return `mover ${id}'s save isn't in ${kept}: ${existsSync(join(kept, 'mover')) ? readdirSync(join(kept, 'mover')) : 'no folder'}`;
  }
  return null;
}

function checkStore(when) {
  const gone = missing();
  if (gone) throw new Error(`${when}: ${gone}`);
}

try {
  // A run that stops by itself: everything it saved is in the folder, and the world is sealed there
  const first = serve(300);
  const [code] = await first.ended;
  if (timedOut) throw timedOut;
  if (code !== 0 || !first.output().includes('is sealed in')) throw new Error(`the first run (${code}): ${first.output()}`);
  checkStore('after a run that stopped');
  if (!readdirSync(folder).includes('checkpoint')) throw new Error(`no checkpoint beside the store: ${readdirSync(folder)}`);
  // Anew, killed outright once its ticks have saved (their records kept, as the store hears of a tick only then),
  // then gone on with: the saves are there after the ticks that made them are run again
  rmSync(folder, { recursive: true, force: true });
  mkdirSync(folder);
  const killed = serve(1000000);
  let running = true;
  killed.ended.then(() => { running = false; });
  while (running && missing()) await new Promise(resolve => setTimeout(resolve, 10));
  if (timedOut) throw timedOut;
  if (!running || !killed.output().includes('sharded world of 2 regions')) throw new Error(`the killed run: ${killed.output()}`);
  killed.server.kill('SIGKILL');
  await killed.ended;
  // As a crash could have kept them from the disk: the saving ticks are in the journal (its only checkpoint is the
  // start's, as the next is a minute on and nothing reshapes without --shard-most), so going on saves them again
  rmSync(join(folder, 'store', 'Tide', 'store', 'mover'), { recursive: true, force: true });
  const again = serve(200);
  const [recovered] = await again.ended;
  if (timedOut) throw timedOut;
  if (recovered !== 0 || !again.output().includes('goes on from its journal')) throw new Error(`the recovery (${recovered}): ${again.output()}`);
  checkStore('after a killed server went on');
  process.stdout.write("a sharded server kept its world's store in its journal folder\n");
} finally {
  current?.server.kill('SIGKILL');
  if (current) await Promise.allSettled([current.ended]);
  rmSync(folder, { recursive: true, force: true });
}
