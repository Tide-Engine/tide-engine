// docs/examples/random.tide, written in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Random = Tide.Random;
using Screen = Tide.Screen;

[assembly: Settings(title = "Random")]

[Local]
public struct Main : IScene { }

[Local]
public struct Dice : ISingleton
{
    [Default(7)] public int seed;
    [Default(400)] public int dots;
}

public static class RandomExample
{
    [View]
    static void Scatter(ref Dice dice)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, -0.25f), 2.2f);

        // A generator is a value. The same seed rolls the same numbers, on every
        // machine and in every frame: the dots stay where they are.
        var random = new Random(dice.seed);
        for (var i = 0; i < dice.dots; i++)
        {
            var at = random.NextFloat2Direction() * Math.Sqrt(random.NextFloat()) * 1.5f;
            var size = random.NextFloat(0.015f, 0.05f);
            Draw.Circle(at, size, new Color(1, random.NextFloat(0.5f, 0.85f), random.NextFloat(0.1f, 0.45f)));
        }

        // Another generator with that seed starts the same sequence over.
        var die = new Random(dice.seed);
        var rolls = $"Random({dice.seed}) rolls";
        for (var i = 0; i < 8; i++) rolls += $" {die.NextInt(1, 7)}";

        Draw.SetScreen();
        Draw.Text(rolls, new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 86, Screen.width - 24, 74)))
        {
            GUILayout.IntSlider("Seed", ref dice.seed, 0, 20);
            GUILayout.IntSlider("Dots", ref dice.dots, 10, 2000);
        }
    }
}
