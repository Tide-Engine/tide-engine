// docs/examples/lists.tide in C#.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Random = Tide.Random;
using Screen = Tide.Screen;

[assembly: Settings(title = "Lists")]

[Local]
public struct Main : IScene { }

[Local]
public struct Bars : ISingleton
{
    [Default(5, 9, 2, 7, 12, 4, 10, 1, 8, 3, 11, 6)] public List<int> heights;
    public Random random;
}

public static class ListsExample
{
    [View]
    static void Show(ref Bars bars)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        var count = bars.heights.Count;
        var width = (Screen.width - 32.0f) / Math.Max(count, 1);
        var floor = Screen.height - 110;
        for (var i = 0; i < count; i++)
        {
            float height = bars.heights[i] * (floor - 50) / 12;
            var center = new float2(16 + (i + 0.5f) * width, floor - height * 0.5f);
            Draw.RoundRect(center, new float2(width - 4, height), 4, new Color(0.98f, 0.45f + bars.heights[i] * 0.025f, 0.14f));
            Draw.Text($"{bars.heights[i]}", new float2(center.x, floor + 4), 12, new Color(0.64f, 0.64f, 0.68f), Anchor.UpperCenter);
        }
        Draw.Text($"{count} items: {bars.heights}", new float2(16, 14), 13, Color.white);

        var order = 0;
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 86, Screen.width - 24, 74)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Sort up")) order = 1;
                if (GUILayout.Button("Sort down")) order = -1;
                if (GUILayout.Button("Shuffle"))
                {
                    for (var i = count - 1; i > 0; i--)
                    {
                        var other = bars.random.NextInt(i + 1);
                        var height = bars.heights[i];
                        bars.heights[i] = bars.heights[other];
                        bars.heights[other] = height;
                    }
                }
            }
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Add")) bars.heights.Add(bars.random.NextInt(1, 13));
                if (GUILayout.Button("Insert first")) bars.heights.Insert(0, bars.random.NextInt(1, 13));
                if (GUILayout.Button("Remove last")) bars.heights.RemoveAt(count - 1);
                if (GUILayout.Button("Clear")) bars.heights.Clear();
            }
        }
        // The comparison says whether the first of two goes before the second: negative when it does.
        if (order > 0) bars.heights.Sort((a, b) => a.CompareTo(b));
        if (order < 0) bars.heights.Sort((a, b) => b.CompareTo(a));
    }
}
