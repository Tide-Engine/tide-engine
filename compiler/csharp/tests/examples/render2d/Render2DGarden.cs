// docs/examples/render2d.tide, written in C#. Render2D's types come from tide.txt (`tide-cs --tide`); with
// `using Render2D = Tide.Game.Render2D;` they're named as Tide names them, `Render2D.Material`. Its generated C is the
// original's but for a float written `0.1f` where the original writes `0.10f`.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using static Tide.Match;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Render2D = Tide.Game.Render2D;
using Screen = Tide.Screen;
using Texture = Tide.Texture;
using Transform = Tide.Transform;

[assembly: Settings(title = "Render2D: the lantern garden")]

public struct Main : IScene { }

public static class Maps
{
    [Asset("assets/render2d/floor.png")] public static readonly Texture floorMap;
    [Asset("assets/render2d/plate.png")] public static readonly Texture plateMap;
    [Asset("assets/render2d/fern.png")] public static readonly Texture fernMap;
    [Asset("assets/render2d/lamp.png")] public static readonly Texture lampMap;
    [Raw, Asset("assets/render2d/floor-normal.png")] public static readonly Texture floorNormal;
    [Raw, Asset("assets/render2d/plate-normal.png")] public static readonly Texture plateNormal;
    [Raw, Asset("assets/render2d/fern-normal.png")] public static readonly Texture fernNormal;
}

public struct Floor : IComponent { }
public struct Plate : IComponent { }
public struct Fern : IComponent { }
public struct Lamp : IComponent { }
public struct MovingLight : IComponent { }

[Local]
public struct Controls : ISingleton
{
    public bool started;
    [Default(true)] public bool normals;
    [Default(true)] public bool shadows;
    [Default(true)] public bool gi;
    [Default(true)] public bool bloom;
    [Default(true)] public bool animate;
    public float phase;
}

public static class LanternGarden
{
    [On, With(typeof(Main))]
    static void Garden(Spawned spawned)
    {
        Spawn(new Floor(), new Transform(),
            new Render2D.SpriteRenderer { size = new float2(11, 8) },
            new Render2D.Material { roughness = 0.85f });
        for (var y = 0; y < 2; y++)
        {
            for (var x = 0; x < 3; x++)
            {
                float2 at = new float2(-3.4f + (float)x * 3.4f, -2 + (float)y * 4);
                Spawn(new Plate(), new Transform { localPosition = new float3(at, 0.25f) },
                    new Render2D.SpriteRenderer { size = new float2(1.9f) },
                    new Render2D.Material { metallic = 0.65f, roughness = 0.32f });
                Spawn(new Fern(), new Transform { localPosition = new float3(at + new float2(-0.12f, 0.1f), 1.1f),
                                                  localRotation = quaternion.Euler(0, 0, (float)(x + y) * math.radians(37)) },
                    new Render2D.SpriteRenderer { size = new float2(2.1f) },
                    new Render2D.Material { roughness = 0.8f });
            }
        }
        // Thin elevated emissive cards: GI reaches the lower floor beside them.
        Spawn(new Lamp(), new Transform { localPosition = new float3(-1.8f, 0, 1.8f) },
            new Render2D.SpriteRenderer { size = new float2(1.1f) },
            new Render2D.Material { baseColor = new Color(1, 0.66f, 0.17f), emission = new float3(8, 3, 0.35f) });
        Spawn(new Lamp(), new Transform { localPosition = new float3(1.8f, 0, 2.3f) },
            new Render2D.SpriteRenderer { size = new float2(1.1f) },
            new Render2D.Material { baseColor = new Color(0.2f, 0.85f, 1), emission = new float3(0.3f, 4, 8) });
    }

