// docs/examples/gui-controls.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Screen = Tide.Screen;

[Local]
public struct Controls : ISingleton
{
    [Default("Tide")] public string name;
    public bool outline;
    public bool disabled;
    [Default(28f)] public float radius;
    [Default(2)] public int circles;
    public int clicks;
}

[Local]
public struct Main : IScene { }

public static class GuiControls
{
    [View]
    static void TryControls(ref Controls controls)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();

        using (GUILayout.Area(new Rect(12, 12, Screen.width - 24, 250)))
        {
            GUILayout.TextField("Name", ref controls.name);
            GUILayout.Toggle("Outline", ref controls.outline);
            GUILayout.Slider("Radius", ref controls.radius, 12, 28);
            GUILayout.IntSlider("Circles", ref controls.circles, 1, 4);
            GUILayout.Toggle("Disable Click", ref controls.disabled);
            using (GUILayout.Horizontal())
            {
                using (GUI.Disabled(controls.disabled))
                {
                    if (GUILayout.Button("Click")) controls.clicks += 1;
                }
                if (GUILayout.Button("Reset"))
                {
                    controls.name = "Tide";
                    controls.outline = false;
                    controls.disabled = false;
                    controls.radius = 28;
                    controls.circles = 2;
                    controls.clicks = 0;
                }
            }
            GUILayout.Label($"Clicks: {controls.clicks}");
        }

        // These Draw calls read the values the widgets just edited.
        for (var i = 0; i < controls.circles; i++)
        {
            var center = new float2(Screen.width * 0.5f + (i - (controls.circles - 1) * 0.5f) * 64,
                                    Screen.height - 76);
            if (controls.outline) Draw.WireCircle(center, controls.radius, new Color(0.98f, 0.75f, 0.14f));
            else Draw.Circle(center, controls.radius, new Color(0.98f, 0.75f, 0.14f));
        }
        Draw.SetClip(new Rect(12, Screen.height - 38, Screen.width - 24, 24));
        Draw.Text(controls.name, new float2(24, Screen.height - 34), 18, Color.white);
    }
}
