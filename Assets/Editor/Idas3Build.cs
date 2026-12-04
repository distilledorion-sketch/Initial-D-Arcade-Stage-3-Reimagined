using System;
using System.Diagnostics;
using System.IO;
using UnityEditor;
using UnityEditor.Build.Reporting;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using Debug = UnityEngine.Debug;

[InitializeOnLoad]
public static class Idas3Build
{
    [UnityEditor.Callbacks.PostProcessBuild(99)]
    private static void StageWindowsUpdateHelper(BuildTarget target,string outputPath)
    {
        if(target!=BuildTarget.StandaloneWindows64)return;
        string source=Path.Combine(Application.dataPath,"Resources/UpdateInstaller.exe.bytes");
        if(Idas3UpdateStaging.Hash(source)!=Idas3Updates.UpdateHelperSha256)throw new IOException("Windows update helper checksum differs from the player reference.");
        string folder=Path.Combine(Path.GetDirectoryName(outputPath),Path.GetFileNameWithoutExtension(outputPath)+"_Data","Updater",Idas3Updates.UpdateHelperSha256);
        Idas3UpdateStaging.NoLinks(folder);
        Directory.CreateDirectory(folder);
        string destination=Path.Combine(folder,"UpdateInstaller.exe");
        Idas3UpdateStaging.NoLinks(destination);
        File.Copy(source,destination,true);
    }

