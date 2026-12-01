// docs/examples/audio.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "A small synthesizer")]

[Local]
public struct Main : IScene { }

public struct Oscillator
{
    public float phase;
}

public struct Note
{
    public float hertz;
}

[Local]
public struct Synth : ISingleton
{
    public Sound tone;
    [Default(220f)] public float hertz;
    [Default(0.08f)] public float volume;
}

public static class Synthesizer
{
    // A source has no clip. Fill each stereo frame with the same sine wave.
    [Audio]
    static void Sine(ref Samples samples, ref Oscillator oscillator, in Note note)
    {
        for (var i = 0; i < samples.values.Length; i += 2)
        {
            var value = Math.Sin(oscillator.phase);
            samples.values[i] = value;
            samples.values[i + 1] = value;
            oscillator.phase += note.hertz * (2 * Math.PI / 48000);
            if (oscillator.phase >= 2 * Math.PI) oscillator.phase -= 2 * Math.PI;
        }
    }

    [View]
    static void Instrument(ref Synth synth)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        GUI.SetTheme(new GUITheme { radius = 6 });

        using (GUILayout.Area(new Rect(16, 16, Screen.width - 32, 170)))
        {
            GUILayout.Label($"Sine wave: {(int)synth.hertz} Hz");
            GUILayout.Slider("Frequency", ref synth.hertz, 110, 880);
            GUILayout.Slider("Volume", ref synth.volume, 0, 0.15f);
            if (GUILayout.Button(synth.tone.playing ? "Stop sound" : "Play sound"))
                synth.tone.playing = !synth.tone.playing;
        }

        // New knobs keep the oscillator's phase; stopping starts it over.
        synth.tone.effect = TideAudio.Sine(new Note { hertz = synth.hertz });
        synth.tone.volume = synth.volume;

        var width = Screen.width - 40;
        var center = Screen.height * 0.7f;
        var amplitude = synth.volume / 0.15f * 48;
        var color = synth.tone.playing ? new Color(0.98f, 0.75f, 0.14f) : new Color(0.64f, 0.64f, 0.68f);
        Draw.Line(new float2(20, center), new float2(20 + width, center), new Color(0.24f, 0.25f, 0.27f));
        for (var i = 0; i < 160; i++)
        {
            var a = i / 160f;
            var b = (i + 1) / 160f;
            // A preview of ten milliseconds, calculated without reading audio state.
            Draw.Line(new float2(20 + width * a, center - Math.Sin(a * 0.01f * synth.hertz * 2 * Math.PI) * amplitude),
                      new float2(20 + width * b, center - Math.Sin(b * 0.01f * synth.hertz * 2 * Math.PI) * amplitude), 2, color);
        }
        Draw.Text("Waveform preview: 10 ms", new float2(Screen.width * 0.5f, center + 64), 13,
                  new Color(0.64f, 0.64f, 0.68f), Anchor.MiddleCenter);
    }
}
