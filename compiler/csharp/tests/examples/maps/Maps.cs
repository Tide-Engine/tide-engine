// docs/examples/maps.tide, written in C#. Its texts' defaults need C# 10's field initializers (csc.rsp): [Default]
// takes numbers only.

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Screen = Tide.Screen;

[assembly: Settings(title = "Maps and sets")]

[Local]
public struct Main : IScene { }

[Local]
public struct Board : ISingleton
{
    public Dictionary<string, int> scores;
    public HashSet<string> tagged;
    public string selected = "Amber";
    public string result = "Choose a name, then change its entry.";

    public Board() { }
}

public static class Maps
{
    [On, Local, With(typeof(Main))]
    static void Setup(Spawned spawned, ref Board board)
    {
        board.scores["Amber"] = 2;
        board.scores["Teal"] = 1;
    }

    [View]
    static void Show(ref Board board)
    {
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetScreen();
        GUI.SetTheme(new GUITheme { radius = 6 });

        using (GUILayout.Area(new Rect(12, 12, Screen.width - 24, 40)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Amber")) board.selected = "Amber";
                if (GUILayout.Button("Teal")) board.selected = "Teal";
                if (GUILayout.Button("Rose")) board.selected = "Rose";
            }
        }

        using (GUILayout.Area(new Rect(12, Screen.height - 150, Screen.width - 24, 76)))
        {
            using (GUILayout.Horizontal())
            {
                // An indexed write adds a missing key; an existing score grows.
                if (GUILayout.Button("Score +1"))
                {
                    board.scores[board.selected] += 1;
                    board.result = $"{board.selected}: score added.";
                }
                // Add returns false when the set already holds the key.
                if (GUILayout.Button("Tag once"))
                {
                    var added = board.tagged.Add(board.selected);
                    board.result = added ? "Set.Add: true, a new tag." : "Set.Add: false, already tagged.";
                }
            }
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button("Remove"))
                {
                    board.scores.Remove(board.selected);
                    board.tagged.Remove(board.selected);
                    board.result = $"{board.selected}: score and tag removed.";
                }
                if (GUILayout.Button("Clear"))
                {
                    board.scores.Clear();
                    board.tagged.Clear();
                    board.result = "Both collections are empty.";
                }
            }
        }

        Draw.Text($"Selected: {board.selected}", new float2(16, 62), 15, Color.white);
        Draw.Text("Scores, in insertion order", new float2(16, 88), 12, new Color(0.64f, 0.64f, 0.68f));
        var row = 0;
        foreach (var entry in board.scores)
        {
            var y = 112 + row * 36;
            var color = entry.Key == "Amber" ? new Color(0.98f, 0.75f, 0.14f)
                      : entry.Key == "Teal" ? new Color(0.18f, 0.83f, 0.75f) : new Color(0.98f, 0.44f, 0.52f);
            Draw.Text($"{entry.Key}: {entry.Value}", new float2(16, y), 15, color);
            if (board.tagged.Contains(entry.Key)) Draw.Text("tagged", new float2(Screen.width - 16, y), 12, color, Anchor.UpperRight);
            row += 1;
        }

        // One lookup returns both presence and the score, or zero if absent.
        var found = board.scores.TryGetValue(board.selected, out var score);
        Draw.Text($"TryGet: {found}, out score = {score}", new float2(16, Screen.height - 65), 13, Color.white);
        Draw.Text($"Tags: {board.tagged}", new float2(16, Screen.height - 44), 12, new Color(0.64f, 0.64f, 0.68f));
        Draw.Text(board.result, new float2(16, Screen.height - 23), 12, new Color(0.64f, 0.64f, 0.68f));
    }
}
