# post: gaps

`docs/examples/post.tide`. With the blit removed from the C# and from a copy of the example, and `[Local]` dropped from the scene, the C# lowers, tidec takes it with no warning, and the generated C is that copy's except `Color.white`, Unity's value written as `(tide_color){1, 1, 1, 1}` where the example has `TIDE_COLOR_WHITE` (the same value). The frag lowers to the example's text (`mut var uv`, `source.Sample(uv, Filter.Point)`), except `Color.white` as `Color(1, 1, 1, 1)`. `post.scene.Clear(...)`, `.SetCamera`, `.Circle` and `.Line` on the target lower as written, and `new RenderTarget(512, 512)` to `RenderTarget(512, 512)`.

## No `Draw.Blit` (shaders, step 3)

- C#: `Draw.Blit(post.scene.color, Draw.window, TideShaders.Pixelate);` (Post.cs:62)
- Happened: `error CS0117: 'Draw' does not contain a definition for 'Blit'`
- Should lower to: `Draw.Blit(post.scene.color, Draw.window, Pixelate);`
- Needs: `Draw.Blit(Texture source, RenderTarget target, FragShader<Vertex> frag)` (and its other forms).

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Post.cs:14-15)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
