// docs/examples/gui-desktop.tide, written in C# the way a Unity developer would.
// A desktop: a window of widgets drawn into a render target (GUI.Target), shown as
// a mesh that bends into the dock with a genie effect, and back out when its
// thumbnail is clicked.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using Font = Tide.Font;
using Gradient = Tide.Gradient;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Screen = Tide.Screen;

public struct Main : IScene { }

[Local]
public struct Desk : ISingleton
{
    public RenderTarget content;   // The window, drawn flat, then bent as a mesh
    public float2 offset;          // Drag offset from the responsive centered position
    public bool minimized;
    public float2 grabbed;         // Where in the title bar the pointer took it
    [Default("Tide demo")] public string title;
    [Default(true)] public bool pinned;
    [Default(15f)] public float fontSize;
    public int shared;
}

public static class DesktopDemo
{
    public const float WIDTH = 340;
    public const float HEIGHT = 244;
    public const int COLUMNS = 10;
    public const int ROWS = 28;
    public static readonly Color INK = new Color(0.12f, 0.13f, 0.16f);

    // The window as its app draws it: title bar, traffic lights and a note
    static void DrawWindow(RenderTarget t, float hover)
    {
        t.Clear(Color.clear);
        t.SetScreen();
        t.RoundRect(new float2(WIDTH * 0.5f, HEIGHT * 0.5f), new float2(WIDTH, HEIGHT), 12, new Color(0.98f, 0.98f, 0.99f));
        t.Shape(new Shape { center = new float2(WIDTH * 0.5f, 22), size = new float2(WIDTH, 44), radius = 12,
                            color = new Color(0.93f, 0.93f, 0.95f), color2 = new Color(0.88f, 0.88f, 0.91f) });
        t.Rect(new float2(WIDTH * 0.5f, 38), new float2(WIDTH, 12), new Color(0.88f, 0.88f, 0.91f));
        t.Rect(new float2(WIDTH * 0.5f, 44), new float2(WIDTH, 1), new Color(0, 0, 0, 0.12f));
        // Traffic lights; the yellow one minimizes this demonstration window.
        var lights = new[] { new Color(1, 0.37f, 0.34f), new Color(1, 0.74f, 0.18f), new Color(0.16f, 0.79f, 0.25f) };
        for (var i = 0; i < 3; i++)
        {
            var c = new float2(20 + i * 20, 22);
            t.Circle(c, 6, lights[i]);
            t.WireCircle(c, 6, 0.5f, new Color(0, 0, 0, 0.18f));
            var glyph = hover;
            if (i == 1) t.Line(c - new float2(3, 0), c + new float2(3, 0), 1.4f, new Color(0.45f, 0.28f, 0, glyph));
            if (i == 0) { t.Line(c - new float2(2.5f, 2.5f), c + new float2(2.5f, 2.5f), 1.4f, new Color(0.4f, 0, 0, glyph)); t.Line(c + new float2(-2.5f, 2.5f), c + new float2(2.5f, -2.5f), 1.4f, new Color(0.4f, 0, 0, glyph)); }
            if (i == 2) t.Line(c - new float2(2.5f, 2.5f), c + new float2(2.5f, 2.5f), 1.4f, new Color(0, 0.35f, 0, glyph));
        }
        t.Text("Notes", new float2(WIDTH * 0.5f, 22), 14, new Color(0.3f, 0.3f, 0.34f), Anchor.MiddleCenter, Font.Bold);
    }

    static void NoteWidgets(ref Desk desk, GUITheme look)
    {
        using (GUI.Theme(look))
        {
            using (GUILayout.Area(new Rect(18, 56, WIDTH - 36, HEIGHT - 64)))
            {
                GUILayout.TextField("Title", ref desk.title);
                GUILayout.Toggle("Pinned to the top", ref desk.pinned);
                GUILayout.Slider("Font size", ref desk.fontSize, 10, 30);
                using (GUILayout.Horizontal())
                {
                    if (GUILayout.Button("Share")) desk.shared++;
                }
                GUILayout.Label(desk.shared > 0 ? $"Shared {desk.shared} times" : "Yellow button minimizes the note.");
            }
        }
    }

    // Every row keeps its height order while the bottom narrows first. At p = 1,
    // the mesh is exactly the thumbnail, so there is no collapsed-line handoff.
    static float2 Genie(float u, float v, float p, Rect window, Rect slot)
    {
        var squeeze = Math.SmoothStep(0, 0.6f, p);
        var slide = Math.SmoothStep(0.15f, 1, p);
        var bend = squeeze * Math.Lerp(v * v, 1, slide);
        var left = Math.Lerp(window.x, slot.x, bend);
        var right = Math.Lerp(window.x + window.width, slot.x + slot.width, bend);
        var y = Math.Lerp(window.y + v * window.height, slot.y + v * slot.height, slide);
        return new float2(Math.Lerp(left, right, u), y);
    }

    // The window's image on a grid bent by the genie
    static void DrawBent(Desk desk, float p, Rect window, Rect slot)
    {
        var vertices = new List<Vertex>();
        var indices = new List<int>();
        for (var r = 0; r <= ROWS; r++)
        {
            for (var c = 0; c <= COLUMNS; c++)
            {
                float u = (float)c / COLUMNS;
                float v = (float)r / ROWS;
                vertices.Add(new Vertex { position = Genie(u, v, p, window, slot), uv = new float2(u, v), color = Color.white });
            }
        }
        for (var r = 0; r < ROWS; r++)
        {
            for (var c = 0; c < COLUMNS; c++)
            {
                int i = r * (COLUMNS + 1) + c;
                indices.Add(i);
                indices.Add(i + 1);
                indices.Add(i + COLUMNS + 2);
                indices.Add(i);
                indices.Add(i + COLUMNS + 2);
                indices.Add(i + COLUMNS + 1);
            }
        }
        Draw.Mesh(vertices, indices, desk.content.color);
    }

