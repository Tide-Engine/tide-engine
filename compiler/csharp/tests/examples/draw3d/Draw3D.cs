// docs/examples/draw3d.tide, written in C# the way a Unity developer would.

using Tide;
using Unity.Mathematics;
using UnityEngine;
using GUI = Tide.GUI;
using Math = Tide.Math;
using Screen = Tide.Screen;

[assembly: Settings(title = "3D")]

[Local]
public struct Main : IScene { }

[Local]
public struct Orbit : ISingleton
{
    [Default(0.7f)] public float yaw;
    [Default(0.6f)] public float pitch;
    [Default(50f)] public float fieldOfView;
    public float wave;
}

public static class Draw3D
{
    [View]
    static void Scenery(in Devices devices, ref Orbit orbit)
    {
        // Drag to look around. Left alone, the camera circles by itself.
        var pointer = devices.pointer;
        if (pointer.press.pressed)
        {
            orbit.yaw += pointer.delta.x * 0.01f;
            orbit.pitch = Math.Clamp(orbit.pitch - pointer.delta.y * 0.01f, 0.15f, 1.4f);
        }
        else orbit.yaw += Frame.dt * 0.25f;
        orbit.wave += Frame.dt * 1.5f;
        if (orbit.wave > Math.TAU) orbit.wave -= Math.TAU;

        // The camera looks along its rotation's +z, from 14 units behind the middle.
        var rotation = quaternion.Euler(new float3(orbit.pitch, orbit.yaw, 0));
        Draw.Clear(new Color(0.086f, 0.086f, 0.094f));
        Draw.SetCamera(new float3(0, 1, 0) - Math.Forward(rotation) * 14, rotation, orbit.fieldOfView);

        // 3D draws hide each other by depth, whatever order they come in.
        Draw.Plane(new float3(0, 0, 0), new float2(11, 11), new Color(0.13f, 0.13f, 0.15f));
        for (var x = -4; x <= 4; x++)
        {
            for (var z = -4; z <= 4; z++)
            {
                var height = 1.3f + Math.Sin(x * 0.8f + orbit.wave) * Math.Cos(z * 0.8f) * 1.1f;
                var shade = height * 0.3f;
                Draw.Cube(new float3(x, height * 0.5f, z), new float3(0.92f, height, 0.92f), new Color(0.3f + shade, 0.22f + shade * 0.75f, 0.08f + shade * 0.08f));
            }
        }
        Draw.Sphere(new float3(0, 4.2f, 0), 0.7f, new Color(0.18f, 0.83f, 0.75f));
        Draw.Cylinder(new float3(0, 3, 0), 0.08f, 1.6f, Color.white);

        Draw.SetScreen();
        Draw.Text("Drag to turn the camera", new float2(16, 14), 16, Color.white);
        GUI.SetTheme(new GUITheme { radius = 6 });
        GUI.Slider(new Rect(16, Screen.height - 48, Screen.width - 32, 32), "Field of view", ref orbit.fieldOfView, 25, 90);
    }
}
