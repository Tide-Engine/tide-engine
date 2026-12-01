# shaders: gaps

`docs/examples/shaders.tide`. With the draw removed from the C# and from a copy of the example, the C# lowers, tidec takes it with no warning, and the generated C is that copy's exactly. The vert and the frag lower to the example's text (`vert Wave(mut RibbonVertex vertex, Ribbon ribbon)`, `frag Stripes(RibbonVertex vertex, out Color color, Ribbon ribbon)`, bodies the same); without a draw tidec doesn't compile them to WGSL, so their generated shader code wasn't compared.

## No draw takes a vert or a frag (shaders, step 3)

- C#: `Draw.Mesh(ribbon.vertices, ribbon.indices, TideShaders.Wave, TideShaders.Stripes);` (Shaders.cs:89)
- Happened: `error CS1503: Argument 1: cannot convert from 'List<RibbonVertex>' to 'List<Tide.Vertex>'`, and arguments 3 and 4 (`VertShader<RibbonVertex>`, `FragShader<RibbonVertex>`) matched against `Texture` and `Filter`. The generated API leaves out "the draws that name a vert or a frag"; `TideShaders.Wave` and `.Stripes` are generated already.
- Should lower to: `Draw.Mesh(ribbon.vertices, ribbon.indices, Wave, Stripes);` (the lowering already writes a `TideShaders` member as its bare name)
- Needs: `Draw.Mesh<V>(List<V> vertices, List<int> indices, VertShader<V> vert, FragShader<V> frag)` and the frag-only, transform and per-draw-values forms, as instance methods of `RenderTarget` too.
