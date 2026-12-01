// More stand-ins for UnityEngine, beside UnityEngine.cs: the frame's clock and the Console.

namespace UnityEngine
{
    public static class Time
    {
        public static float deltaTime => 0;
        public static float unscaledDeltaTime => 0;
        public static float time => 0;
    }

    public static class Random
    {
        public static int Range(int minInclusive, int maxExclusive) => minInclusive;
        public static float Range(float minInclusive, float maxInclusive) => minInclusive;
        public static float value => 0;
        public static Vector2 insideUnitCircle => default;
        public static Vector3 onUnitSphere => default;
        public static Quaternion rotation => default;
    }

    public static class Debug
    {
        public static void Log(object message) { }
        public static void LogWarning(object message) { }
        public static void LogError(object message) { }
    }
}
