// docs/examples/render3d-materials.tide, written in C#. Render3D's types come from tide.txt (`tide-cs --tide`); with
// `using Render3D = Tide.Game.Render3D;` they're named as Tide names them. Its generated C is the original's but for
// its lambdas' identities, which Tide hashes from where they're written (with them numbered instead, the same), and a
// float written `0.3f` for `0.30f`.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Render3D = Tide.Game.Render3D;
using Screen = Tide.Screen;
using Texture = Tide.Texture;
using Transform = Tide.Transform;

[assembly: Settings(title = "Render3D: maps, cutout shadows and transparency")]

public struct Main : IScene { }

public static class Assets3D
{
    [Asset("assets/render3d/cube.obj")] public static readonly Mesh<Render3D.MeshVertex> cube;
    [Asset("assets/render3d/sphere.obj")] public static readonly Mesh<Render3D.MeshVertex> sphere;
    [Asset("assets/render3d/quad.obj")] public static readonly Mesh<Render3D.MeshVertex> card;
    [Asset("assets/render3d/tiles-base.png")] public static readonly Texture tiles;
    [Asset("assets/render3d/tiles-emission.png")] public static readonly Texture glow;
    [Asset("assets/render3d/leaves.png")] public static readonly Texture leaves;
    [Raw, Asset("assets/render3d/tiles-normal.png")] public static readonly Texture normals;
    [Raw, Asset("assets/render3d/tiles-orm.png")] public static readonly Texture orm;
    [Raw, Asset("assets/render3d/tiles-height.png")] public static readonly Texture heights;
}

public struct Mapped : IComponent { }
public struct Foliage : IComponent { }
public struct Glass : IComponent { }

[Local]
public struct Controls : ISingleton
{
    public bool lightsCreated;
    public int exhibit;
    [Default(true)] public bool open;
    [Default(true)] public bool useOrm;
    [Default(1f)] public float normal;
    [Default(1f)] public float ao;
    [Default(1f)] public float emission;
    [Default(0.65f)] public float roughness;
    [Default(1f)] public float metallic;
    [Default(1f)] public float height;
    [Default(1f)] public float sentHeight;
    [Default(0.5f)] public float cutoff;
    [Default(0.45f)] public float opacity;
    [Default(0.8f)] public float ambient;
    [Default(true)] public bool shadows;
    [Default(0.35f)] public float yaw;
    [Default(0.30f)] public float pitch;
    [Default(1f)] public float distance; // Zoom multiplier over the distance fitting the active exhibit.
    public bool dragging;
    public float pinch;
    public int firstFinger;
    public int secondFinger;
}

public static class Materials3D
{
    [Command, With(typeof(Mapped))]
    static void SetHeight(float scale, ref Render3D.Material material, [Sender] PlayerID sender)
    {
        material.heightScale = Math.Clamp(scale, 0, 0.08f);
    }

    [On, With(typeof(Main))]
    static void BuildScene(Spawned spawned)
    {
        Spawn(new Render3D.MeshRenderer { mesh = Assets3D.cube },
            new Render3D.Material { baseColor = new Color(0.34f, 0.36f, 0.39f), roughness = 0.9f },
            new Transform { localPosition = new float3(0, -0.12f, 0), localScale = new float3(18, 0.24f, 7) });
        // Three exhibits spaced apart: the buttons move the camera between them.
        Spawn(new Mapped { }, new Render3D.MeshRenderer { mesh = Assets3D.cube },
            new Render3D.Material { roughness = 1, metallic = 1, emission = new float3(5), heightScale = 0.08f },
            new Transform { localPosition = new float3(0, 1.05f, 0), localScale = new float3(1.8f),
                            localRotation = quaternion.Euler(0, math.radians(-20), 0) });
        Spawn(new Foliage { }, new Render3D.MeshRenderer { mesh = Assets3D.card },
            new Render3D.Material { mode = Render3D.SurfaceMode.Cutout, doubleSided = true, roughness = 0.8f },
            new Transform { localPosition = new float3(-5, 1.4f, 0), localScale = new float3(2.4f, 2.8f, 1) });
        Spawn(new Render3D.MeshRenderer { mesh = Assets3D.sphere },
            new Render3D.Material { baseColor = new Color(0.95f, 0.7f, 0.15f), roughness = 0.28f },
            new Transform { localPosition = new float3(5, 0.8f, 0.8f), localScale = new float3(0.8f) });
        // Separate, nonintersecting cards make object sorting easy to inspect.
        Spawn(new Glass { }, new Render3D.MeshRenderer { mesh = Assets3D.card },
            new Render3D.Material { mode = Render3D.SurfaceMode.Transparent, doubleSided = true,
                                    baseColor = new Color(0.12f, 0.85f, 0.75f), roughness = 0.25f },
            new Transform { localPosition = new float3(4.65f, 1.1f, -0.55f), localScale = new float3(1.8f, 2.2f, 1) });
        Spawn(new Glass { }, new Render3D.MeshRenderer { mesh = Assets3D.card },
            new Render3D.Material { mode = Render3D.SurfaceMode.Transparent, doubleSided = true,
                                    baseColor = new Color(0.95f, 0.26f, 0.4f), roughness = 0.25f },
            new Transform { localPosition = new float3(5.35f, 1.1f, 0.15f), localScale = new float3(1.8f, 2.2f, 1) });
    }

