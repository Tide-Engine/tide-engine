// docs/examples/render3d.tide, written in C#. Render3D's types come from tide.txt (`tide-cs --tide`); with
// `using Render3D = Tide.Game.Render3D;` they're named as Tide names them. Its generated C is the original's but for
// one spawn's fields in another order: Tide numbers components in the order they're declared, which the lowering
// writes after the code. `material.shader = new Render3D.Lit { surface = Striped }` is a configured stage's struct.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Render3D = Tide.Game.Render3D;
using Screen = Tide.Screen;
using Transform = Tide.Transform;

[assembly: Settings(title = "Render3D: PBR, shadows and custom surfaces")]

public struct Main : IScene { }

public static class Models
{
    [Asset("assets/render3d/sphere.obj")] public static readonly Mesh<Render3D.MeshVertex> sphere;
    [Asset("assets/render3d/cube.obj")] public static readonly Mesh<Render3D.MeshVertex> cube;
}

public struct Bands : IComponent { [Local] public bool configured; }
public struct Sun : IComponent { }

[Local]
public struct Controls : ISingleton
{
    public bool lightsCreated;
    [Default(1f)] public float exposure;
    [Default(5f)] public float sunlight;
    [Default(true)] public bool shadows;
    [Default(0.64f)] public float yaw;
    [Default(0.38f)] public float pitch;
    [Default(10.8f)] public float distance;
    public bool dragging;
    public float pinch;
    public int firstFinger;
    public int secondFinger;
    [Default(true)] public bool open;
}

public static class Showcase
{
    [On, With(typeof(Main))]
    static void BuildScene(Spawned spawned)
    {
        Spawn(new Render3D.MeshRenderer { mesh = Models.cube },
              new Render3D.Material { baseColor = new Color(0.46f, 0.49f, 0.54f), roughness = 0.9f },
              new Transform { localPosition = new float3(0, -0.15f, 0), localScale = new float3(10, 0.3f, 7) });
        Spawn(new Render3D.MeshRenderer { mesh = Models.sphere },
              new Render3D.Material { baseColor = new Color(0.86f, 0.2f, 0.12f), roughness = 0.25f },
              new Transform { localPosition = new float3(-2.1f, 0.9f, 0), localScale = new float3(0.9f) });
        Spawn(new Render3D.MeshRenderer { mesh = Models.sphere },
              new Render3D.Material { baseColor = new Color(1, 0.78f, 0.33f), metallic = 1, roughness = 0.22f },
              new Transform { localPosition = new float3(0, 0.9f, 0), localScale = new float3(0.9f) });
        Spawn(new Render3D.MeshRenderer { mesh = Models.sphere }, new Bands { },
              new Render3D.Material { baseColor = new Color(0.12f, 0.72f, 0.62f), roughness = 0.5f },
              new Transform { localPosition = new float3(2.1f, 0.9f, 0), localScale = new float3(0.9f, 1.2f, 0.9f) });
        Spawn(new Render3D.MeshRenderer { mesh = Models.cube },
              new Render3D.Material { baseColor = new Color(0.23f, 0.36f, 0.65f), roughness = 0.7f },
              new Transform { localPosition = new float3(0, 0.55f, 2), localScale = new float3(1.1f),
                              localRotation = quaternion.Euler(new float3(0, math.radians(30), 0)) });
    }

    // Local lights can be adjusted by this machine's UI.
    [View, Before(Render3D.Stages.Prepare)]
    static void BuildLights(ref Controls controls)
    {
        if (controls.lightsCreated) return;
        controls.lightsCreated = true;
        Local.Spawn(new Sun { }, new Render3D.DirectionalLight { direction = new float3(-1, -2, 1), radiance = new float3(5) });
        Local.Spawn(new Render3D.DirectionalLight
        {
            direction = new float3(1, -0.4f, -1), radiance = new float3(0.12f, 0.18f, 0.3f), castShadows = false
        });
        Local.Spawn(new Transform { localPosition = new float3(2.1f, 4, -1) }, new Render3D.SpotLight
        {
            direction = new float3(0, -1, 0.3f), intensity = new float3(10, 20, 30), range = 8,
            innerAngle = math.radians(25), outerAngle = math.radians(55), castShadows = true
        });
        Local.Spawn(new Transform { localPosition = new float3(-3, 2, -2) }, new Render3D.PointLight
        {
            intensity = new float3(6, 1.5f, 0.5f), range = 7
        });
    }

