using System.IO;
using Tide.Unity;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

// Makes the sample's scene and ball prefab: Tools > Tide Sample > Make Scene, or
// Unity.exe -batchmode -projectPath . -executeMethod SampleSetup.Make -quit
// The ball (Roller.prefab) and the pillars in the scene are Tide entities, with
// the game's components (Ball, Spinner): tide reads them as Tide's prefabs
// Roller and Bounce, which Bounce.tide spawns.
public static class SampleSetup
{
    const string Folder = "Assets/Sample";

    [MenuItem("Tools/Tide Sample/Make Scene")]
    public static void Make()
    {
        Directory.CreateDirectory(Folder);
        foreach (var old in new[] { "Ball.prefab", "Roller.prefab", "Bounce.unity", "Bonus.unity", "Ball.mat", "Floor.mat", "Pillar.mat" })
        {
            AssetDatabase.DeleteAsset(Folder + "/" + old);
        }
        var material = new Material(Shader.Find("Standard"));
        AssetDatabase.CreateAsset(material, Folder + "/Ball.mat");
        var floorMaterial = new Material(Shader.Find("Standard")) { color = new Color(0.18f, 0.19f, 0.22f) };
        AssetDatabase.CreateAsset(floorMaterial, Folder + "/Floor.mat");
        var pillarMaterial = new Material(Shader.Find("Standard")) { color = new Color(0.85f, 0.55f, 0.25f) };
        AssetDatabase.CreateAsset(pillarMaterial, Folder + "/Pillar.mat");

        var sphere = GameObject.CreatePrimitive(PrimitiveType.Sphere);
        sphere.name = "Roller";
        Object.DestroyImmediate(sphere.GetComponent<Collider>());
        sphere.GetComponent<MeshRenderer>().sharedMaterial = material;
        // One of Unity's own textures in a local Texture field, which Tide's Marks view draws (Mark.png, as imported)
        var ball = sphere.AddComponent<Tide.Authoring.Ball>();
        ball.mark = AssetDatabase.LoadAssetAtPath<Texture2D>(Folder + "/Mark.png");
        // ...and Unity's own mesh, material and sound, which Tide's code hands back to Unity (Draw.UnityMesh, Audio.Play)
        ball.badge = Resources.GetBuiltinResource<Mesh>("Cube.fbx");
        ball.badgeLook = AssetDatabase.LoadAssetAtPath<Material>(Folder + "/Badge.mat");
        ball.chime = AssetDatabase.LoadAssetAtPath<AudioClip>("Assets/Tide/bonk.wav");
        sphere.AddComponent<BallTint>();
        PrefabUtility.SaveAsPrefabAsset(sphere, Folder + "/Roller.prefab");
        Object.DestroyImmediate(sphere);

        var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var camera = new GameObject("Camera").AddComponent<Camera>();
        camera.tag = "MainCamera";
        camera.transform.position = new Vector3(0, 9, -10);
        camera.transform.rotation = Quaternion.Euler(42, 0, 0);
        camera.clearFlags = CameraClearFlags.SolidColor;
        camera.backgroundColor = new Color(0.039f, 0.043f, 0.051f);
        camera.gameObject.AddComponent<AudioListener>(); // What hears the game's sound (TideAudio)
        var light = new GameObject("Light").AddComponent<Light>();
        light.type = LightType.Directional;
        light.transform.rotation = Quaternion.Euler(50, -30, 0);
        var floor = GameObject.CreatePrimitive(PrimitiveType.Cube);
        floor.name = "Floor";
        floor.transform.localScale = new Vector3(11, 0.2f, 11);
        floor.transform.position = new Vector3(0, -0.1f, 0);
        floor.GetComponent<MeshRenderer>().sharedMaterial = floorMaterial;
        // Two spinning pillars, under a GameObject that's no entity: Tide places them as Unity has them
        var pillars = new GameObject("Pillars").transform;
        pillars.position = new Vector3(0, 0, 3.5f);
        Pillar(pillars, "Pillar", new Vector3(-3.5f, 0.75f, 0), pillarMaterial, 1.5f);
        Pillar(pillars, "Pillar", new Vector3(3.5f, 0.75f, 0), pillarMaterial, -0.75f);
        new GameObject("Tide").AddComponent<TideRunner>();
        EditorSceneManager.SaveScene(scene, Folder + "/Bounce.unity");
        // A scene the match loads when its code says (the ShowBonus command), which Unity then loads beside Bounce
        var bonus = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        Pillar(new GameObject("Bonus").transform, "Totem", new Vector3(0, 0.75f, -3.5f), pillarMaterial, 3f);
        EditorSceneManager.SaveScene(bonus, Folder + "/Bonus.unity");
        MakeOutdoors();
        Debug.Log("SampleSetup: made " + Folder + "/Bounce.unity");
    }

