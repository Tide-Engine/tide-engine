# assets: gaps

1. **A grid of colors isn't a `Texture`** (the C# API: no conversion, no overload).
   - `Assets.cs:72`: `Draw.Mesh(new List<Vertex> { ... }, new List<int> { ... }, Art.sprite, Filter.Point);`
   - C#: `error CS1503: Argument 3: cannot convert from 'Tide.Grid2<UnityEngine.Color>' to 'Tide.Texture'`
   - Tide: `Draw.Mesh([...], [0, 1, 2, 0, 2, 3], sprite, Filter.Point);`

2. **`tide-cs --tidec` can't find the asset** (tide-cs): it compiles the lowered Tide in a temporary folder, so
   `art/sprite.png`, relative to the game's files, isn't there.
   - `Assets.cs:16`: `[Asset("art/sprite.png")] public static readonly Grid2<Color> sprite;`
   - tidec: `error: there's no file at 'art/sprite.png' (C:/Users/.../Temp/tide-cs-<guid>/art/sprite.png)`
   - Tide: `asset Grid2<Color> sprite = "art/sprite.png";`, found next to the `.tide`. The lowered file needs a place
     (or tidec an asset root) where its paths mean what they meant beside the C#. Here the C# is in
     `compiler/csharp/tests/...` and the art in `docs/examples/art/`, so a test would also need the asset copied or
     a root to look in.

With 1 written around in a scratch copy and put back in the lowered Tide, compiled next to a copy of
`docs/examples/art/`, tidec takes it and the generated C is the example's but for `Color.white` as Unity's value
(four corners) and the declarations' source lines.