    [UnityEditor.Callbacks.PostProcessBuild(100)]
    private static void StageRomInstructions(BuildTarget target,string outputPath)
    {
        if(target!=BuildTarget.StandaloneWindows64)return;
        string folder=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(outputPath)),"rom");
        string readme=Path.Combine(folder,"README.txt");
        if((Directory.Exists(folder)&&(File.GetAttributes(folder)&FileAttributes.ReparsePoint)!=0)||
           (File.Exists(readme)&&(File.GetAttributes(readme)&FileAttributes.ReparsePoint)!=0))
            throw new IOException("ROM instructions cannot be staged through a link.");
        Directory.CreateDirectory(folder);
        // Stage only our instructions. A local original dump is never read or copied.
        File.WriteAllText(readme,Idas3RomValidation.ReadmeText,new System.Text.UTF8Encoding(false));
    }

    [UnityEditor.Callbacks.PostProcessBuild(101)]
    private static void StageCustomMusicInstructions(BuildTarget target,string outputPath)
    {
        if(target!=BuildTarget.StandaloneWindows64)return;
        string folder=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(outputPath)),Idas3CustomRaceMusic.FolderName);
        string readme=Path.Combine(folder,"README.txt");
        if((Directory.Exists(folder)&&(File.GetAttributes(folder)&FileAttributes.ReparsePoint)!=0)||
           (File.Exists(readme)&&(File.GetAttributes(readme)&FileAttributes.ReparsePoint)!=0))
            throw new IOException("Custom music instructions cannot be staged through a link.");
        Directory.CreateDirectory(folder);
        // Only our instructions are staged; never enumerate, read or copy personal tracks.
        File.WriteAllText(readme,Idas3CustomRaceMusic.ReadmeText,new System.Text.UTF8Encoding(false));
    }

    static Idas3Build()
    {
        EditorApplication.delayCall += () => {
            if (!EditorApplication.isPlayingOrWillChangePlaymode && !File.Exists("Assets/Scenes/InitialDUnityScene.unity")) Configure();
        };
        AssemblyReloadEvents.beforeAssemblyReload += StopHosts;
        EditorApplication.playModeStateChanged += state => {
            if (state == PlayModeStateChange.ExitingPlayMode) StopHosts();
        };
    }

    private static void StopHosts()
    {
        foreach (var host in UnityEngine.Object.FindObjectsByType<Idas3Game>(FindObjectsSortMode.None)) host.StopNative();
        foreach (var host in UnityEngine.Object.FindObjectsByType<Idas3SceneGame>(FindObjectsSortMode.None)) host.StopNative();
    }

    [MenuItem("Initial D/Configure Project")]
    public static void Configure()
    {
        PlayerSettings.companyName = "Chris";
        PlayerSettings.productName = "Initial D Unity";
        PlayerSettings.bundleVersion = Idas3CommunityTimes.RequiredSubmissionBuild;
        PlayerSettings.colorSpace = ColorSpace.Gamma;
        PlayerSettings.allowUnsafeCode = true;
        PlayerSettings.defaultScreenWidth = 1280;
        PlayerSettings.defaultScreenHeight = 720;
        PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
        PlayerSettings.resizableWindow = true;
        PlayerSettings.runInBackground = true;
        PlayerSettings.enableFrameTimingStats = true;
        // Imported materials are created at runtime, so scene scanning cannot
        // discover their instanced variants. Keep them in standalone builds.
        var graphics = new SerializedObject(AssetDatabase.LoadAllAssetsAtPath("ProjectSettings/GraphicsSettings.asset")[0]);
        graphics.FindProperty("m_InstancingStripping").intValue = 2; // Keep All
        graphics.ApplyModifiedPropertiesWithoutUndo();
        PlayerSettings.SetUseDefaultGraphicsAPIs(BuildTarget.StandaloneWindows64, false);
        PlayerSettings.SetGraphicsAPIs(BuildTarget.StandaloneWindows64, new[] { GraphicsDeviceType.Direct3D11 });
        PlayerSettings.SetScriptingBackend(UnityEditor.Build.NamedBuildTarget.Standalone, ScriptingImplementation.Mono2x);
        QualitySettings.vSyncCount = 1;
        QualitySettings.antiAliasing = 4;
        // Per-texture anisotropy. Without this the anisoLevel each original
        // material asks for is ignored and angled surfaces alias.
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
        GraphicsSettings.defaultRenderPipeline = null;
        int previousQuality = QualitySettings.GetQualityLevel();
        for (int level = 0; level < QualitySettings.names.Length; ++level)
        {
            QualitySettings.SetQualityLevel(level, false);
            QualitySettings.renderPipeline = null;
        }
        QualitySettings.SetQualityLevel(previousQuality, false);
        var settingsAssets = AssetDatabase.LoadAllAssetsAtPath("ProjectSettings/ProjectSettings.asset");
        if (settingsAssets.Length > 0)
        {
            var settings = new SerializedObject(settingsAssets[0]);
            var inputHandler = settings.FindProperty("activeInputHandler");
            // Keep legacy keyboard/menu input alongside HID gamepad support.
            if (inputHandler != null) { inputHandler.intValue = 2; settings.ApplyModifiedPropertiesWithoutUndo(); }
        }
        var plugin = AssetImporter.GetAtPath("Assets/Plugins/x86_64/Idas3Unity.dll") as PluginImporter;
        if (plugin != null)
        {
            plugin.SetCompatibleWithAnyPlatform(false);
            plugin.SetCompatibleWithEditor(true);
            plugin.SetEditorData("OS", "Windows");
            plugin.SetEditorData("CPU", "x86_64");
            plugin.SetCompatibleWithPlatform(BuildTarget.StandaloneWindows64, true);
            plugin.SetPlatformData(BuildTarget.StandaloneWindows64, "CPU", "x86_64");
            plugin.SaveAndReimport();
        }
        Directory.CreateDirectory("Assets/Scenes");
        const string scenePath = "Assets/Scenes/InitialDUnityScene.unity";
        if (!File.Exists(scenePath))
        {
            // A fresh batch editor starts with an unsaved Untitled scene.
            // Unity forbids additive scene creation in that state; this owned
            // batch process has no user edits to preserve.
            var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene,
                Application.isBatchMode ? NewSceneMode.Single : NewSceneMode.Additive);
            var host = new GameObject("Initial D — Unity game");
            UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(host, scene);
            host.AddComponent<Camera>();
            host.AddComponent<Idas3SceneGame>();
            EditorSceneManager.SaveScene(scene, scenePath);
            if (!Application.isBatchMode) EditorSceneManager.CloseScene(scene, true);
        }
        EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(scenePath, true) };
        AssetDatabase.SaveAssets();
        foreach(string path in Directory.GetFiles("Assets/Resources/Challenger","*.png")){
            var texture=AssetImporter.GetAtPath(path.Replace('\\','/')) as TextureImporter;
            if(texture==null)continue;
            texture.textureCompression=TextureImporterCompression.Uncompressed;
            texture.mipmapEnabled=false;texture.alphaIsTransparency=true;
            texture.wrapMode=TextureWrapMode.Clamp;texture.filterMode=FilterMode.Bilinear;
            texture.SaveAndReimport();
        }
        Debug.Log("Initial D: Windows x64 / Direct3D11 / gamma display configured.");
    }

    [MenuItem("Initial D/Build Windows Player")]
    public static void BuildWindows()
    {
        // Preserve existing build-script callers without replacing the frozen
        // framebuffer-host reference player in Builds/Windows.
        BuildUnityScene();
    }

    public static void RebuildWindowsPlayer(){
        const string output="Builds/Current/InitialDUnity.exe";
        if(!File.Exists(output))throw new FileNotFoundException("Build the complete Windows package first.",output);
        Configure();
        BuildPlayer(output,"Assets/Scenes/InitialDUnityScene.unity");
    }
    public static void RebuildWindowsScripts(){
        const string output="Builds/Current/InitialDUnity.exe";
        if(!File.Exists(output))throw new FileNotFoundException("Build the complete Windows package first.",output);
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},locationPathName=output,
            target=BuildTarget.StandaloneWindows64,options=ScriptBuildOptions(output)});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Windows script build failed: "+report.summary.result);
    }

    // Faster private investigation of managed changes. The caller must retain
    // baseline/output hashes; a scripts-only copy is not release-build evidence.
    // GUI/lifecycle failures here do not rule out stale player data. Confirm
    // them in a clean candidate before attributing them to gameplay changes.
    // Unity may copy Assets plugin binaries: callers must restore their verified
    // native inputs and check all output changes before launching this copy.
    public static void BuildPrivateAllocationDiagnostic(){
        string folder=Environment.GetEnvironmentVariable("IDAS3_DIAGNOSTIC_SCRIPT_PLAYER");
        if(string.IsNullOrWhiteSpace(folder)||!Path.IsPathFullyQualified(folder))
            throw new ArgumentException("An explicit private diagnostic destination is required.");
        folder=Path.GetFullPath(folder);
        string verification=Path.GetFullPath(Path.Combine(Application.dataPath,"../Verification"))+Path.DirectorySeparatorChar;
        if(!folder.StartsWith(verification,StringComparison.OrdinalIgnoreCase)||Directory.Exists(folder)||File.Exists(folder))
            throw new IOException("Allocation profiling requires a NEW destination inside Verification.");
        for(var directory=new DirectoryInfo(Path.GetDirectoryName(folder));directory!=null;directory=directory.Parent)
            if(directory.Exists&&(directory.Attributes&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Diagnostic build paths cannot use directory links.");
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},
            locationPathName=Path.Combine(folder,"InitialDUnity.exe"),target=BuildTarget.StandaloneWindows64,
            options=BuildOptions.Development|BuildOptions.CompressWithLz4HC});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Allocation diagnostic build failed: "+report.summary.result);
        File.WriteAllText(Path.Combine(folder,"PRIVATE_TEST_ONLY.txt"),"Private allocation diagnostic. Never distribute.\n");
        File.WriteAllText(Path.Combine(folder,"DEVELOPMENT_PROFILE_ONLY.txt"),"Development build: profiler overhead, not release FPS.\n");
        File.WriteAllText(Path.Combine(Path.GetDirectoryName(folder),"development-build.json"),JsonUtility.ToJson(new ReleaseBuildReport{
            passed=true,unityVersion=Application.unityVersion,applicationVersion=PlayerSettings.bundleVersion,
            output=folder,buildOptions=report.summary.options.ToString(),scriptsOnly=(report.summary.options&BuildOptions.BuildScriptsOnly)!=0,
            cleanBuildCache=(report.summary.options&BuildOptions.CleanBuildCache)!=0},true));
    }

    public static void RebuildPrivateDiagnosticScripts(){
        string folder=Environment.GetEnvironmentVariable("IDAS3_DIAGNOSTIC_SCRIPT_PLAYER");
        if(string.IsNullOrWhiteSpace(folder)||!Path.IsPathFullyQualified(folder))
            throw new ArgumentException("An explicit private diagnostic player is required.");
        folder=Path.GetFullPath(folder);
        string verification=Path.GetFullPath(Path.Combine(Application.dataPath,"../Verification"))+Path.DirectorySeparatorChar;
        if(!folder.StartsWith(verification,StringComparison.OrdinalIgnoreCase)||
           !File.Exists(Path.Combine(folder,"PRIVATE_TEST_ONLY.txt")))
            throw new IOException("Scripts-only diagnostics require a marked private copy inside Verification.");
        for(var directory=new DirectoryInfo(folder);directory!=null;directory=directory.Parent)
            if((directory.Attributes&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Diagnostic build paths cannot use directory links.");
        string output=Path.Combine(folder,"InitialDUnity.exe");
        if(!File.Exists(output)||!File.Exists(Path.Combine(folder,"InitialDUnity_Data/data.unity3d")))
            throw new FileNotFoundException("Copy a complete compressed Windows player first.");
        var pending=new System.Collections.Generic.Stack<string>();pending.Push(folder);
        while(pending.Count>0)foreach(string entry in Directory.EnumerateFileSystemEntries(pending.Pop())){
            var attributes=File.GetAttributes(entry);
            if((attributes&FileAttributes.ReparsePoint)!=0)throw new IOException("Diagnostic build entries cannot use links.");
            if((attributes&FileAttributes.Directory)!=0)pending.Push(entry);
        }
        var options=ScriptBuildOptions(output);
        if(File.Exists(Path.Combine(folder,"DEVELOPMENT_PROFILE_ONLY.txt")))options|=BuildOptions.Development;
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},locationPathName=output,
            target=BuildTarget.StandaloneWindows64,options=options});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Private script build failed: "+report.summary.result);
    }

    public static void BuildSadamineStaging(){Configure();BuildPlayer("Builds/Staging/InitialDUnity.exe","Assets/Scenes/InitialDUnityScene.unity");}
    public static void BuildMenuPresentationDiagnostic(){Configure();BuildPlayer("Builds/MenuPresentationCheck/InitialDUnity.exe","Assets/Scenes/InitialDUnityScene.unity");}
    public static void RebuildMenuPresentationDiagnosticScripts(){
        const string output="Builds/MenuPresentationCheck/InitialDUnity.exe";
        if(!File.Exists(output))throw new FileNotFoundException("Build the complete diagnostic package first.",output);
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},locationPathName=output,
            target=BuildTarget.StandaloneWindows64,options=ScriptBuildOptions(output)});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Diagnostic script build failed: "+report.summary.result);
    }
    public static void RebuildSadamineStagingScripts(){
        const string output="Builds/Staging/InitialDUnity.exe";
        if(!File.Exists(output))throw new FileNotFoundException("Build the complete staged package first.",output);
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},locationPathName=output,
            target=BuildTarget.StandaloneWindows64,options=ScriptBuildOptions(output)});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Staged script build failed: "+report.summary.result);
    }
    public static void RebuildSadamineStagingPlayer(){
        // A release version change needs player data rebuilt too; scripts-only
        // builds retain Application.version from their original full build.
        const string output="Builds/Staging/InitialDUnity.exe";
        if(!File.Exists(output))throw new FileNotFoundException("Build the complete staged package first.",output);
        Configure();
        BuildPlayer(output,"Assets/Scenes/InitialDUnityScene.unity");
    }
    public static void BuildPerformanceStaging(){
        // Existing isolated package supplies the unchanged runtime assets.
        Configure();
        var report=BuildPipeline.BuildPlayer(new BuildPlayerOptions{
            scenes=new[]{"Assets/Scenes/InitialDUnityScene.unity"},
            locationPathName="Builds/Staging/InitialDUnity.exe",
            target=BuildTarget.StandaloneWindows64,options=BuildOptions.Development});
        if(report.summary.result!=BuildResult.Succeeded)throw new InvalidOperationException("Performance build failed");
    }

    public static void BuildUnityScene()
    {
        Configure();
        const string scenePath = "Assets/Scenes/InitialDUnityScene.unity";
        EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(scenePath,true) };
        AssetDatabase.SaveAssets();
        BuildPlayer("Builds/Current/InitialDUnity.exe",scenePath);
    }

    // The verification runner owns a new output directory and supplies freshly
    // compiled native plugins. Never rebuild Current or rewrite project settings.
    public static void BuildReleaseCandidate()
    {
        if (PlayerSettings.bundleVersion != Idas3CommunityTimes.RequiredSubmissionBuild)
            throw new InvalidOperationException("Player version and Time Attack submission policy must match before building.");
        string output = Environment.GetEnvironmentVariable("IDAS3_RELEASE_OUTPUT");
        string evidence = Environment.GetEnvironmentVariable("IDAS3_RELEASE_EVIDENCE");
        string native = Environment.GetEnvironmentVariable("IDAS3_RELEASE_NATIVE_DIRECTORY");
        foreach (string path in new[] { output, evidence, native })
            if (string.IsNullOrWhiteSpace(path) || !Path.IsPathFullyQualified(path))
                throw new ArgumentException("Release paths must be explicit absolute paths.");
        if (Directory.Exists(output) || File.Exists(output))
            throw new IOException("Release candidate output already exists: " + output);
        if (!File.Exists(Path.Combine(native,"pack_native_assets.exe")))
            throw new FileNotFoundException("Fresh asset packer is missing.");
        foreach (string plugin in new[] { "Idas3Unity.dll", "Idas3WheelFeedback.dll" })
            if (!File.Exists(Path.Combine(native,plugin))) throw new FileNotFoundException("Fresh native plugin missing: " + plugin);
        if (PlayerSettings.GetScriptingBackend(UnityEditor.Build.NamedBuildTarget.Standalone) != ScriptingImplementation.Mono2x ||
            PlayerSettings.colorSpace != ColorSpace.Gamma || GraphicsSettings.defaultRenderPipeline != null)
            throw new InvalidOperationException("Configure the supported Mono / Gamma / built-in pipeline before building a candidate.");
        var apis = PlayerSettings.GetGraphicsAPIs(BuildTarget.StandaloneWindows64);
        if (apis.Length != 1 || apis[0] != GraphicsDeviceType.Direct3D11)
            throw new InvalidOperationException("Release verification requires the configured Direct3D11 player.");
        // A new output directory does not invalidate Unity's shared build cache.
        // Release candidates must rebuild scripts AND player data together.
        var report=BuildPlayer(Path.Combine(output,"InitialDUnity.exe"),"Assets/Scenes/InitialDUnityScene.unity",true);
        string plugins = Path.Combine(output,"InitialDUnity_Data/Plugins/x86_64");
        foreach (string plugin in new[] { "Idas3Unity.dll", "Idas3WheelFeedback.dll" })
        {
            string target = Path.Combine(plugins,plugin);
            if (!File.Exists(target)) throw new FileNotFoundException("Unity did not stage the expected plugin",target);
            File.Copy(Path.Combine(native,plugin),target,true);
        }
        File.WriteAllText(Path.Combine(evidence,"unity-build.json"),JsonUtility.ToJson(new ReleaseBuildReport {
            passed=true,unityVersion=Application.unityVersion,applicationVersion=PlayerSettings.bundleVersion,
            output=Path.GetFullPath(output),
            cleanBuildCache=(report.summary.options&BuildOptions.CleanBuildCache)!=0,
            scriptsOnly=(report.summary.options&BuildOptions.BuildScriptsOnly)!=0,
            buildOptions=report.summary.options.ToString()
        },true));
    }

    [Serializable] private sealed class ReleaseBuildReport
    {
        public bool passed,cleanBuildCache,scriptsOnly;
        public string unityVersion,applicationVersion,output,buildOptions;
    }

    public static void BuildTestPlayer()
    {
        Configure();
        // Separate output AND saves: testing never changes the released player
        // or the user's normal progress, options, or controller bindings.
        PlayerSettings.productName = "Initial D Unity Test";
        AssetDatabase.SaveAssets();
        BuildPlayer("Builds/ControllerAudioLobbyTest/InitialDUnity.exe", "Assets/Scenes/InitialDUnityScene.unity");
        string readme = "Builds/ControllerAudioLobbyTest/READ ME.txt";
        File.WriteAllText(readme, "SEPARATE TEST BUILD - Desktop Current has not been updated.\n" +
            "This build uses its own saves and settings under Initial D Unity Test.\n" +
            "Both multiplayer players must run this same test build.\n\n" +
            File.ReadAllText(readme).Replace("INITIAL D UNITY - CURRENT BUILD", "INITIAL D UNITY - TEST BUILD")
                .Replace("LocalLow\\Chris\\Initial D Unity\\", "LocalLow\\Chris\\Initial D Unity Test\\"));
    }

    public static void BuildIdZeroPreview()
    {
        Configure();
        string product=PlayerSettings.productName;
        try {
            PlayerSettings.productName="Initial D IdZero Preview";
            AssetDatabase.SaveAssets();
            BuildPlayer("Builds/IdZeroPreview/InitialDUnity.exe","Assets/Scenes/InitialDUnityScene.unity");
            File.WriteAllText("Builds/IdZeroPreview/PREVIEW.txt",
                "Gunsai and Odawara integration preview. Select either course in Time Attack or Online Battle.\n"+
                "Odawara runs two laps, with different roads for clockwise/counterclockwise.\n"+
                "Gunsai uses Usui handling; Odawara uses Tsuchisaka handling with 27.05% stronger powered acceleration. Wet scenery is adapted from dry assets.\n"+
                "Uses separate saves under Initial D IdZero Preview. This build has not been published.\n");
        } finally {PlayerSettings.productName=product;AssetDatabase.SaveAssets();}
    }

    public static void BuildSpecialStagePreview()
    {
        Configure();
        string product=PlayerSettings.productName;
        try {
            PlayerSettings.productName="Initial D Course Preview";
            AssetDatabase.SaveAssets();
            BuildPlayer("Builds/SpecialStagePreview/InitialDUnity.exe","Assets/Scenes/InitialDUnityScene.unity");
            File.WriteAllText("Builds/SpecialStagePreview/READ ME.txt",
                "LOCAL SPECIAL STAGE PREVIEW - NOT PUBLISHED\n"+
                "Uses separate saves under Initial D Course Preview.\n"+
                "Select Time Attack, then Myogi (Special Stage), Usui (Special Stage) or Momiji Line.\n"+
                "Both directions, dry/wet and night scenery are available. Online tests require two copies of this build.\n"+
                "These courses have community leaderboard boards; preview save data remains separate from the normal game.\n");
        } finally {
            PlayerSettings.productName=product;
            AssetDatabase.SaveAssets();
        }
    }

    public static void BuildInputFixPlayer()
    {
        Configure();var product=PlayerSettings.productName;var version=PlayerSettings.bundleVersion;
        try {
            PlayerSettings.productName="Initial D Unity Input Test";
            PlayerSettings.bundleVersion="0.3.75-input-fix.1";AssetDatabase.SaveAssets();
            BuildPlayer("Builds/InputFixTest/InitialDUnity.exe","Assets/Scenes/InitialDUnityScene.unity");
            File.WriteAllText("Builds/InputFixTest/READ ME.txt","INPUT FIX TEST - Desktop Current unchanged.\nOptions exit/input recovery and faster keyboard steering.\nExperimental multiplayer authority is NOT enabled.\nThis build uses separate saves under Initial D Unity Input Test.\n");
        }finally {PlayerSettings.productName=product;PlayerSettings.bundleVersion=version;AssetDatabase.SaveAssets();}
    }

    public static void BuildAuthorityPlayer()
    {
        Configure();
        var product=PlayerSettings.productName;var version=PlayerSettings.bundleVersion;
        try {
            PlayerSettings.productName = "Initial D Unity Online Test";
            PlayerSettings.bundleVersion = "0.3.75-authority.1";
            AssetDatabase.SaveAssets();
            BuildPlayer("Builds/OnlineAuthorityTest/InitialDUnity.exe", "Assets/Scenes/InitialDUnityScene.unity");
            foreach(var name in new[]{"READ ME.txt","MULTIPLAYER TEST.txt"})File.Copy("Tools/OnlineAuthority-Test.txt",Path.Combine("Builds/OnlineAuthorityTest",name),true);
            File.WriteAllText("Builds/OnlineAuthorityTest/authority_test.txt", "Experimental input-authority/collision build. Separate saves. Both players must use this build.\n");
        } finally {
            PlayerSettings.productName=product;PlayerSettings.bundleVersion=version;AssetDatabase.SaveAssets();
        }
    }

    private static BuildOptions ScriptBuildOptions(string output)
    {
        string archive=Path.Combine(Path.GetDirectoryName(output),Path.GetFileNameWithoutExtension(output)+"_Data/data.unity3d");
        return BuildOptions.BuildScriptsOnly | (File.Exists(archive)?BuildOptions.CompressWithLz4HC:BuildOptions.None);
    }

    private static BuildReport BuildPlayer(string relativeOutput,string scenePath,bool cleanBuild=false)
    {
        string project = Path.GetFullPath(Path.Combine(Application.dataPath, ".."));
        if (!File.Exists(Path.Combine(project, "Assets/Plugins/x86_64/Idas3Unity.dll")))
            throw new FileNotFoundException("Run Build Native.cmd before building Unity.");
        string output = Path.Combine(project, relativeOutput);
        Directory.CreateDirectory(Path.GetDirectoryName(output));
        var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions {
            scenes = new[] { scenePath }, locationPathName = output,
            target = BuildTarget.StandaloneWindows64,
            options = BuildOptions.CompressWithLz4HC | (cleanBuild?BuildOptions.CleanBuildCache:BuildOptions.None)
        });
        if (report.summary.result != BuildResult.Succeeded)
            throw new InvalidOperationException("Unity build failed: " + report.summary.result);
        // Keep the imported course beside the original runtime data, so the
        // shipped player does not depend on the experimental build or source drive.
        foreach(string pack in Idas3CourseCatalog.Packs){
            string source=Path.Combine(project,"RuntimeAssets",pack);
            string destinationPack=Path.Combine(Path.GetDirectoryName(output),"InitialDUnity_Data/StreamingAssets",pack);
            foreach(string file in Directory.GetFiles(source,"*",SearchOption.AllDirectories)){
                string target=Path.Combine(destinationPack,Path.GetRelativePath(source,file));
                Directory.CreateDirectory(Path.GetDirectoryName(target));File.Copy(file,target,true);
            }
            Idas3PreparedCourseBuild.Stage(pack,source,destinationPack);
        }
        // Post-build staging avoids importing 14,376 native assets into Unity.
        string destination = Path.Combine(Path.GetDirectoryName(output), Path.GetFileNameWithoutExtension(output)+"_Data/StreamingAssets/IDAS3");
        string script = Path.Combine(project, "Tools/Stage-GameData.ps1");
        var start = new ProcessStartInfo("powershell.exe") {
            Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" + script + "\" -DestinationRoot \"" + destination + "\" -CompressAssets",
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = project,
            RedirectStandardOutput = true, RedirectStandardError = true
        };
        string releaseEvidence=Environment.GetEnvironmentVariable("IDAS3_RELEASE_EVIDENCE");
        string releaseNative=Environment.GetEnvironmentVariable("IDAS3_RELEASE_NATIVE_DIRECTORY");
        if(!string.IsNullOrEmpty(releaseEvidence))
            start.Arguments += " -ManifestPath \"" + Path.Combine(releaseEvidence,"game-data-manifest.json") + "\"";
        if(!string.IsNullOrEmpty(releaseNative))
            start.Arguments += " -PackerPath \"" + Path.Combine(releaseNative,"pack_native_assets.exe") + "\"";
        // A PowerShell 7 caller can leave its module path in the editor's
        // environment; the Windows PowerShell 5 staging process needs its own.
        start.EnvironmentVariables.Remove("PSModulePath");
        using (var process = Process.Start(start))
        {
            var stdout = process.StandardOutput.ReadToEndAsync();
            var stderr = process.StandardError.ReadToEndAsync();
            process.WaitForExit();
            string stagingLog = stdout.GetAwaiter().GetResult() + stderr.GetAwaiter().GetResult();
            string stagingLogDirectory=string.IsNullOrEmpty(releaseEvidence)?Path.Combine(project,"Logs"):releaseEvidence;
            Directory.CreateDirectory(stagingLogDirectory);
            File.WriteAllText(Path.Combine(stagingLogDirectory, "staging.log"), stagingLog);
            if (process.ExitCode != 0) throw new InvalidOperationException("Game data staging failed: " + stagingLog);
        }
        File.Copy(Path.Combine(project, "Tools/Player-Readme.txt"),
            Path.Combine(Path.GetDirectoryName(output), "READ ME.txt"), true);
        File.Copy(Path.Combine(project, "Tools/Replay Viewer.cmd"),
            Path.Combine(Path.GetDirectoryName(output), "Replay Viewer.cmd"), true);
        File.Copy(Path.Combine(project, "Tools/Multiplayer-Test.txt"),
            Path.Combine(Path.GetDirectoryName(output), "MULTIPLAYER TEST.txt"), true);
        Debug.Log("Initial D Unity player and all game assets: " + output);
        return report;
    }
}

