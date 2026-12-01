using UnityEngine;

// A component of a Box3D joint's rules, for GeometryTests
[Tide.Unity.TideJoint("a", "b", "anchorA", "anchorB", "rotationA", "rotationB")]
public sealed class GeometryJoint : Tide.Unity.TideComponent
{
    public GameObject a, b;
    public Vector3 anchorA, anchorB;
    public Quaternion rotationA = Quaternion.identity, rotationB = Quaternion.identity;

    public override string TideName => "GeometryJoint";

    protected override unsafe void ReadLive(byte* values, byte* locals, Tide.Unity.TidePacket packet, Tide.Unity.TideRunner runner)
    {
    }
}
