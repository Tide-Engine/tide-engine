// docs/examples/math.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Math")]

[Local]
public struct Main : IScene { }

[Local]
public struct Plot : ISingleton
{
    [Default(1)] public int curve;
    public float x; // Goes from 0 to 1, again and again
}

public static class Graphs
{
    // Each takes a number from 0 to 1 and gives one back.
    static float Curve(int curve, float x)
    {
        switch (curve)
        {
            case 0: return Math.Lerp(0, 1, x);
            case 1: return Math.SmoothStep(0, 1, x);
            case 2: return Math.Pow(x, 3);
            case 3: return Math.Sin(x * Math.PI);
            case 4: return Math.Frac(x * 3);
        }
        return Math.Abs(Math.Cos(x * Math.TAU * 1.5f)) * (1 - x);
    }

    static string Formula(int curve)
    {
        switch (curve)
        {
            case 0: return "Math.Lerp(0, 1, x)";
            case 1: return "Math.SmoothStep(0, 1, x)";
            case 2: return "Math.Pow(x, 3)";
            case 3: return "Math.Sin(x * Math.PI)";
            case 4: return "Math.Frac(x * 3)";
        }
        return "Math.Abs(Math.Cos(x * Math.TAU * 1.5)) * (1 - x)";
    }

    [View]
    static void Graph(ref Plot plot)
    {
        plot.x += Math.Min(Frame.dt, 0.05f) * 0.4f;
        if (plot.x > 1) plot.x -= 1;

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0.62f, 0.42f), 0.85f); // The graph goes from (0, 0) to (1, 1)
        Draw.WireRect(new float2(0.5f), new float2(1), new Color(0.24f, 0.25f, 0.27f));
        for (var i = 0; i < 96; i++)
        {
            float from = i / 96f;
            float to = (i + 1) / 96f;
            Draw.Line(new float2(from, Curve(plot.curve, from)), new float2(to, Curve(plot.curve, to)), 0.012f, new Color(0.98f, 0.75f, 0.14f));
        }
        var y = Curve(plot.curve, plot.x);
        Draw.Line(new float2(plot.x, 0), new float2(plot.x, y), new Color(0.3f, 0.3f, 0.33f));
        Draw.Line(new float2(plot.x, y), new float2(1.25f, y), new Color(0.3f, 0.3f, 0.33f));
        Draw.Circle(new float2(plot.x, y), 0.03f, Color.white);
        // The same number, moving something.
        Draw.Circle(new float2(1.25f, y), 0.06f, new Color(0.18f, 0.83f, 0.75f));

        Draw.SetScreen();
        Draw.Text(Formula(plot.curve), new float2(16, 14), 15, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 52, Screen.width - 24, 40)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Lerp")) plot.curve = 0;
                if (GUILayout.Button("Smooth")) plot.curve = 1;
                if (GUILayout.Button("Pow")) plot.curve = 2;
                if (GUILayout.Button("Sin")) plot.curve = 3;
                if (GUILayout.Button("Frac")) plot.curve = 4;
                if (GUILayout.Button("Mix")) plot.curve = 5;
            }
        }
    }
}
