# grain: gaps

`docs/examples/grain.tide`. With the frag and the draw removed from the C# and from a copy of the example, and `[Local]` dropped from the scene, the C# lowers, tidec takes it with no warning, and the generated C is that copy's exactly. The frag itself can't be compared: two of its gaps are in its body.

## No draw takes a frag (shaders, step 3)

- C#: `Draw.Mesh(film.corners, film.faces, TideShaders.Develop);` (Grain.cs:72)
- Happened: `error CS1503: Argument 1: cannot convert from 'List<FilmVertex>' to 'List<Tide.Vertex>'` and `Argument 3: cannot convert from 'Tide.FragShader<FilmVertex>' to 'Tide.Texture'`
- Should lower to: `Draw.Mesh(film.corners, film.faces, Develop);`

## A frag can't read its pixel (Tide's `this`)

No spelling exists ("shaders' own (`Pixel`, ...) wait for shaders in C#, step 3"). This follows `Entity entity` being an entity's `this`: a `Pixel` parameter is the frag's.

- C#: `static void Develop(in FilmVertex vertex, out Color color, in Film film, Pixel pixel)` and `Math.Hash((int2)pixel.position)` (Grain.cs:37, 46)
- Happened: `error CS0246: The type or namespace name 'Pixel' could not be found`
- Should lower to: `frag Develop(FilmVertex vertex, out Color color, Film film)` and `Math.Hash(int2(this.position))`

## `Random`'s static rolls aren't in C#

- C#: `float rolled = Random.NextFloat();` and `Random.NextFloat() < film.sparks` (Grain.cs:45, 51), with `using Random = Tide.Random;`
- Happened: `error CS0120: An object reference is required for the non-static field, method, or property 'Random.NextFloat()'` (the API declares the generator's instance methods only, as one C# struct can't have both)
- Should lower to: `float rolled = Random.NextFloat();` and `Random.NextFloat() < film.sparks`. Here it's a roll for the pixel and the frame. The notes list this as a pick awaiting the lead ("`Random`'s instance methods, not the static rolls on the type"); a frag has no generator to call instance methods on, so the static rolls are needed.

## `[Local]` on a scene is refused

- C#: `[Local] public struct Main : IScene { }` (Grain.cs:14-15)
- Happened: `error TCS0002: [Local] on a scene: only components, singletons and events can be this machine's own`
- Should lower to: `local scene Main { }`
