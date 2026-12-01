using UnityEngine;

// A component of a Box3D box's rules, for GeometryTests: the shape the Scene view draws of it
[Tide.Unity.TideShape("box", "size", "offset")]
public sealed class GeometryBox : Tide.Unity.TideComponent
{
    public Vector3 size = Vector3.one;
    public Vector3 offset;

    public override string TideName => "GeometryBox";

    protected override unsafe void ReadLive(byte* values, byte* locals, Tide.Unity.TidePacket packet, Tide.Unity.TideRunner runner)
    {
    }
}
