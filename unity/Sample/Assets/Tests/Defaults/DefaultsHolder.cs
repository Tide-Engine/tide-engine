using Tide;
using UnityEngine;

namespace Tide.Sample.Defaults
{
    // A MonoBehaviour's fields get their defaults as Unity makes it (DefaultsCheck)
    public class DefaultsHolder : MonoBehaviour
    {
        public Body body;
        [Default(2)] public int count;
    }
}
