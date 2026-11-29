// The standard host with no window (tide/run.h's --capture, --record, --frames,
// --script, --size, --scale and --seed), on capture.tide, which draws a block for each thing a
// script's input did, and for what its match rolled: the pictures a run takes
// are read back (png_read.mjs) and checked for those blocks, pixel by pixel.
//
//   node capture.mjs <tide_platform_capture> <scratch folder> [refused]
//
// Without `refused`, it runs the game, which needs a desktop session with
// Vulkan, though nothing shows on it. With it, only what a run refuses before
// it opens anything: flags and script lines that are wrong, each with a
// message that names what to fix. That needs no GPU.

import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { readGif } from './gif_read.mjs';
import { readPng } from './png_read.mjs';

const [programArg, scratchArg, mode] = process.argv.slice(2);
const program = resolve(programArg); // It runs in the scratch folder
const scratch = resolve(scratchArg);
rmSync(scratch, { recursive: true, force: true });
mkdirSync(scratch, { recursive: true });

let failures = 0;
function check(ok, what) {
    console.log(`${ok ? 'ok' : 'FAIL'}: ${what}`);
    if (!ok) failures++;
}

function run(args) {
    const ran = spawnSync(program, args, { cwd: scratch, encoding: 'utf8', timeout: 100000 });
    return { status: ran.status, out: ran.stdout || '', err: ran.stderr || '', error: ran.error };
}

function script(name, lines) {
    const path = join(scratch, name);
    writeFileSync(path, lines.join('\n') + '\n');
    return path;
}

const same = (a, b) => a[0] === b[0] && a[1] === b[1] && a[2] === b[2];
const blue = [0, 0, 255], red = [255, 0, 0], green = [0, 255, 0], white = [255, 255, 255];
const magenta = [255, 0, 255], cyan = [0, 255, 255], yellow = [255, 255, 0], black = [0, 0, 0];

if (mode === 'refused') {
    // A run that's refused says why, with exit code 2, and starts nothing
    const refused = (what, args, ...says) => {
        const ran = run(args);
        const said = says.every(text => ran.err.includes(text));
        const how = ran.status === 2 && said ? '' : `: exit ${ran.status}, "${ran.err.trim()}" ${ran.error ? ran.error.message : ''}`;
        check(ran.status === 2 && said, `${what} is refused${how}`);
    };
    const line = (text, ...says) => refused(`the line "${text}"`, ['--script', script('bad.txt', ['# A script', '', '3 key d', text])],
                                           'bad.txt:4:', ...says);
    line('5 kye d down', "'kye' isn't something a line does");
    line('5 key D down', "no key is named 'D'", "did you mean 'd'?");
    line('5 key shift', "did you mean 'leftShift'?");
    line('5 key blorp', 'no key is named', 'leftShift');
    line('5 key d sideways', "'sideways' is neither `down` nor `up`");
    line('5 key d down now', "'now' is one word too many");
    line('key d down', 'a line starts with its frame');
    line('0 key d down', 'counted from 1');
    line('2 key d down', 'frame 2 comes after frame 3');
    line('5 mouse 10', '`mouse` takes where the mouse goes');
    line('5 mouse ten 20', '`mouse` takes where the mouse goes');
    line('5 button primary', "no mouse button is named 'primary'");
    line('5 touch one down 1 2', '`touch` takes a finger');
    line('5 touch 1 down', '`touch` takes a finger');
    line('5 touch 1 press 4 4', "'press' is none of `down`, `move` and `up`");
    line('5 pad buttonsouth down', "did you mean 'buttonSouth'?");
    line('5 pad leftStick 1', 'a stick takes where');
    line('5 text', '`text` takes the characters');
    line('5 capture', '`capture` takes the file');
    line('5 capture-audio', '`capture-audio` takes the file');
    line('5 record', '`record` takes the file');
    line('5 captur-audio x.wav', "'captur-audio' isn't something a line does", 'capture-audio, record, checkpoint, sleep, leave, drop, rejoin or quit');
    line('5', 'nothing happens');
    refused('a script that is no file', ['--script', join(scratch, 'none.txt')], "can't read the script", 'none.txt');
    refused('a run nothing ends', ['--capture', 'x.png'], 'nothing ends this run', '--frames');
    refused('a script that never quits', ['--script', script('endless.txt', ['3 key d'])], 'nothing ends this run', '`quit`');
    refused('--frames with no number', ['--frames'], '--frames takes how many frames');
    refused('--interactive without a replay file', ['--interactive'], '--interactive takes a replay file');
    refused('--interactive with an unreadable output folder', ['--interactive', 'missing/replay.txt'], "can't write replay");
    refused('--interactive combined with a script', ['--interactive', 'replay.txt', '--script', 'unused.txt'],
            '--interactive takes new actions over stdin', 'omit --script');
    refused('--data-dir with no directory', ['--data-dir'], '--data-dir takes a save directory');
    refused('--data-dir with an empty directory', ['--data-dir', ''], '--data-dir takes a nonempty save directory');
    refused('--capture-audio with no file', ['--frames', '2', '--capture-audio'], '--capture-audio takes the file');
    refused('--record with no file', ['--frames', '2', '--record'], '--record takes the file');
    refused('--frames that is no number', ['--frames', 'many'], "not 'many'");
    refused('--size with one number', ['--frames', '2', '--size', '320'], '--size takes');
    refused('--scale without a run it is for', ['--scale', '2'], '--scale is for a run with no window');
    refused('--insets without a run it is for', ['--insets', '40', '0', '0', '0'], '--insets is for a run with no window');
    refused('--insets with three numbers', ['--frames', '2', '--insets', '40', '0', '0'], '--insets takes');
    refused('an inset under 0', ['--frames', '2', '--insets', '-4', '0', '0', '0'], '--insets takes');
    refused('a scale past 8', ['--frames', '2', '--scale', '9'], '--scale takes');
    refused('a picture too big', ['--frames', '2', '--size', '16000', '9000', '--scale', '2'], "more than a capture's");
    refused('--seed with no number', ['--frames', '2', '--seed'], '--seed takes the seed');
    refused('a seed that is no number', ['--frames', '2', '--seed', 'lucky'], 'from 0 to 2147483647', "not 'lucky'");
    refused('a seed past the last one', ['--frames', '2', '--seed', '2147483648'], "not '2147483648'");
    refused('a seed under 0', ['--frames', '2', '--seed', '-1'], "not '-1'");
    refused('a seed that is no whole number', ['--frames', '2', '--seed', '1.5'], "not '1.5'");
    check(!existsSync(join(scratch, 'x.png')) && !existsSync(join(scratch, 'x.wav')), 'and wrote no picture, and no audio');
    process.exit(failures ? 1 : 0);
}