    [View, Before(Render3D.Stages.Prepare)]
    static void Lights(ref Controls controls)
    {
        if (controls.lightsCreated) return;
        controls.lightsCreated = true;
        Local.Spawn(new Render3D.DirectionalLight
        {
            direction = new float3(0.7f, -1.3f, 0.8f), radiance = new float3(4)
        });
        Local.Spawn(new Render3D.DirectionalLight
        {
            direction = new float3(-1, -0.3f, -1), radiance = new float3(0.3f, 0.4f, 0.6f), castShadows = false
        });
    }

    // Captures are ordinary values. Texture resources stay on Material.
    static void AdjustMaps(Render3D.SurfaceInput input, ref Render3D.Surface surface,
        float normal, float ao, float emission, float roughness, float metallic, bool useOrm)
    {
        surface.normal = Math.Normalize(Math.Lerp(input.normal, surface.normal, normal));
        surface.occlusion = useOrm ? Math.Lerp(1, surface.occlusion, ao) : 1;
        surface.emission *= emission;
        surface.roughness = useOrm ? surface.roughness * roughness : roughness;
        surface.metallic = useOrm ? surface.metallic * metallic : metallic;
    }

    static void AdjustCutoff(Render3D.SurfaceInput input, ref Render3D.Coverage coverage, float cutoff)
    {
        coverage.cutoff = cutoff;
    }

    static void AdjustOpacity(Render3D.SurfaceInput input, ref Render3D.Coverage coverage, float opacity)
    {
        coverage.alpha *= opacity;
    }

    [View, Before(Render3D.Stages.Prepare), With(typeof(Mapped))]
    static void MapMaterial(ref Render3D.Material material, in Controls controls)
    {
        material.baseMap = Assets3D.tiles;
        material.normalMap = Assets3D.normals;
        material.maskMap = Assets3D.orm;
        material.emissionMap = Assets3D.glow;
        material.heightMap = Assets3D.heights;
        float normal = controls.normal;
        float ao = controls.ao;
        float emission = controls.emission;
        float roughness = controls.roughness;
        float metallic = controls.metallic;
        bool useOrm = controls.useOrm;
        material.shader = new Render3D.Lit
        {
            surface = (Render3D.SurfaceInput input, ref Render3D.Surface surface) =>
                AdjustMaps(input, ref surface, normal, ao, emission, roughness, metallic, useOrm)
        };
    }

    [View, Before(Render3D.Stages.Prepare), With(typeof(Foliage))]
    static void LeafMaterial(ref Render3D.Material material, in Controls controls)
    {
        material.baseMap = Assets3D.leaves;
        float cutoff = controls.cutoff;
        material.coverage = (Render3D.SurfaceInput input, ref Render3D.Coverage coverage) =>
            AdjustCutoff(input, ref coverage, cutoff);
    }

