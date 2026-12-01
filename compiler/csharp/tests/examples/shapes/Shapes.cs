// docs/examples/shapes.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "Smooth shapes", maxPlayers = 1)]

public struct Main : IScene { }

[Local]
public struct ShapeSettings : ISingleton
{
    [Default(0.65f)] public float amount;
}

public static class ShapesExample
{
    [View]
    static void Shapes(in ShapeSettings settings)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0), 3.6f);
        // A shadow and a card with a gradient, rounded corners and an outline.
        Draw.Shape(new Shape { center = new float2(-1.2f, -0.08f), size = new float2(2, 2.6f), radius = 0.2f,
                               color = new Color(0, 0, 0, 0.6f), soft = 0.3f });
        Draw.Shape(new Shape { center = new float2(-1.2f, 0), size = new float2(2, 2.6f), radius = 0.2f,
                               color = new Color(0.22f, 0.22f, 0.25f), color2 = new Color(0.12f, 0.12f, 0.14f),
                               outline = 0.025f, outlineColor = new Color(0.36f, 0.37f, 0.41f) });
        // A pill-shaped bar fills with the slider's value.
        Draw.RoundRect(new float2(-1.2f, 0), new float2(1.6f, 0.28f), 0.14f, new Color(0.086f, 0.086f, 0.094f));
        Draw.RoundRect(new float2(-2 + settings.amount * 0.8f, 0), new float2(settings.amount * 1.6f, 0.28f), 0.14f, new Color(0.98f, 0.75f, 0.14f));
        Draw.WireRoundRect(new float2(-1.2f, 0), new float2(1.6f, 0.28f), 0.14f, 0.02f, Color.white);
        // Outlines stay equally wide all the way around an ellipse.
        Draw.Shape(new Shape { center = new float2(1.2f, 0.65f), size = new float2(1.7f, 0.8f), ellipse = true,
                               rotation = settings.amount, color = new Color(0.98f, 0.44f, 0.52f),
                               outline = 0.045f, outlineColor = Color.white });
        Draw.WireCircle(new float2(1.2f, -0.7f), 0.5f, 0.13f, new Color(0.24f, 0.25f, 0.27f));
        Draw.Arc(new float2(1.2f, -0.7f), 0.5f, 0, Math.TAU * settings.amount, 0.13f, new Color(0.18f, 0.83f, 0.75f));
        Draw.Line(new float2(-2, -1.8f), new float2(2, -1.8f), 0.08f, new Color(0.18f, 0.83f, 0.75f));
    }

    [View]
    static void Controls(ref ShapeSettings settings)
    {
        Draw.SetScreen();
        Draw.Text("Shapes, gradients and outlines", new float2(16, 14), 18, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.Slider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Amount", ref settings.amount, 0, 1);
    }
}