// A whole run: every kind of input, three pictures and two recordings, at twice the pixels
const play = script('play.txt', [
    '# The mover at its start, and a recording from it',
    '5 capture start.png',
    '5 record part.gif',
    '10 key d down',
    '12 text K7QF2M',
    '15 record stop',
    '20 pad buttonNorth down',
    '20 pad rightStick 0 1',
    '20 pad rightTrigger 1',
    '25 scroll 0 -3',
    '',
    '# L asks for the cursor, which the mouse then turns with, and L again lets it go',
    '30 key l',
    '35 move 30 0',
    '36 move 30 0',
    '38 capture locked.png',
    '40 key l',
    '',
    '# The button: the mouse goes to it and clicks',
    '50 mouse 80 40',
    '51 button left',
    '60 touch 1 down 250 150',
    '65 touch 1 move 300 150',
    '90 key d up',
    '100 capture played.png',
    '110 touch 1 up',
    '110 pad buttonNorth up',
    '120 quit',
]);
const args = ['--script', play, '--capture', join(scratch, 'last.png'), '--record', join(scratch, 'whole.gif'), '--size', '320',
              '200', '--scale', '2'];
const ran = run(args);
check(ran.status === 0, `a run with a script ends with exit code 0${ran.status === 0 ? '' : `: ${ran.status} ${ran.error || ''}\n${ran.err}`}`);
if (ran.status !== 0) process.exit(1);
for (const name of ['start.png', 'locked.png', 'played.png', 'last.png']) check(ran.out.includes(name), `and says it captured ${name}`);
for (const name of ['part.gif', 'whole.gif']) check(ran.out.includes(`recorded ${join(scratch, name)}`), `and says it recorded ${name}`);