    [View]
    static void Desktop(ref Desk desk)
    {
        if (!desk.content.valid) desk.content = new RenderTarget(WIDTH, HEIGHT);
        var progress = GUI.Tween(desk.minimized ? 1f : 0f, 0.42f);
        var p = Math.EaseInOut(progress);
        Draw.SetScreen();
        Draw.Rect(Screen.rect, 0, Gradient.Linear(1.2f, new Color(0.18f, 0.22f, 0.52f), new Color(0.55f, 0.33f, 0.62f), new Color(0.95f, 0.55f, 0.45f)));
        Draw.Rect(new Rect(0, 0, Screen.width, 26), new Color(1, 1, 1, 0.2f));
        Draw.Text("Notes", new float2(16, 13), 14, Color.white, Anchor.MiddleLeft, Font.Bold);
        Draw.Text("Tue 9:41", new float2(Screen.width - 16, 13), 14, Color.white, Anchor.MiddleRight);

        // Keep the entire dock above the host's bottom-right stats corner. Its
        // geometry stays fixed while the window moves, including on reversal.
        var dock = new Rect(Screen.width * 0.5f - 76, Screen.height - 104, 152, 56);
        var appRect = new Rect(dock.x + 14, dock.y + 8, 40, 40);
        var slot = new Rect(dock.x + 82, dock.y + 9, 52, 38);
        Draw.Shadow(dock, 16, 10, new Color(0, 0, 0, 0.18f));
        Draw.Rect(dock, 16, new Color(1, 1, 1, 0.3f));
        Draw.Rect(new Rect(dock.x + 68, dock.y + 10, 1, 36), new Color(1, 1, 1, 0.3f));
        var app = GUI.Control(appRect);
        if (app.clicked) { desk.minimized = false; GUI.ClearFocus(); }
        Draw.Rect(appRect, 10, Gradient.Vertical(new Color(1, 0.88f, 0.4f), new Color(0.96f, 0.66f, 0.17f)));
        Draw.Text("N", new float2(appRect.x + 20, appRect.y + 20), 24, INK, Anchor.MiddleCenter, Font.Bold);
        if (app.hover > 0 || app.focus > 0)
            Draw.WireRoundRect(new float2(appRect.x + 20, appRect.y + 20), new float2(44, 44), 12, 2, Color.white);
        Draw.Text("Click note to restore", new float2(Screen.width * 0.5f, dock.y + 68), 12, Color.white, Anchor.MiddleCenter);

        // Full-sized text in the normal docs embed; scale only for smaller views.
        var scale = Math.Min(1f, Math.Min((Screen.width - 32) / WIDTH, (dock.y - 50) / HEIGHT));
        var size = new float2(WIDTH, HEIGHT) * scale;
        var origin = new float2((Screen.width - size.x) * 0.5f, 38);
        var window = new Rect(origin.x + desk.offset.x, origin.y + desk.offset.y, size.x, size.y)
            .MoveInside(new Rect(12, 34, Screen.width - 24, dock.y - 42));
        float overLights = 0;
        if (progress == 0)
        {
            var yellow = GUI.Control(new Rect(window.x + 28 * scale, window.y + 10 * scale, 24 * scale, 24 * scale));
            overLights = yellow.hover;
            if (yellow.clicked) { desk.minimized = true; GUI.ClearFocus(); }
            var title = GUI.Control(new Rect(window.x + 76 * scale, window.y, window.width - 76 * scale, 44 * scale));
            if (title.down) desk.grabbed = title.position - new float2(window.x, window.y);
            if (title.pressed)
            {
                window = new Rect(title.position.x - desk.grabbed.x, title.position.y - desk.grabbed.y, size.x, size.y)
                    .MoveInside(new Rect(12, 34, Screen.width - 24, dock.y - 42));
            }
            desk.offset = new float2(window.x, window.y) - origin;
            DrawWindow(desk.content, overLights);
            GUITheme NOTE = new GUITheme { text = INK, panel = Color.clear, control = new Color(0.92f, 0.93f, 0.96f),
                hot = new Color(0.86f, 0.89f, 0.97f), pressed = new Color(0.8f, 0.84f, 0.94f), field = Color.white,
                fieldHot = new Color(0.97f, 0.98f, 1), accent = new Color(0.25f, 0.45f, 1), radius = 7,
                borderWidth = 0, shadowSize = 0,
                textSize = 15, padding = 0, spacing = 10 };
            using (GUI.Target(desk.content, window)) { NoteWidgets(ref desk, NOTE); }
        }
        else if (progress == 1)
        {
            var thumb = GUI.Control(slot);
            if (thumb.clicked) { desk.minimized = false; GUI.ClearFocus(); }
            if (thumb.focus > 0)
                Draw.WireRoundRect(new float2(slot.x + 26, slot.y + 19), new float2(56, 42), 4, 2, Color.white);
        }
        // Freeze the target while bent: hidden widgets cannot receive input.
        // Restore is available from the Notes icon even during minimization.
        using (GUI.Draw())
        {
            if (p < 0.25f) Draw.Shadow(window, 12, 12, new Color(0, 0, 0, 0.22f * (1 - p * 4)));
            DrawBent(desk, p, window, slot);
        }
    }
}