    [View, Before(Render3D.Stages.Prepare), With(typeof(Glass))]
    static void GlassMaterial(ref Render3D.Material material, in Controls controls)
    {
        float opacity = controls.opacity;
        material.coverage = (Render3D.SurfaceInput input, ref Render3D.Coverage coverage) =>
            AdjustOpacity(input, ref coverage, opacity);
    }

    [View, Before(Render3D.Stages.Prepare)]
    static void Camera(ref Render3D.Renderer renderer, ref Controls controls, in Devices devices)
    {
        float panelHeight = controls.open ? (controls.exhibit == 0 ? 256 : 200) : 96;
        float panelTop = Screen.height - panelHeight;
        var pointer = devices.pointer;
        if (pointer.press.down) controls.dragging = Screen.Flip(pointer.position).y < panelTop;
        if (!pointer.press.pressed) controls.dragging = false;
        int fingers = 0;
        float2 firstPosition = new float2(0);
        float2 secondPosition = new float2(0);
        int firstId = 0;
        int secondId = 0;
        foreach (var touch in devices.touchscreen.touches)
        {
            if (!touch.press.pressed || Screen.Flip(touch.startPosition).y >= panelTop) continue;
            if (fingers == 0)
            {
                firstPosition = touch.position;
                firstId = touch.id;
            }
            if (fingers == 1)
            {
                secondPosition = touch.position;
                secondId = touch.id;
            }
            fingers += 1;
        }
        if (fingers >= 2)
        {
            float span = Math.Distance(firstPosition, secondPosition);
            if (controls.pinch > 0 && firstId == controls.firstFinger && secondId == controls.secondFinger)
                controls.distance *= controls.pinch / Math.Max(span, 1);
            controls.pinch = span;
            controls.firstFinger = firstId;
            controls.secondFinger = secondId;
            controls.dragging = false;
        }
        else
        {
            controls.pinch = 0;
            if (controls.dragging)
            {
                controls.yaw -= pointer.delta.x * 0.008f;
                controls.pitch -= pointer.delta.y * 0.008f;
            }
        }
        if (Screen.Flip(devices.mouse.position).y < panelTop)
            controls.distance *= Math.Pow(0.85f, devices.mouse.scroll.y);
        controls.pitch = Math.Clamp(controls.pitch, 0.05f, 1.3f);
        controls.distance = Math.Clamp(controls.distance, 0.55f, 2.5f);
        float x = controls.exhibit == 1 ? -5 : (controls.exhibit == 2 ? 5 : 0);
        float3 center = new float3(x, controls.exhibit == 1 ? 1.4f : (controls.exhibit == 2 ? 1.1f : 1.05f),
            controls.exhibit == 2 ? 0.525f : 0);
        float3 half = controls.exhibit == 1 ? new float3(1.2f, 1.4f, 0)
            : (controls.exhibit == 2 ? new float3(1.25f, 1.1f, 1.075f) : new float3(1.16f, 0.9f, 1.16f));
        float cosPitch = Math.Cos(controls.pitch);
        float sinPitch = Math.Sin(controls.pitch);
        float3 outward = new float3(Math.Sin(controls.yaw) * cosPitch, sinPitch, -Math.Cos(controls.yaw) * cosPitch);
        float3 right = new float3(Math.Cos(controls.yaw), 0, Math.Sin(controls.yaw));
        float3 up = Math.Cross(-outward, right);
        float height = Math.Max(Screen.height, 1);
        float tanHalf = Math.Tan(math.radians(45) * 0.5f);
        float ndcY = Math.Clamp(panelHeight / height, 0, 0.9f);
        float halfVisible = (1 - ndcY) * 0.85f;
        float top = ndcY + halfVisible;
        float bottom = ndcY - halfVisible;
        float horizontal = Math.Max(Screen.width / height, 0.1f) * tanHalf * 0.85f;
        float centerDepth = 1;
        for (var i = 0; i < 8; i++)
        {
            float3 corner = half * new float3((i & 1) == 0 ? -1 : 1,
                (i & 2) == 0 ? -1 : 1, (i & 4) == 0 ? -1 : 1);
            float y = Math.Dot(corner, up);
            float z = Math.Dot(corner, -outward);
            centerDepth = Math.Max(centerDepth, Math.Abs(Math.Dot(corner, right)) / horizontal - z);
            centerDepth = Math.Max(centerDepth, (y - top * tanHalf * z) / (halfVisible * tanHalf));
            centerDepth = Math.Max(centerDepth, (bottom * tanHalf * z - y) / (halfVisible * tanHalf));
            centerDepth = Math.Max(centerDepth, 0.2f - z);
        }
        float distance = centerDepth * (cosPitch + ndcY * tanHalf * sinPitch) / cosPitch * controls.distance;
        float dy = ndcY * distance * tanHalf / (cosPitch + ndcY * tanHalf * sinPitch);
        float3 target = center - new float3(0, dy, 0);
        float3 eye = target + outward * distance;
        renderer.camera = new Render3D.Camera
        {
            position = eye, rotation = quaternion.LookRotation(target - eye, new float3(0, 1, 0)), verticalFov = math.radians(45)
        };
        renderer.background = new Color(0.039f, 0.043f, 0.051f);
        renderer.ambientIrradiance = new float3(controls.ambient);
        renderer.shadows = controls.shadows;
        renderer.shadowRange = Math.Dot(center - eye, -outward) + Math.Length(half) + 4;
    }