// A block is `color` at its middle and one pixel in from its corners, and the
// background just outside it. Places are in logical pixels: the pictures have
// twice as many.
function block(png, x, y, half, color) {
    const inside = [[x, y], [x - half + 1, y - half + 1], [x + half - 2, y + half - 2]];
    const outside = [[x - half - 2, y], [x + half + 1, y]];
    return inside.every(([px, py]) => same(png.at(px * 2, py * 2), color))
        && outside.every(([px, py]) => !same(png.at(px * 2, py * 2), color));
}
const none = (png, x, y) => same(png.at(x * 2, y * 2), blue);

const pictures = {};
for (const name of ['start.png', 'locked.png', 'played.png', 'last.png']) {
    try {
        pictures[name] = readPng(readFileSync(join(scratch, name)));
    } catch (error) {
        check(false, `${name} is a PNG: ${error.message}`);
        process.exit(1);
    }
    const { width, height, channels } = pictures[name];
    check(width === 640 && height === 400 && channels === 3, `${name} is 640 by 400 pixels, without alpha (${width} by ${height})`);
}

const { 'start.png': start, 'locked.png': locked, 'played.png': played, 'last.png': last } = pictures;
check(same(start.at(2, 2), blue) && same(start.at(637, 397), blue), 'the view cleared the frame, corner to corner');
check(block(start, 20, 180, 10, red), 'before any input, the mover is at its start');
check(none(start, 200, 40) && none(start, 280, 40) && none(start, 40, 100), 'and nothing else happened yet');
check(!same(start.at(80 * 2, 40 * 2), blue), 'the GUI drew its button, over the world');

check(block(locked, 240, 100, 10, yellow), 'the cursor is locked while the game asks for it');
check(block(locked, 200, 100, 10, red), 'and the mouse turned with it, by what `move` said');
check(block(locked, 280, 40, 20, white), 'what `text` typed reached the view');
check(block(locked, 40, 100, 10, magenta), "a gamepad's button is down");
check(block(locked, 80, 100, 10, cyan) && block(locked, 120, 100, 10, white), 'its stick is pushed and its trigger pulled');
check(block(locked, 160, 100, 10, green), 'the wheel turned');
check(none(locked, 200, 40), 'the button is not pressed yet');

check(block(played, 220, 180, 10, red) && none(played, 20, 180), 'the D key, held, moved the mover through the match: 50 steps');
check(block(played, 200, 40, 20, green), "a click on the GUI's button pressed it");
check(none(played, 240, 100), 'the cursor came back when the game stopped asking');
check(block(played, 300, 150, 10, yellow) && none(played, 250, 150), 'a finger is where it moved to, from the top left');

// What the match picks for itself is no machine's either: its seed is 0, which
// the game draws as a black block, and what it rolled from it one of 12 places
const spots = Array.from({ length: 12 }, (_, i) => 40 + i * 20).filter(x => same(played.at(x * 2, 130 * 2), magenta));
check(block(start, 280, 100, 10, black) && block(last, 280, 100, 10, black), "the match's seed is 0, as nothing of this machine picks it");
check(spots.length === 1 && none(played, 20, 130), `and the match rolled once, with a generator seeded from it (at ${spots.join(', ') || 'no place'})`);

check(none(last, 300, 150), 'in the last frame, the finger lifted');
check(none(last, 40, 100) && block(last, 80, 100, 10, cyan), "and the gamepad's button is up, its stick still pushed");
check(block(last, 220, 180, 10, red) && block(last, 200, 40, 20, green), 'and what happened before stays');

// The recordings: every second frame, from `record` to `record stop` and of
// the whole run, the size of its pictures, each frame shown for as long as
// it was. A frame of one is the picture taken at that frame, but for the
// colors a frame of more than 256 has picked for it (gif.c).
const recordings = {};
for (const name of ['part.gif', 'whole.gif']) {
    try {
        recordings[name] = readGif(readFileSync(join(scratch, name)));
    } catch (error) {
        check(false, `${name} is a GIF: ${error.message}`);
        process.exit(1);
    }
    const { width, height, loops } = recordings[name];
    check(width === 640 && height === 400 && loops === 0, `${name} is 640 by 400 pixels, and loops (${width} by ${height})`);
}
const { 'part.gif': part, 'whole.gif': whole } = recordings;
const hundredths = gif => gif.frames.reduce((sum, frame) => sum + frame.delay, 0);
check(part.frames.length === 6 && hundredths(part) === 20,
      `\`record\` to \`record stop\` is frames 5 to 15, every second: 6 frames, a fifth of a second (${part.frames.length}, ${hundredths(part)} hundredths)`);
