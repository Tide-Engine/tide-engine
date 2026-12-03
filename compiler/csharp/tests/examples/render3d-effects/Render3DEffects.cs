// docs/examples/render3d-effects.tide, written in C#. Render3D's types come from tide.txt (`tide-cs --tide`); with
// `using Render3D = Tide.Game.Render3D;` they're named as Tide names them. The ribbon's clip is named by a contract
// (RibbonParts), as C# can't read the model's file. Its generated C is the original's but for that contract and its
// lambdas' identities, which Tide hashes from where they're written (with them numbered instead, the same).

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
using Animation = Tide.Animation;

[assembly: Settings(title = "Render3D: skinning, deformation and bloom")]

public struct Main : IScene { }

public struct RibbonParts
{
    public Animation slide;
}

public static class Models
{
    [Asset("assets/render3d/ribbon.gltf")] public static readonly SkinnedMesh<Render3D.MeshVertex, RibbonParts> ribbon;
    [Asset("assets/render3d/sphere.obj")] public static readonly Mesh<Render3D.MeshVertex> sphere;
    [Asset("assets/render3d/cube.obj")] public static readonly Mesh<Render3D.MeshVertex> cube;
}

public struct Ribbon : IComponent { }
public struct Warped : IComponent { }

[Local]
public struct Controls : ISingleton
{
    public bool lightsCreated;
    [Default(true)] public bool open;
    [Default(true)] public bool play;
    [Default(true)] public bool animate;
    [Default(true)] public bool deform;
    [Default(true)] public bool bloom;
    public bool tint;
    public float seconds;
    [Default(0.3f)] public float bend;
    [Default(0.6f)] public float glow;
    [Default(1f)] public float exposure;
    [Default(0.35f)] public float yaw;
    [Default(0.3f)] public float pitch;
    [Default(1f)] public float distance;
    public bool dragging;
    public float pinch;
    public int firstFinger;
    public int secondFinger;
}

public struct TintSettings { public float3 multiplier; }

public static class Effects3D
{
    [On, With(typeof(Main))]
    static void Build(Spawned spawned)
    {
        Spawn(new Ribbon(), new Warped(), new Render3D.SkinnedMeshRenderer { mesh = Models.ribbon },
            new Render3D.Material { baseColor = new Color(0.1f, 0.65f, 0.9f), roughness = 0.4f,
                                    emission = new float3(0.1f, 1.5f, 3), doubleSided = true },
            new Transform { localPosition = new float3(-0.4f, 1.3f, 0) });
        Spawn(new Warped(), new Render3D.MeshRenderer { mesh = Models.sphere },
            new Render3D.Material { baseColor = new Color(1, 0.2f, 0.08f), emission = new float3(6, 0.4f, 0.1f), roughness = 0.3f },
            new Transform { localPosition = new float3(1.8f, 1, 0), localScale = new float3(0.7f) });
        Spawn(new Render3D.MeshRenderer { mesh = Models.cube }, new Render3D.Material { roughness = 1 },
            new Transform { localPosition = new float3(0, -0.15f, 0), localScale = new float3(14, 0.3f, 7) });
    }

    // This example owns its animation clock. Render3D only consumes the pose.
    [View, Before(Render3D.Stages.Prepare)]
    static void Configure(ref Render3D.Renderer renderer, ref Controls controls)
    {
        if (controls.play) controls.seconds += Frame.dt;
        if (!controls.lightsCreated)
        {
            controls.lightsCreated = true;
            Local.Spawn(new Render3D.DirectionalLight { direction = new float3(0.7f, -1.5f, 0.9f), radiance = new float3(3) });
        }
        renderer.bloom.enabled = controls.bloom;
        renderer.bloom.intensity = controls.glow;
        renderer.exposure = controls.exposure;
        renderer.postEffects.Clear();
        if (controls.tint)
        {
            float3 multiplier = new float3(1.2f, 0.85f, 0.65f);
            renderer.postEffects.Add((Texture source, RenderTarget destination) => ApplyTint(source, destination, multiplier));
        }
    }

    [View, Before(Render3D.Stages.Prepare), After(nameof(Configure)), With(typeof(Ribbon))]
    static void AnimateRibbon(ref Render3D.SkinnedMeshRenderer mesh, in Controls controls)
    {
        mesh.pose = null;
        if (controls.animate)
            mesh.pose = Models.ribbon.animations.slide.Sample((Math.Sin(controls.seconds) + 1) * 0.5f);
    }

    static void Bend(Render3D.VertexInput input, ref Render3D.MeshVertex vertex, float amount)
    {
        float slope = 2 * amount * vertex.position.y;
        vertex.position.x += amount * vertex.position.y * vertex.position.y;
        vertex.normal = Math.Normalize(new float3(vertex.normal.x, vertex.normal.y - slope * vertex.normal.x, vertex.normal.z));
        float3 tangent = vertex.tangent.xyz;
        vertex.tangent = new float4(Math.Normalize(new float3(tangent.x + slope * tangent.y, tangent.y, tangent.z)), vertex.tangent.w);
    }

