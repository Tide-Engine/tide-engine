// docs/examples/text.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using Font = Tide.Font;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Screen = Tide.Screen;

[assembly: Settings(title = "Text")]

[Local]
public struct Main : IScene { }

[Local]
public struct Label : ISingleton
{
    [Default("Tide\nfits text to pixels")] public string words;
    [Default(26f)] public float size;
    [Default(4)] public int anchor; // Anchor.MiddleCenter
    public bool bold;
}

public static class TextExample
{
    [View]
    static void Show(ref Label label)
    {
        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));
        Draw.SetScreen();
        var at = new float2(Screen.width * 0.5f, Screen.height * 0.3f);
        var anchor = (Anchor)label.anchor;
        var font = label.bold ? Font.Bold : Font.Regular;

        // The box MeasureText gives is the one an anchor names a place of.
        var size = Draw.MeasureText(label.words, label.size, font);
        var corner = at - new float2(size.x * (label.anchor % 3) * 0.5f, size.y * (label.anchor / 3) * 0.5f);
        Draw.WireRect(corner + size * 0.5f, size, new Color(0.3f, 0.3f, 0.33f));
        Draw.Text(label.words, at, label.size, Color.white, anchor, font);

        // The position the text was given.
        Draw.Line(at - new float2(10, 0), at + new float2(10, 0), 2, new Color(0.98f, 0.75f, 0.14f));
        Draw.Line(at - new float2(0, 10), at + new float2(0, 10), 2, new Color(0.98f, 0.75f, 0.14f));

        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 178, Screen.width - 24, 166)))
        {
            GUILayout.Label($"Anchor.{anchor}: {size.x:F0} by {size.y:F0} pixels");
            GUILayout.IntSlider("Anchor", ref label.anchor, 0, 8);
            GUILayout.Slider("Size", ref label.size, 10, 56);
            GUILayout.Toggle("Font.Bold", ref label.bold);
        }
    }
}