check(whole.frames.length === 60 && hundredths(whole) === 200,
      `--record is the whole run, 120 frames: 60, 2 seconds (${whole.frames.length}, ${hundredths(whole)} hundredths)`);
function off(frame, png) {
    let worst = 0;
    for (let y = 0; y < 400; y++) {
        for (let x = 0; x < 640; x++) {
            const a = frame.at(x, y), b = png.at(x, y);
            for (let c = 0; c < 3; c++) worst = Math.max(worst, Math.abs(a[c] - b[c]));
        }
    }
    return worst;
}
const partOff = off(part.frames[0], start), wholeOff = off(whole.frames[2], start);
check(partOff <= 24 && wholeOff <= 24, `the recordings' frame 5 is the picture captured at it (up to ${partOff} and ${wholeOff} off)`);

// The same run again is the same pictures and recordings, byte for byte, the
// match's seed and its roll among what they show
const files = ['start.png', 'locked.png', 'played.png', 'last.png', 'part.gif', 'whole.gif'];
const bytes = name => readFileSync(join(scratch, name));
const first = files.map(bytes);
const again = run(args);
check(again.status === 0 && files.every((name, i) => bytes(name).equals(first[i])),
      'a run repeats exactly: the same pictures and recordings, byte for byte');

// --seed picks the match's seed. A run with one, 20 frames long: the picture,
// its bytes, the color of the seed's block and where the roll's block is.
function seeded(seed) {
    const name = seed === undefined ? 'unseeded.png' : `seed-${seed}.png`;
    const ran = run(['--frames', '20', '--capture', name, '--size', '320', '200', '--scale', '2',
                     ...(seed === undefined ? [] : ['--seed', String(seed)])]);
    if (ran.status !== 0) return { status: ran.status, err: ran.err, spots: [] };
    const png = readPng(bytes(name));
    const rolled = Array.from({ length: 12 }, (_, i) => 40 + i * 20).filter(x => same(png.at(x * 2, 130 * 2), magenta));
    return { status: 0, png, bytes: bytes(name), spots: rolled };
}
// 2134933696 is 0x7F4080C0: its low bytes are the block's red, green and blue
const picked = seeded(2134933696);
check(picked.status === 0, `a run with --seed ends with exit code 0${picked.status === 0 ? '' : `: ${picked.status}\n${picked.err}`}`);
if (picked.status === 0) {
    check(block(picked.png, 280, 100, 10, [0xC0, 0x80, 0x40]), "--seed picks the match's seed: the game draws its bits");
    check(picked.spots.length === 1, 'and the match rolled with it');
    const pickedAgain = seeded(2134933696);
    check(pickedAgain.status === 0 && pickedAgain.bytes.equals(picked.bytes), 'the same seed again is the same picture, byte for byte');
    // Seeds are for trying other matches: of a few, not all roll alike. Seed 0
    // is the run with no --seed.
    const zero = seeded(0), unseeded = seeded();
    check(zero.status === 0 && unseeded.status === 0 && zero.bytes.equals(unseeded.bytes) && block(zero.png, 280, 100, 10, black),
          '--seed 0 is the run with no --seed');
    const others = [zero, seeded(1), seeded(2)];
    const rolls = [picked, ...others].map(ran => ran.spots.join());
    check(others.every(ran => ran.status === 0 && ran.spots.length === 1) && new Set(rolls).size > 1,
          `other seeds roll otherwise (at ${rolls.join(', ')})`);
}

// --frames and --capture alone, at the size and scale asked for
const plain = run(['--frames', '3', '--capture', 'plain.png', '--size', '300', '100', '--scale', '1.5']);
check(plain.status === 0, '--frames with --capture ends with exit code 0');
if (plain.status === 0) {
    const png = readPng(bytes('plain.png'));
    check(png.width === 450 && png.height === 150, `300 by 100 at scale 1.5 is 450 by 150 pixels (${png.width} by ${png.height})`);
    check(same(png.at(225, 140), blue), 'and it is the game there');
}

