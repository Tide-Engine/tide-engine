# audio: gaps

`docs/examples/audio.tide`. With the audio declaration and the line that uses it removed from the C# and from a copy of the example, and `[Local]` dropped from the scene, the C# lowers, tidec takes it with no warning, and the generated C is that copy's except that the C# copy doesn't declare `Oscillator` and `Note` (no lowered code reaches them once the audio declaration is gone; the `.tide` declares them anyway).

## An audio declaration has no C# spelling

The notes put audio declarations under Open ("still written in `.tide` beside the C#"), so there's no spelling to follow; this is the one that mirrors `[Vert]`/`[Frag]` and the `TideShaders` handles:

- C#: `[Audio] static void Sine(ref Samples samples, ref Oscillator oscillator, in Note note)` (Audio.cs:37-38), called as `synth.tone.effect = TideAudio.Sine(new Note { hertz = synth.hertz });` (Audio.cs:67)
- Happened: `error CS0616: 'Audio' is not an attribute class`, `error CS0246: The type or namespace name 'Samples' could not be found`, `error CS0103: The name 'TideAudio' does not exist`
- Should lower to: `audio Sine(mut Samples samples, mut Oscillator oscillator, Note note) { ... }` and `synth.tone.effect = Sine(Note { hertz = synth.hertz });`
- Needs: `AudioAttribute`, `Samples` (with `values`, a `List<float>`) in the API, and an `Effect`-returning handle per audio declaration from the source generator (its knobs' parameters, here `Note note`). Written in `.tide` instead, the C# can't call it, as nothing declares it to C#.

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Audio.cs:13-14)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
