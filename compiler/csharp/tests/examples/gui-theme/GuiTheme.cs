// docs/examples/gui-theme.tide, written in C#. A name's default is text, which needs C# 10's field initializers
// (csc.rsp): [Default] takes numbers only.

using Tide;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Screen = Tide.Screen;

[assembly: Settings(title = "Themes")]

[Local]
public struct Main : IScene { }

[Local]
public struct Look : ISingleton
{
    public int theme = 1;
    public float radius = 10;
    public string name = "Player";
    public float volume = 0.6f;
    public bool music = true;

    public Look() { }
}

public static class GuiTheme
{
    // A theme is a value: it names only what it changes of the GUI's own look.
    static GUITheme Pick(int theme, float radius)
    {
        if (theme == 1)
            return new GUITheme { text = new Color(0.94f, 0.94f, 0.925f), panel = new Color(0.09f, 0.094f, 0.114f), control = new Color(0.145f, 0.15f, 0.176f),
                                  hot = new Color(0.2f, 0.21f, 0.25f), pressed = new Color(0.105f, 0.11f, 0.13f), field = new Color(0.039f, 0.043f, 0.051f),
                                  fieldHot = new Color(0.063f, 0.067f, 0.078f), accent = new Color(0.18f, 0.83f, 0.75f), radius = radius };
        if (theme == 2)
            return new GUITheme { text = new Color(0.25f, 0.12f, 0.1f), panel = new Color(1, 0.93f, 0.85f), control = new Color(1, 0.75f, 0.55f),
                                  hot = new Color(1, 0.84f, 0.68f), pressed = new Color(0.95f, 0.62f, 0.42f), field = new Color(1, 1, 1),
                                  fieldHot = new Color(1, 0.97f, 0.93f), accent = new Color(0.9f, 0.3f, 0.35f), radius = radius };
        return new GUITheme { radius = radius };
    }

    [View]
    static void Themed(ref Look look)
    {
        Draw.Clear(new Color(0.039f, 0.043f, 0.051f));

        // These widgets have the look every frame starts with.
        using (GUILayout.Area(new Rect(12, 12, Screen.width - 24, 86)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Default")) look.theme = 0;
                if (GUILayout.Button("Teal")) look.theme = 1;
                if (GUILayout.Button("Peach")) look.theme = 2;
            }
            GUILayout.Slider("radius", ref look.radius, 0, 20);
        }

        // The block's widgets have the theme, and the look it found is back after it.
        using (GUI.Theme(Pick(look.theme, look.radius)))
        {
            using (GUILayout.Area(new Rect(12, 116, Screen.width - 24, 200)))
            {
                GUILayout.Label("A menu in this theme");
                GUILayout.TextField("Name", ref look.name);
                GUILayout.Slider("Volume", ref look.volume, 0, 1);
                GUILayout.Toggle("Music", ref look.music);
                using (GUILayout.Horizontal())
                {
                    GUILayout.Button("Play");
                    GUILayout.Button("Quit");
                }
            }
        }
    }
}