// What a run played, as a WAV: a game with no sound plays silence, a 60th of
// a second a frame at 48 kHz, and a script's `capture-audio` line takes what
// played since the last one. The mixer is the engine's own float code, so the
// bytes are the same on every machine.
const wav = name => {
    const b = readFileSync(join(scratch, name));
    const ok = b.length >= 44 && b.toString('latin1', 0, 4) === 'RIFF' && b.toString('latin1', 8, 12) === 'WAVE'
        && b.toString('latin1', 12, 16) === 'fmt ' && b.toString('latin1', 36, 40) === 'data';
    if (!ok) return null;
    const frames = b.readUInt32LE(40) / 4;
    let silent = true;
    for (let i = 44; i < b.length; i += 2) if (b.readInt16LE(i) !== 0) { silent = false; break; }
    return { channels: b.readUInt16LE(22), rate: b.readUInt32LE(24), bits: b.readUInt16LE(34), frames, silent, size: b.length };
};
const heard = run(['--frames', '10', '--capture-audio', 'run.wav', '--size', '64', '64']);
check(heard.status === 0 && heard.out.includes('captured run.wav'), `--capture-audio ends with exit code 0 and says so (${heard.status})`);
if (heard.status === 0) {
    const w = wav('run.wav');
    check(w && w.channels === 2 && w.rate === 48000 && w.bits === 16, 'and the file is a WAV of 16-bit stereo at 48 kHz');
    check(w && w.frames === 10 * 800 && w.size === 44 + 10 * 800 * 4, `with a 60th of a second a frame (${w && w.frames} frames)`);
    check(w && w.silent, 'silent, for a game with no sound');
    const heardAgain = run(['--frames', '10', '--capture-audio', 'again.wav', '--size', '64', '64']);
    check(heardAgain.status === 0 && readFileSync(join(scratch, 'again.wav')).equals(readFileSync(join(scratch, 'run.wav'))),
          'and the same bytes again');
}
const parts = run(['--script', script('parts.txt', ['3 capture-audio a.wav', '5 capture-audio b.wav', '8 capture-audio c.wav', '8 quit']),
                   '--capture-audio', 'all.wav', '--size', '64', '64']);
