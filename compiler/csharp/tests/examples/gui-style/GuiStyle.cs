// docs/examples/gui-style.tide in C#.
// A Material-inspired menu: tonal surfaces, pill buttons and soft state layers.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using Font = Tide.Font;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

public struct Main : IScene { }

[Local]
public struct Menu : ISingleton
{
    public bool options;
    [Default(true)] public bool music;
    [Default(0.7f)] public float volume;
    public int played;
}

public static class GuiStyleExample
{
    static readonly Color INK = new Color(0.11f, 0.10f, 0.13f);
    static readonly Color MUTED = new Color(0.29f, 0.27f, 0.32f);
    static readonly Color SURFACE = new Color(0.99f, 0.97f, 1);
    static readonly Color PRIMARY = new Color(0.40f, 0.31f, 0.64f);
    static readonly Color TONAL = new Color(0.91f, 0.87f, 0.98f);

    // Flat surfaces and a quiet shadow; custom buttons share this transition time.
    static readonly GUITheme LOOK = new GUITheme {
        text = INK, panel = new Color(0.95f, 0.92f, 0.98f), control = TONAL,
        hot = new Color(0.85f, 0.80f, 0.94f), pressed = new Color(0.79f, 0.73f, 0.88f), accent = PRIMARY,
        radius = 20, shading = 0, borderWidth = 0,
        shadow = new Color(0.11f, 0.10f, 0.13f, 0.10f), shadowSize = 8,
        textSize = 16, padding = 20, spacing = 10, transition = 0.15f };

    // Material-style state layers keep the button still as hover and press ease in.
    static bool MaterialButton(Rect rect, string text, bool filled)
    {
        var button = GUI.Control(rect);
        var @base = filled ? PRIMARY : TONAL;
        var foreground = filled ? Color.white : PRIMARY;
        using (GUI.Draw())
        {
            Draw.Rect(rect, 24, @base);
            Draw.Rect(rect, 24, foreground.WithAlpha(button.hover * 0.08f + button.press * 0.12f));
            if (button.focus > 0)
                Draw.WireRoundRect(new float2(rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f),
                                   new float2(rect.width + 8, rect.height + 8), 28, 2, PRIMARY.WithAlpha(button.focus));
            Draw.Text(text, new float2(rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f),
                      16, foreground, Anchor.MiddleCenter, Font.Bold);
        }
        return button.clicked;
    }

    [View]
    static void MainMenu(ref Menu menu)
    {
        Draw.SetScreen();
        GUI.SetTheme(LOOK);
        Draw.Rect(Screen.rect, SURFACE);
        var middle = Screen.width * 0.5f;
        var width = Math.Min(312.0f, Screen.width - 48);
        var left = middle - width * 0.5f;
        var top = Math.Max(24.0f, (Screen.height - 360) * 0.5f);

        // A small brand mark leaves the title and actions room to breathe.
        Draw.Rect(new Rect(middle - 24, top, 48, 48), 16, TONAL);
        Draw.Text("S", new float2(middle, top + 24), 28, PRIMARY, Anchor.MiddleCenter, Font.Bold);
        Draw.Text("Skyward", new float2(middle, top + 84), 36, INK, Anchor.MiddleCenter);
        Draw.Text("A little room for adventure.", new float2(middle, top + 120), 16, MUTED, Anchor.MiddleCenter);

        // Settings replaces the actions, keeping a narrow embedded demo uncluttered.
        var shown = GUI.Animate(menu.options ? 1.0f : 0.0f, 0.22f);
        if (!menu.options && shown < 0.01f)
        {
            if (MaterialButton(new Rect(left, top + 164, width, 48), "Play", true)) menu.played++;
            if (MaterialButton(new Rect(left, top + 224, width, 48), "Settings", false)) menu.options = true;
            Draw.Text("MAKE YOURSELF AT HOME", new float2(middle, top + 308), 11, MUTED, Anchor.MiddleCenter);
        }

        if (shown > 0.001f)
        {
            // One compact card, eased up into place, with ordinary themed widgets.
            using (GUILayout.Area(new Rect(left, top + 140 + (1 - shown) * 24, width, 188)))
            {
                GUILayout.Label("Sound & music", 20);
                GUILayout.Toggle("Music", ref menu.music);
                GUILayout.Slider("Volume", ref menu.volume, 0, 1);
                if (GUILayout.Button("Done")) menu.options = false;
            }
        }

        // The snackbar acknowledges this example's Play action.
        if (menu.played > 0 && !menu.options && shown < 0.01f)
        {
            using (GUI.Key(menu.played))
            {
                var fade = GUI.Animate(1, 0.25f, 0);
                using (GUI.Draw())
                {
                    var at = new Rect(left, Screen.height - 88 + (1 - fade) * 8, width, 40);
                    Draw.Rect(at, 8, INK.WithAlpha(fade));
                    Draw.Text("Ready for takeoff.", new float2(middle, at.y + 20), 14,
                              SURFACE.WithAlpha(fade), Anchor.MiddleCenter);
                }
            }
        }
    }
}