    [View, Before(Render2D.Stages.Prepare)]
    static void Lighting(ref Controls controls, ref Render2D.Renderer renderer, ref Render2D.GlobalIllumination gi)
    {
        if (!controls.started)
        {
            controls.started = true;
            Local.Spawn(new MovingLight(), new Transform { localPosition = new float3(-2, 0, 5) },
                new Render2D.PointLight { intensity = new float3(90, 48, 12), range = 18, castShadows = true });
            Local.Spawn(new Transform { localPosition = new float3(3, 1, 4) },
                new Render2D.PointLight { intensity = new float3(5, 35, 60), range = 15, castShadows = true });
        }
        if (controls.animate)
            controls.phase = Math.Frac((controls.phase + Frame.dt * 0.4f) / (2 * Math.PI)) * (2 * Math.PI);
        float aspect = Math.Max(Screen.width, 1) / Math.Max(Screen.height, 1);
        // Fit the full garden above a compact control panel, also in a narrow embed.
        float usable = Math.Max(0.25f, 1 - 132.0f / Math.Max(Screen.height, 1));
        float size = Math.Max(9 / usable, 12 / aspect);
        renderer.camera.verticalSize = size;
        renderer.camera.position = new float2(0, -(1 - usable) * size * 0.5f);
        renderer.background = new Color(0.086f, 0.086f, 0.094f);
        renderer.ambientIrradiance = new float3(0.08f, 0.10f, 0.14f);
        renderer.shadows = controls.shadows;
        renderer.maxShadowMaps = 12;
        renderer.shadowResolution = 512;
        renderer.exposure = 1.25f;
        renderer.bloom.enabled = controls.bloom;
        renderer.bloom.intensity = 0.25f;
        gi.enabled = controls.gi;
        gi.resolution = 128;
        gi.distance = 6;
    }

    [View, Before(Render2D.Stages.Prepare), With(typeof(MovingLight), Local = true)]
    static void MoveLamp([Local] ref Transform transform, in Controls controls)
    {
        transform.localPosition = new float3(-1.8f + Math.Sin(controls.phase) * 1.7f, Math.Cos(controls.phase) * 2.0f, 4.5f);
    }

    [View, Before(Render2D.Stages.Prepare), With(typeof(Floor))]
    static void FloorMaps(ref Render2D.Material material, in Controls controls)
    {
        material.baseMap = Maps.floorMap;
        if (controls.normals) material.normalMap = Maps.floorNormal;
        else material.normalMap = default;
    }

    [View, Before(Render2D.Stages.Prepare), With(typeof(Plate))]
    static void PlateMaps(ref Render2D.Material material, in Controls controls)
    {
        material.baseMap = Maps.plateMap;
        if (controls.normals) material.normalMap = Maps.plateNormal;
        else material.normalMap = default;
    }

    [View, Before(Render2D.Stages.Prepare), With(typeof(Fern))]
    static void FernMaps(ref Render2D.Material material, in Controls controls)
    {
        material.baseMap = Maps.fernMap;
        if (controls.normals) material.normalMap = Maps.fernNormal;
        else material.normalMap = default;
    }

    [View, Before(Render2D.Stages.Prepare), With(typeof(Lamp))]
    static void LampMaps(ref Render2D.Material material)
    {
        material.baseMap = Maps.lampMap;
    }

    [View, After(Render2D.Stages.Present)]
    static void Panel(ref Controls controls)
    {
        GUI.SetTheme(new GUITheme { radius = 6 });
        using (GUILayout.Area(new Rect(12, Screen.height - 132, Screen.width - 24, 84)))
        {
            GUILayout.Label("THE LANTERN GARDEN");
            using (GUILayout.Horizontal())
            {
                GUILayout.Toggle("Normals", ref controls.normals);
                GUILayout.Toggle("Shadows", ref controls.shadows);
                GUILayout.Toggle("GI", ref controls.gi);
            }
            using (GUILayout.Horizontal())
            {
                GUILayout.Toggle("Bloom", ref controls.bloom);
                GUILayout.Toggle("Move light", ref controls.animate);
            }
        }
    }
}