check(parts.status === 0, `a script's capture-audio lines end with exit code 0 (${parts.status})`);
if (parts.status === 0) {
    const [a, b, c, all] = ['a.wav', 'b.wav', 'c.wav', 'all.wav'].map(wav);
    check(a && b && c && all && a.frames === 3 * 800 && b.frames === 2 * 800 && c.frames === 3 * 800 && all.frames === 8 * 800,
          `each takes what played since the last, and --capture-audio the whole run (${[a, b, c, all].map(w => w && w.frames).join(', ')})`);
}
// A sound the game plays is in what's captured: P at frame 3 plays 400 frames
// at half amplitude, on both channels, from the first whole block of 256 not
// yet rendered when frame 3 ran (frames 2 and 3 are 1600 frames of audio,
// 6.25 blocks, so the 7th was rendered with frame 2: the clip starts at the
// 8th, 1792) to 400 frames on; the same bytes in a second run.
const pinged = run(['--script', script('ping.txt', ['3 key p', '6 quit']), '--capture-audio', 'played.wav', '--size', '64', '64']);
check(pinged.status === 0, `a run that plays a clip ends with exit code 0 (${pinged.status})`);
if (pinged.status === 0) {
    const b = readFileSync(join(scratch, 'played.wav'));
    const sample = (frame, channel) => b.readInt16LE(44 + frame * 4 + channel * 2);
    const w = wav('played.wav');
    check(w && w.frames === 6 * 800 && !w.silent, `six frames of audio, with sound in them (${w && w.frames})`);
    check(sample(1791, 0) === 0 && sample(1792, 0) === 16384 && sample(1792, 1) === 16384 && sample(2191, 0) === 16384
          && sample(2192, 0) === 0, `the clip plays from frame 1792 to 2192 (${sample(1791, 0)}, ${sample(1792, 0)}, ${sample(2191, 0)}, ${sample(2192, 0)})`);
    const playedAgain = run(['--script', script('ping.txt', ['3 key p', '6 quit']), '--capture-audio', 'played2.wav', '--size', '64', '64']);
    check(playedAgain.status === 0 && readFileSync(join(scratch, 'played2.wav')).equals(b), 'and the same bytes again');
}
// An echo written in Tide, whose delay line is a second of stereo in memory
// the mixer makes for the voice: E at frame 3 starts the ping through it, at
// the same block as above, and the ping plays again 4000 frames later at half,
// 5792 to 6192, the voice silent between and after (its clip ended, and its
// effect goes on); the same bytes in a second run.
const echoed = run(['--script', script('echo.txt', ['3 key e', '10 quit']), '--capture-audio', 'echoed.wav', '--size', '64', '64']);
check(echoed.status === 0, `a run that plays through an echo ends with exit code 0 (${echoed.status})`);
if (echoed.status === 0) {
    const b = readFileSync(join(scratch, 'echoed.wav'));
    const sample = (frame, channel) => b.readInt16LE(44 + frame * 4 + channel * 2);
    check(sample(1791, 0) === 0 && sample(1792, 0) === 16384 && sample(2191, 1) === 16384 && sample(2192, 0) === 0,
          `the clip plays from frame 1792 to 2192 (${sample(1791, 0)}, ${sample(1792, 0)}, ${sample(2191, 1)}, ${sample(2192, 0)})`);
    check(sample(5791, 0) === 0 && sample(5792, 0) === 8192 && sample(5792, 1) === 8192 && sample(6191, 0) === 8192 && sample(6192, 0) === 0,
          `and again at half, 4000 frames later (${sample(5791, 0)}, ${sample(5792, 0)}, ${sample(6191, 0)}, ${sample(6192, 0)})`);
    let quiet = true;
    for (let frame = 2192; frame < 10 * 800; frame++) if (frame < 5792 || frame >= 6192) quiet = quiet && sample(frame, 0) === 0 && sample(frame, 1) === 0;
    check(quiet, 'with nothing between the two, and nothing after');
    const echoedAgain = run(['--script', script('echo.txt', ['3 key e', '10 quit']), '--capture-audio', 'echoed2.wav', '--size', '64', '64']);
    check(echoedAgain.status === 0 && readFileSync(join(scratch, 'echoed2.wav')).equals(b), 'and the same bytes again');
    // Stopped before its echo is due (E again at frame 5: frames 1 to 4 are 3200 frames of audio), and started
    // again at frame 10: the voice's line went with it, so the first ping's echo never plays, and the second
    // ping (frames 1 to 9 are 7200 frames, 28.125 blocks: from the 30th, 7424) echoes from a line of zeros
    const cut = run(['--script', script('cut.txt', ['3 key e', '5 key e', '10 key e', '16 quit']), '--capture-audio', 'cut.wav', '--size', '64', '64']);
    check(cut.status === 0, `an echo stopped and started again ends with exit code 0 (${cut.status})`);
    if (cut.status === 0) {
        const c = readFileSync(join(scratch, 'cut.wav'));
        const at = (frame, channel) => c.readInt16LE(44 + frame * 4 + channel * 2);
        check(at(1792, 0) === 16384 && at(5792, 0) === 0 && at(6000, 0) === 0, `the first ping's echo is gone with its voice (${at(1792, 0)}, ${at(5792, 0)}, ${at(6000, 0)})`);
        check(at(7423, 0) === 0 && at(7424, 0) === 16384 && at(7824, 0) === 0 && at(11423, 0) === 0 && at(11424, 0) === 8192 && at(11823, 0) === 8192
              && at(11824, 0) === 0, `and the second plays and echoes from zeros (${at(7424, 0)}, ${at(11424, 0)}, ${at(11824, 0)})`);
    }
}
// Without --capture-audio the run keeps only what a capture-audio line can still
// ask for, and lets go of what the last one took: a line far from the one
// before it still gets every frame between, with the clip where it played (P at
// frame 20: 19 frames are 59.375 blocks, so the clip starts at the 61st block,
// 15360, which is 12960 into b.wav, which starts at frame 2400).
const spans = run(['--script', script('spans.txt', ['3 capture-audio a.wav', '20 key p', '40 capture-audio b.wav', '41 capture-audio c.wav', '41 quit']),
                   '--size', '64', '64']);
check(spans.status === 0, `capture-audio lines without --capture-audio end with exit code 0 (${spans.status})`);
if (spans.status === 0) {
    const [a, b, c] = ['a.wav', 'b.wav', 'c.wav'].map(wav);
    check(a && b && c && a.frames === 3 * 800 && b.frames === 37 * 800 && c.frames === 800,
          `each takes what played since the last (${[a, b, c].map(w => w && w.frames).join(', ')})`);
    const bytes = readFileSync(join(scratch, 'b.wav'));
    const sample = frame => bytes.readInt16LE(44 + frame * 4);
    check(a && a.silent && c && c.silent && sample(12959) === 0 && sample(12960) === 16384 && sample(13359) === 16384 && sample(13360) === 0,
          `and the clip is where it played in the one that has it (${sample(12959)}, ${sample(12960)}, ${sample(13359)}, ${sample(13360)})`);
}
// The microphone: a run with no window has no capture device, so --microphone
// plays a file into it, looped: M at frame 3 starts a Sound of Clip.Microphone,
// and the ping (0.5 for 400 frames, looped: a constant) is in what's captured
// from the first block the mixer had four blocks of it for, on both channels.
// Frame 3's feed primes nothing (799 frames), frame 4's does, and frame 4's
// first whole block is the 11th, at frame 2560.
const pingFile = fileURLToPath(new URL('./ping.wav', import.meta.url));
const listened = run(['--script', script('mic.txt', ['3 key m', '8 quit']), '--microphone', pingFile, '--capture-audio', 'mic.wav',
                      '--size', '64', '64']);
