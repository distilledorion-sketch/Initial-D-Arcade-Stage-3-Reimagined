using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

// One-time setup uses the same disc converters and recovery transactions as the installer.
internal sealed class PortableSetup : IDisposable
{
    readonly string root = PortableLauncher.Root, data = PortableLauncher.Data, user = PortableLauncher.User;
    readonly string cache = PortableLauncher.Cache, setup = PortableLauncher.Setup;
    readonly Form window;
    readonly Label status;
    readonly string transcript;

    internal PortableSetup()
    {
        string logs = PortableLauncher.Folder(Path.Combine(user, "Logs"));
        transcript = Path.Combine(logs, "Preparation-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff") + "-" + Process.GetCurrentProcess().Id + ".log");
        if (!PortableLauncher.Quiet) {
            window = new Form { Text = PortableLauncher.Title + " Setup", Width = 510, Height = 115, ControlBox = false,
                                StartPosition = FormStartPosition.CenterScreen };
            status = new Label { Dock = DockStyle.Fill, Padding = new Padding(12), Text = "Preparing game files..." };
            window.Controls.Add(status);
            window.Show();
            Application.DoEvents();
        }
    }

    public void Dispose() { if (window != null) window.Dispose(); }

    int Tool(string script, string[] args, string task, out string result, params int[] allowed)
    {
        if (status != null) { status.Text = task; status.Refresh(); }
        string python = PortableLauncher.SafePath(Path.Combine(setup, @"python\python.exe"));
        var options = new [] { "-B", "-u", "-X", "utf8", PortableLauncher.SafePath(Path.Combine(setup, script)) }.Concat(args);
        var start = new ProcessStartInfo(python, PortableLauncher.Arguments(options)) {
            UseShellExecute = false, WorkingDirectory = root, CreateNoWindow = true,
            RedirectStandardOutput = true, RedirectStandardError = true,
            StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
        };
        start.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8:backslashreplace";
        var stdout = new StringBuilder();
        string lastError = "";
        using (var log = File.AppendText(PortableLauncher.SafePath(transcript)))
        using (var process = new Process { StartInfo = start }) {
            log.AutoFlush = true;
            log.WriteLine(task + " (" + script + " " + args[0] + ")");
            process.OutputDataReceived += delegate(object sender, DataReceivedEventArgs e) {
                if (e.Data != null) lock (log) { log.WriteLine(e.Data); stdout.AppendLine(e.Data); }
            };
            process.ErrorDataReceived += delegate(object sender, DataReceivedEventArgs e) {
                if (e.Data != null) lock (log) { log.WriteLine(e.Data); if (e.Data.Trim().Length > 0) lastError = e.Data; }
            };
            process.Start();
            process.BeginOutputReadLine(); process.BeginErrorReadLine();
            while (!process.WaitForExit(100)) if (window != null) Application.DoEvents();
            process.WaitForExit(); // Finish both redirected streams before reading their result.
            result = stdout.ToString().Trim();
            if (process.ExitCode != 0 && !allowed.Contains(process.ExitCode)) {
                if (lastError.Length == 0) lastError = result.Split('\n').Last().Trim();
                throw new IOException(task + " failed (" + script + " " + args[0] + ", exit code " + process.ExitCode + ")." +
                                      Environment.NewLine + lastError + Environment.NewLine + transcript);
            }
            return process.ExitCode;
        }
    }

    string Run(string script, string task, params string[] args)
    {
        string value;
        Tool(script, args, task, out value);
        return value;
    }

    string Pick(string title, string filter, string directory)
    {
        if (PortableLauncher.Quiet) return null;
        using (var dialog = new OpenFileDialog { Title = title, Filter = filter, CheckFileExists = true }) {
            if (directory != null) dialog.InitialDirectory = directory;
            return dialog.ShowDialog(window) == DialogResult.OK ? dialog.FileName : null;
        }
    }

    string PickFolder()
    {
        if (PortableLauncher.Quiet) return null;
        using (var dialog = new FolderBrowserDialog { Description = "Select your previous Initial D game folder or its UserData folder.", ShowNewFolderButton = false })
            return dialog.ShowDialog(window) == DialogResult.OK ? dialog.SelectedPath : null;
    }

    DialogResult Ask(string message, MessageBoxButtons buttons)
    {
        return MessageBox.Show(window, message, PortableLauncher.Title, buttons, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2);
    }

    const string Disc = "disc_setup.py", Portable = "disc_portable.py", Recovery = "save_recovery.py";
    const string English = "gds-0033", Japanese = "gds-0032c";
    const string Discs = "Arcade Stage 3 disc image (*.chd)|*.chd";
    string DiscPath(string region) { return Path.Combine(root, "rom", region + ".chd"); }
    string Pic(string region) { return Path.Combine(root, "rom", region == Japanese ? "317-0379-jpn.pic" : "317-0384-com.pic"); }

    bool Security(string region, bool ask, params string[] sources)
    {
        var args = new List<string> { "find-security", "--region", region };
        foreach (string s in sources.Where(s => !String.IsNullOrEmpty(s) && Path.IsPathRooted(s)).Distinct()) {
            args.Add("--source-disc"); args.Add(s);
        }
        string unused;
        if (Tool(Portable, args.ToArray(), "Checking the existing arcade security file", out unused, 3) == 0) return true;
        if (!ask) return false;
        string name = Path.GetFileName(Pic(region));
        string selected = Pick("Choose your existing arcade ZIP or " + name, "Arcade security files (*.pic;*.zip)|*.pic;*.zip",
                               Path.GetDirectoryName(sources[0]));
        if (selected == null) return false;
        Run(Portable, "Importing " + name, "import", "--region", region, "--security", selected);
        return true;
    }

    string SelectRegion(string installed, bool ask)
    {
        string region = PortableLauncher.RequestedRegion(installed);
        if (region == installed) return installed;
        string desired = DiscPath(region), selected = desired;
        if (!File.Exists(desired)) {
            if (!ask) return installed;
            selected = Pick("ROM Language: choose " + region + ".chd, or cancel to keep playing", Discs, null);
            if (selected == null) return installed;
            Run(Portable, "Importing the selected regional disc", "import", "--region", region, "--chd", selected, "--keep-source");
        }
        if (!File.Exists(Path.Combine(data, "RegionCache", region, "disc-receipt.json")) && !Security(region, ask, selected, desired))
            return installed;
        Run(Disc, "Switching ROM Language", "--switch-region", region, "--chd", desired, "--security", Pic(region), "--output", cache);
        return region;
    }

    internal void Verify()
    {
        Run(Disc, "Verifying game files", "--verify", "--output", cache);
        string region = Run(Disc, "Identifying the installed region", "--base-region", "--output", cache);
        PortableLauncher.VerifyNative(region);
        if (!PortableLauncher.Quiet) MessageBox.Show(window, "Game files verified.", PortableLauncher.Title);
    }

    internal void Prepare(bool installOnly)
    {
        if (Directory.Exists(Path.Combine(cache, "data")) && !File.Exists(Path.Combine(cache, "disc-receipt.json")))
            throw new IOException("This folder contains an earlier game installation. Install into a new folder and use Recover Saves and Settings to select the old game.");
        Run(Portable, "Preparing the Windows game runtime", "runtime");
        if (File.Exists(Path.Combine(data, @"RegionCache\switch-from.txt")))
            Run(Disc, "Recovering the previous ROM selection", "--recover-region", "--output", cache);
        bool ready = File.Exists(Path.Combine(cache, "disc-receipt.json"));
        string region = English;
        if (ready) {
            region = Run(Disc, "Identifying installed disc data", "--base-region", "--output", cache);
            if (region != English && region != Japanese) throw new IOException("Unrecognized installed disc region.");
            region = SelectRegion(region, !installOnly && !PortableLauncher.Quiet);
        } else if (File.Exists(DiscPath(Japanese)))
            region = File.Exists(DiscPath(English)) ? PortableLauncher.RequestedRegion(English) : Japanese;
        string previous = PortableLauncher.Read(Path.Combine(cache, "disc-source.txt"));
        string original = DiscPath(region);
        if (!File.Exists(original)) {
            original = Pick("Select your English or Japanese Rev C Arcade Stage 3 disc", Discs, null);
            if (original == null) throw new IOException("Setup needs your original English or Japanese Rev C Arcade Stage 3 disc.");
            string selected = Run(Portable, "Identifying the original disc", "disc-region", "--chd", original);
            if (selected != English && selected != Japanese || ready && selected != region) throw new IOException("The selected disc does not match the installation.");
            region = selected;
            Run(Portable, "Importing the original disc", "import", "--region", region, "--chd", original);
        } else if (ready && previous != "rom/" + region + ".chd")
            Run(Portable, "Verifying the installed disc", "import", "--region", region, "--chd", original);
        if (ready && Path.IsPathRooted(previous) && !File.Exists(Pic(region))) Security(region, false, original);
        string[] extract = { "--chd", DiscPath(region), "--security", Pic(region), "--output", cache };
        if (!ready) {
            if (!Security(region, true, original)) throw new IOException("Setup needs the matching " + Path.GetFileName(Pic(region)) + " or arcade ZIP.");
            Run(Disc, "Extracting original disc assets", extract);
        }
        string unused;
        int activation = Tool(Disc, new [] { "--activate", "--chd", DiscPath(region), "--output", cache }, "Preparing the installed game files", out unused, 3, 4);
        if (activation != 0) {
            if (!Security(region, true, original)) throw new IOException("Updating this installation needs the matching arcade security file.");
            if (activation == 4) Run(Disc, "Upgrading the previous disc extraction", extract);
            Run(Disc, "Activating the upgraded files", new [] { "--activate" }.Concat(extract).ToArray());
        }
        // An interrupted write simply causes preparation to be checked again.
        File.WriteAllText(PortableLauncher.SafePath(PortableLauncher.Marker), PortableLauncher.Stamp(region));
    }

    static Dictionary<string, object> ObjectValue(object value) { return (Dictionary<string, object>)value; }
    internal void Recover(string source)
    {
        if (Directory.Exists(Path.Combine(user, ".pending-save-recovery")))
            Run(Recovery, "Finishing your previously requested recovery", "resume");
        if (source == null) { source = PickFolder(); if (source == null) return; }
        if (!PortableLauncher.Quiet && Ask("Restore from " + source + "? Your current copies will be backed up.", MessageBoxButtons.OKCancel) != DialogResult.OK) return;
        // Prevent copying a portable profile during another player's save transaction.
        string folder = Path.GetFullPath(source);
        if (String.Equals(Path.GetFileName(folder), "UserData", StringComparison.OrdinalIgnoreCase)) folder = Path.GetDirectoryName(folder);
        string lease = PortableLauncher.SafePath(Path.Combine(folder, @"UserData\rom-region.lock"));
        using (var sourceLease = File.Exists(lease) ? File.Open(lease, FileMode.Open, FileAccess.Read, FileShare.None) : null)
            Run(Recovery, "Restoring the selected player profile", "copy", "--source", source);
        var state = ObjectValue(PortableLauncher.Json.DeserializeObject(Run(Recovery, "Checking restored HUD settings", "check")));
        if (!PortableLauncher.Quiet && ObjectValue(state["appearance"]).Count > 0 &&
            Ask("Restore your previous tachometer and ornament selections?", MessageBoxButtons.YesNo) == DialogResult.Yes)
            Run(Recovery, "Restoring HUD selections", "appearance");
        Run(Recovery, "Recording save recovery", "done");
    }
}
