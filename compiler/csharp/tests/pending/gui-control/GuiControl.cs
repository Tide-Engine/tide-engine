// docs/examples/gui-control.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Screen = Tide.Screen;

[assembly: Settings(title = "Controls")]

[Local]
public struct Main : IScene { }

[Local]
public struct Draft : ISingleton
{
    [Default(-1)] public int picked;
}

public static class GuiControlExample
{
    static Color Shade(Color color, float light)
    {
        return new Color(color.r * light, color.g * light, color.b * light);
    }

    [View]
    static void Cards(ref Draft draft)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        var width = (Screen.width - 64) / 3;
        for (var slot = 0; slot < 3; slot++)
        {
            // The GUI handles the rect's input as a button's, and draws nothing.
            var rect = new Rect(16 + slot * (width + 16), 64, width, 200);
            var card = GUI.Control(rect);

            // Showing hover, focus and a press is the view's.
            var lit = card.hovered || card.focused;
            var lift = card.pressed && card.hovered ? 3 : lit ? -5 : 0;
            var center = new float2(rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f + lift);
            var size = new float2(rect.width, rect.height);
            var tint = slot == 0 ? new Color(0.98f, 0.75f, 0.14f) : slot == 1 ? new Color(0.98f, 0.44f, 0.52f) : new Color(0.18f, 0.83f, 0.75f);
            var picked = draft.picked == slot;
            Draw.Shape(new Shape { center = center + new float2(0, 8), size = size, radius = 14, color = new Color(0, 0, 0, 0.5f), soft = 14 });
            Draw.Shape(new Shape { center = center, size = size, radius = 14,
                                   color = Shade(tint, lit ? 0.55f : 0.3f), color2 = Shade(tint, 0.12f),
                                   outline = picked ? 3 : 1.5f, outlineColor = picked || card.focused ? Color.white : tint });
            Draw.Circle(center - new float2(0, 30), width * 0.24f, tint);
            Draw.Text($"Card {slot + 1}", center + new float2(0, 50), 16, Color.white, Anchor.MiddleCenter);
            if (card.clicked) draft.picked = slot;
        }
        Draw.Text(draft.picked < 0 ? "Pick a card" : $"You picked card {draft.picked + 1}",
                  new float2(Screen.width * 0.5f, 30), 20, Color.white, Anchor.MiddleCenter);
        Draw.Text("The pointer, or Tab and Enter", new float2(Screen.width * 0.5f, 296), 13, new Color(0.64f, 0.64f, 0.68f), Anchor.MiddleCenter);
        GUI.SetTheme(new GUITheme { radius = 6 });
        if (GUI.Button(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Put it back")) draft.picked = -1;
    }
}
