using System.IO;
using Tide.Unity;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

// Makes the C# sample's scene and the prefabs its entities show through, and builds its player. In batch mode:
// Unity.exe -batchmode -nographics -noAudio -projectPath . -executeMethod CSharpSetup.Make -quit
public static class CSharpSetup
{
    const string Scene = "Assets/Game.unity";

    [MenuItem("Tide Sample/Make the C# Sample's Scene")]
    public static void Make()
    {
        Directory.CreateDirectory("Assets/Views");
        var ball = View("BallView", Color.red, 1f);
        var player = View("PlayerView", Color.yellow, 0.8f, typeof(Balls.BallLook));
        var crate = View("CrateView", Color.cyan, 0.5f);

        var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var camera = new GameObject("Main Camera", typeof(Camera), typeof(AudioListener)) { tag = "MainCamera" };
        camera.transform.position = new Vector3(0, 0, -10);
        var view = camera.GetComponent<Camera>();
        view.clearFlags = CameraClearFlags.SolidColor;
        view.backgroundColor = new Color(0.1f, 0.1f, 0.12f);
        // The game's entities show through these: the players' (an Owner) first, then every other Ball
        var runner = new GameObject("Tide").AddComponent<TideRunner>();
        runner.views.Add(new TideViewRule { match = "Owner", prefab = player });
        runner.views.Add(new TideViewRule { match = "Balls.Ball", prefab = ball });
        runner.views.Add(new TideViewRule { match = "Glow", prefab = crate });
        // An entity of the scene's, of the game's C# types, authored with the components tide writes of them
        // (Tide.Game.Authoring.Balls.Body and Ball), as any of the game's: Add Component > Tide. Before tide has built
        // the game once there are none, and the TideEntity's list says them as Tide literals.
        var authored = Object.Instantiate(ball);
        authored.name = "Authored Ball";
        authored.transform.position = new Vector3(2, 0, 0);
        var entity = authored.AddComponent<TideEntity>();
        var body = System.Type.GetType("Tide.Game.Authoring.Balls.Body, Tide.Game");
        var tag = System.Type.GetType("Tide.Game.Authoring.Balls.Ball, Tide.Game");
        if (body != null && tag != null)
        {
            var made = new SerializedObject(authored.AddComponent(body));
            made.FindProperty("velocity").vector2Value = new Vector2(10, 0);
            made.FindProperty("radius").floatValue = 30;
            made.ApplyModifiedPropertiesWithoutUndo();
            authored.AddComponent(tag);
        }
        else
        {
            entity.components.Add(new TideAuthoredComponent { type = "Balls.Body", values = "velocity = float2(10, 0), radius = 30" });
            entity.components.Add(new TideAuthoredComponent { type = "Balls.Ball", values = "" });
        }
        EditorSceneManager.SaveScene(scene, Scene);
        EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(Scene, true) };
        AssetDatabase.SaveAssets();
    }

    static GameObject View(string name, Color color, float size, System.Type script = null)
    {
        var path = $"Assets/Views/{name}.prefab";
        var made = GameObject.CreatePrimitive(PrimitiveType.Sphere);
        made.name = name;
        Object.DestroyImmediate(made.GetComponent<Collider>());
        made.transform.localScale = Vector3.one * size;
        var material = new Material(Shader.Find("Unlit/Color")) { color = color };
        AssetDatabase.CreateAsset(material, $"Assets/Views/{name}.mat");
        made.GetComponent<Renderer>().sharedMaterial = material;
        if (script != null) made.AddComponent(script);
        var prefab = PrefabUtility.SaveAsPrefabAsset(made, path);
        Object.DestroyImmediate(made);
        return prefab;
    }

    // This machine's player, into the folder after -tideOut, which checks itself when run with
    // -batchmode -nographics -tide-smoke (CSharpSmoke):
    // Unity.exe -batchmode -nographics -noAudio -projectPath . -executeMethod CSharpSetup.BuildPlayer -tideOut <folder> [-tideIl2cpp] -quit
    public static void BuildPlayer()
    {
        var args = System.Environment.GetCommandLineArgs();
        var at = System.Array.IndexOf(args, "-tideOut");
        var folder = at >= 0 && at + 1 < args.Length ? args[at + 1] : "Builds/Player";
        var target = Application.platform == RuntimePlatform.WindowsEditor ? BuildTarget.StandaloneWindows64
            : Application.platform == RuntimePlatform.OSXEditor ? BuildTarget.StandaloneOSX
            : BuildTarget.StandaloneLinux64;
        var name = target == BuildTarget.StandaloneWindows64 ? "CSharpSample.exe" : target == BuildTarget.StandaloneOSX ? "CSharpSample.app" : "CSharpSample";
        var output = Path.Combine(folder, name);
        // -tideIl2cpp: compiled ahead of time, as consoles' and phones' players are, rather than with Mono
        PlayerSettings.SetScriptingBackend(UnityEditor.Build.NamedBuildTarget.Standalone,
            System.Array.IndexOf(args, "-tideIl2cpp") >= 0 ? ScriptingImplementation.IL2CPP : ScriptingImplementation.Mono2x);
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { Scene },
            locationPathName = output,
            target = target,
        });
        Debug.Log($"CSharpSetup: player build {report.summary.result} in {output}");
        if (report.summary.result != UnityEditor.Build.Reporting.BuildResult.Succeeded) EditorApplication.Exit(1);
    }
}
