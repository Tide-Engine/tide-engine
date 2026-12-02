import { spawn, spawnSync } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { once } from 'node:events';
import { mkdtempSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { createRelay } from '../../relay/relay.mjs';

const [serverPath, clientPath, mode] = process.argv.slice(2);
const room = mode === 'room' || mode === 'shards-room';
// A sharded game's server: two regions, 40 units wide, either side of x = 0
const shards = mode === 'shards' || mode === 'shards-room' ? ['--shards', '2', '--shard-width', '40'] : [];
const relay = room ? createRelay({ iceServers: [] }) : null;
if (relay) await new Promise(resolve => relay.listen(0, '127.0.0.1', resolve));
const env = { ...process.env, TIDE_HIDDEN: '1', ...(relay ? {
  TIDE_RELAY: `ws://127.0.0.1:${relay.address().port}`, TIDE_RTC_LOCAL: '1', TIDE_RTC_DEBUG: '1'
} : {}) };
const socket = createSocket('udp4');
socket.bind(0, '127.0.0.1');
await once(socket, 'listening');
const port = socket.address().port;
await new Promise(resolve => socket.close(resolve));
// The plain server keeps its matches' recordings (--record-matches), in a folder it makes: the one the client plays
// in is run again below (--replay-match), from a file whose server was stopped as it wrote it
const recorded = !room && !shards.length ? join(mkdtempSync(join(tmpdir(), 'tide-server-pack-')), 'recordings') : null;
const server = spawn(serverPath, ['--anonymous', ...(!room ? ['--udp-only'] : []), '--port', String(port), '--frames', shards.length ? '20000' : '5000', ...shards,
  ...(recorded ? ['--record-matches', recorded] : [])],
  { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'], env });
let output = '';
server.stderr.on('data', chunk => { output += chunk; });
const serverEnded = once(server, 'close');
let client = null, clientEnded = null, timedOut = false;
const deadline = setTimeout(() => {
  timedOut = true;
  server.kill();
  client?.kill();
}, shards.length ? 25000 : 15000);
try {
  await new Promise((resolve, reject) => {
    server.on('error', reject);
    server.on('exit', code => reject(new Error(`server ended before listening (${code}): ${output}`)));
    server.stderr.on('data', () => {
      if (room ? /server room [A-Z2-9]{6}/.test(output) : output.includes('dedicated server listening')) resolve();
    });
  });
  const address = room ? /server room ([A-Z2-9]{6})/.exec(output)[1] : `127.0.0.1:${port}`;
  client = spawn(clientPath, [address], { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'], env });
  clientEnded = once(client, 'close');
  let clientOutput = '';
  client.stderr.on('data', chunk => { clientOutput += chunk; });
  const [code] = await clientEnded;
  if (timedOut) throw new Error(`server/client timed out: ${clientOutput}\n${output}`);
  if (code !== 0) throw new Error(`client failed (${code}): ${clientOutput}\n${output}`);
  process.stdout.write(clientOutput);
  // The client has verified the transferred pack and twenty ticks. Stop our
  // service now instead of waiting for 5,000 real-time service iterations;
  // their duration depends on the host's timer resolution and scheduling.
  const stopped = server.kill();
  const [serverCode, signal] = await serverEnded;
  if (timedOut) throw new Error(`server/client timed out: ${clientOutput}\n${output}`);
  if (serverCode !== 0 && !(stopped && signal === 'SIGTERM'))
    throw new Error(`server failed (${serverCode}, ${signal}): ${output}`);
  if (recorded) {
    const files = readdirSync(recorded).filter(name => name.endsWith('.recording'));
    if (files.length !== 1) throw new Error(`one match was played, and ${files.length} recorded: ${files}
${output}`);
    if (!/^[0-9a-f]{16}-\d+\.recording$/.test(files[0])) throw new Error(`a recording named ${files[0]}`);
    const replay = spawnSync(serverPath, ['--replay-match', join(recorded, files[0])], { windowsHide: true, encoding: 'utf8', env });
    const ticks = Number(/: SAME: (\d+) ticks \(0 to \d+\)/.exec(replay.stdout)?.[1] ?? 0);
    // The client left once it had verified twenty ticks: the file has those at least, and each is the server's world
    if (replay.status !== 0 || ticks < 20)
      throw new Error(`the recording didn't replay the same (${replay.status}): ${replay.stdout}${replay.stderr}`);
    process.stdout.write(replay.stdout);
    // What isn't a recording is said, with another exit code
    const none = spawnSync(serverPath, ['--replay-match', join(recorded, 'none.recording')], { windowsHide: true, encoding: 'utf8', env });
    if (none.status !== 2 || !none.stdout.includes('NOT REPLAYED')) throw new Error(`a missing recording: ${none.status} ${none.stdout}`);
  }
} finally {
  clearTimeout(deadline);
  client?.kill();
  server.kill();
  await Promise.allSettled([serverEnded, ...(clientEnded ? [clientEnded] : [])]);
  if (relay) await new Promise(resolve => relay.close(resolve));
  if (recorded) rmSync(join(recorded, '..'), { recursive: true, force: true });
}
