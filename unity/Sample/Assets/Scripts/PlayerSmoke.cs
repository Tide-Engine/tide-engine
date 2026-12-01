using System;
using System.Collections;
using Tide.Unity;
using UnityEngine;

// A player's check of itself, for a build with no one at it: run it with
// -batchmode -nographics -tide-smoke (or open a web player's page with
// ?tide-smoke, as web-smoke.mjs does) and it says in its log whether the match
// ran, its ball is shown and the scene's pillars turn, and with a GPU whether
// Tide's renderer drew the game's frag and the cube over the ball into Unity's
// frame, then quits (1 if not).
public sealed class PlayerSmoke : MonoBehaviour
{
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Begin()
    {
        // A desktop player's command line, or a web player's address (index.html?tide-smoke)
        var asked = Array.IndexOf(Environment.GetCommandLineArgs(), "-tide-smoke") >= 0 || Application.absoluteURL.Contains("tide-smoke");
#if UNITY_ANDROID && !UNITY_EDITOR
        // An Android player's, in the intent that started it: am start ... -e unity -tide-smoke
        try
        {
            using var player = new AndroidJavaClass("com.unity3d.player.UnityPlayer");
            using var activity = player.GetStatic<AndroidJavaObject>("currentActivity");
            using var intent = activity.Call<AndroidJavaObject>("getIntent");
            asked |= (intent.Call<string>("getStringExtra", "unity") ?? "").Contains("-tide-smoke");
        }
        catch (Exception)
        {
        }
#endif
#if TIDE_SMOKE
        // A player built to check itself (SampleSetup.BuildIos -tideSmoke): a phone's app has no command line
        asked = true;
#endif
        if (!asked) return;
        new GameObject("Player smoke").AddComponent<PlayerSmoke>();
    }

    // What it found, on the screen, where the player stays open: an iPhone's app has no log at hand and doesn't quit
    string shown = "Tide smoke: running...";

    void OnGUI()
    {
        if (Application.platform != RuntimePlatform.IPhonePlayer) return;
        var style = new GUIStyle(GUI.skin.label) { fontSize = Mathf.Max(18, Screen.height / 32), wordWrap = true };
        style.normal.textColor = shown.EndsWith("PASS") ? Color.green : shown.EndsWith("FAIL") ? Color.red : Color.white;
        GUI.Label(new Rect(Screen.width * 0.05f, Screen.height * 0.08f, Screen.width * 0.9f, Screen.height * 0.5f), shown, style);
    }

    IEnumerator Start()
    {
        // The match first: on the web, Tide's program loads beside Unity's, which takes a moment
        var deadline = Time.realtimeSinceStartup + 30f;
        TideEntity ball = null;
        while (Time.realtimeSinceStartup < deadline && (ball = Ball()) == null) yield return null;
        var pillar = GameObject.Find("Pillars")?.transform.GetChild(0);
        var before = pillar != null ? pillar.rotation : Quaternion.identity;
        var until = Time.realtimeSinceStartup + 2f;
        while (Time.realtimeSinceStartup < until) yield return null;
        var runner = TideRunner.Current;
        ball = Ball();
        var turned = pillar != null && Quaternion.Angle(before, pillar.rotation) > 10f;
        var drew = "no GPU";
        if (SystemInfo.graphicsDeviceType != UnityEngine.Rendering.GraphicsDeviceType.Null) yield return Drew(ball, seen => drew = seen);
        // A GPU Tide's renderer doesn't draw with (Unity's WebGL 2, which has no compute; the iOS simulator's, which has no
        // indirect draws) shows the match all the same
        var drawn = drew == "no GPU" || drew == "yes" || (!TideRender.Supported && drew.StartsWith("not with Tide's renderer"));
        var ok = runner != null && runner.Running && ball != null && ball.Mine && turned && drawn;
        shown = $"Tide smoke: running {runner != null && runner.Running}, ball {(ball != null ? ball.transform.position.ToString("F2") : "none")}, " +
                $"mine {ball != null && ball.Mine}, pillar turned {turned}, drew {drew} ({SystemInfo.graphicsDeviceType}): {(ok ? "PASS" : "FAIL")}";
        Debug.Log(shown);
        if (Application.platform == RuntimePlatform.IPhonePlayer) yield break; // It stays, with what it found on the screen
        Application.Quit(ok ? 0 : 1);
    }

    // Whether Tide's renderer drew into the main camera, as the frame on the screen shows: the plate's orange stripe in
    // the game's frag, and the cube over the ball in its color. "yes", or what it saw.
    static IEnumerator Drew(TideEntity ball, Action<string> said)
    {
        var camera = Camera.main;
        if (ball == null || camera == null)
        {
            said("nothing to look at");
            yield break;
        }
        if (TideRunner.Current == null || !TideRunner.Current.TryGetComponent(out TideRender render) || !render.enabled)
        {
            var there = TideRunner.Current != null && TideRunner.Current.TryGetComponent(out TideRender made) ? $"there, enabled {made.enabled}" : "not there";
            said($"not with Tide's renderer ({there}; {SystemInfo.graphicsDeviceName}, {SystemInfo.graphicsDeviceType}, shader level {SystemInfo.graphicsShaderLevel}, " +
                 $"constant buffers {SystemInfo.supportsSetConstantBuffer}, compute {SystemInfo.supportsComputeShaders}, indirect {SystemInfo.supportsIndirectArgumentsBuffer}, " +
                 $"storage buffers a kernel {SystemInfo.maxComputeBufferInputsCompute}, a frag {SystemInfo.maxComputeBufferInputsFragment}, " +
                 $"a vert {SystemInfo.maxComputeBufferInputsVertex}; pipeline {(UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline != null ? "scriptable" : "built-in")})");
            yield break;
        }
        Texture2D read;
        if (Application.isBatchMode)
        {
            // No window, so no screen to read: the camera drawn into a texture of its own, once the game's frames are
            // for that size
            var target = RenderTexture.GetTemporary(640, 480, 24);
            camera.targetTexture = target;
            yield return null;
            yield return null;
            camera.Render();
            RenderTexture.active = target;
            read = new Texture2D(640, 480, TextureFormat.RGBA32, false);
            read.ReadPixels(new Rect(0, 0, 640, 480), 0, 0);
            read.Apply();
            RenderTexture.active = null;
        }
        else
        {
            yield return new WaitForEndOfFrame();
            read = ScreenCapture.CaptureScreenshotAsTexture();
        }
        if (read == null)
        {
            said("no frame to read");
            yield break;
        }
        Color At(Vector3 world)
        {
            var p = camera.WorldToScreenPoint(world);
            return read.GetPixel(Mathf.RoundToInt(p.x), Mathf.RoundToInt(p.y));
        }
        static bool Near(Color a, Color b) => Mathf.Abs(a.r - b.r) < 0.05f && Mathf.Abs(a.g - b.g) < 0.05f && Mathf.Abs(a.b - b.b) < 0.05f;
        var stripe = At(new Vector3(-1.1f, 0.02f, -2.25f));
        var cube = At(ball.transform.position + new Vector3(0, 1.2f, 0));
        var color = ball.GetComponent<Tide.Game.Authoring.Ball>().color;
        Destroy(read);
        said(Near(stripe, new Color(1f, 0.5f, 0f)) && Near(cube, color) ? "yes" : $"stripe {stripe}, cube {cube} for {color}");
    }

    static TideEntity Ball()
    {
        foreach (var view in FindObjectsByType<TideEntity>())
        {
            if (view.Showing && view.GetComponent<Tide.Game.Authoring.Ball>() != null) return view;
        }
        return null;
    }
}