    [View, Before(Render3D.Stages.Prepare), After(nameof(Configure)), With(typeof(Warped))]
    static void ConfigureDeform(ref Render3D.Material material, in Controls controls)
    {
        material.vertex = null;
        if (controls.deform)
        {
            float amount = controls.bend;
            material.vertex = new Render3D.Deform
            {
                vertex = (Render3D.VertexInput input, ref Render3D.MeshVertex vertex) => Bend(input, ref vertex, amount)
            };
        }
    }

    [Frag]
    static void Tint(in Vertex vertex, out Color color, Texture source, in TintSettings settings)
    {
        Color sample = source.Sample(vertex.uv);
        color = Colors.Of(new float3(sample.r, sample.g, sample.b) * settings.multiplier, 1);
    }

    static bool ApplyTint(Texture source, RenderTarget destination, float3 multiplier)
    {
        Draw.Blit(source, destination, TideShaders.Tint, new TintSettings { multiplier = multiplier });
        return true;
    }

    [View, Before(Render3D.Stages.Prepare)]
    static void Camera(ref Render3D.Renderer renderer, ref Controls controls, in Devices devices)
    {
        float panelHeight = controls.open ? 272 : 96;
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
        // Includes the ribbon at all animation/deformation settings and the sphere.
        float3 center = new float3(-0.2f, 1.3f, 0);
        float3 half = new float3(3.1f, 1.4f, 1.1f);
        float cosPitch = Math.Cos(controls.pitch);
        float sinPitch = Math.Sin(controls.pitch);
        float3 outward = new float3(Math.Sin(controls.yaw) * cosPitch, sinPitch, -Math.Cos(controls.yaw) * cosPitch);
        float3 right = new float3(Math.Cos(controls.yaw), 0, Math.Sin(controls.yaw));
        float3 up = Math.Cross(-outward, right);
        float height = Math.Max(Screen.height, 1);
        float tanHalf = Math.Tan(math.radians(45) * 0.5f);
        // Center the exhibit in the space above the panel, with a 15% inset.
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
        // Zoom scales the fitted distance; it is never clamped back to that fit.
        float distance = centerDepth * (cosPitch + ndcY * tanHalf * sinPitch) / cosPitch * controls.distance;
        float dy = ndcY * distance * tanHalf / (cosPitch + ndcY * tanHalf * sinPitch);
        float3 target = center - new float3(0, dy, 0);
        float3 eye = target + outward * distance;
        renderer.camera = new Render3D.Camera
        {
            position = eye, rotation = quaternion.LookRotation(target - eye, new float3(0, 1, 0)), verticalFov = math.radians(45)
        };
        renderer.background = new Color(0.039f, 0.043f, 0.051f);
        renderer.ambientIrradiance = new float3(0.3f);
        renderer.shadows = true;
        // Include the deformed exhibit and its ground shadow at every zoom distance.
        renderer.shadowRange = Math.Dot(center - eye, -outward) + Math.Length(half) + 4;
    }

    [View, After(Render3D.Stages.Present)]
    static void Overlay(ref Controls controls)
    {
        GUI.SetTheme(new GUITheme { radius = 6 });
        float panelHeight = controls.open ? 272 : 96;
        using (GUILayout.Area(new Rect(12, Screen.height - panelHeight, Screen.width - 24, controls.open ? panelHeight - 52 : 44)))
        {
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button(controls.open ? "Hide" : "Controls")) controls.open = !controls.open;
                if (GUILayout.Button("Reset")) { controls.yaw = 0.35f; controls.pitch = 0.3f; controls.distance = 1; }
                if (GUILayout.Button("Zoom +")) controls.distance = Math.Max(0.55f, controls.distance * 0.85f);
                if (GUILayout.Button("Zoom -")) controls.distance = Math.Min(2.5f, controls.distance / 0.85f);
            }
            if (controls.open)
            {
                using (GUILayout.Horizontal()) { GUILayout.Toggle("Play", ref controls.play); GUILayout.Toggle("Pose", ref controls.animate); }
                using (GUILayout.Horizontal()) { GUILayout.Toggle("Deform", ref controls.deform); GUILayout.Toggle("Bloom", ref controls.bloom); }
                GUILayout.Slider("Bend", ref controls.bend, -0.6f, 0.6f);
                GUILayout.Slider("Glow", ref controls.glow, 0, 2);
                using (GUILayout.Horizontal()) { GUILayout.Toggle("Warm tint", ref controls.tint); GUILayout.Slider("Exposure", ref controls.exposure, 0.25f, 2); }
                GUILayout.Label("Drag / swipe to orbit; pinch to zoom");
            }
        }
    }
}
