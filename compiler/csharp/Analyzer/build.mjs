// The analyzer com.tide.unity ships: the lowering (compiler/csharp/Lowering) inside a Roslyn analyzer
// (compiler/csharp/Analyzer), built with .NET and copied into the package, which needs no .NET to use it.
//
//   node compiler/csharp/Analyzer/build.mjs          builds it (dotnet), copies it in, and records what it was built from
//   node compiler/csharp/Analyzer/build.mjs --check  says whether the DLL in the package is that of the sources as they
//                                                    are, with no .NET: the sources' digest and the DLL's are compared
//                                                    with built-from.txt (CTest tide_csharp_analyzer_fresh runs it)
//
// A change to the lowering or the analyzer is committed with the DLL built again from it.

import { createHash } from "node:crypto";
import { execFileSync } from "node:child_process";
import { copyFileSync, existsSync, readdirSync, readFileSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const csharp = dirname(here);
const repository = dirname(dirname(csharp));
const shipped = join(repository, "unity", "com.tide.unity", "Runtime", "Api", "Analyzer", "Tide.CSharp.Analyzer.dll");
const record = join(here, "built-from.txt");

// What the DLL is made of: the analyzer's sources and project, and the lowering's sources, each by its path from
// compiler/csharp and its text with Windows' line endings as git's
function sources() {
    const files = [];
    const walk = (dir) => {
        for (const name of readdirSync(dir)) {
            const path = join(dir, name);
            if (statSync(path).isDirectory()) {
                if (name !== "bin" && name !== "obj") walk(path);
            } else if (name.endsWith(".cs") || (dir === here && name.endsWith(".csproj"))) {
                files.push(path);
            }
        }
    };
    walk(here);
    walk(join(csharp, "Lowering"));
    const hash = createHash("sha256");
    for (const path of files.map((f) => relative(csharp, f).replaceAll("\\", "/")).sort()) {
        hash.update(path + "\0");
        hash.update(readFileSync(join(csharp, path), "utf8").replaceAll("\r\n", "\n") + "\0");
    }
    return hash.digest("hex");
}

function digest(path) {
    return createHash("sha256").update(readFileSync(path)).digest("hex");
}

if (process.argv.includes("--check")) {
    const said = existsSync(record) ? readFileSync(record, "utf8") : "";
    const want = { sources: sources(), dll: existsSync(shipped) ? digest(shipped) : "none" };
    const stale = Object.entries(want).filter(([key, value]) => !said.includes(`${key} ${value}`));
    if (stale.length) {
        console.error(`The C# analyzer in com.tide.unity isn't built from the sources as they are (${stale.map(([k]) => k).join(", ")} differ): ` +
            "run `node compiler/csharp/Analyzer/build.mjs` and commit the DLL with them");
        process.exit(1);
    }
    console.log("The C# analyzer in com.tide.unity is built from the sources as they are");
    process.exit(0);
}

execFileSync("dotnet", ["build", join(here, "Tide.CSharp.Analyzer.csproj"), "-c", "Release", "-nologo", "-v", "quiet"], { stdio: "inherit" });
copyFileSync(join(here, "bin", "Release", "netstandard2.0", "Tide.CSharp.Analyzer.dll"), shipped);
writeFileSync(record, `sources ${sources()}\ndll ${digest(shipped)}\n`);
console.log(`Built ${relative(repository, shipped).replaceAll("\\", "/")}`);
