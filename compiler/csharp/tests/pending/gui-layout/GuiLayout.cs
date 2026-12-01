// docs/examples/gui-layout.tide in C#.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Screen = Tide.Screen;

[Local]
public struct Menu : ISingleton
{
    public bool open;
    [Default(true)] public bool teal;
    [Default(true)] public bool guide;
    public int choices;
}

[Local]
public struct Main : IScene { }

public static class GuiLayoutExample
{
    [View]
    static void TryLayout(ref Menu menu)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();

        using (GUILayout.Area(Anchor.UpperLeft))
        {
            GUILayout.Label("Horizontal: a row of buttons");
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Teal"))
                {
                    menu.teal = true;
                    menu.choices += 1;
                }
                if (GUILayout.Button("Gold"))
                {
                    menu.teal = false;
                    menu.choices += 1;
                }
            }
            using (GUILayout.Vertical())
            {
                GUILayout.Label("Vertical: these labels stack");
                GUILayout.Label($"Choices: {menu.choices}");
            }
        }

        var center = new float2(Screen.width * 0.5f, Screen.height - 136);
        var color = menu.teal ? new Color(0.18f, 0.83f, 0.75f) : new Color(0.98f, 0.75f, 0.14f);
        Draw.Rect(center, new float2(120, 80), color);
        if (menu.guide) Draw.WireRect(center, new float2(144, 104), Color.white);

        // GUI places a widget at the exact rect; GUILayout sizes the modal for us.
        if (GUI.Button(new Rect(12, Screen.height - 52, Screen.width - 24, 40), "Open modal")) menu.open = true;
        using (GUILayout.Modal(Anchor.MiddleCenter, ref menu.open))
        {
            GUILayout.Label("The modal has the focus");
            GUILayout.Label("Try the Teal / Gold buttons");
            GUILayout.Toggle("Show guide", ref menu.guide);
            if (GUILayout.Button("Close")) menu.open = false;
        }
    }
}
