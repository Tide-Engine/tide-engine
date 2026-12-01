// docs/examples/particles.tide, written in C#. The Particles package's types and functions come from tide.txt
// (`tide-cs --tide`): with `using Tide.Game.Particles;`, `Particles.Burst(...)` is the package's function as Tide
// writes it, and its types are named alone (`Renderer`, as `Particles` is the functions' class there). Its generated C is
// the original's but for its lambda's identity, which Tide hashes from where it's written, and functions in another order.

using Tide;
using Tide.Game.Particles;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using GUILayout = Tide.GUILayout;
using Math = Tide.Math;
using Random = Tide.Random;
using Screen = Tide.Screen;

[assembly: Settings(title = "Particles: effects written in code")]

[Local]
public struct Main : IScene { }

[Local]
public struct Effects : ISingleton
{
    public Emitter sparks;
    public Emitter smoke;
    public Renderer renderer;
    [Default(70f)] public float rate;
    [Default(true)] public bool flowing;
}

public static class Effects2D
{
    // An effect is a function: this one chooses the newborn spark's values.
    static void Spark(ref Particle particle, ref Random random)
    {
        float2 direction = random.NextFloat2Direction();
        float speed = random.NextFloat(0.8f, 2.5f);
        particle.position = new float3(0, 0.15f, 0);
        particle.velocity = new float3(direction * speed + new float2(0, 1.7f), 0);
        particle.lifetime = random.NextFloat(0.55f, 1.15f);
        particle.size = new float2(0.07f, 0.11f);
        particle.color = new Color(0.98f, 0.75f, 0.14f);
        particle.endColor = new Color(0.98f, 0.3f, 0.08f, 0);
        particle.rotation = random.NextFloat(Math.TAU);
        particle.angularVelocity = random.NextFloat(-5, 5);
    }

    static void Puff(ref Particle particle, ref Random random)
    {
        float x = random.NextFloat(-0.18f, 0.18f);
        float rise = random.NextFloat(0.6f, 0.9f);
        particle.position = new float3(x, 0.2f, 0);
        particle.velocity = new float3(x * 0.4f, rise, 0);
        particle.lifetime = random.NextFloat(1.5f, 2.3f);
        particle.size = new float2(0.35f);
        particle.endSize = new float2(1.1f);
        particle.color = new Color(0.18f, 0.83f, 0.75f, 0.38f);
        particle.endColor = new Color(0.3f, 0.45f, 0.5f, 0);
        particle.custom.x = random.NextFloat(Math.TAU);
    }

    // Custom movement uses ordinary code too. The package manages age and expiry.
    static void Drift(ref Particle particle, float dt)
    {
        Particles.Integrate(ref particle, dt, acceleration: new float3(0, 0.2f, 0), drag: 0.2f);
        particle.position.x += Math.Sin(particle.age * 4 + particle.custom.x) * dt * 0.18f;
    }

    static void SparkAt(ref Particle particle, ref Random random, float3 position)
    {
        Spark(ref particle, ref random);
        particle.position = position;
    }

    static void BurstAt(ref Emitter emitter, float3 position)
    {
        Particles.Burst(ref emitter, 70,
            (ref Particle particle, ref Random random) => SparkAt(ref particle, ref random, position));
    }

    [View]
    static void Show(ref Effects effects, in Devices devices)
    {
        float dt = Math.Min(Frame.dt, 0.05f);
        Particles.Update(ref effects.sparks, dt, acceleration: new float3(0, -4, 0), drag: 0.5f);
        Particles.Update(ref effects.smoke, dt, Drift);
        if (effects.flowing)
        {
            Particles.Emit(ref effects.sparks, effects.rate, dt, Spark);
            Particles.Emit(ref effects.smoke, effects.rate * 0.25f, dt, Puff);
        }

        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float2(0, 0.75f), 2.7f);
        float panelTop = Screen.height - 140;
        float2 pointer = Screen.Flip(devices.pointer.position);
        if (devices.pointer.press.down && pointer.y > 64 && pointer.y < panelTop)
            BurstAt(ref effects.sparks, new float3(Draw.ScreenToWorld(pointer), 0));

        Particles.DrawSprites(ref effects.renderer, effects.smoke.particles);
        Particles.DrawSprites(ref effects.renderer, effects.sparks.particles, Blend.Add);

        Draw.SetScreen();
        Draw.Text($"{effects.sparks.particles.Count + effects.smoke.particles.Count} particles", new float2(16, 14), 18, Color.white);
        Draw.Text("Click above the controls for a burst", new float2(16, 40), 13, new Color(0.64f, 0.64f, 0.68f));
        GUI.SetTheme(new GUITheme { radius = 6 });
        // Keep the host's stats corner clear below the controls.
        using (GUILayout.Area(new Rect(12, panelTop, Screen.width - 24, 88)))
        {
            GUILayout.Slider("Rate", ref effects.rate, 0, 200);
            using (GUILayout.Horizontal())
            {
                if (GUILayout.Button(effects.flowing ? "Stop flow" : "Start flow")) effects.flowing = !effects.flowing;
                if (GUILayout.Button("Burst")) BurstAt(ref effects.sparks, new float3(0, 0.15f, 0));
                if (GUILayout.Button("Clear"))
                {
                    Particles.Clear(ref effects.sparks);
                    Particles.Clear(ref effects.smoke);
                }
            }
        }
    }
}
