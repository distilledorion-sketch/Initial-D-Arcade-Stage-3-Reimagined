#if IDAS3_PORTABLE_PLAYER && UNITY_STANDALONE_WIN && !UNITY_EDITOR
using PlayerStorage = Idas3DiscStorage;
#else
using PlayerStorage = UnityEngine.Application;
#endif
using System;
using System.IO;
using System.Runtime.InteropServices;
using UnityEngine;
using Idas3.Multiplayer;

// Unity owns drawing, cameras, lights and audio output. The original C++
// simulation and presentation timelines remain the authoritative data model.
[DefaultExecutionOrder(-100)]
[RequireComponent(typeof(Camera))]
public sealed class Idas3SceneGame : MonoBehaviour
{
    // Actual output dimensions, refreshed on every window/target resize.
    public int renderWidth = 1280, renderHeight = 720;
    public bool audioEnabled = true;
    [SerializeField] private string stage;
    private bool stageIsMenu;
    private int stageNumber = int.MinValue;
    [SerializeField] private float speedKmh;
    [SerializeField] private float simulationAndSubmissionMs;
    private bool ready, stopping;
    private string failure;
    private string failureReport, failureReportPath, failureTitle;
    private Vector2 failureScroll;
    private Idas3SceneRenderer scene;
    internal Idas3ShowcaseEffects Stage8Aura {get;private set;}
    private Idas3UnityUi ui;
    private Idas3UnityAudio sound;
    private Idas3MultiplayerSession multiplayer;
    private ulong presentedOnlineRace;
    private Idas3MultiplayerMenu multiplayerMenu;
    private Idas3ChallengerOverlay challenger;
    private Idas3GameOptions gameOptions;
    private Idas3PauseMenu pauseMenu;
    private Idas3ReplayLibrary replayLibrary;
    private Idas3LiveAttract liveAttract;
    internal void EndLiveAttract() => liveAttract?.Stop();
    private Idas3TimeAttackGhost timeAttackGhost;
    private Idas3ControlBindings controlBindings;
    private Idas3ControllerDevices controllerDevices = new Idas3ControllerDevices();
    private Idas3WheelFeedback wheelFeedback;
    private Idas3ControllerVibration controllerVibration;
    private bool feedbackExportUnavailable;
    internal Idas3ControllerDevices ControllerDevices => controllerDevices;
    internal Idas3ControlBindings ControlBindings => controlBindings;
    internal Idas3Native.FrameInput DiagnosticSubmittedInput { get; private set; }
    private readonly Idas3UserTracks userTracks=new Idas3UserTracks();
    private double nextTrackCheck;
    private readonly Idas3RankedMaps rankedMaps=new Idas3RankedMaps();
    private void RefreshOptionalTracks(){
        int mask=rankedMaps.Discover(true);
        if((userTracks.Discover()>0||(mask&((1<<9)|(1<<10)|(7<<15)))!=0)&&FindAnyObjectByType<Idas8HakoneCourse>()==null)
            new GameObject("Imported courses").AddComponent<Idas8HakoneCourse>();
        if((mask&(15<<11))!=0&&FindAnyObjectByType<IdasSpecialStageEnnaCourse>()==null)
            new GameObject("Special Stage courses").AddComponent<IdasSpecialStageEnnaCourse>();
    }
    private bool precisePedalExportUnavailable;
    private static readonly Idas3PrecisePedals.LegacyStep LegacyPedalStep=Idas3SceneStep;
    private static readonly Idas3PrecisePedals.PreciseStep PrecisePedalStep=Idas3Native.Idas3SceneStepWithPedals;
    private Idas3RaceMusicCatalog raceMusic;
    private Idas3RaceMusicMenu raceMusicMenu;
    internal Idas3CustomRaceMusic CustomMusic {get;private set;}
    private bool saveCarLevelsLoaded, saveCarLevelsWarned;
    private int musicPickerContext;
    private static readonly Func<KeyCode,bool> ReadPhysicalKey = Input.GetKey, ReadNoKey = NoKeyHeld;
    internal Idas3RaceMusicCatalog RaceMusic => raceMusic;
    internal Idas3RaceMusicMenu RaceMusicMenu => raceMusicMenu;
    private readonly Idas3MenuInputRouter menuInput = new Idas3MenuInputRouter();
    private bool diagnosticMode, preservePauseOnClose, startFocusPending;
    private bool? diagnosticFocusOverride;
    private bool appliedBackgroundMute;
    internal Idas3GameOptions GameOptions => gameOptions;
    internal Idas3PauseMenu PauseMenu => pauseMenu;
    internal Idas3MultiplayerSession MultiplayerSession => multiplayer;
    internal bool? DiagnosticFocusOverride
    {
        get => diagnosticFocusOverride;
        set
        {
            if (!diagnosticMode) throw new InvalidOperationException("Focus injection requires an isolated diagnostic session.");
            diagnosticFocusOverride = value;
        }
    }
    private bool Focused => diagnosticFocusOverride ?? Application.isFocused;
    private bool OnlineRace => multiplayer != null && multiplayer.IsRacing;
    internal bool CanViewReplay => ready && !stopping && !OnlineRace && !multiplayer.InLobby && !multiplayer.Busy && !multiplayer.ChallengerPending;
    internal void SetReplayPresentation(bool playback){
        scene.SetWorldVisible(!playback);
        pauseMenu.enabled=!playback;
        timeAttackGhost.enabled=!playback;
        if(playback){
            wheelFeedback?.Stop();controllerVibration?.Stop();
            sound.StopOutput();
        }else if(!stopping){
            if(audioEnabled)sound.Initialize();
            controlBindings.BlockStartUntilRelease();
            menuInput.VisibilityChanged(pauseMenu.IsOpen,Time.frameCount);
            RefreshScene();
        }
    }
    private bool GameplayInputContext => OnlineRace || (Status.flags & 1u) == 0;
    private bool CanOpenPause => ready && (Status.flags & (1u | 32u | 512u | 1024u | 4096u)) == 0 && Status.racePhase < 3;
    private bool AttractScreen => ready && (Status.flags & (1u | 32u | 512u | 1024u | 4096u)) == 1u &&
        Status.frontendStage == 0 && !OnlineRace && !multiplayer.ChallengerPending;
    private bool AttractOptionsAllowed => AttractScreen && !pauseMenu.IsOpen && !multiplayerMenu.IsOpen && !raceMusicMenu.IsOpen;
    private static Idas3SceneGame instance;
    private Camera outputCamera;
    private int windowedWidth = 1280, windowedHeight = 720;
    internal string Failure => failure;
    internal bool Ready => ready;
    internal bool PresenceAllowed => ready&&!stopping&&!diagnosticMode;
    internal bool ReplayViewerOpen => replayLibrary!=null&&replayLibrary.ViewerOpen;
    internal Idas3Native.Status Status { get; private set; }
    internal float SubmissionMilliseconds => simulationAndSubmissionMs;
    internal float NativeStepMilliseconds { get; private set; }
    internal float RendererMilliseconds { get; private set; }
    internal float UiMilliseconds { get; private set; }
    internal float NetworkMilliseconds { get; private set; }
    internal float CommandMilliseconds { get; private set; }
    internal int PerformanceSampleFrame { get; private set; } = -1;
    private bool performanceDiagnostics;
    private bool loadKeepAliveRegistered;
    // Root the reverse-P/Invoke delegate for the entire managed lifetime. It
    // performs transport IO only; game/native/UI methods must not be re-entered.
    private static readonly Idas3Native.LoadKeepAliveCallback loadKeepAliveCallback=ServiceOnlineLoadKeepAlive;
    [AOT.MonoPInvokeCallback(typeof(Idas3Native.LoadKeepAliveCallback))]
    private static void ServiceOnlineLoadKeepAlive()
    {
        try { Idas3OnlineTransportPump.KeepAliveDuringNativeLoad(); }
        catch (Exception) { /* Exceptions must never cross this native ABI. */ }
    }

    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Idas3SceneInitialize(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string assets,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string saves, int width, int height);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Idas3SceneStep(ref Idas3Native.FrameInput frame);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Idas3SceneShutdown();

