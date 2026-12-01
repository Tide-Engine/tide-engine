using System.Collections.Generic;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Compilation;
using Tide.Unity;

namespace Tide.Editor
{
    // The game's C# (notes/csharp-front-end.md, In Unity): the analyzer beside Tide.Api's asmdef
    // (Runtime/Api/Analyzer) writes each assembly's Tide to Library/Tide/csharp/<assembly>.tide as Unity compiles it,
    // or <assembly>.none for one with no Tide code, and tide unity builds the .tide files with the project's own. A
    // compile Unity's build cache answers runs no compiler, so Library/Tide made anew (deleted, or a fresh clone whose
    // compiles this machine's cache has) would build a game without the C# of assemblies whose DLLs came from the
    // cache: an assembly referencing Tide.Api with neither file has the scripts compiled again, once a session.
    [InitializeOnLoad]
    static class TideCSharp
    {
        internal const string Folder = "Library/Tide/csharp";
        const string AskedKey = "Tide.CSharpCompiledAgain";

        static TideCSharp()
        {
            if (AssetDatabase.IsAssetImportWorkerProcess()) return;
            // As the scripts load, so a batch run (a build server's, a test run) compiles again before its work
            Check();
            CompilationPipeline.compilationFinished += _ => EditorApplication.delayCall += Check;
        }

        // com.tide.unity's assemblies and com.tide.game's, which hold no game code: the analyzer skips them by these names
        // (TideAnalyzer.PackageAssemblies), and a game's own assembly may be named Tide.Anything else
        internal static readonly string[] PackageAssemblies =
        {
            "Tide.Api", "Tide.Game", "Tide.Runtime", "Tide.Runtime.CSharp", "Tide.Runtime.URP", "Tide.Editor", "Tide.Editor.Android",
            "Tide.Editor.iOS", "Unity.Tide.CodeGen",
        };

        // The assemblies that reference Tide.Api whose compile wrote nothing in Library/Tide/csharp (or `folder`)
        internal static string[] Unlowered(string folder = null)
        {
            folder ??= Path.Combine(TideSettings.ProjectFolder, Folder);
            var missing = new List<string>();
            foreach (var assembly in CompilationPipeline.GetAssemblies())
            {
                if (PackageAssemblies.Contains(assembly.name) || !assembly.assemblyReferences.Any(r => r.name == "Tide.Api")) continue;
                var lowered = Path.Combine(folder, assembly.name);
                if (!File.Exists(lowered + ".tide") && !File.Exists(lowered + ".none")) missing.Add(assembly.name);
            }
            return missing.ToArray();
        }

        static void Check()
        {
            if (EditorApplication.isCompiling || SessionState.GetBool(AskedKey, false) || Unlowered().Length == 0) return;
            SessionState.SetBool(AskedKey, true);
            CompilationPipeline.RequestScriptCompilation(RequestScriptCompilationOptions.CleanBuildCache);
        }
    }
}
