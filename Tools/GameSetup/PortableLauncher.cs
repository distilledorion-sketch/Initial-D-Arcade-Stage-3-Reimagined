using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;

[assembly: AssemblyTitle("Initial D Arcade Stage 3 Reimagined")]
[assembly: AssemblyProduct("Initial D Arcade Stage 3 Reimagined")]

internal static class PortableLauncher
{
    internal const string Title = "Initial D Arcade Stage 3 Reimagined";
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern int GetModuleFileName(IntPtr module, StringBuilder path, int capacity);
    static bool extendedLaunch;

    // Released native updaters may restart the application using a Windows extended path.
    static string ExecutablePath()
    {
        AppContext.SetSwitch("Switch.System.IO.UseLegacyPathHandling", false);
        AppContext.SetSwitch("Switch.System.IO.BlockLongPaths", false);
        var path = new StringBuilder(32768);
        int length = GetModuleFileName(IntPtr.Zero, path, path.Capacity);
        if (length < 1 || length >= path.Capacity) throw new IOException("Cannot locate the game launcher.");
        string name = path.ToString();
        extendedLaunch = name.StartsWith(@"\\?\", StringComparison.Ordinal);
        if (name.StartsWith(@"\\?\UNC\", StringComparison.OrdinalIgnoreCase)) return @"\\" + name.Substring(8);
        return name.StartsWith(@"\\?\", StringComparison.Ordinal) ? name.Substring(4) : name;
    }

    internal static readonly string Self = ExecutablePath();
    internal static readonly string Root = Path.GetDirectoryName(Self);
    internal static readonly string Data = Path.Combine(Root, "InitialDUnity_Data");
    internal static readonly string Setup = Directory.Exists(Path.Combine(Data, "GameSetup")) ? Path.Combine(Data, "GameSetup") : Path.Combine(Root, "setup");
    internal static readonly string User = Path.Combine(Root, "UserData");
    internal static readonly string Cache = Path.Combine(Data, @"StreamingAssets\IDAS3");
    internal static readonly JavaScriptSerializer Json = new JavaScriptSerializer();
    internal static bool Quiet;

    internal static string SafePath(string path)
    {
        for (string p = Path.GetFullPath(path); p != null; p = Path.GetDirectoryName(p)) {
            try {
                if ((File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                    throw new IOException("Linked game path needs manual review: " + p);
            } catch (FileNotFoundException) { } catch (DirectoryNotFoundException) { }
        }
        return path;
    }

    internal static string Folder(string path) { return Directory.CreateDirectory(SafePath(path)).FullName; }

    internal static string Hash(string path)
    {
        using (var hash = SHA256.Create())
        using (var stream = File.OpenRead(SafePath(path)))
            return BitConverter.ToString(hash.ComputeHash(stream)).Replace("-", "").ToLowerInvariant();
    }

    // Quote each argument using the Windows command-line parsing rules.
    internal static string Arguments(IEnumerable<string> args)
    {
        return String.Join(" ", args.Select(delegate(string value) {
            var quoted = new StringBuilder("\"");
            int slashes = 0;
            foreach (char c in value) {
                if (c == '\\') { ++slashes; continue; }
                if (c == '"') quoted.Append('\\', slashes + 1);
                quoted.Append('\\', slashes).Append(c);
                slashes = 0;
            }
            return quoted.Append('\\', slashes * 2).Append('"').ToString();
        }));
    }

    internal static FileStream Lease(string file, FileShare share)
    {
        try { return File.Open(SafePath(Path.Combine(User, file)), FileMode.OpenOrCreate, FileAccess.ReadWrite, share); }
        catch (IOException e) {
            int code = e.HResult & 65535;
            if (code != 32 && code != 33) throw;
            return null;
        }
    }

    internal static string Read(string path)
    {
        return File.Exists(SafePath(path)) ? File.ReadAllText(path).Trim() : "";
    }

    static Dictionary<string, object> SavedOptions()
    {
        string options = Read(Path.Combine(User, @"userdata-unity-scene\game-options.json"));
        if (options.Length == 0) return null;
        Dictionary<string, object> saved;
        try { saved = Json.Deserialize<Dictionary<string, object>>(options); }
        catch (ArgumentException) { return null; } catch (InvalidOperationException) { return null; }
        object version;
        return saved != null && saved.TryGetValue("version", out version) && Object.Equals(version, 1) ? saved : null;
    }

    internal static string RequestedRegion(string installed)
    {
        var saved = SavedOptions();
        if (saved == null) return installed;
        object value;
        if (saved.TryGetValue("romLanguage", out value)) {
            if (Object.Equals(value, 0)) return "gds-0033";
            if (Object.Equals(value, 1)) return "gds-0032c";
        }
        return saved.TryGetValue("arcadeTextLanguage", out value) && Object.Equals(value, 1) ? "gds-0032c" : installed;
    }

    internal static readonly string Marker = Path.Combine(User, "prepared-launch-v1.txt");

    internal static string Stamp(string region)
    {
        string recipeFolder = region == "gds-0032c" ? Path.Combine(Setup, @"regions\gds-0032c") : Setup;
        return String.Join("\n", region, Read(Path.Combine(Setup, "package-version.txt")), Hash(Path.Combine(recipeFolder, "native-recipe.json")),
            File.GetLastWriteTimeUtc(Path.Combine(Cache, "disc-receipt.json")).Ticks.ToString(), Added());
    }

    // The added features' files, and any disc image put in rom since: a new one is looked at on the next start.
    static string Added()
    {
        string added = Path.Combine(Data, @"StreamingAssets\ArcadeAccuracy"), rom = Path.Combine(Root, "rom");
        string made = String.Join(" ", new [] { "reflections", "story" }.Select(n => File.Exists(Path.Combine(added, n, "receipt.json"))));
        if (!Directory.Exists(rom)) return made;
        return made + " " + String.Join("|", new DirectoryInfo(rom).GetFiles().Where(f => new [] { ".chd", ".iso", ".bin" }.Contains(f.Extension.ToLowerInvariant()))
            .OrderBy(f => f.Name, StringComparer.OrdinalIgnoreCase).Select(f => f.Name + "," + f.Length));
    }

    static bool Prepared()
    {
        string region = Read(Path.Combine(Cache, "disc-source.txt"));
        if (region != "rom/gds-0033.chd" && region != "rom/gds-0032c.chd") return false;
        region = Path.GetFileNameWithoutExtension(region);
        if (RequestedRegion(region) != region || !File.Exists(Path.Combine(Root, "rom", region + ".chd")) ||
            File.Exists(Path.Combine(Data, @"RegionCache\switch-from.txt"))) return false;
        if (!File.Exists(Marker) || !File.Exists(Path.Combine(Cache, "disc-receipt.json")) || Read(Marker) != Stamp(region)) return false;
        foreach (string file in new [] { "InitialDUnity.bin", "UnityPlayer.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll",
                                        @"InitialDUnity_Data\Plugins\x86_64\Idas3Unity.dll" })
            if (!File.Exists(SafePath(Path.Combine(Root, file))))
                throw new FileNotFoundException("An installed game file is missing. Check Windows Security protection history and verify the installation before running setup again.", file);
        VerifyNative(region);
        return true;
    }

    internal static void VerifyNative(string region)
    {
        string folder = region == "gds-0032c" ? Path.Combine(Setup, @"regions\gds-0032c") : Setup;
        var recipe = Json.Deserialize<Dictionary<string, object>>(Read(Path.Combine(folder, "native-recipe.json")));
        if (Hash(Path.Combine(Data, @"Plugins\x86_64\Idas3Unity.dll")) != (string)recipe["library"])
            throw new IOException("The installed game library failed verification. Check its source before repairing the installation.");
    }

    static bool SendReplay(string file)
    {
        string engine = Path.Combine(Root, "InitialDUnity.bin");
        foreach (string name in new [] { "InitialDUnity", "InitialDUnity.bin" }) {
            foreach (var process in Process.GetProcessesByName(name)) using (process) {
                string running;
                try { running = process.MainModule.FileName; }
                catch (InvalidOperationException) { continue; }
                catch (System.ComponentModel.Win32Exception) { continue; }
                if (!String.Equals(engine, running, StringComparison.OrdinalIgnoreCase)) continue;
                string inbox = SafePath(Path.Combine(Folder(Path.Combine(User, "Temp")), "replay-" + process.Id + ".request"));
                string pending = inbox + "." + Guid.NewGuid().ToString("N");
                try {
                    File.WriteAllText(pending, file);
                    try { File.Move(pending, inbox); }
                    catch (IOException) {
                        if (!File.Exists(inbox)) throw;
                        try { File.Replace(pending, inbox, null); }
                        catch (FileNotFoundException) { File.Move(pending, inbox); }
                    }
                } finally { File.Delete(pending); }
                return true;
            }
        }
        return false;
    }

    // Unity chooses the graphics submission thread before loading the scene.
    // Preserve explicit engine overrides and all other display profiles.
    static bool DirectPresentation(List<string> args)
    {
        if (args.Any(a => a.StartsWith("-force-", StringComparison.OrdinalIgnoreCase) ||
                          a.StartsWith("-screen-", StringComparison.OrdinalIgnoreCase) ||
                          a.StartsWith("-window-mode", StringComparison.OrdinalIgnoreCase) ||
                          a.Equals("-batchmode", StringComparison.OrdinalIgnoreCase) ||
                          a.Equals("-nographics", StringComparison.OrdinalIgnoreCase))) return false;
        var saved = SavedOptions();
        object mode, sync, fps;
        return saved != null && saved.TryGetValue("displayMode", out mode) && Object.Equals(mode, 2) &&
               saved.TryGetValue("vSync", out sync) && Object.Equals(sync, true) &&
               saved.TryGetValue("frameRateLimit", out fps) && Object.Equals(fps, 120);
    }

    // Keep vertical-blank notifications active on each output during synchronized
    // 120 Hz play on mixed-refresh desktops. These waits are independent of
    // Unity's render thread and never change the display modes or the frame cap.
    sealed class DisplayRefresh : IDisposable
    {
        [StructLayout(LayoutKind.Explicit, Size = 220)]
        struct DisplayMode
        {
            [FieldOffset(68)] public ushort size;
            [FieldOffset(184)] public uint frequency;
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct Adapter
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string name;
            public uint handle, luidLow, luidHigh, source;
        }
        [StructLayout(LayoutKind.Sequential)]
        struct Blank { public uint adapter, device, source; }

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern bool EnumDisplaySettings(string device, int index, ref DisplayMode mode);
        [DllImport("gdi32.dll", ExactSpelling = true)]
        static extern int D3DKMTOpenAdapterFromGdiDisplayName(ref Adapter adapter);
        [DllImport("gdi32.dll", ExactSpelling = true)]
        static extern int D3DKMTWaitForVerticalBlankEvent(ref Blank blank);
        [DllImport("gdi32.dll", ExactSpelling = true)]
        static extern int D3DKMTCloseAdapter(ref uint handle);

        volatile bool stop;
        public void Dispose() { stop = true; } // Never block shutdown waiting for a sleeping monitor.

        public static DisplayRefresh Start()
        {
            var observer = new DisplayRefresh();
            try {
                if (SystemInformation.TerminalServerSession) return null;
                var screens = Screen.AllScreens;
                if (screens.Length < 2 || screens.Length > 4) return null;
                bool primary120 = false, mixed = false;
                foreach (var screen in screens) {
                    var mode = new DisplayMode { size = 220 };
                    if (!EnumDisplaySettings(screen.DeviceName, -1, ref mode) || mode.frequency <= 1) return null;
                    if (screen.Primary) primary120 = mode.frequency == 120;
                    else if (mode.frequency != 120) mixed = true;
                }
                if (!primary120 || !mixed) return null;
                foreach (var screen in screens) {
                    var thread = new Thread(observer.Observe) { IsBackground = true, Name = "Display refresh" };
                    thread.Start(screen.DeviceName);
                }
                return observer;
            } catch (Exception) {
                observer.Dispose();
                return null; // Optional. A display change must not prevent the player from running.
            }
        }

        void Observe(object device)
        {
            var adapter = new Adapter { name = (string)device };
            try {
                if (D3DKMTOpenAdapterFromGdiDisplayName(ref adapter) != 0) return;
                try {
                    var blank = new Blank { adapter = adapter.handle, source = adapter.source };
                    long start = Stopwatch.GetTimestamp();
                    int count = 0;
                    while (!stop && D3DKMTWaitForVerticalBlankEvent(ref blank) == 0) {
                        // A virtual or unplugged output may stop blocking. Never busy-loop on it.
                        if ((++count & 31) != 0) continue;
                        long now = Stopwatch.GetTimestamp();
                        if (now - start < Stopwatch.Frequency / 50) break;
                        start = now;
                    }
                } finally { D3DKMTCloseAdapter(ref adapter.handle); }
            } catch (System.Runtime.InteropServices.ExternalException) { }
              catch (EntryPointNotFoundException) { }
              catch (DllNotFoundException) { }
        }
    }

    static int Play(List<string> args)
    {
        bool direct = DirectPresentation(args);
        bool observe = direct && !args.Contains("-idas3-no-display-waits", StringComparer.OrdinalIgnoreCase);
        if (direct) {
            // Unity remembers its last window mode separately from our game
            // settings. Defer exclusive mode until the game owns focus.
            args.Add("-screen-fullscreen"); args.Add("1");
            args.Add("-window-mode"); args.Add("borderless");
            args.Add("-force-gfx-direct");
        }
        string logs = Folder(Path.Combine(User, "Logs"));
        string stem = args.Contains("-idas3-replay-viewer", StringComparer.OrdinalIgnoreCase) ? "ReplayViewer" : "Player";
        using (FileStream logLease = args.Contains("-logFile", StringComparer.OrdinalIgnoreCase) ? null : Lease(@"Logs\" + stem + ".lock", FileShare.None)) {
            if (!args.Contains("-logFile", StringComparer.OrdinalIgnoreCase)) {
                if (logLease == null) stem += "-" + Process.GetCurrentProcess().Id;
                string log = SafePath(Path.Combine(logs, stem + ".log"));
                string previous = SafePath(Path.Combine(logs, stem + "-prev.log"));
                if (File.Exists(log)) {
                    if (File.Exists(previous)) File.Replace(log, previous, null);
                    else File.Move(log, previous);
                }
                args.Add("-logFile"); args.Add(log);
            }
            if (!args.Contains("-crash-report-folder", StringComparer.OrdinalIgnoreCase)) {
                args.Add("-crash-report-folder"); args.Add(Folder(Path.Combine(User, "Crashes")));
            }
            var start = new ProcessStartInfo(SafePath(Path.Combine(Root, "InitialDUnity.bin")), Arguments(args)) { UseShellExecute = false, WorkingDirectory = Root };
            using (var player = Process.Start(start))
            using (var refresh = observe ? DisplayRefresh.Start() : null) {
                player.WaitForExit();
                return player.ExitCode;
            }
        }
    }

    [STAThread]
    static int Main(string[] args)
    {
        var originalTemp = Path.GetTempPath();
        try {
            // Framework configuration still uses the original process image path.
            // Old update helpers supply a device prefix that Framework rejects.
            if (extendedLaunch) {
                using (Process.Start(new ProcessStartInfo(Self, Arguments(args)) { WorkingDirectory = Root, UseShellExecute = false })) { }
                return 0;
            }
            string self = Self;
            string legacy = Path.Combine(Root, "InitialDUnity.exe");
            // Updaters already in circulation replace only the legacy entry point.
            string forwarded = Environment.GetEnvironmentVariable("IDAS3_RENAMED_LAUNCH_ARGS");
            Environment.SetEnvironmentVariable("IDAS3_RENAMED_LAUNCH_ARGS", null);
            if (String.Equals(self, legacy, StringComparison.OrdinalIgnoreCase) && args.Length == 0 && forwarded != null)
                args = Json.Deserialize<string[]>(Encoding.UTF8.GetString(Convert.FromBase64String(forwarded)));
            Quiet = args.Contains("-batchmode") || args.Contains("-idas3-test-silent");
            if (!String.Equals(self, legacy, StringComparison.OrdinalIgnoreCase) && File.Exists(legacy) && Hash(self) != Hash(legacy)) {
                using (Process.Start(new ProcessStartInfo(legacy, Arguments(args)) { UseShellExecute = false, WorkingDirectory = Root })) { }
                return 0;
            }
            string mode = args.FirstOrDefault() ?? "";
            bool setupOnly = mode == "--setup-only", verify = mode == "--verify", restore = mode == "--recover-saves";
            Folder(User);
            if (mode == "--open-replay") {
                string file = args.Length > 1 ? Path.GetFullPath(args[1]) : "";
                if (file.Length != 0 && (!File.Exists(file) || !String.Equals(Path.GetExtension(file), ".idreplay", StringComparison.OrdinalIgnoreCase)))
                    throw new IOException("Select an existing .idreplay recording.");
                if (SendReplay(file)) return 0;
                args = file.Length == 0 ? new [] { "-idas3-replay-viewer" } : new [] { "-idas3-replay-viewer", file };
            }
            Environment.SetEnvironmentVariable("IDAS3_LEGACY_TEMP", originalTemp);
            Environment.SetEnvironmentVariable("TEMP", Folder(Path.Combine(User, "Temp")));
            Environment.SetEnvironmentVariable("TMP", Path.Combine(User, "Temp"));
            Environment.SetEnvironmentVariable("IDAS3_LAUNCHER_PID", Process.GetCurrentProcess().Id.ToString());
            FileStream playing = null;
            try {
                using (var launch = args.Length == 0 ? Lease("launch.lock", FileShare.None) : null) {
                    if (args.Length == 0 && launch == null) return 0;
                    var wait = Stopwatch.StartNew();
                    FileStream setupLock;
                    while ((setupLock = Lease("setup.lock", FileShare.None)) == null) {
                        if (wait.Elapsed.TotalMinutes >= 10) throw new IOException("Another copy is still preparing game files. Let it finish and try again.");
                        Thread.Sleep(250);
                    }
                    using (setupLock) {
                        if (!restore && Directory.Exists(Path.Combine(User, ".pending-save-recovery")))
                            throw new IOException("An earlier save recovery was interrupted. Open Recover Saves and Settings before playing.");
                        if (verify || restore || setupOnly || !Prepared()) {
                            using (var exclusive = Lease("rom-region.lock", FileShare.None)) {
                                if (exclusive == null) throw new IOException("Close the running game before verifying, preparing or restoring this installation.");
                                using (var setup = new PortableSetup()) {
                                    if (verify) { setup.Verify(); return 0; }
                                    if (restore) { setup.Recover(args.Skip(1).FirstOrDefault(a => !a.StartsWith("-"))); return 0; }
                                    setup.Prepare(setupOnly);
                                }
                            }
                        }
                        if (setupOnly) return 0;
                        playing = Lease("rom-region.lock", FileShare.ReadWrite);
                        if (playing == null) throw new IOException("The selected ROM is being changed. Try again when setup finishes.");
                    }
                }
                return Play(args.ToList());
            } finally { if (playing != null) playing.Dispose(); }
        } catch (Exception e) {
            string message = e.Message;
            try {
                string logs = Folder(Path.Combine(User, "Logs"));
                string report = Path.Combine(logs, "Setup-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff") + "-" + Process.GetCurrentProcess().Id + ".log");
                File.WriteAllText(SafePath(report), e.ToString());
                message += Environment.NewLine + report;
                File.WriteAllText(SafePath(Path.Combine(logs, "Launcher-error.txt")), message);
            } catch (Exception logError) { message += Environment.NewLine + logError.Message; }
            Console.Error.WriteLine(message);
            if (!Quiet) MessageBox.Show(message, Title, MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }
}
