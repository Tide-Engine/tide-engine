using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Unity.CompilationPipeline.Common.ILPostProcessing;

namespace Tide.CodeGen
{
    // Plain C# gives a value its Tide defaults, as Tide does: `default` of a struct is its fields' defaults (spec,
    // Default values), whether a struct says them with [Default] (C# 9) or with field initializers and a parameterless
    // constructor (C# 10 and later). Unity runs this on every assembly it compiles that reaches Tide.Api; what it
    // rewrites is in DefaultsWeave. notes/csharp-front-end.md, The defaults weaver.
    //
    // Unity hands an ILPostProcessor Unity.CompilationPipeline.Common only in an assembly named Unity.*.CodeGen, hence
    // this one's name.
    sealed class TideDefaultsWeaver : ILPostProcessor
    {
        internal const string Api = "Tide.Api";

        public override ILPostProcessor GetInstance()
        {
            return this;
        }

        public override bool WillProcess(ICompiledAssembly compiled)
        {
            return compiled.Name != Api && ApiReach.Reaches(compiled.References);
        }

        public override ILPostProcessResult Process(ICompiledAssembly compiled)
        {
            if (!WillProcess(compiled)) return null;
            using (var weave = new DefaultsWeave(compiled))
            {
                return weave.Run();
            }
        }
    }

    // Whether an assembly reaches Tide.Api, itself or through the assemblies it references: a struct with defaults is
    // declared where Tide.Api is referenced, and used wherever that assembly is, which needn't reference Tide.Api
    // (C# needs no reference to an attribute's assembly to use the field it's on).
    static class ApiReach
    {
        // By file, as Unity's compile writes them again: its references, or null where it can't be read
        static readonly Dictionary<string, (DateTime time, long size, string[] references)> read =
            new Dictionary<string, (DateTime, long, string[])>(StringComparer.OrdinalIgnoreCase);

        static readonly string[] never = { "UnityEngine", "UnityEditor", "System", "Microsoft", "mscorlib", "netstandard", "nunit", "Mono." };

        internal static bool Reaches(IEnumerable<string> references)
        {
            var byName = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var path in references) byName[Path.GetFileNameWithoutExtension(path)] = path;
            if (byName.ContainsKey(TideDefaultsWeaver.Api)) return true;
            var known = new Dictionary<string, bool>(StringComparer.OrdinalIgnoreCase);
            return byName.Keys.ToList().Any(name => Reaches(name, byName, known));
        }

        static bool Reaches(string name, Dictionary<string, string> byName, Dictionary<string, bool> known)
        {
            if (string.Equals(name, TideDefaultsWeaver.Api, StringComparison.OrdinalIgnoreCase)) return true;
            if (known.TryGetValue(name, out var answer)) return answer;
            known[name] = false;
            if (never.Any(prefix => name.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) || !byName.TryGetValue(name, out var path))
                return false;
            var answered = ReferencesOf(path).Any(reference => Reaches(reference, byName, known));
            known[name] = answered;
            return answered;
        }

        static string[] ReferencesOf(string path)
        {
            try
            {
                var file = new FileInfo(path);
                if (!file.Exists) return Array.Empty<string>();
                lock (read)
                {
                    if (read.TryGetValue(path, out var kept) && kept.time == file.LastWriteTimeUtc && kept.size == file.Length) return kept.references;
                }
                string[] names;
                using (var module = ModuleDefinition.ReadModule(path, new ReaderParameters { ReadingMode = ReadingMode.Deferred, ReadSymbols = false }))
                {
                    names = module.AssemblyReferences.Select(reference => reference.Name).ToArray();
                }
                lock (read)
                {
                    read[path] = (file.LastWriteTimeUtc, file.Length, names);
                }
                return names;
            }
            catch (Exception)
            {
                return Array.Empty<string>(); // Not an assembly Cecil reads (a native library given as a reference)
            }
        }
    }
}
