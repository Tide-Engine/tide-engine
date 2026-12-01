using UnityEngine;

// A component of a Box2D box's rules, for GeometryTests: the shape the Scene view draws of it
[Tide.Unity.TideShape("rect", "size", "offset")]
public sealed class GeometryRect : Tide.Unity.TideComponent
{
    public Vector2 size = Vector2.one;
    public Vector2 offset;

    public override string TideName => "GeometryRect";

    protected override unsafe void ReadLive(byte* values, byte* locals, Tide.Unity.TidePacket packet, Tide.Unity.TideRunner runner)
    {
    }
}
