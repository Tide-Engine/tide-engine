using System.Runtime.CompilerServices;

// The Sample's editor tests reach what the runner keeps beside a GameObject's Tide components
[assembly: InternalsVisibleTo("Tide.Sample.EditorTests")]
// The runtime for game C# says how a Tide.Texture holds one of Unity's textures (TideLayout.TextureNumber)
[assembly: InternalsVisibleTo("Tide.Runtime.CSharp")]