    [View, After(Render3D.Stages.Present), With(typeof(Mapped))]
    static void Overlay(ref Controls controls)
    {
        GUI.SetTheme(new GUITheme { radius = 6 });
        float panelHeight = controls.open ? (controls.exhibit == 0 ? 256 : 200) : 96;
        using (GUILayout.Area(new Rect(12, Screen.height - panelHeight, Screen.width - 24, controls.open ? panelHeight - 12 : 44)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button(controls.open ? "Hide" : "Controls")) controls.open = !controls.open;
                if (GUILayout.Button("Reset"))
                {
                    controls.yaw = 0.35f;
                    controls.pitch = 0.30f;
                    controls.distance = 1;
                }
                if (GUILayout.Button("Zoom +")) controls.distance = Math.Max(0.55f, controls.distance * 0.85f);
                if (GUILayout.Button("Zoom -")) controls.distance = Math.Min(2.5f, controls.distance / 0.85f);
            }
            if (controls.open)
            {
                using (GUILayout.Horizontal())
                {
                    if (GUILayout.Button("PBR maps")) controls.exhibit = 0;
                    if (GUILayout.Button("Cutout")) controls.exhibit = 1;
                    if (GUILayout.Button("Blend")) controls.exhibit = 2;
                }
                if (controls.exhibit == 0)
                {
                    using (GUILayout.Horizontal())
                    {
                        GUILayout.Slider("Normal", ref controls.normal, 0, 2);
                        GUILayout.Slider("Height", ref controls.height, 0, 1);
                    }
                    using (GUILayout.Horizontal())
                    {
                        GUILayout.Slider("AO", ref controls.ao, 0, 1);
                        GUILayout.Slider("Emission", ref controls.emission, 0, 3);
                    }
                    using (GUILayout.Horizontal())
                    {
                        GUILayout.Slider("Roughness", ref controls.roughness, 0.05f, 1);
                        GUILayout.Slider("Metallic", ref controls.metallic, 0, 1);
                    }
                    GUILayout.Toggle("ORM texture", ref controls.useOrm);
                }
                if (controls.exhibit == 1)
                {
                    GUILayout.Label("Alpha test also cuts the shadow");
                    GUILayout.Slider("Cutoff", ref controls.cutoff, 0.05f, 0.95f);
                    GUILayout.Toggle("Shadows", ref controls.shadows);
                    GUILayout.Label("Orbit behind the double-sided leaves");
                }
                if (controls.exhibit == 2)
                {
                    GUILayout.Label("Orbit around overlapping colored cards");
                    GUILayout.Slider("Opacity", ref controls.opacity, 0, 1);
                    GUILayout.Label("Opaque sphere draws before sorted cards");
                    GUILayout.Label("No refraction or transparent shadows");
                }
                GUILayout.Label("Drag / swipe to orbit; pinch to zoom");
            }
        }
        if (controls.height != controls.sentHeight)
        {
            TideCommands.SetHeight(controls.height * 0.08f);
            controls.sentHeight = controls.height;
        }
    }
}