    // What's this machine's of the scenes and prefabs (Bounce.tide's Outdoors and Tuning), which Make makes too:
    // Unity.exe -batchmode -projectPath . -executeMethod SampleSetup.MakeOutdoors -quit
    // Glade.unity, a scene whose contents local code loads (local Scene.Load), its Lantern (a Flame) and Wick local
    // entities, and a second Tuning, which the first leaves out; Lamp.prefab, a Spark with one of Unity's textures, which
    // local code loads too (a component only local entities can have, which a scene, the match's to load too, can't
    // hold); and Bounce.unity's Tuning, a local singleton's component a designer sets with no code, made where it has none.
    public static void MakeOutdoors()
    {
        var mark = AssetDatabase.LoadAssetAtPath<Texture2D>(Folder + "/Mark.png");
        var bounce = EditorSceneManager.OpenScene(Folder + "/Bounce.unity", OpenSceneMode.Single);
        var has = false;
        foreach (var root in bounce.GetRootGameObjects()) has |= root.GetComponent<Tide.Authoring.Tuning>() != null;
        if (!has)
        {
            var tuning = new GameObject("Tuning").AddComponent<Tide.Authoring.Tuning>();
            tuning.speed = 3f;
            tuning.greeting = "hello";
            tuning.steps = new System.Collections.Generic.List<int> { 1, 2, 3 };
            tuning.tint = new Color(0.25f, 0.5f, 1f, 1f);
            tuning.pin = new Tide.Authoring.Pin { label = "here", at = 7 };
            tuning.badge = mark;
            EditorSceneManager.SaveScene(bounce);
        }
        var glade = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var lantern = new GameObject("Lantern");
        lantern.transform.position = new Vector3(2f, 1.5f, -2f);
        lantern.AddComponent<Tide.Authoring.Flame>().size = 5f; // With its TideEntity, which a Tide component requires
        var wick = new GameObject("Wick");
        wick.AddComponent<TideEntity>();
        wick.transform.SetParent(lantern.transform, false);
        wick.transform.localPosition = new Vector3(0f, 0.5f, 0f);
        var again = new GameObject("Tuning Again").AddComponent<Tide.Authoring.Tuning>();
        again.speed = 9f;
        EditorSceneManager.SaveScene(glade, Folder + "/Glade.unity");
        var lamp = new GameObject("Lamp");
        var spark = lamp.AddComponent<Tide.Authoring.Spark>();
        spark.heat = 6f;
        spark.label = "lamp";
        spark.image = mark;
        PrefabUtility.SaveAsPrefabAsset(lamp, Folder + "/Lamp.prefab");
        Object.DestroyImmediate(lamp);
        EditorBuildSettings.scenes = new[]
        {
            new EditorBuildSettingsScene(Folder + "/Bounce.unity", true), // The first: the match loads it as Main starts
            new EditorBuildSettingsScene(Folder + "/Bonus.unity", true),
            new EditorBuildSettingsScene(Folder + "/Glade.unity", true),
        };
        AssetDatabase.SaveAssets();
        Debug.Log("SampleSetup: made " + Folder + "/Glade.unity, Lamp.prefab and Bounce.unity's Tuning");
    }

