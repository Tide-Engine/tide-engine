// More stand-ins for UnityEngine, beside UnityEngine.cs: the frame's clock and the Console.

namespace UnityEngine
{
    public static class Time
    {
        public static float deltaTime => 0;
        public static float unscaledDeltaTime => 0;
        public static float time => 0;
    }

    public static class Debug
    {
        public static void Log(object message) { }
        public static void LogWarning(object message) { }
        public static void LogError(object message) { }
    }
}
