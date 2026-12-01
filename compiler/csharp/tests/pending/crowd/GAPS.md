# crowd: gaps

Shaders and skinned models are the furthest from C# today. The C# doesn't compile, so the lowering's own refusals
(if any) aren't known yet.

1. **The baked-animation types aren't in the C# API.** They're Tide written in tidec (`builtins.c`), which
   `tidec --csharp-api` doesn't write: `BakedVertex`, `BakedInstance`, `BakedPoses` (`Of`, `AddClip`, `AddSocket`,
   `Socket`), `BakedClip` (`duration`), `BakedFrame` (`HeaviestBone`), `BakedFader` (`Play`), the vert `BakedSkin`,
   and the enum `Playback`.
   - e.g. `Crowd.cs:20`: `[Asset("assets/crowd/stalk.glb")] public static readonly Mesh<BakedVertex> stalk;`
   - C#: `error CS0246: The type or namespace name 'BakedVertex' could not be found` (and the rest);
     `Crowd.cs:151`: `error CS0117: 'TideShaders' does not contain a definition for 'BakedSkin'`
   - Tide: as the example, the names are Tide's own.

2. **A skinned model's own names have no C#** (the C# API, and likely a generator's job): `defaultPose`,
   `animations.<clip>`, `skeleton.bones.<bone>` come from the file.
   - `Crowd.cs:91-94`: `Models.stalkModel.defaultPose`, `Models.stalkModel.animations.sway`,
     `Models.stalkModel.skeleton.bones.bone5`
   - C#: `error CS1061: 'SkinnedMesh<Vertex3>' does not contain a definition for 'defaultPose'` (`animations`,
     `skeleton`)
   - Tide: `stalkModel.defaultPose`, `stalkModel.animations.sway`, `stalkModel.skeleton.bones.bone5`

3. **`Instance` has no `Normal`** (the C# API): `Crowd.cs:67`, `instance.Normal(vertex.normal)` (CS1061).

4. **No instanced draws with a vert and a frag** (the C# API; step 3).
   - `Crowd.cs:151`: `Draw.Instanced(Models.stalk, field.stalks, TideShaders.BakedSkin, TideShaders.Lit, field.poses);`
   - `Crowd.cs:152`: `Draw.Instanced(field.bud, field.budFaces, field.buds, TideShaders.OnTip, TideShaders.BudColor, field.poses);`
   - Tide: `Draw.Instanced(stalk, field.stalks, BakedSkin, Lit, field.poses);`,
     `Draw.Instanced(field.bud, field.budFaces, field.buds, OnTip, BudColor, field.poses);`

5. **`[Local]` on a scene is refused** (the lowering): `Crowd.cs:12-13` (TCS0002). Tide: `local scene Main { }`

6. Expected once the rest compiles: `Color * float` (the UnityEngine stand-in lacks Unity's operator, as in `model`)
   at `item.tint * 0.55f`; `var frame = ...; frame = frame.HeaviestBone(...)` and `plant.fader.Play(...)` need
   `mut var`s the lowering may not see (as `random`'s `Random`); and `assets/crowd/stalk.glb` isn't found from
   tide-cs's temporary folder (as in `assets`).