    // A WebGL player of the scene, into the folder after -tideOut, for web-smoke.mjs:
    // Unity.exe -batchmode -buildTarget WebGL -projectPath . -executeMethod SampleSetup.BuildWeb -tideOut <folder> -quit
    public static void BuildWeb()
    {
        var args = System.Environment.GetCommandLineArgs();
        var at = System.Array.IndexOf(args, "-tideOut");
        var output = at >= 0 && at + 1 < args.Length ? args[at + 1] : "Builds/Web";
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { Folder + "/Bounce.unity" },
            locationPathName = output,
            target = BuildTarget.WebGL,
        });
        Debug.Log($"SampleSetup: WebGL build {report.summary.result} in {output}");
        if (report.summary.result != UnityEditor.Build.Reporting.BuildResult.Succeeded) EditorApplication.Exit(1);
    }

    // An Android player (IL2CPP, ARM64), as the APK after -tideOut, which checks
    // itself when started with the intent's extra `unity` saying -tide-smoke (PlayerSmoke; its lines are in logcat):
    // Unity.exe -batchmode -buildTarget Android -projectPath . -executeMethod SampleSetup.BuildAndroid -tideOut <apk> -quit
    public static void BuildAndroid()
    {
        var args = System.Environment.GetCommandLineArgs();
        var at = System.Array.IndexOf(args, "-tideOut");
        var output = at >= 0 && at + 1 < args.Length ? args[at + 1] : "Builds/Bounce.apk";
        var android = UnityEditor.Build.NamedBuildTarget.Android;
        PlayerSettings.SetScriptingBackend(android, ScriptingImplementation.IL2CPP);
        PlayerSettings.Android.targetArchitectures = AndroidArchitecture.ARM64;
        PlayerSettings.SetApplicationIdentifier(android, "dev.tide.unity.bounce");
        PlayerSettings.Android.minSdkVersion = AndroidSdkVersions.AndroidApiLevel29;
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { Folder + "/Bounce.unity", Folder + "/Bonus.unity", Folder + "/Glade.unity" },
            locationPathName = output,
            target = BuildTarget.Android,
        });
        Debug.Log($"SampleSetup: Android build {report.summary.result} in {output}");
        if (report.summary.result != UnityEditor.Build.Reporting.BuildResult.Succeeded) EditorApplication.Exit(1);
    }

    // An iOS player, as the Xcode project in the folder after -tideOut, with the game in it as sources (Tide's build
    // processor), from any system; a Mac's Xcode builds it. -tideSmoke: the app checks itself as it starts and
    // shows what it found (PlayerSmoke). -tideSimulator: for the iOS simulator, not a device.
    // Unity.exe -batchmode -buildTarget iOS -projectPath . -executeMethod SampleSetup.BuildIos -tideOut <folder> -quit
    public static void BuildIos()
    {
        var args = System.Environment.GetCommandLineArgs();
        var at = System.Array.IndexOf(args, "-tideOut");
        var output = at >= 0 && at + 1 < args.Length ? args[at + 1] : "Builds/iOS";
        var ios = UnityEditor.Build.NamedBuildTarget.iOS;
        PlayerSettings.SetApplicationIdentifier(ios, "dev.tide.unity.bounce");
        PlayerSettings.iOS.sdkVersion = System.Array.IndexOf(args, "-tideSimulator") >= 0 ? iOSSdkVersion.SimulatorSDK : iOSSdkVersion.DeviceSDK;
        // An Apple-silicon Mac's simulator, which is what GitHub's Macs are: Unity's default is Intel's
        PlayerSettings.iOS.simulatorSdkArchitecture = AppleMobileArchitectureSimulator.ARM64;
        var defines = PlayerSettings.GetScriptingDefineSymbols(ios);
        var smoke = System.Array.IndexOf(args, "-tideSmoke") >= 0;
        if (smoke) PlayerSettings.SetScriptingDefineSymbols(ios, defines.Length > 0 ? defines + ";TIDE_SMOKE" : "TIDE_SMOKE");
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { Folder + "/Bounce.unity", Folder + "/Bonus.unity", Folder + "/Glade.unity" },
            locationPathName = output,
            target = BuildTarget.iOS,
        });
        if (smoke) PlayerSettings.SetScriptingDefineSymbols(ios, defines);
        Debug.Log($"SampleSetup: iOS build {report.summary.result} in {output}");
        if (report.summary.result != UnityEditor.Build.Reporting.BuildResult.Succeeded) EditorApplication.Exit(1);
    }

    // A desktop player for this machine, into the folder after -tideOut, which checks itself when run with
    // -batchmode -tide-smoke (PlayerSmoke):
    // Unity.exe -batchmode -projectPath . -executeMethod SampleSetup.BuildPlayer -tideOut <folder> -quit
    public static void BuildPlayer()
    {
        var args = System.Environment.GetCommandLineArgs();
        var at = System.Array.IndexOf(args, "-tideOut");
        var folder = at >= 0 && at + 1 < args.Length ? args[at + 1] : "Builds/Player";
        var target = Application.platform == RuntimePlatform.WindowsEditor ? BuildTarget.StandaloneWindows64
            : Application.platform == RuntimePlatform.OSXEditor ? BuildTarget.StandaloneOSX
            : BuildTarget.StandaloneLinux64;
        var name = target == BuildTarget.StandaloneWindows64 ? "Bounce.exe" : target == BuildTarget.StandaloneOSX ? "Bounce.app" : "Bounce";
        var output = System.IO.Path.Combine(folder, name);
        // -tideIl2cpp: compiled ahead of time, as consoles' and phones' players are, rather than with Mono
        PlayerSettings.SetScriptingBackend(UnityEditor.Build.NamedBuildTarget.Standalone,
            System.Array.IndexOf(args, "-tideIl2cpp") >= 0 ? ScriptingImplementation.IL2CPP : ScriptingImplementation.Mono2x);
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { Folder + "/Bounce.unity", Folder + "/Bonus.unity", Folder + "/Glade.unity" },
            locationPathName = output,
            target = target,
        });
        Debug.Log($"SampleSetup: player build {report.summary.result} in {output}");
        if (report.summary.result != UnityEditor.Build.Reporting.BuildResult.Succeeded) EditorApplication.Exit(1);
    }

    static void Pillar(Transform parent, string name, Vector3 at, Material material, float speed)
    {
        var pillar = GameObject.CreatePrimitive(PrimitiveType.Cube);
        pillar.name = name;
        Object.DestroyImmediate(pillar.GetComponent<Collider>());
        pillar.transform.SetParent(parent, false);
        pillar.transform.localPosition = at;
        pillar.transform.localScale = new Vector3(0.4f, 1.5f, 1.6f);
        pillar.GetComponent<MeshRenderer>().sharedMaterial = material;
        pillar.AddComponent<Tide.Authoring.Spinner>().speed = speed; // With its TideEntity, which a Tide component requires
    }
}
