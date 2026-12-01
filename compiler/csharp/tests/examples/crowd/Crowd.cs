// docs/examples/crowd.tide, written in C#. Its model is docs/examples/assets/crowd/stalk.glb, found next to the
// lowered file. Its generated C is the original's but for the contract, StalkParts: C# can't read the model's file
// for its clips' and bones' names, so it says the ones it uses (the original with that struct gives the same C).

using System.Collections.Generic;
using Tide;
using Unity.Mathematics;
using UnityEngine;
using Animation = Tide.Animation;
using Math = Tide.Math;

[assembly: Settings(title = "Crowd")]

[Local]
public struct Main : IScene { }

// What the stalk's file has that the code names: its two clips and the bone a bud sits on. C# can't read the file,
// so a contract says them, and tidec checks the file has them.
public struct StalkParts
{
    public Animation sway;
    public Animation bow;
    public Bone bone5;
}

public static class Models
{
    // One model, read twice: as a skinned model for its skeleton and clips, and as
    // a mesh with its bones in each corner, which the GPU skins.
    [Asset("assets/crowd/stalk.glb")] public static readonly SkinnedMesh<Vertex3, StalkParts> stalkModel;
    [Asset("assets/crowd/stalk.glb")] public static readonly Mesh<BakedVertex> stalk;
}

public static class Sizes
{
    public const int ACROSS = 64;              // 64 by 64: 4,096 stalks
    public const float SPACING = 1.1f;
    public const float HEAVIEST_FROM = 30;     // Metres beyond which each corner follows its heaviest bone alone
}

public struct Plant
{
    public float3 at;
    public float phase;
    public Color tint;
    [Default(-100f)] public float bowedAt;
    public BakedFader fader;
}

// A bud on a stalk's tip: where, and the stalk's frame, for its vert
public struct Bud
{
    public float4x4 transform;
    public BakedFrame frame;
}

[Local]
public struct Field : ISingleton
{
    public bool made;
    public BakedPoses poses;
    public BakedClip sway;
    public BakedClip bow;
    public List<Plant> plants;
    public List<BakedInstance> stalks;
    public List<Bud> buds;
    public List<Vertex3> bud;
    public List<int> budFaces;
    public float time;
    public float turn;
}

public static class Crowd
{
    [Frag]
    static void Lit(in BakedVertex vertex, out Color color, in BakedInstance item, in Instance instance)
    {
        float3 normal = instance.Normal(vertex.normal);
        float light = 0.35f + 0.65f * Math.Max(Math.Dot(normal, Math.Normalize(new float3(0.4f, 1, 0.3f))), 0);
        float tip = Math.Saturate(vertex.position.y / 3);
        color = Math.Lerp(item.tint * 0.55f, item.tint, tip) * light;
        color.a = 1;
    }

    // The bud follows the tip's socket, as the rows carry it
    [Vert]
    static void OnTip(ref Vertex3 corner, in Bud item, in BakedPoses poses)
    {
        corner.position = Math.Mul(poses.Socket(item.frame, 0), new float4(corner.position, 1)).xyz;
    }

    [Frag]
    static void BudColor(in Vertex3 corner, out Color color)
    {
        color = new Color(1, 0.85f, 0.35f);
    }

    static void Make(ref Field field)
    {
        field.made = true;
        // Every frame of both clips, 30 a second, posed once: 60 rows and 46 more
        field.poses = BakedPoses.Of(Models.stalkModel.defaultPose);
        field.sway = field.poses.AddClip(Models.stalkModel.animations.sway, 30, Playback.Loop);
        field.bow = field.poses.AddClip(Models.stalkModel.animations.bow, 30);
        field.poses.AddSocket(Models.stalkModel.skeleton.bones.bone5, float4x4.Translate(new float3(0, 0.5f, 0)));
        for (int z = 0; z < Sizes.ACROSS; z++)
        {
            for (int x = 0; x < Sizes.ACROSS; x++)
            {
                int seed = Math.Hash(new int2(x, z));
                float jitter = (seed & 255) / 255.0f;
                field.plants.Add(new Plant
                {
                    at = new float3((x - Sizes.ACROSS / 2) * Sizes.SPACING + jitter * 0.4f, 0, (z - Sizes.ACROSS / 2) * Sizes.SPACING - jitter * 0.3f),
                    phase = ((seed >> 8) & 1023) / 512.0f,
                    tint = new Color(0.25f + 0.2f * jitter, 0.55f + 0.25f * ((seed >> 20) & 255) / 255.0f, 0.3f),
                });
            }
        }
        float s = 0.09f;
        field.bud = new List<Vertex3>
        {
            new Vertex3 { position = new float3(0, s, 0) }, new Vertex3 { position = new float3(s, 0, 0) },
            new Vertex3 { position = new float3(0, 0, s) }, new Vertex3 { position = new float3(-s, 0, 0) },
            new Vertex3 { position = new float3(0, 0, -s) }, new Vertex3 { position = new float3(0, -s, 0) },
        };
        field.budFaces = new List<int> { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 1, 5, 2, 1, 5, 3, 2, 5, 4, 3, 5, 1, 4 };
    }

    [View]
    static void Show(ref Field field)
    {
        if (!field.made) Make(ref field);
        float dt = Math.Min(Frame.dt, 0.1f);
        field.time += dt;
        field.turn += dt * 0.08f;
        var eye = new float3(Math.Sin(field.turn) * 42, 20, Math.Cos(field.turn) * 42);
        Draw.Clear(new Color(0.55f, 0.7f, 0.85f));
        Draw.SetCamera(eye, quaternion.LookRotation(Math.Normalize(new float3(0, -2, 0) - eye), new float3(0, 1, 0)), 50);
        Draw.Plane(new float3(0, 0, 0), new float2(Sizes.ACROSS * Sizes.SPACING + 4), new Color(0.32f, 0.27f, 0.2f));

        // Each stalk sways; now and then one bows, and the fader eases it from
        // one clip to the other and back, where it would snap
        field.stalks.Clear();
        field.buds.Clear();
        int second = (int)field.time;
        for (int i = 0; i < field.plants.Count; i++)
        {
            var plant = field.plants[i];
            if (field.time - plant.bowedAt > 3 && (Math.Hash(new int2(i, second)) & 63) == 0) plant.bowedAt = field.time;
            float since = field.time - plant.bowedAt;
            var frame = since < field.bow.duration ? plant.fader.Play(field.bow, since, dt)
                                                   : plant.fader.Play(field.sway, field.time + plant.phase, dt);
            var to = plant.at - eye;
            frame = frame.HeaviestBone(Math.Dot(to, to) > Sizes.HEAVIEST_FROM * Sizes.HEAVIEST_FROM);
            field.plants[i] = plant;
            var place = float4x4.Translate(plant.at);
            field.stalks.Add(new BakedInstance { transform = place, frame = frame, tint = plant.tint });
            field.buds.Add(new Bud { transform = place, frame = frame });
        }
        // All of them in two draws: the stalks, and the buds on their tips
        Draw.Instanced(Models.stalk, field.stalks, Tide.TideShaders.BakedSkin, TideShaders.Lit, field.poses);
        Draw.Instanced(field.bud, field.budFaces, field.buds, TideShaders.OnTip, TideShaders.BudColor, field.poses);
    }
}
