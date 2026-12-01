using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Compilation;
using Tide.Unity;

namespace Tide.Editor
{
    // Newer C# for the game's C#, offered in Project Settings > Tide and never added otherwise: `-langversion:12` in
    // the csc.rsp of Assets (Unity's own assemblies: Assembly-CSharp and the rest) and beside each assembly definition
    // in Assets whose assembly references Tide.Api. Unity's supported version is C# 9, which is what Tide's C# is
    // written to; the defaults weaver gives values the same defaults in both (notes/csharp-front-end.md).
    static class TideNewerCSharp
    {
        internal const string Line = "-langversion:12";
        internal const string Mark = "# Tide's newer C# (Project Settings > Tide): turning it off there takes these two lines away";
        const string File = "csc.rsp";

        // Where it goes, as absolute folders: Assets, then the game's assembly definitions' folders
        internal static List<string> Folders()
        {
            var project = TideSettings.ProjectFolder;
            var folders = new List<string> { Path.GetFullPath(UnityEngine.Application.dataPath) };
            foreach (var assembly in CompilationPipeline.GetAssemblies(AssembliesType.Editor))
            {
                if (!assembly.assemblyReferences.Any(r => r.name == "Tide.Api")) continue;
                var definition = CompilationPipeline.GetAssemblyDefinitionFilePathFromAssemblyName(assembly.name);
                if (string.IsNullOrEmpty(definition) || !definition.Replace('\\', '/').StartsWith("Assets/", StringComparison.Ordinal)) continue;
                var folder = Path.GetFullPath(Path.Combine(project, Path.GetDirectoryName(definition) ?? ""));
                if (!folders.Contains(folder, StringComparer.OrdinalIgnoreCase)) folders.Add(folder);
            }
            return folders;
        }

        internal static bool Has(string folder)
        {
            var path = Path.Combine(folder, File);
            return System.IO.File.Exists(path) && System.IO.File.ReadAllLines(path).Any(l => l.Trim() == Mark);
        }

        // A csc.rsp that says a language version of its own: left as it is
        internal static bool OwnVersion(string folder)
        {
            var path = Path.Combine(folder, File);
            if (!System.IO.File.Exists(path) || Has(folder)) return false;
            return System.IO.File.ReadAllLines(path).Any(l => l.TrimStart().StartsWith("-langversion", StringComparison.OrdinalIgnoreCase)
                                                             || l.TrimStart().StartsWith("/langversion", StringComparison.OrdinalIgnoreCase));
        }

        // Adds the two lines where they aren't, keeping a file's own lines; gives the folders left alone
        internal static List<string> Add(IEnumerable<string> folders)
        {
            var left = new List<string>();
            foreach (var folder in folders)
            {
                if (Has(folder)) continue;
                if (OwnVersion(folder))
                {
                    left.Add(folder);
                    continue;
                }
                var path = Path.Combine(folder, File);
                var text = System.IO.File.Exists(path) ? System.IO.File.ReadAllText(path) : "";
                if (text.Length > 0 && !text.EndsWith("\n")) text += "\n";
                System.IO.File.WriteAllText(path, text + Mark + "\n" + Line + "\n");
            }
            return left;
        }

        // Takes the two lines out of each csc.rsp under `root` that has them; a file left with nothing goes, its meta too
        internal static void Remove(string root)
        {
            foreach (var path in Directory.GetFiles(root, File, SearchOption.AllDirectories))
            {
                var lines = System.IO.File.ReadAllLines(path).ToList();
                var at = lines.FindIndex(l => l.Trim() == Mark);
                if (at < 0) continue;
                lines.RemoveAt(at);
                if (at < lines.Count && lines[at].Trim() == Line) lines.RemoveAt(at);
                if (lines.All(string.IsNullOrWhiteSpace))
                {
                    System.IO.File.Delete(path);
                    if (System.IO.File.Exists(path + ".meta")) System.IO.File.Delete(path + ".meta");
                }
                else
                {
                    System.IO.File.WriteAllText(path, string.Join("\n", lines) + "\n");
                }
            }
        }

        static string Shown(string folder)
        {
            var project = TideSettings.ProjectFolder.Replace('\\', '/').TrimEnd('/') + "/";
            var path = folder.Replace('\\', '/');
            return path.StartsWith(project, StringComparison.OrdinalIgnoreCase) ? path.Substring(project.Length) : path;
        }

        static List<string> missing;
        static double lookedAt;

        // Project Settings > Tide's part
        internal static void OnGUI(TideSettings settings)
        {
            var on = UnityEditor.EditorGUILayout.Toggle(new UnityEngine.GUIContent("Newer C# (C# 12)",
                "Adds -langversion:12 to a csc.rsp in Assets and beside each of the game's assembly definitions; off, it takes those lines away."), settings.newerCSharp);
            UnityEditor.EditorGUILayout.HelpBox(
                "Lets the game's C# use C# 12, such as field initializers with a parameterless struct constructor and [With<Owner>], by adding -langversion:12 to a csc.rsp in Assets and beside each of the game's assembly definitions; Unity officially supports C# 9, and Tide gives values the same defaults either way.",
                UnityEditor.MessageType.None);
            if (on != settings.newerCSharp)
            {
                settings.newerCSharp = on;
                settings.Save();
                if (on)
                {
                    var left = Add(Folders());
                    foreach (var folder in left)
                        UnityEngine.Debug.LogWarning($"Tide: {Shown(folder)}/{File} sets its own language version, so it's left as it is.");
                }
                else
                {
                    Remove(UnityEngine.Application.dataPath);
                }
                AssetDatabase.Refresh();
            }
            if (!settings.newerCSharp) return;
            if (missing == null || UnityEditor.EditorApplication.timeSinceStartup > lookedAt + 2)
            {
                missing = Folders().Where(f => !Has(f) && !OwnVersion(f)).ToList();
                lookedAt = UnityEditor.EditorApplication.timeSinceStartup;
            }
            if (missing.Count == 0) return;
            UnityEditor.EditorGUILayout.HelpBox("Not in: " + string.Join(", ", missing.Select(Shown)) + " (an assembly made since it was turned on).", UnityEditor.MessageType.Info);
            if (UnityEngine.GUILayout.Button("Add it there"))
            {
                Add(missing);
                missing = null;
                AssetDatabase.Refresh();
            }
        }
    }
}