    // A material changes a numeric surface, while the package owns lighting/passes.
    static void Striped(Render3D.SurfaceInput input, ref Render3D.Surface surface)
    {
        float band = Math.Sin(input.world.y * 10 + input.world.x * 2);
        surface.roughness = band > 0 ? 0.14f : 0.8f;
        if (band < 0) surface.albedo *= 0.25f;
    }

    [View, Before(Render3D.Stages.Prepare)]
    static void SetCustomSurface(ref Bands bands, ref Render3D.Material material)
    {
        if (bands.configured) return;
        material.shader = new Render3D.Lit { surface = Striped };
        bands.configured = true;
    }

    [View, Before(Render3D.Stages.Prepare), With(typeof(Sun), Local = true)]
    static void ConfigureSun([Local] ref Render3D.DirectionalLight light, in Controls controls)
    {
        light.radiance = new float3(controls.sunlight);
    }

    [View, Before(Render3D.Stages.Prepare)]
    static void CameraAndLight(ref Render3D.Renderer renderer, ref Controls controls, in Devices devices)
    {
        // GUI coordinates count down from the top; device coordinates count up.
        float panelTop = Screen.height - (controls.open ? 208 : 96);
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
        controls.pitch = Math.Clamp(controls.pitch, 0.08f, 1.35f);
        controls.distance = Math.Clamp(controls.distance, 4, 18);
        float3 target = new float3(0, controls.open ? -0.8f : 0.5f, 0);
        float3 eye = target + new float3(Math.Sin(controls.yaw) * Math.Cos(controls.pitch),
            Math.Sin(controls.pitch), -Math.Cos(controls.yaw) * Math.Cos(controls.pitch)) * controls.distance;
        renderer.camera = new Render3D.Camera
        {
            position = eye,
            rotation = quaternion.LookRotation(target - eye, new float3(0, 1, 0)),
            verticalFov = math.radians(45)
        };
        renderer.exposure = controls.exposure;
        renderer.shadows = controls.shadows;
        // Cover the exhibits and their ground shadows at every zoom distance.
        renderer.shadowRange = controls.distance + 8;
        renderer.shadowDistance = 30;
    }

    [View, After(Render3D.Stages.Present)]
    static void Overlay(ref Controls controls)
    {
        GUI.SetTheme(new GUITheme { radius = 6 });
        // Leave the bottom-right stats line its own 40-pixel corner.
        using (GUILayout.Area(new Rect(12, Screen.height - (controls.open ? 208 : 96), Screen.width - 24, controls.open ? 196 : 44)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button(controls.open ? "Hide controls" : "Controls")) controls.open = !controls.open;
                if (GUILayout.Button("Reset camera"))
                {
                    controls.yaw = 0.64f;
                    controls.pitch = 0.38f;
                    controls.distance = 10.8f;
                }
            }
            if (controls.open)
            {
                GUILayout.Label("Drag / swipe to orbit; pinch to zoom");
                using (GUILayout.Horizontal())
                {
                    if (GUILayout.Button("Zoom +")) controls.distance = Math.Max(4, controls.distance - 1);
                    if (GUILayout.Button("Zoom -")) controls.distance = Math.Min(18, controls.distance + 1);
                }
                GUILayout.Slider("Exposure", ref controls.exposure, 0.25f, 3);
                GUILayout.Slider("Sunlight", ref controls.sunlight, 0, 12);
                GUILayout.Toggle("Shadows", ref controls.shadows);
            }
        }
    }
}