    internal static readonly bool SilentTestOutput = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-test-silent") >= 0;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    private static void ConfigureSilentTestOutput()
    {
        if (!SilentTestOutput) return;
        // Mute the final listener before any scene starts audio. Keep sources
        // and the native mixer running for state/timing diagnostics.
        AudioListener.volume = 0;
        Debug.Log("IDAS3 diagnostic output muted before scene load.");
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    private static void Bootstrap()
    {
        if(Idas3ChallengerGraphicsSmoke.Requested){new GameObject("Private challenger render checks").AddComponent<Idas3ChallengerGraphicsSmoke>();return;}
        if (Idas3ReplayViewer.Requested) return;

        if (Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-legacy-host") >= 0) return;
        if (FindAnyObjectByType<Idas3SceneGame>() != null) return;
        new GameObject("Initial D â€” Unity scene").AddComponent<Idas3SceneGame>();
    }

    private void Awake(){if(Idas3RomGate.Verified&&Idas3Updates.StartupFinished)InitializeGame();}
    private void InitializeGame()
    {
        if (!Idas3RomGate.Verified || !Idas3Updates.StartupFinished) return;
        if (Idas3ReplayViewer.Requested || Idas3ChallengerGraphicsSmoke.Requested) { enabled = false; return; }
        if (Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-legacy-host") >= 0) { enabled = false; return; }
        if (instance != null && instance != this) { Destroy(gameObject); return; }
        instance = this;
        Application.runInBackground = true;
        // The host owns focus gating and online games remain live. Keep device
        // discovery alive when unfocused; neutralize driving below as usual.
        UnityEngine.InputSystem.InputSystem.settings.backgroundBehavior =
            UnityEngine.InputSystem.InputSettings.BackgroundBehavior.IgnoreFocus;
        // Presentation runs at the display rate; the source simulation stays a
        // fixed 60 Hz and the renderer interpolates between its steps.
        Application.targetFrameRate = 60;
        QualitySettings.vSyncCount = 1;
        outputCamera = GetComponent<Camera>();
        try
        {
            string assets = Application.isEditor
                ? Path.GetFullPath(Path.Combine(Application.dataPath, "../Native"))
                : Path.Combine(Application.streamingAssetsPath, "IDAS3");
            string saves = Path.Combine(PlayerStorage.persistentDataPath, "userdata-unity-scene");
            Idas3MenuLocalization.SetLanguage(Idas3MenuLocalization.LoadLanguage(saves));
            if(Idas3Native.Idas3SceneSetCustomMenuLanguage(Idas3MenuLocalization.Language)!=1)throw new InvalidOperationException(Idas3Native.Error());
            var hakone=FindAnyObjectByType<Idas8HakoneCourse>();
            var enna=FindAnyObjectByType<IdasSpecialStageEnnaCourse>();
            bool ennaTest=enna!=null&&enna.testBuild;
            bool importedTest=(hakone!=null&&hakone.testBuild)||ennaTest;
            string pack=Idas3CourseCatalog.PackPath("HAKONE");
            if(importedTest&&!Application.isEditor)assets=File.ReadAllText(Path.Combine(Application.streamingAssetsPath,"d3-assets.txt")).Trim();
            if(importedTest)saves=Path.Combine(PlayerStorage.persistentDataPath,"hakone-race-test");
            bool diagnostic = Idas3RomGateSmoke.Configure(ref saves);
            diagnostic = Idas3SceneSmoke.Configure(this, ref saves) || diagnostic;
            diagnostic = Idas8HakoneTimeAttackSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3MultiplayerSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3MultiplayerPresentationSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3PauseSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3PreRaceSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3ModeFlowSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3ControlsSmoke.Configure(ref saves) || diagnostic;
            bool controllerDeviceDiagnostic = Idas3ControllerDevicesSmoke.Configure(ref saves);
            diagnostic = controllerDeviceDiagnostic || diagnostic;
            if (controllerDeviceDiagnostic) controllerDevices = Idas3ControllerDevicesSmoke.CreateProvider();
            diagnostic = Idas3OnlineControllerSmoke.Configure(ref saves) || diagnostic;
            controllerDevices = Idas3OnlineControllerSmoke.IsolatedProvider() ?? controllerDevices;
            diagnostic = Idas3RaceMusicSmoke.Configure(ref saves) || diagnostic;
            diagnostic = Idas3AttractOptionsSmoke.Configure(ref saves) || diagnostic;
            diagnosticMode = diagnostic || (importedTest && (Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-smoke")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-menu-smoke")>=0));
            performanceDiagnostics = Idas3StutterTrace.Requested || diagnostic && (Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-scene-perf-check") >= 0 || Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-scene-transition-check") >= 0 || Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-multiplayer-profile") >= 0);
            if (Idas3StutterTrace.Requested)
                gameObject.AddComponent<Idas3StutterTrace>().Initialize(this, Path.Combine(diagnosticMode ? saves : PlayerStorage.persistentDataPath, "Diagnostics"));
            MatchOutputResolution();
            Directory.CreateDirectory(saves);
            // Complete durable online results before native initialization can
            // load stale tuning profiles or offline play can modify them.
            if(Idas3BattleRecordSettlement.RecoverPending(saves))
                Debug.Log("IDAS3 recovered a previously interrupted online result.");
            bool japaneseDisc=Idas3GameOptions.UsesJapaneseDisc(assets);
            if (Idas3Native.Idas3SceneConfigureLanguage(japaneseDisc?1:0) != 1)
                throw new InvalidOperationException(Idas3Native.Error());
            Idas3Native.Idas3SceneSetLoadKeepAlive(loadKeepAliveCallback);loadKeepAliveRegistered=true;
            if (Idas3SceneInitialize(assets, saves, renderWidth, renderHeight) != 1)
                throw new InvalidOperationException(Idas3Native.Error());
            ready = true;
            var camera = GetComponent<Camera>();
            scene = gameObject.AddComponent<Idas3SceneRenderer>();
            Stage8Aura = new Idas3ShowcaseEffects();
            scene.Initialize(camera);
            timeAttackGhost=gameObject.AddComponent<Idas3TimeAttackGhost>();
            ui = gameObject.AddComponent<Idas3UnityUi>();
            ui.Initialize(camera);
            sound = gameObject.AddComponent<Idas3UnityAudio>();
            if (audioEnabled) sound.Initialize();
            RefreshScene();
            Debug.Log("IDAS3 Unity scene ready: native simulation, Unity meshes/materials/cameras/UI and AudioSource. No external framebuffer.");
            RefreshOptionalTracks();
            multiplayer = new Idas3MultiplayerSession(Status.car,saves);
            multiplayer.SetShowcaseEffects = Stage8Aura.Assign;
            multiplayerMenu = gameObject.AddComponent<Idas3MultiplayerMenu>();
            multiplayerMenu.InputRouter = menuInput;
            multiplayerMenu.Initialize(multiplayer);
            if(!diagnosticMode){multiplayer.InitializeOnlinePresence();multiplayer.PublishActivity=!Application.isEditor;}
            if (!diagnosticMode && !Application.isEditor)
                liveAttract=new Idas3LiveAttract(this,assets,saves);
            gameOptions = new Idas3GameOptions();
            gameOptions.Changed += ApplyNativeOptions;
            gameOptions.Initialize(saves,japaneseDisc);
            controlBindings = new Idas3ControlBindings();
            controlBindings.Initialize(saves);
            multiplayerMenu.ManagedControlInput = true;
            pauseMenu = gameObject.AddComponent<Idas3PauseMenu>();
            pauseMenu.Initialize(gameOptions);
            pauseMenu.Updates=Idas3Updates.Instance;
            if(pauseMenu.Updates==null){pauseMenu.Updates=gameObject.AddComponent<Idas3Updates>();pauseMenu.Updates.Initialize(false);}
            pauseMenu.Updates.InstallationAllowed=()=>!multiplayer.InLobby&&!multiplayer.Busy&&!multiplayer.IsRacing&&!multiplayer.ChallengerPending;
            replayLibrary=gameObject.AddComponent<Idas3ReplayLibrary>();replayLibrary.Initialize(this,pauseMenu,saves);
            if(!diagnosticMode)gameObject.AddComponent<Idas3CommunityTimes>().Initialize(this,gameOptions,pauseMenu);
            pauseMenu.InitializeBindings(controlBindings);
            controllerDevices.IsWheelAccessory=controlBindings.IsWheelAccessory;
            controllerDevices.Initialize(saves);
            controllerDevices.ActiveDeviceChanged += ControllerDeviceChanged;
            ControllerDeviceChanged();
            pauseMenu.InitializeControllerDevices(controllerDevices);
            wheelFeedback=new Idas3WheelFeedback(diagnosticMode);
            controllerVibration=new Idas3ControllerVibration(diagnosticMode);
            pauseMenu.InitializeWheelFeedback(wheelFeedback);
            pauseMenu.OpenChanged += PauseVisibilityChanged;
            raceMusic = new Idas3RaceMusicCatalog();
            raceMusic.Initialize();
            raceMusicMenu = gameObject.AddComponent<Idas3RaceMusicMenu>();
            raceMusicMenu.Initialize(raceMusic.Entries, raceMusic.State.selectedIndex);
            raceMusicMenu.ConfigurePlayer(saves);
            raceMusicMenu.Preview.AudibilityChanged += MusicPreviewChanged;
            CustomMusic=gameObject.AddComponent<Idas3CustomRaceMusic>();
            CustomMusic.Initialize(saves,raceMusicMenu,raceMusic,diagnosticMode?Path.Combine(Path.GetDirectoryName(saves),Idas3CustomRaceMusic.FolderName):null);
            raceMusicMenu.HintPressed += () => OpenRaceMusic(MusicLobbyAllowed?1:0);
            raceMusicMenu.Selected += SelectRaceMusic;
            raceMusicMenu.DeleteRequested += DeleteRaceMusic;
            raceMusicMenu.OpenChanged += MusicVisibilityChanged;
            multiplayerMenu.MusicSelectionRequested += () => OpenRaceMusic(1);
            multiplayer.RaceDisconnected += ShowDisconnectedFinish;
            multiplayer.ReturnedToLobby += ShowReturnedLobby;
            multiplayer.ReturnedToMode += ShowReturnedLobby;
            challenger=gameObject.AddComponent<Idas3ChallengerOverlay>();
            challenger.Initialize(this,multiplayer);
            Idas3MultiplayerSmoke.Attach(this, multiplayer);
            Idas3PauseSmoke.Attach(this, gameOptions, pauseMenu);
            Idas3PreRaceSmoke.Attach(this);
            Idas3ModeFlowSmoke.Attach(this);
            Idas3ControlsSmoke.Attach(this);
            Idas3ControllerDevicesSmoke.Attach(this);
            Idas3OnlineControllerSmoke.Attach(this);
            Idas3RaceMusicSmoke.Attach(this);
            Idas3AttractOptionsSmoke.Attach(this);
            if(ennaTest&&Idas3CourseCatalog.Available(11)){
                string ennaPack=Idas3CourseCatalog.PackPath("ENNA");
                int direction=Array.IndexOf(Environment.GetCommandLineArgs(),"-enna-uphill")>=0?1:0;
                bool direct=Array.IndexOf(Environment.GetCommandLineArgs(),"-enna-race")>=0;
                int weather=Array.IndexOf(Environment.GetCommandLineArgs(),"-enna-wet")>=0?1:0;
                int started=direct?Idas3Native.Idas3SceneStartImportedCourseConditions(ennaPack,direction,1,weather):Idas3Native.Idas3SceneShowImportedCourseMenu(ennaPack);
                if(started!=1)throw new InvalidOperationException(Idas3Native.Error());RefreshScene();
            }
            if(Idas3CourseCatalog.Available(9)){
                if(importedTest&&!ennaTest){
                int direction=Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-uphill")>=0?1:0;
                int night=Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-night")>=0?1:0;
                int wet=Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-wet")>=0?1:0;
                bool direct=Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-race")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-smoke")>=0;
                int started=direct?Idas3Native.Idas3SceneStartImportedCourseConditions(pack,direction,night,wet):Idas3Native.Idas3SceneShowImportedCourseMenu(pack);
                if(started!=1)throw new InvalidOperationException(Idas3Native.Error());
                RefreshScene();
                }
                if(diagnosticMode)DiagnosticFocusOverride=true;
            }
            Idas8HakoneTimeAttackSmoke.Attach(this);
            if(Idas3ReplayViewer.LaunchIndex>=0&&!Idas3ReplayViewer.Requested)replayLibrary.OpenViewer(Idas3ReplayViewer.LaunchFile);
        }
        catch (Exception error) { Fail(error.ToString()); }
    }

    private static readonly KeyCode[] keys = {
        KeyCode.Backspace,KeyCode.Return,KeyCode.Escape,KeyCode.Space,
        KeyCode.LeftArrow,KeyCode.UpArrow,KeyCode.RightArrow,KeyCode.DownArrow,
        KeyCode.A,KeyCode.C,KeyCode.D,KeyCode.E,KeyCode.Q,KeyCode.R,KeyCode.S,KeyCode.W,
        KeyCode.F1,KeyCode.F2,KeyCode.F3,KeyCode.F5,KeyCode.Delete
    };
    private static readonly int[] virtualKeys = {8,13,27,32,37,38,39,40,65,67,68,69,81,82,83,87,112,113,114,116,46};

    private void MatchOutputResolution()
    {
        var target = outputCamera != null ? outputCamera.targetTexture : null;
        int width = target != null ? target.width : Screen.width;
        int height = target != null ? target.height : Screen.height;
        // A minimized/initializing window can briefly report no drawable area.
        if (width > 0 && height > 0) { renderWidth = width; renderHeight = height; }
    }

    private void ToggleFullscreen()
    {
        gameOptions.CancelStartupFullscreen();
        if (Screen.fullScreen)
            Screen.SetResolution(windowedWidth, windowedHeight, FullScreenMode.Windowed);
        else
        {
            windowedWidth = Screen.width; windowedHeight = Screen.height;
            var display = Screen.currentResolution;
            Screen.SetResolution(display.width, display.height, FullScreenMode.FullScreenWindow);
        }
    }

    private void Update()
    {
        if (performanceDiagnostics) {
            PerformanceSampleFrame = Time.frameCount;
            NativeStepMilliseconds = RendererMilliseconds = UiMilliseconds = NetworkMilliseconds = CommandMilliseconds = 0;
        }
        if(!ready&&!stopping&&failure==null){if(Idas3RomGate.Verified&&Idas3Updates.StartupFinished)InitializeGame();return;}
        if (!ready || stopping || failure != null || ReplayViewerOpen) return;
        try
        {
            double networkBegan=performanceDiagnostics?Time.realtimeSinceStartupAsDouble:0;
            // The previous frame's LateUpdate scenery loaders and first draw
            // have completed now. Reporting ready inside the native Start call
            // lets a fast peer start while this client is still loading.
            multiplayer.ConfirmRacePresentation(presentedOnlineRace);
            presentedOnlineRace=0;
            multiplayer.BeforeFrame();
            challenger.Tick();
            if(performanceDiagnostics)NetworkMilliseconds=(float)((Time.realtimeSinceStartupAsDouble-networkBegan)*1000);
            // A modal owns local input, not online discovery or heartbeats.
            if(pauseMenu.Updates.WindowVisible&&multiplayer.IsRacing){
                pauseMenu.Updates.ContinueToGame();pauseMenu.SetOpen(false);
            }
            if(pauseMenu.Updates.WindowVisible){EndLiveAttract();return;}
            gameOptions.Tick(Time.realtimeSinceStartupAsDouble);
            gameOptions.TickStartupFullscreen(GameplayInputContext);
            controllerDevices.Tick(Focused && !pauseMenu.IsOpen && !multiplayerMenu.IsOpen &&
                !raceMusicMenu.IsOpen && !controlBindings.IsCapturing && !controlBindings.SuppressInput);
            pauseMenu.FrameRate = Time.unscaledDeltaTime > 0 ? 1f / Time.unscaledDeltaTime : 0;
            pauseMenu.SetContext(OnlineRace, CanOpenPause && !OnlineRace, Idas3CourseCatalog.SceneName(Status), (Status.flags & 8192u) != 0);
            pauseMenu.FullTuneAvailable=pauseMenu.IsOpen&&!multiplayer.InLobby&&!multiplayer.Busy&&!multiplayer.ChallengerPending&&Idas3Native.Idas3SceneCanFullTune()==1;
            double commandBegan=performanceDiagnostics?Time.realtimeSinceStartupAsDouble:0;
            ExecutePauseCommands();
            if(performanceDiagnostics)CommandMilliseconds=(float)((Time.realtimeSinceStartupAsDouble-commandBegan)*1000);
            if (stopping || ReplayViewerOpen) return;
            if (Focused && !pauseMenu.IsOpen && !controlBindings.SuppressInput && Input.GetKeyDown(KeyCode.F11)) ToggleFullscreen();
            bool muteBackground = gameOptions.Current.muteWhenUnfocused && !Focused;
            if (muteBackground != appliedBackgroundMute) ApplyNativeOptions(gameOptions.Current, false);
            MatchOutputResolution();
            var frame = new Idas3Native.FrameInput {
                size = (uint)Marshal.SizeOf<Idas3Native.FrameInput>(),
                // The native host receives actual focus and keeps online
                // simulation live while independently neutralizing input.
                flags = Focused ? 1u : 0u,
                deltaSeconds = Math.Min(Time.unscaledDeltaTime, .25),
                width = renderWidth, height = renderHeight
            };
            // A waiting room must not capture the original offline menus.
            bool networkRoom = multiplayer.IsRacing || multiplayer.ChallengerPending;
            int pointerOwner = Idas3Native.Idas3SceneSaveMenuPointer(0, 0, Screen.width, Screen.height, 0);
            if(Status.frontendStage==6&&(Status.flags&1u)!=0&&!networkRoom&&Time.unscaledTimeAsDouble>=nextTrackCheck){
                nextTrackCheck=Time.unscaledTimeAsDouble+3;
                RefreshOptionalTracks();
            }
            bool nativeMenuOwnsPointer = pointerOwner != 0;
            SyncSaveCarLevels(pointerOwner == 1);
            var physicalPad = new Idas3ControlBindings.PadState();
            if (Focused)
            {
                for (int i = 0; i < keys.Length; ++i)
                    if (keys[i] != KeyCode.F1 && Input.GetKey(keys[i])) frame.SetKey(virtualKeys[i]);
                // Managed menus hit-test the pointer themselves. Translating
                // their click to Enter activates the controller selection first.
                Idas3MenuPointer.ApplyConfirm(ref frame,Input.GetKey(KeyCode.KeypadEnter),Input.GetMouseButton(0),
                    !networkRoom&&!pauseMenu.IsOpen&&!multiplayerMenu.BlocksGameInput&&!raceMusicMenu.BlocksGameInput&&
                    !nativeMenuOwnsPointer&&!menuInput.SavePointerReleaseBlocked);
                controllerDevices.TryRead(out physicalPad);
            }
            Func<KeyCode,bool> physicalKey = Focused ? ReadPhysicalKey : ReadNoKey;
            bool diagnosticPad = Idas3MultiplayerSmoke.PreparePhysicalInput(ref physicalKey, ref physicalPad);
            diagnosticPad |= Idas3ControlsSmoke.PreparePhysicalInput(ref physicalKey, ref physicalPad);
            diagnosticPad |= Idas3ModeFlowSmoke.PreparePhysicalInput(ref physicalKey, ref physicalPad);
            diagnosticPad |= Idas3RaceMusicSmoke.PreparePhysicalInput(ref physicalKey, ref physicalPad);
            diagnosticPad |= Idas3AttractOptionsSmoke.PreparePhysicalInput(ref physicalKey, ref physicalPad);
            diagnosticPad |= Idas3PauseSmoke.PreparePhysicalInput(ref physicalPad);
            Idas3ControllerDevicesSmoke.PreparePhysicalInput(ref physicalKey);
            Idas3OnlineControllerSmoke.PreparePhysicalInput(ref physicalKey);
            if (physicalPad.connected)
            {
                frame.padConnected = 1; frame.padButtons = physicalPad.buttons;
                frame.leftTrigger = physicalPad.leftTrigger; frame.rightTrigger = physicalPad.rightTrigger;
                frame.thumbLX = physicalPad.thumbLX; frame.thumbLY = physicalPad.thumbLY;
                frame.thumbRX = physicalPad.thumbRX; frame.thumbRY = physicalPad.thumbRY;
            }
            if (!Focused){controlBindings.BlockStartUntilRelease();controlBindings.CancelCapture();startFocusPending=true;}
            // An unfocused synthetic neutral sample is not a physical release.
            // Keep capture's release latch until focused hardware is neutral.
            else{
                controlBindings.Poll(physicalKey, physicalPad, Time.realtimeSinceStartupAsDouble,
                    diagnosticPad ? null : controllerDevices.Controls, diagnosticPad ? null : controllerDevices.RigSamples);
                if(startFocusPending){controlBindings.BlockStartUntilRelease();startFocusPending=false;}
            }
            bool bindingInputBlocked = challenger.Active || controlBindings.SuppressInput || controlBindings.IsCapturing;
            controlBindings.StripStartSourceAliases(ref frame);
            bool onlineMenuWasOpen=multiplayerMenu.IsOpen;
            multiplayerMenu.NativeFinishDriving=(Status.flags&0x10000000u)!=0;
            multiplayerMenu.RaceHudActive = (Status.flags & 1u) == 0;
            multiplayerMenu.ProcessControlInput(controlBindings.RawOnlineHeld, controlBindings.RawPauseHeld||controlBindings.StartHeld,
                bindingInputBlocked || !Focused || raceMusicMenu.BlocksGameInput || menuInput.MusicReleaseBlocked || pauseMenu.AttractOptions || challenger.Active,
                MenuNavigationHeld(frame) || controlBindings.ViewChangeHeld);
            if(onlineMenuWasOpen!=multiplayerMenu.IsOpen)controlBindings.BlockStartUntilRelease();
            if (multiplayerMenu.IsOpen && pauseMenu.IsOpen)
            {
                // The offline race stays paused while visiting the F1 room.
                preservePauseOnClose = true;
                pauseMenu.SetOpen(false);
                preservePauseOnClose = false;
            }
            // The native menus retain their established navigation. Only the
            // driving packet is translated; original steering conditioning
            // and simulation code receive the same analog ranges as before.
            var precisePedals=ApplyControlBindings(ref frame,physicalPad,controlBindings,
                Status.flags,Status.racePhase,pauseMenu.IsOpen,multiplayerMenu.BlocksGameInput,controllerDevices.ActiveIsGeneric);
            if (!Idas3SceneSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3MultiplayerSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3PauseSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3PreRaceSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3ModeFlowSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3ControlsSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3ControllerDevicesSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3OnlineControllerSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3RaceMusicSmoke.PrepareFrame(ref frame)) return;
            if (!Idas3AttractOptionsSmoke.PrepareFrame(ref frame)) return;
            // Start belongs to the original frontend until a host modal or race owns it.
            // Translating it to Escape on Title used to request application exit.
            bool challengeStart=RouteChallengeStart(frame,bindingInputBlocked);
            ApplyCabinetPauseRouting(ref frame,controlBindings,Status.flags,pauseMenu.IsOpen,multiplayerMenu.IsOpen,raceMusicMenu.IsOpen,challengeStart);
            multiplayerMenu.ProcessResultsInput(Held(frame, 13) || (frame.padButtons & 0x1000) != 0,
                controlBindings.PauseHeld || controlBindings.StartHeld || Held(frame, 27) || Held(frame, 8) || (frame.padButtons & 0x2000) != 0,
                !Focused || bindingInputBlocked,Held(frame,13) || controlBindings.StartHeld);
            bool disconnectedFinish = multiplayer.DisconnectedFinish;
            multiplayerMenu.ProcessDisconnectedInput(Held(frame, 13) || (frame.padButtons & 0x1000) != 0,
                controlBindings.PauseHeld || controlBindings.StartHeld || Held(frame, 27) || Held(frame, 8) || (frame.padButtons & 0x2000) != 0,
                !Focused || bindingInputBlocked);
            if (disconnectedFinish && !multiplayer.DisconnectedFinish) menuInput.BlockMusicUntilRelease();
            bool musicInputBlocked = UpdateRaceMusic(ref frame, bindingInputBlocked || multiplayerMenu.CapturesTextInput, pointerOwner == 3);
            bool attractInputBlocked = UpdateAttractOptions(ref frame, bindingInputBlocked || musicInputBlocked);
            bool savePointerBlocked = RouteSaveMenuPointer(frame, nativeMenuOwnsPointer,
                bindingInputBlocked || musicInputBlocked || attractInputBlocked || disconnectedFinish || challenger.Active || networkRoom);
            if (diagnosticFocusOverride.HasValue) frame.flags = (frame.flags & ~1u) | (diagnosticFocusOverride.Value ? 1u : 0u);
            if (bindingInputBlocked || musicInputBlocked || attractInputBlocked || disconnectedFinish || challenger.Active || savePointerBlocked)
            {
                menuInput.ObserveCovered(MenuInputSample(frame), Focused);
                NeutralizeControls(ref frame);
            }
            else RoutePauseInput(ref frame);
            if ((frame.flags & 1u) == 0) NeutralizeControls(ref frame);
            if ((Status.flags & 1u) == 0) ClearKey(ref frame, 114); // No song switching during a race.
            if (networkRoom)
            {
                // Neither shortcuts nor menu confirmation may restart or
                // leave an online race outside the session's ownership.
                for (int i = 0; i < keys.Length; ++i)
                    if (!MultiplayerKey(keys[i])) ClearKey(ref frame, virtualKeys[i]);
                frame.padButtons &= 0xE30F;
            }
            Idas8HakoneRaceSmoke.PrepareFrame(ref frame);
            Idas8HakoneTimeAttackSmoke.PrepareFrame(ref frame);
            // Diagnostic input replaces gameplay controls, never output sizing.
            frame.width = renderWidth; frame.height = renderHeight;
            if ((frame.flags & 3u) == 1u && Status.racePhase == 2 && (Status.flags & 3u) == 0)
                frame.flags |= Idas3FramePacing.PresentationFlags();
            if (diagnosticMode) DiagnosticSubmittedInput = frame;
            if (liveAttract!=null) {
                bool watch=AttractOptionsAllowed && Focused && !multiplayer.InLobby && !multiplayer.Busy &&
                    !multiplayer.DisconnectedFinish && !bindingInputBlocked && !attractInputBlocked &&
                    !controlBindings.StartHeld && !MenuNavigationHeld(frame) && !MusicControlsHeld(frame);
                bool drive=gameOptions.Current.liveReplays && multiplayer.QuickMatchPending && multiplayer.IsQuickMatching && !multiplayer.HandshakeComplete &&
                    !multiplayer.ChallengerPending && !OnlineRace && !pauseMenu.IsOpen && !multiplayerMenu.IsOpen &&
                    (Status.flags&(1u|2u|32u|512u|1024u|4096u|16384u))==0 && Status.racePhase==2;
                if (liveAttract.Tick(watch,drive)) {
                    multiplayer.AfterFrame();
                    return;
                }
            }
            double began = Time.realtimeSinceStartupAsDouble;
            if (Idas3PrecisePedals.Submit(ref frame,precisePedals,diagnosticMode,
                ref precisePedalExportUnavailable,LegacyPedalStep,PrecisePedalStep) != 1)
                throw new InvalidOperationException(Idas3Native.Error());
            if (performanceDiagnostics) NativeStepMilliseconds = (float)((Time.realtimeSinceStartupAsDouble - began) * 1000);
            RefreshScene();
            if((Status.flags&Idas3Native.OfferChallengersFlag)!=0)multiplayerMenu.OfferChallengers();
            simulationAndSubmissionMs = (float)((Time.realtimeSinceStartupAsDouble - began) * 1000);
            if(multiplayer.IsRacing&&!multiplayer.RaceReleased&&!multiplayer.DisconnectedFinish)
                presentedOnlineRace=multiplayer.CurrentRaceId;
            networkBegan=performanceDiagnostics?Time.realtimeSinceStartupAsDouble:0;
            multiplayer.AfterFrame();
            if(performanceDiagnostics)NetworkMilliseconds+=(float)((Time.realtimeSinceStartupAsDouble-networkBegan)*1000);
            Idas3MultiplayerPresentationSmoke.AfterFrame(this,multiplayer);
            UpdateWheelFeedback();
            if (!OnlineRace && !challenger.Active && CanOpenPause && (Status.flags & 2u) != 0 && !pauseMenu.IsOpen && !multiplayerMenu.IsOpen)
                pauseMenu.SetOpen(true);
            if (pauseMenu.IsOpen && !CanOpenPause && !OnlineRace && !(pauseMenu.AttractOptions && AttractScreen))
            {
                preservePauseOnClose = true;
                pauseMenu.SetOpen(false);
                preservePauseOnClose = false;
            }
            UpdateAttractPrompt();
            if ((Status.flags & 8) == 0)
            {
                StopNative();
#if UNITY_EDITOR
                UnityEditor.EditorApplication.isPlaying = false;
#else
                Application.Quit();
#endif
            }
        }
        catch (Exception error) { Fail(error.ToString()); }
    }

    private static bool MultiplayerKey(KeyCode key) => key == KeyCode.LeftArrow || key == KeyCode.RightArrow || key == KeyCode.UpArrow || key == KeyCode.DownArrow ||
        key == KeyCode.A || key == KeyCode.D || key == KeyCode.W || key == KeyCode.S || key == KeyCode.Space || key == KeyCode.Q || key == KeyCode.E || key == KeyCode.C || key == KeyCode.F2;

    private void ShowDisconnectedFinish()
    {
        controlBindings.CancelCapture();
        pauseMenu.SetOpen(false);
        raceMusicMenu.SetOpen(false);
        menuInput.ResetNavigation();
        Status = Idas3Native.ReadStatus();
        Cursor.lockState = CursorLockMode.None;
        Cursor.visible = true;
    }

    private void ShowReturnedLobby()
    {
        controlBindings.CancelCapture();
        preservePauseOnClose = true;
        pauseMenu.SetOpen(false);
        preservePauseOnClose = false;
        raceMusicMenu.SetOpen(false);
        menuInput.BlockMusicUntilRelease();
        Status = Idas3Native.ReadStatus();
        menuInput.ResetNavigation();
    }

    internal bool WaitingWithChallengerMenu => multiplayerMenu.IsOpen||((multiplayer.InLobby||multiplayer.Busy)&&HasChallengerMenu);
    internal bool HasChallengerMenu => multiplayerMenu.IsOpen||pauseMenu.IsOpen||raceMusicMenu.IsOpen||pauseMenu.Updates.WindowVisible;
    internal void BeginChallenger()
    {
        if(pauseMenu.Updates.WindowVisible)pauseMenu.Updates.ContinueToGame();
        controlBindings.CancelEdit(false);
        preservePauseOnClose=true;pauseMenu.SetOpen(false);preservePauseOnClose=false;
        raceMusicMenu.SetOpen(false);multiplayerMenu.SetOpen(false);
        menuInput.ClearMusicReleaseGuard();menuInput.ClearAttractReleaseGuard();
        if(Idas3Native.Idas3SceneChallenger(1)!=1)throw new InvalidOperationException(Idas3Native.Error());
        Status=Idas3Native.ReadStatus();
    }
    internal void CancelChallenger()
    {
        if(Idas3Native.Idas3SceneChallenger(0)!=1)throw new InvalidOperationException(Idas3Native.Error());
        menuInput.BlockMusicUntilRelease();
    }
    internal void EnterChallengerLobby()
    {
        if(pauseMenu.Updates.WindowVisible)pauseMenu.Updates.ContinueToGame();
        controlBindings.CancelEdit(false);
        menuInput.ClearAttractReleaseGuard();
        if(Idas3Native.Idas3SceneChallenger(2)!=1)throw new InvalidOperationException(Idas3Native.Error());
        ShowReturnedLobby();multiplayerMenu.SetOpen(true);
    }

    private void ApplyNativeOptions(Idas3GameOptions.Values values) => ApplyNativeOptions(values, true);
    private void ApplyNativeOptions(Idas3GameOptions.Values values, bool changeCamera)
    {
        if(Idas3Native.Idas3SceneSetCustomMenuLanguage(values.customMenuLanguage)!=1)throw new InvalidOperationException(Idas3Native.Error());
        if (!ready || stopping) return;
        if(Idas3Native.Idas3UseInstallationRankings(values.communityTimes?0:1)!=1)throw new InvalidOperationException(Idas3Native.Error());
        if(Idas3ReplayLibrary.Idas3ReplayRecordingOptions(Idas3ReplayLibrary.RecordingFlags(values))!=1)throw new InvalidOperationException("Could not apply replay recording options.");
        var options = Idas3Native.ReadOptions();
        appliedBackgroundMute = values.muteWhenUnfocused && !Focused;
        options.masterGain = appliedBackgroundMute ? 0 : values.masterVolume;
        options.musicGain = raceMusicMenu!=null&&raceMusicMenu.Preview!=null&&raceMusicMenu.Preview.Playing ? 0 : values.musicVolume;
        options.engineGain = values.engineVolume;
        options.effectsGain = values.effectsVolume;
        if (changeCamera) options.cameraView = (uint)values.defaultCamera;
        options.managedPauseOverlay = 1;
        if (Idas3Native.Idas3SceneApplyOptions(ref options) != 1)
            throw new InvalidOperationException("Could not apply audio/camera options. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetTireVolume(values.tireVolume) != 1)
            throw new InvalidOperationException("Could not apply tire-squeal volume. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetControllerResponse(values.controllerResponse) != 1)
            throw new InvalidOperationException("Could not apply controller response. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetSteeringDeadzone(values.SteeringDeadzone) != 1)
            throw new InvalidOperationException("Could not apply steering deadzone. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetSteeringSmoothing(values.steeringSmoothing) != 1)
            throw new InvalidOperationException("Could not apply steering smoothing. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetPerformance(values.rainDetail) != 1)
            throw new InvalidOperationException("Could not apply performance options. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetSunGlare(values.sunGlare?1:0) != 1)
            throw new InvalidOperationException("Could not apply sun glare option. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetCameraFov(values.cameraFovPercent) != 1)
            throw new InvalidOperationException("Could not apply field of view. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetAiDifficulty(values.aiDifficulty) != 1)
            throw new InvalidOperationException("Could not apply AI difficulty. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetMapDisplay(values.minimapDisplay) != 1)
            throw new InvalidOperationException(Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetMapZoom(values.minimapZoom) != 1)
            throw new InvalidOperationException("Could not apply minimap zoom. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetMapSize(values.minimapSize) != 1)
            throw new InvalidOperationException("Could not apply minimap size. " + Idas3Native.Error());
        if (Idas3Native.Idas3SceneSetLightsOffAdvantage(1) != 1)
            throw new InvalidOperationException(Idas3Native.Error());
        if(scene!=null)scene.HudOptions=values.Clone();
        if(timeAttackGhost!=null)timeAttackGhost.ShowGhost=values.timeAttackGhost;
        wheelFeedback?.Stop();
    }

    private void UpdateWheelFeedback()
    {
        if(wheelFeedback==null)return;
        bool allowed=ready&&!stopping&&Application.isFocused&&!ReplayViewerOpen&&!pauseMenu.BlocksGameInput&&
            !multiplayerMenu.BlocksGameInput&&!raceMusicMenu.BlocksGameInput&&!controlBindings.SuppressInput;
        var target=controllerDevices.VibrationTarget;
        var state=new Idas3Native.FeedbackState{size=40};
        if(feedbackExportUnavailable)allowed=false;
        if(allowed){
            // This read consumes the peak once; share the same snapshot with
            // both destinations, even with output disabled so old events cannot
            // reappear when enabled. An older DLL must never revive approximations.
            try{if(Idas3Native.Idas3SceneGetFeedbackState(ref state)!=1)allowed=false;}
            catch(EntryPointNotFoundException){feedbackExportUnavailable=true;allowed=false;}
            catch(DllNotFoundException){feedbackExportUnavailable=true;allowed=false;}
            catch(BadImageFormatException){feedbackExportUnavailable=true;allowed=false;}
        }
        double now=Time.realtimeSinceStartupAsDouble;
        wheelFeedback.Update(gameOptions.Current,controllerDevices.WheelIdentity,state,allowed,now);
        controllerVibration.Update(gameOptions.Current,target,state,allowed,now);
    }
    private void OnApplicationFocus(bool focused){if(!focused){wheelFeedback?.Stop();controllerVibration?.Stop();}}
    private void OnApplicationPause(bool paused){if(paused){wheelFeedback?.Stop();controllerVibration?.Stop();}}
    private void OnDisable(){wheelFeedback?.Stop();controllerVibration?.Stop();}
    private static bool NoKeyHeld(KeyCode key) => false;

    private void ControllerDeviceChanged()
    {
        wheelFeedback?.Stop();controllerVibration?.Stop();
        if (controlBindings == null) return;
        Debug.Log("IDAS3 controller input source: "+controllerDevices.ActiveName+"; profile="+controllerDevices.ActiveProfileKey);
        controlBindings.SelectControllerProfile(controllerDevices.ActiveProfileKey,
            controllerDevices.ActiveName, controllerDevices.ActiveIsGeneric);
        controlBindings.ControllerDeviceChanged();
    }

    private bool MusicLobbyAllowed => !multiplayerMenu.BattleEntry.Active && !multiplayer.ChallengerPending && multiplayerMenu.IsOpen && !multiplayerMenu.CapturesTextInput && multiplayer.InLobby && !multiplayer.IsRacing && !multiplayer.Busy && !multiplayer.HasCourseDraw;
    private bool OfflineMusicControlsVisible => !multiplayer.ChallengerPending && !multiplayerMenu.BattleEntry.Active && !multiplayerMenu.IsOpen && !pauseMenu.IsOpen;
    private bool MusicOpponentAllowed => raceMusic.State.opponentEligible != 0 && OfflineMusicControlsVisible;
    private bool MusicSelectionHintVisible => raceMusic.State.hintVisible != 0 && OfflineMusicControlsVisible;
    private string ViewChangeHint(bool compact = false)
    {
        string keyboard = controlBindings.BindingName(Idas3ControlBindings.ActionId.Camera, Idas3ControlBindings.Slot.Primary, false);
        for (int slot = 1; slot < 3 && keyboard == "Unbound"; ++slot)
            keyboard = controlBindings.BindingName(Idas3ControlBindings.ActionId.Camera, (Idas3ControlBindings.Slot)slot, false);
        string controller = controlBindings.BindingName(Idas3ControlBindings.ActionId.Camera, Idas3ControlBindings.Slot.Controller, false);
        string controls = keyboard == "Unbound" ? "" : keyboard;
        if (controller != "Unbound") controls += (controls.Length > 0 ? " / " : "") + controller;
        if (controls.Length == 0) return "VIEW CHANGE";
        return compact ? controls : "VIEW CHANGE (" + controls + ")";
    }
    private void OpenRaceMusic(int context)
    {
        if (!ready || stopping) return;
        raceMusic.Refresh();
        if (!Focused || controlBindings.SuppressInput || raceMusicMenu.IsOpen ||
            (context == 1 ? !MusicLobbyAllowed : !MusicOpponentAllowed)) return;
        musicPickerContext = context;
        if (context == 1 && multiplayer.LocalReady) multiplayer.SetReady(false);
        raceMusicMenu.SetSelected(CustomMusic.SelectedId);
        raceMusicMenu.SetOpen(true);
        raceMusicMenu.SetNotice("");
        CustomMusic.RefreshFolder(context);raceMusicMenu.Busy=CustomMusic.Busy;
    }
    private void SelectRaceMusic(int id)
    {
        if (!ready || stopping || !raceMusicMenu.IsOpen) return;
        if(CustomMusic.Busy)return;
        raceMusic.Refresh();
        if (musicPickerContext == 1 ? !MusicLobbyAllowed : !MusicOpponentAllowed)
        { raceMusicMenu.SetOpen(false); return; }
        if(id==Idas3CustomRaceMusic.AddId){CustomMusic.AddMusic();return;}
        if(id>=Idas3SoundRoomCatalog.FirstId){
            int context=musicPickerContext,openVersion=raceMusicMenu.OpenVersion;
            StartCoroutine(CustomMusic.SelectPackaged(id,context,
                ()=>ready&&!stopping&&raceMusicMenu.IsOpen&&raceMusicMenu.OpenVersion==openVersion&&(context==1?MusicLobbyAllowed:MusicOpponentAllowed),
                success=>{if(success){raceMusicMenu.SetSelected(CustomMusic.SelectedId);raceMusicMenu.SetOpen(false);}}));
            return;
        }
        if(id>=Idas3CustomRaceMusic.FirstId){if(!CustomMusic.Select(id,musicPickerContext)){raceMusicMenu.SetNotice(CustomMusic.LastError);return;}}
        else {if (!raceMusic.Select(id, musicPickerContext)) { raceMusicMenu.SetNotice(raceMusic.LastError); return; }CustomMusic.ClearSelection();}
        raceMusicMenu.SetSelected(CustomMusic.SelectedId);
        raceMusicMenu.SetOpen(false);
    }
    private void DeleteRaceMusic(int id)
    {
        if(!ready||stopping||!raceMusicMenu.IsOpen||CustomMusic.Busy||id<Idas3CustomRaceMusic.FirstId||id>=Idas3SoundRoomCatalog.FirstId)return;
        raceMusic.Refresh();
        if(musicPickerContext==1?!MusicLobbyAllowed:!MusicOpponentAllowed){raceMusicMenu.SetOpen(false);return;}
        bool deleted=CustomMusic.Delete(id,musicPickerContext);
        raceMusicMenu.Busy=CustomMusic.Busy;
        raceMusicMenu.SetSelected(CustomMusic.SelectedId);
        raceMusicMenu.SetNotice(deleted?"Song deleted.":CustomMusic.LastError??"The song could not be deleted.");
        menuInput.MusicSelectionChanged();
    }
    private void MusicVisibilityChanged(bool open)
    {
        controlBindings?.BlockStartUntilRelease();
        multiplayerMenu.InputCovered = open;
        menuInput.MusicVisibilityChanged();
    }
    private void MusicPreviewChanged(bool playing)
    {
        if(!ready||stopping||gameOptions==null)return;
        var options=Idas3Native.ReadOptions();options.musicGain=playing?0:gameOptions.Current.musicVolume;
        if(Idas3Native.Idas3SceneApplyOptions(ref options)!=1)Debug.LogWarning("Could not adjust music for the preview.");
    }
    private bool MusicControlsHeld(Idas3Native.FrameInput raw) =>
        controlBindings.ViewChangeHeld || controlBindings.PauseHeld || controlBindings.OnlineHeld ||
        Held(raw, 13) || Held(raw, 8) || Held(raw, 27) || Held(raw,46) ||
        (raw.padButtons & 0xf010u) != 0 || Input.GetMouseButton(0) ||
        (!controlBindings.UsesStartKey(KeyCode.P)&&Input.GetKey(KeyCode.P));
    private bool UpdateRaceMusic(ref Idas3Native.FrameInput frame, bool bindingBlocked, bool inModsPicker)
    {
        raceMusicMenu.WheelNavigation=controllerDevices.ActiveIsGeneric;
        raceMusicMenu.Busy=CustomMusic.Busy;
        if(raceMusicMenu.Preview!=null){var values=gameOptions.Current;raceMusicMenu.Preview.GameGain=values.muteWhenUnfocused&&!Focused?0:values.masterVolume*values.musicVolume;}
        raceMusic.Refresh();
        bool opponent = MusicOpponentAllowed, lobby = MusicLobbyAllowed;
        multiplayerMenu.RaceHudActive = (Status.flags & 1u) == 0;
        if (raceMusicMenu.IsOpen && !(musicPickerContext == 1 ? lobby : opponent)) raceMusicMenu.SetOpen(false);
        bool selectionHint = MusicSelectionHintVisible;
        string hint = selectionHint || lobby ? ViewChangeHint(inModsPicker) : "VIEW CHANGE";
        multiplayerMenu.MusicSelectionAllowed = lobby;
        multiplayerMenu.SelectedMusicTitle = CustomMusic.SelectedTitle;
        var sample = new Idas3MenuInputRouter.MusicSample {
            Navigation = MenuInputSample(frame), Delete = Held(frame, 46),
            ViewHeld = controlBindings.ViewChangeHeld, AnyControlHeld = MusicControlsHeld(frame),
            SearchEscapePressed = Input.GetKeyDown(KeyCode.Escape), PreviewPressed = !controlBindings.UsesStartKey(KeyCode.P) && Input.GetKeyDown(KeyCode.P)
        };
        var command = menuInput.ProcessMusic(sample, new Idas3MenuInputRouter.MusicContext {
            Focused = Focused, Blocked = bindingBlocked, MenuOpen = raceMusicMenu.IsOpen,
            BlocksGameInput = raceMusicMenu.BlocksGameInput, SearchFocused = raceMusicMenu.SearchFocused,
            LobbyAllowed = lobby, OpponentAllowed = opponent, Gameplay = GameplayInputContext, DeltaSeconds = Time.unscaledDeltaTime,
            Now = Time.realtimeSinceStartupAsDouble,
            PointerActive = Idas3MenuPointer.Active,
            NavigationHeld = MenuNavigationHeld(frame) || Held(frame, 46) || (frame.padButtons & 0x4000u) != 0
        });
        switch (command.Kind)
        {
            case Idas3MenuInputRouter.MusicAction.BlurSearch: raceMusicMenu.BlurSearch(); break;
            case Idas3MenuInputRouter.MusicAction.Preview: raceMusicMenu.TogglePreview(); break;
            case Idas3MenuInputRouter.MusicAction.Back: raceMusicMenu.Back(); break;
            case Idas3MenuInputRouter.MusicAction.Activate: raceMusicMenu.Activate(); break;
            case Idas3MenuInputRouter.MusicAction.Delete: raceMusicMenu.RequestDelete(); break;
            case Idas3MenuInputRouter.MusicAction.Navigate:
                raceMusicMenu.NavigateDevice(command.Horizontal, command.Vertical, controllerDevices.ActiveIsGeneric); break;
            case Idas3MenuInputRouter.MusicAction.OpenLobby: OpenRaceMusic(1); break;
            case Idas3MenuInputRouter.MusicAction.OpenOpponent: OpenRaceMusic(0); break;
        }
        // Opening the picker resets hold progress in its visibility callback.
        raceMusicMenu.SetContext(selectionHint, command.ShowHoldProgress ? menuInput.MusicHoldProgress : 0, hint, inModsPicker);
        if (command.BlocksGameInput) NeutralizeControls(ref frame);
        return command.BlocksGameInput;
    }

    private void UpdateAttractPrompt()
    {
        bool visible = AttractOptionsAllowed;
        pauseMenu.SetAttractPrompt(visible,
            menuInput.AttractHoldProgress, visible ? ViewChangeHint() : "VIEW CHANGE");
    }
    private bool UpdateAttractOptions(ref Idas3Native.FrameInput frame, bool inputBlocked)
    {
        var command = menuInput.ProcessAttract(new Idas3MenuInputRouter.AttractSample {
            ViewHeld = controlBindings.ViewChangeHeld, AnyControlHeld = MusicControlsHeld(frame),
            StartHeld = controlBindings.StartHeld || Held(frame, 13) || (frame.padButtons & 0x1010) != 0
        }, new Idas3MenuInputRouter.AttractContext {
            Focused = Focused, Blocked = inputBlocked, Allowed = AttractOptionsAllowed, Gameplay = GameplayInputContext,
            Child = Status.attractChild, DeltaSeconds = Time.unscaledDeltaTime
        });
        if (command.Kind == Idas3MenuInputRouter.AttractAction.OpenOptions) pauseMenu.OpenAttractOptions();
        else if (command.Kind == Idas3MenuInputRouter.AttractAction.NativeViewTap) frame.SetKey(67);
        return command.BlocksGameInput;
    }

    private void PauseVisibilityChanged(bool open)
    {
        controlBindings?.BlockStartUntilRelease();
        if(open){wheelFeedback?.Stop();controllerVibration?.Stop();}
        menuInput.VisibilityChanged(open, Time.frameCount);
        if (pauseMenu.AttractOptions)
        {
            menuInput.AttractVisibilityChanged();
            return; // Attract presentation keeps running; this is not a paused race.
        }
        if (!ready || stopping || OnlineRace || (!open && preservePauseOnClose)) return;
        if (Idas3Native.Idas3SceneSetPaused(open ? 1 : 0) != 1)
            Debug.LogWarning("Pause state was not changed: " + Idas3Native.Error());
        Status = Idas3Native.ReadStatus();
    }

    private void ExecutePauseCommands()
    {
        while (pauseMenu.TryConsumeCommand(out var command))
        {
            int result = 1;
            switch (command)
            {
                case Idas3PauseMenu.Command.Resume: pauseMenu.SetOpen(false); break;
                case Idas3PauseMenu.Command.Replays: replayLibrary.OpenViewer(); return;
                case Idas3PauseMenu.Command.FullTune:
                    if(multiplayer.InLobby||multiplayer.Busy||multiplayer.ChallengerPending)break;
                    result=Idas3Native.Idas3SceneFullTune();
                    if(result==1)pauseMenu.SetOpen(false);
                    break;
                case Idas3PauseMenu.Command.Restart:
                    if (OnlineRace || multiplayer.ChallengerPending) break;
                    result = Idas3Native.Idas3SceneRestart();
                    if (result == 1) pauseMenu.SetOpen(false);
                    break;
                case Idas3PauseMenu.Command.Retire:
                    result = Idas3Native.Idas3SceneRetire();
                    if (result == 1) pauseMenu.SetOpen(false);
                    break;
                case Idas3PauseMenu.Command.ReturnToCourse:
                    result = Idas3Native.Idas3SceneReturnToCourse();
                    if (result == 1) pauseMenu.SetOpen(false);
                    break;
                case Idas3PauseMenu.Command.LeaveOnline:
                    multiplayer.LeaveBattle(); pauseMenu.SetOpen(false); break;
                case Idas3PauseMenu.Command.Quit:
                    StopNative();
#if UNITY_EDITOR
                    UnityEditor.EditorApplication.isPlaying = false;
#else
                    Application.Quit();
#endif
                    return;
            }
            if (result != 1) Debug.LogWarning("Pause action is unavailable: " + Idas3Native.Error());
        }
    }

    private static bool Held(Idas3Native.FrameInput frame, int key)
    {
        uint word;
        switch (key >> 5)
        {
            case 0: word = frame.key0; break; case 1: word = frame.key1; break;
            case 2: word = frame.key2; break; case 3: word = frame.key3; break;
            case 4: word = frame.key4; break; case 5: word = frame.key5; break;
            case 6: word = frame.key6; break; default: word = frame.key7; break;
        }
        return (word & (1u << (key & 31))) != 0;
    }
    private static void ClearKey(ref Idas3Native.FrameInput frame, int key)
    {
        uint mask = ~(1u << (key & 31));
        switch (key >> 5)
        {
            case 0: frame.key0 &= mask; break; case 1: frame.key1 &= mask; break;
            case 2: frame.key2 &= mask; break; case 3: frame.key3 &= mask; break;
            case 4: frame.key4 &= mask; break; case 5: frame.key5 &= mask; break;
            case 6: frame.key6 &= mask; break; default: frame.key7 &= mask; break;
        }
    }
    internal static Idas3PrecisePedals.Sample ApplyControlBindings(ref Idas3Native.FrameInput frame,
        Idas3ControlBindings.PadState physicalPad,Idas3ControlBindings bindings,uint statusFlags,int racePhase,
        bool pauseOpen,bool onlineBlocked,bool genericDevice)
    {
        // Native advertises the local finish child explicitly. A result or
        // Continue menu, and older native builds, retain their menu routing.
        bool driving=(statusFlags&(1u|32u|512u|1024u|4096u))==0&&
            (racePhase<3||(statusFlags&0x10000000u)!=0);
        var pedals=Idas3PrecisePedals.Physical(frame,physicalPad);
        if(driving&&!pauseOpen&&!onlineBlocked)bindings.ApplyDriving(ref frame,out pedals);
        else bindings.ApplyMenu(ref frame,genericDevice,true);
        // Read the physical/configured source, never Enter/A emitted by menu
        // aliases. Native samples this HELD bit on accepted source updates.
        frame.flags &= ~Idas3Native.CabinetStartHeldFlag;
        if((frame.flags&3u)==1u&&!pauseOpen&&!onlineBlocked&&
            (driving&&racePhase<3?bindings.RaceCabinetStartHeld:bindings.CabinetStartHeld))
            frame.flags |= Idas3Native.CabinetStartHeldFlag;
        return pedals;
    }
    bool challengeStartArmed, challengeStartWasHeld, challengeChoiceInputGuard;
    bool RouteChallengeStart(Idas3Native.FrameInput frame,bool blocked){
        bool eligible=multiplayerMenu.CanChangeChallengeChoice&&CanOpenPause&&Status.racePhase==2&&!OnlineRace&&
            !multiplayer.ChallengerPending&&(!multiplayer.InLobby||multiplayer.QuickMatchPending)&&!ReplayViewerOpen&&
            !pauseMenu.IsOpen&&!multiplayerMenu.BlocksGameInput&&!raceMusicMenu.BlocksGameInput&&Focused&&!blocked;
        bool start=controlBindings.RaceCabinetStartHeld||(frame.flags&Idas3Native.CabinetStartHeldFlag)!=0;
        bool view=controlBindings.ViewChangeHeld||MenuInputSample(frame).ViewChange;
        // Commit on release so a Start + View Change retirement chord always has priority.
        if(!eligible||view)challengeStartArmed=false;
        else if(start&&!challengeStartWasHeld)challengeStartArmed=true;
        else if(!start&&challengeStartArmed){challengeStartArmed=false;multiplayerMenu.ToggleChallengers();}
        challengeStartWasHeld=start;
        return eligible&&!view;
    }
    internal static void ApplyCabinetPauseRouting(ref Idas3Native.FrameInput frame,Idas3ControlBindings bindings,
        uint statusFlags,bool pauseOpen,bool onlineOpen,bool musicOpen,bool challengeStart=false)
    {
        bool reserve=(challengeStart||(statusFlags&Idas3Native.SourceCabinetForcedQuitFlag)!=0)&&!pauseOpen&&!onlineOpen&&!musicOpen;
        if(reserve){
            //Remove only menu aliases of logical Start; separately bound Pause
            //and Escape still reach the host. No invented delayed-Pause timer.
            if(bindings.UsesStartKey(KeyCode.Escape))ClearKey(ref frame,27);
            frame.padButtons&=~0x10u;
            if(bindings.ExplicitPauseWithoutCabinetStart)frame.SetKey(27);
        }else if((bindings.RawPauseHeld||bindings.StartHeld)&&
            ((statusFlags&1u)==0||pauseOpen||onlineOpen||musicOpen))frame.SetKey(27);
    }
    private static void NeutralizeControls(ref Idas3Native.FrameInput frame)
    {
        frame.flags = (frame.flags & ~0x7F00u) | 2u; // Reset native steering smoothing while gameplay controls are blocked.
        frame.key0 = frame.key1 = frame.key2 = frame.key3 = frame.key4 = frame.key5 = frame.key6 = frame.key7 = 0;
        frame.padButtons = frame.leftTrigger = frame.rightTrigger = frame.padConnected = 0;
        frame.thumbLX = frame.thumbLY = frame.thumbRX = frame.thumbRY = 0;
    }
    private static bool MenuNavigationHeld(Idas3Native.FrameInput frame) =>
        Held(frame,13)||Held(frame,8)||Held(frame,27)||Held(frame,37)||Held(frame,38)||Held(frame,39)||Held(frame,40)||
        (frame.padButtons&0x301Fu)!=0||Math.Abs(frame.thumbLX)>16000||Math.Abs(frame.thumbLY)>16000;
    private void SyncSaveCarLevels(bool ownsPointer)
    {
        if(!ownsPointer){saveCarLevelsLoaded=false;return;}
        if(saveCarLevelsLoaded||multiplayer==null)return;
        var records=new Idas3BattleRecord[35];
        for(int car=0;car<records.Length;++car)
        {
            try{records[car]=multiplayer.ReadCarBattleRecord(car);}
            catch(Exception error)when(error is IOException||error is InvalidDataException||error is UnauthorizedAccessException||error is ArgumentException)
            {
                // Unknown history stays unknown. Reading the save menu must
                // never reset or overwrite a damaged online record.
                records[car]=default;
                if(!saveCarLevelsWarned)
                {
                    saveCarLevelsWarned=true;
                    Debug.LogWarning("Saved car level could not be read for "+Idas3MultiplayerSession.CarNames[car]+": "+error.Message);
                }
            }
        }
        if(Idas3Native.Idas3SceneSetSaveCarRecords(records,records.Length)!=1&&!saveCarLevelsWarned)
        {
            saveCarLevelsWarned=true;
            Debug.LogWarning("Save menu car levels could not be refreshed: "+Idas3Native.Error());
        }
        // Refresh on the next entry, including after an online race changes
        // the same records used by its car's aura.
        saveCarLevelsLoaded=true;
    }
    private bool RouteSaveMenuPointer(Idas3Native.FrameInput frame, bool ownsPointer, bool inputBlocked)
    {
        var point = diagnosticMode ? default : Input.mousePosition;
        var command = menuInput.ProcessSavePointer(new Idas3MenuInputRouter.SavePointerSample {
            Available = !diagnosticMode, Held = !diagnosticMode && Input.GetMouseButton(0),
            Pressed = !diagnosticMode && Input.GetMouseButtonDown(0), X = point.x, Y = point.y,
            NavigationHeld = MenuNavigationHeld(frame) || Held(frame, 65) || Held(frame, 68) ||
                Held(frame, 69) || Held(frame, 81) || (frame.padButtons & 0xC000u) != 0
        }, new Idas3MenuInputRouter.SavePointerContext {
            Allowed = Focused && !inputBlocked && !pauseMenu.BlocksGameInput && !multiplayerMenu.BlocksGameInput,
            OwnsPointer = ownsPointer, Focused = Focused, Gameplay = GameplayInputContext
        });
        float wheel=ownsPointer&&Focused&&!diagnosticMode&&!inputBlocked&&!pauseMenu.BlocksGameInput&&!multiplayerMenu.BlocksGameInput?Input.mouseScrollDelta.y:0;
        if(wheel!=0)Idas3Native.Idas3SceneSaveMenuPointer(point.x,Screen.height-point.y,Screen.width,Screen.height,wheel>0?3:4);
        else if (command.Hover) Idas3Native.Idas3SceneSaveMenuPointer(point.x, Screen.height - point.y, Screen.width, Screen.height, 2);
        if (command.Click) Idas3Native.Idas3SceneSaveMenuPointer(point.x, Screen.height - point.y, Screen.width, Screen.height, 1);
        return command.BlocksGameInput;
    }
    private Idas3MenuInputRouter.Sample MenuInputSample(Idas3Native.FrameInput raw) => new Idas3MenuInputRouter.Sample {
        Escape = Held(raw, 27), Back = Held(raw, 8), Confirm = Held(raw, 13), Buttons = raw.padButtons,
        ViewChange = Held(raw, 67) || (raw.padButtons & 0x8000u) != 0,
        // Start is already translated by the binding layer. Treating it as a
        // second toggle would immediately close a menu opened with Start.
        CloseHeld = (pauseMenu.AttractOptions && controlBindings.ViewChangeHeld) || (!diagnosticMode && Input.GetMouseButton(0)),
        Vertical = (Held(raw, 40) || (raw.padButtons & 2) != 0 || raw.thumbLY < -16000 ? 1 : 0)
            - (Held(raw, 38) || (raw.padButtons & 1) != 0 || raw.thumbLY > 16000 ? 1 : 0),
        Horizontal = (Held(raw, 39) || (raw.padButtons & 8) != 0 || raw.thumbLX > 16000 ? 1 : 0)
            - (Held(raw, 37) || (raw.padButtons & 4) != 0 || raw.thumbLX < -16000 ? 1 : 0)
    };

    private void RoutePauseInput(ref Idas3Native.FrameInput frame)
    {
        var sample = MenuInputSample(frame);
        if(multiplayerMenu.BattleEntry.Active){
            challengeChoiceInputGuard=multiplayerMenu.BattleEntry.ChoosingChallengers;
            multiplayerMenu.BattleEntry.Input(sample.Horizontal,sample.Vertical,
                sample.Confirm||(sample.Buttons&0x1000)!=0||frame.rightTrigger>80||Held(frame,87),
                sample.Back||(sample.Escape&&!controlBindings.CabinetStartHeld)||(sample.Buttons&0x2000)!=0,
                controlBindings.CabinetStartHeld||(frame.flags&Idas3Native.CabinetStartHeldFlag)!=0,
                (frame.flags&1)==0||controlBindings.SuppressInput,Time.realtimeSinceStartupAsDouble);
            NeutralizeControls(ref frame);
            return;
        }
        if(challengeChoiceInputGuard){
            challengeChoiceInputGuard=MenuNavigationHeld(frame)||frame.rightTrigger>80||Held(frame,87)||controlBindings.CabinetStartHeld;
            if(challengeChoiceInputGuard){NeutralizeControls(ref frame);return;}
        }
        pauseMenu.SetWheelNavigation(controllerDevices.ActiveIsGeneric);
        var command = menuInput.Process(sample, new Idas3MenuInputRouter.Context {
            Focused = (frame.flags & 1) != 0, OnlineBlocksInput = multiplayerMenu.BlocksGameInput,
            PauseOpen = pauseMenu.IsOpen, CanOpenPause = CanOpenPause, Now = Time.realtimeSinceStartupAsDouble,
            CardForcedQuit = (Status.flags & 134217728u) != 0 && !OnlineRace,
            SourceCabinetStartReserved = (Status.flags & Idas3Native.SourceCabinetForcedQuitFlag) != 0,
            PointerActive = Idas3MenuPointer.Active, NavigationHeld = MenuNavigationHeld(frame)
        });
        switch (command.Kind)
        {
            case Idas3MenuInputRouter.Action.OnlineNavigation:
                multiplayerMenu.ProcessMenuNavigation(command.Horizontal, command.Vertical,
                    sample.Confirm || (sample.Buttons & 0x1000) != 0, sample.Back || (sample.Buttons & 0x2000) != 0,
                    (frame.flags & 1) == 0 || controlBindings.SuppressInput, Time.realtimeSinceStartupAsDouble, controllerDevices.ActiveIsGeneric);
                break;
            case Idas3MenuInputRouter.Action.PauseBack: pauseMenu.Back(); break;
            case Idas3MenuInputRouter.Action.PauseActivate: pauseMenu.Activate(); break;
            case Idas3MenuInputRouter.Action.PauseNavigate:
                if (command.Vertical != 0) pauseMenu.Navigate(command.Vertical);
                else pauseMenu.NavigateHorizontal(command.Horizontal);
                break;
            case Idas3MenuInputRouter.Action.OpenPause: pauseMenu.SetOpen(true); break;
        }
        ApplyPauseOwnership(ref frame,menuInput,pauseMenu.BlocksGameInput,(Status.flags&1u)!=0,Time.frameCount);
    }

    // Final ownership is evaluated after ProcessResultsInput has refreshed
    // its page. A transition to points cannot leak an already-mapped shift.
    internal static void ApplyPauseOwnership(ref Idas3Native.FrameInput frame,Idas3MenuInputRouter menuInput,
        bool pauseBlocksInput,bool returningToFrontend,int frameNumber)
    {
        if (menuInput.SuppressClosingControls && !returningToFrontend)
        {
            ClearKey(ref frame, 27); ClearKey(ref frame, 13); ClearKey(ref frame, 8);
            // Preserve canonical shift-up B and unrelated driving controls
            // while a closing confirm/Start button is still held.
            frame.padButtons &= ~0x1010u;
            frame.flags &= ~Idas3Native.CabinetStartHeldFlag;
        }
        if (menuInput.BlocksGameInput(pauseBlocksInput, returningToFrontend, frameNumber))
            NeutralizeControls(ref frame);
    }

    private void RefreshScene()
    {
        Status = Idas3Native.ReadStatus();
        if (Status.state != 1 || Status.reserved != 1)
            throw new InvalidOperationException("Unity scene simulation did not initialize correctly. " + Idas3Native.Error());
        double began = performanceDiagnostics ? Time.realtimeSinceStartupAsDouble : 0;
        scene.AttractPresentation = (Status.flags & 1u) != 0 && Status.frontendStage == 0;
        scene.MidnightMode = OnlineRace && multiplayer.RaceMidnightMode;
        scene.ApplyFrame();
        Stage8Aura?.Update(scene,(uint)Status.flags);
        timeAttackGhost?.ApplyFrame();
        if (performanceDiagnostics) RendererMilliseconds = (float)((Time.realtimeSinceStartupAsDouble - began) * 1000);
        began = performanceDiagnostics ? Time.realtimeSinceStartupAsDouble : 0;
        ui.ApplyFrame();
        if (performanceDiagnostics) UiMilliseconds = (float)((Time.realtimeSinceStartupAsDouble - began) * 1000);
        bool menuStage=(Status.flags&1)!=0;
        int number=menuStage?Status.frontendStage:Status.racePhase;
        if(stageIsMenu!=menuStage||stageNumber!=number){
            stageIsMenu=menuStage;stageNumber=number;
            stage=(menuStage?"Menu ":"Race ")+number;
        }
        speedKmh = Status.speedMetresPerSecond * 3.6f;
    }
    private void Fail(string message)
    {
        failure = message;
        failureTitle = ready ? "The game stopped" : "The game could not start";
        failureReport = "Initial D error report\n" + DateTime.UtcNow.ToString("u") +
            "\nVersion: " + Idas3CommunityTimes.ShownVersion + " (" + Application.version + ")" + "\nPlatform: " + Application.platform +
            "\nSystem: " + SystemInfo.operatingSystem + "\nGraphics: " + SystemInfo.graphicsDeviceName +
            " / " + SystemInfo.graphicsDeviceType + "\nStage: " + stage +
            "\nGame data: " + Application.dataPath + "\n\n" + message;
        // A screenshot previously clipped long paths and the actual exception.
        // Keep a small standalone report alongside Player.log for support.
        try
        {
            string path = Path.Combine(PlayerStorage.persistentDataPath, "last-error.txt");
            Directory.CreateDirectory(PlayerStorage.persistentDataPath);
            File.WriteAllText(path, failureReport);
            failureReportPath = path;
        }
        catch (Exception error) { Debug.LogWarning("Could not save error report: " + error.Message); }
        Debug.LogError(message);
        try { StopNative(); }
        catch (Exception error) { Debug.LogError("Error while stopping the failed game: " + error); }
    }
    private void OnGUI()
    {
        if (failure == null) return;
        float width = Mathf.Max(240, Mathf.Min(Screen.width - 32, 1100));
        float height = Mathf.Max(200, Mathf.Min(Screen.height - 32, 650));
        Rect panel = new Rect((Screen.width-width)*.5f, (Screen.height-height)*.5f, width, height);
        Idas3MenuTheme.Window(panel);
        var title = new GUIStyle(GUI.skin.label) { fontSize=24, wordWrap=true };
        var body = new GUIStyle(GUI.skin.label) { fontSize=16, wordWrap=true, alignment=TextAnchor.UpperLeft };
        GUILayout.BeginArea(new Rect(panel.x+20, panel.y+16, width-40, height-32));
        Idas3MenuGui.Label(failureTitle, title);
        GUILayout.Space(8);
        failureScroll = GUILayout.BeginScrollView(failureScroll);
        GUILayout.Label(failureReport ?? failure, body);
        GUILayout.EndScrollView();
        GUILayout.Space(8);
        if (!string.IsNullOrEmpty(failureReportPath))
            Idas3MenuGui.Label(Idas3MenuLocalization.Format("Error report saved to: {0}", failureReportPath), body);
        if (Idas3MenuGui.Button("COPY ERROR DETAILS", GUILayout.Height(38)))
            GUIUtility.systemCopyBuffer = failureReport ?? failure;
        GUILayout.EndArea();
    }
    public void StopNative()
    {
        if (stopping) return;
        stopping = true;
        liveAttract?.Dispose();liveAttract=null;
        replayLibrary?.CloseViewer();
        if(loadKeepAliveRegistered){Idas3Native.Idas3SceneSetLoadKeepAlive(null);loadKeepAliveRegistered=false;}
        if(timeAttackGhost!=null)timeAttackGhost.ShowGhost=false;
        raceMusicMenu?.StopPreview();
        if(CustomMusic!=null)CustomMusic.StopAllCoroutines();
        controllerVibration?.Dispose();
        wheelFeedback?.Dispose();
        if (sound != null) sound.StopOutput();
        multiplayer?.Dispose();
        controllerDevices.Dispose();
        if (ready)
        {
            if (Idas3SceneShutdown() != 1) Debug.LogError("Unity scene shutdown: " + Idas3Native.Error());
            ready = false;
        }
    }
    private void OnApplicationQuit() { StopNative(); }
    private void OnDestroy() { Stage8Aura?.Dispose(); StopNative(); if (instance == this) instance = null; }
}