check(listened.status === 0, `a run with a microphone file ends with exit code 0 (${listened.status})`);
if (listened.status === 0) {
    const b = readFileSync(join(scratch, 'mic.wav'));
    const sample = (frame, channel) => b.readInt16LE(44 + frame * 4 + channel * 2);
    const w = wav('mic.wav');
    check(w && w.frames === 8 * 800 && !w.silent, `eight frames of audio, with the microphone in them (${w && w.frames})`);
    check(sample(2559, 0) === 0 && sample(2560, 0) === 16384 && sample(2560, 1) === 16384 && sample(4000, 0) === 16384
          && sample(6399, 1) === 16384, `the file plays from frame 2560 on (${sample(2559, 0)}, ${sample(2560, 0)}, ${sample(4000, 0)}, ${sample(6399, 1)})`);
    const listenedAgain = run(['--script', script('mic.txt', ['3 key m', '8 quit']), '--microphone', pingFile, '--capture-audio', 'mic2.wav',
                               '--size', '64', '64']);
    check(listenedAgain.status === 0 && readFileSync(join(scratch, 'mic2.wav')).equals(b), 'and the same bytes again');
}
// Without the file the microphone is silent; a file that isn't there is refused before anything runs
const unheard = run(['--script', script('mic2.txt', ['3 key m', '6 quit']), '--capture-audio', 'quiet.wav', '--size', '64', '64']);
check(unheard.status === 0 && wav('quiet.wav') && wav('quiet.wav').silent, `a run with no microphone file hears silence (${unheard.status})`);
const noFile = run(['--frames', '2', '--microphone', 'nope.wav']);
check(noFile.status === 2 && noFile.err.includes("can't be read"), `a microphone file that isn't there is refused before anything runs (${noFile.status})`);
const lostAudio = run(['--frames', '2', '--capture-audio', join(scratch, 'no', 'such', 'folder.wav')]);
check(lostAudio.status === 1 && lostAudio.err.includes("can't write"), `audio that can't be written is exit code 1 (${lostAudio.status})`);

// The safe area: the whole screen without --insets, and what the insets leave with them. A frame's GUI begins with
// it (tide_platform_safe_area), and Screen.safeArea reads it
check(block(start, 310, 190, 5, black), "with no insets, Screen.safeArea ends at the screen's corner");
check(block(start, 310, 70, 5, cyan), 'a script with a finger in it has a touchscreen from its first frame, before the finger touches');
const inset = run(['--frames', '3', '--capture', join(scratch, 'inset.png'), '--size', '320', '200', '--scale', '2',
                   '--insets', '0', '0', '40', '30']);
check(inset.status === 0, `a run with --insets ends with exit code 0 (${inset.status} ${inset.err || ''})`);
if (inset.status === 0) {
    const png = readPng(readFileSync(join(scratch, 'inset.png')));
    check(block(png, 270, 160, 5, black) && none(png, 310, 190), 'with --insets 0 0 40 30, Screen.safeArea ends 40 in and 30 up');
    check(none(png, 310, 70), 'and a run with no script has no touchscreen');
}

// A picture that can't be written fails the run
const lost = run(['--frames', '2', '--capture', join(scratch, 'no', 'such', 'folder.png')]);
check(lost.status === 1 && lost.err.includes("can't write"), `a picture that can't be written is exit code 1, and says so (${lost.status})`);
const lostLine = run(['--script', script('lost.txt', ['2 capture no/such/folder.png', '3 quit'])]);
check(lostLine.status === 1 && lostLine.err.includes("can't write"), "and so is a script's");

process.exit(failures ? 1 : 0);
