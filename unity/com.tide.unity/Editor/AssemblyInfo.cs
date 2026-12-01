using System.Runtime.CompilerServices;
using Tide.Unity;

// The Sample's editor tests drive the inspector's Reset and Revert to Prefab as its menus do, and log as the build service does
[assembly: InternalsVisibleTo("Tide.Sample.EditorTests")]
// The Sample's graph editor tests drive the graph model and window as their edits do
[assembly: InternalsVisibleTo("Tide.Sample.GraphTests")]
// The Android build's part, an assembly compiled only where Unity's Android module is
[assembly: InternalsVisibleTo("Tide.Editor.Android")]
[assembly: InternalsVisibleTo("Tide.Editor.iOS")]
// The C# sample's editor tests ask which assemblies' C# isn't lowered (TideCSharp)
[assembly: InternalsVisibleTo("CSharpSample.EditorTests")]
