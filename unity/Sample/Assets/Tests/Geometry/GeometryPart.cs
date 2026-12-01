using UnityEngine;

// A component of a Box2D part's rules, for GeometryTests: its entity's shapes are on `of`'s body
[Tide.Unity.TidePart("of")]
public sealed class GeometryPart : Tide.Unity.TideComponent, Tide.Unity.ITidePart
{
    public GameObject of;

    GameObject Tide.Unity.ITidePart.TidePartOf => of;

    public override string TideName => "GeometryPart";

    protected override unsafe void ReadLive(byte* values, byte* locals, Tide.Unity.TidePacket packet, Tide.Unity.TideRunner runner)
    {
    }
}
