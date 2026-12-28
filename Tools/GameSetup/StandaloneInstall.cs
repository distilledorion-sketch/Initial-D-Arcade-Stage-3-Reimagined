using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Windows.Forms;

internal static class StandaloneInstall
{
    static string ChooseFolder()
    {
        using (var dialog = new FolderBrowserDialog()) {
            dialog.Description = "Where should the game go? Choose your existing Initial D game folder to update it, or any folder for a new installation.";
            return dialog.ShowDialog() == DialogResult.OK ? dialog.SelectedPath : null;
        }
    }

    const string GameFolder = "Initial D Arcade Stage 3 Reimagined";
    static SetupWindow window;

    static void Show(int step, string detail)
    {
        Console.WriteLine(detail);
        if (window == null) return;
        window.Step(step);
        window.Detail(detail);
        window.Tick();
    }

    // Keeps the window alive meanwhile. done and total are read by the window's own thread.
    static void Work(double from, double to, Func<double> part, Action action)
    {
        if (window == null) { action(); return; }
        var thread = System.Threading.Tasks.Task.Run(action);
        while (!((IAsyncResult)thread).AsyncWaitHandle.WaitOne(80)) window.Progress(from + (to - from) * part(), -1);
        thread.GetAwaiter().GetResult();
        window.Progress(to, -1);
    }

    static int Run(string file, string arguments, string directory)
    {
        using (var child = Process.Start(new ProcessStartInfo(file, arguments) {
            WorkingDirectory = directory, UseShellExecute = false, CreateNoWindow = true
        })) {
            while (!child.WaitForExit(80)) if (window != null) window.Tick();
            return child.ExitCode;
        }
    }

    static void InstallFresh(FileStream archive, string root, string session)
    {
        string staged = Path.Combine(session, "new-game");
        long total = 1, written = 0;
        Show(1, "Copying the game's files");
        Work(.2, 1, () => (double)System.Threading.Interlocked.Read(ref written) / System.Threading.Interlocked.Read(ref total), () => {
        Directory.CreateDirectory(staged);
        using (var zip = new ZipArchive(archive, ZipArchiveMode.Read, true)) {
            System.Threading.Interlocked.Exchange(ref total, Math.Max(1, zip.Entries.Sum(e => e.Length)));
            var buffer = new byte[1 << 20];
            foreach (var entry in zip.Entries) {
                string name = Idas3UpdateStaging.SafeName(entry.FullName);
                string dest = Idas3UpdateStaging.Inside(staged, name);
                Directory.CreateDirectory(Path.GetDirectoryName(dest));
                using (var input = entry.Open())
                using (var output = new FileStream(dest, FileMode.CreateNew, FileAccess.Write))
                    for (int n; (n = input.Read(buffer, 0, buffer.Length)) > 0; System.Threading.Interlocked.Add(ref written, n)) output.Write(buffer, 0, n);
            }
        }
        });
        if (Directory.Exists(root)) Directory.Delete(root, false);
        Directory.Move(staged, root);
        Directory.Delete(session, false);
    }

    [STAThread]
    static int Main(string[] args)
    {
        string logFolder = AppDomain.CurrentDomain.BaseDirectory;
        string stage = "Choosing the installation folder";
        try {
            string root = args.Length == 0 ? ChooseFolder() : args[0];
            if (String.IsNullOrWhiteSpace(root)) return 0;
            root = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar);
            // Any folder will do for a new game: it gets a folder of its own there.
            if (args.Length == 0 && !File.Exists(Path.Combine(root, "InitialDUnity.exe")) &&
                (root.Length < 4 || Directory.EnumerateFileSystemEntries(root).Any()))
                root = Path.Combine(root + Path.DirectorySeparatorChar, GameFolder);
            if (root.Length < 4 || Path.GetDirectoryName(root) == null) throw new IOException("Choose a game folder below the drive root.");
            Idas3UpdateStaging.NoLinks(root);
            stage = "Checking the Windows game package";
            string source = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, PackageIdentity.Name);
            if (!File.Exists(source))
                throw new IOException("Place the matching full Windows game ZIP beside Install Initial D Arcade Stage 3 Reimagined.exe and try again.");
            bool existing = File.Exists(Path.Combine(root, "InitialDUnity.exe"));
            if (existing) {
                string info = Path.Combine(root, "InitialDUnity_Data", "app.info");
                var identity = File.Exists(info) ? File.ReadAllLines(info) : new string[0];
                if (identity.Length != 2 || identity[0] != "Chris" ||
                    (identity[1] != "Initial D Unity" && identity[1] != "Initial D Arcade Stage 3 Reimagined"))
                    throw new IOException("Choose the existing Initial D game folder.");
                string assets = Path.Combine(root, @"InitialDUnity_Data\StreamingAssets\IDAS3");
                if (Directory.Exists(Path.Combine(assets, "data")) && !File.Exists(Path.Combine(assets, "disc-receipt.json")))
                    throw new IOException("This game predates disc setup or has an incomplete cache. Install into a new folder and use Recover Saves and Settings to select the previous game.");
                logFolder = Path.Combine(root, @"UserData\Logs");
            } else if (Directory.Exists(root) && Directory.EnumerateFileSystemEntries(root).Any())
                throw new IOException("Choose your existing game folder or an empty folder.");
            if (args.Length == 0 || args.Contains("--window")) {
                window = new SetupWindow("Initial D Arcade Stage 3 Reimagined Setup", existing ? "Updating your game" : "Installing the game",
                    root + Environment.NewLine + "Next, the game is prepared from your own discs. You will be asked for them right away.");
                window.Steps("Check the download", existing ? "Update the game's files" : "Copy the game's files", "Prepare the game from your discs");
                window.Show();
            }
            stage = existing ? "Updating the existing installation" : "Unpacking the Windows game package";
            string session = existing
                ? Path.Combine(root, @"UserData\Temp\InitialDUpdates", Guid.NewGuid().ToString("N"))
                : Path.Combine(Path.GetDirectoryName(root), ".initial-d-install-" + Guid.NewGuid().ToString("N"));
            Idas3UpdateStaging.NoLinks(session);
            Directory.CreateDirectory(session);
            Console.WriteLine("Installing into " + root);
            Show(0, "Checking the download");
            if (existing) {
                string archive = Path.Combine(session, "game.zip");
                Work(0, .2, () => .5, () => File.Copy(source, archive));
                string plan = null;
                int done = 0, of = 1;
                Show(1, "Preparing the new files");
                Work(.2, .8, () => (double)done / of, () => plan = Idas3UpdateStaging.Prepare(root, session, archive, PackageIdentity.Sha, false,
                    "", PackageIdentity.Version, 0, 0, null, (current, count) => { of = Math.Max(1, count); done = current; }));
                Show(1, "Putting the new files in place");
                string helper = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "UpdateInstaller.exe");
                if (Idas3UpdateStaging.Hash(helper) != PackageIdentity.HelperSha) throw new IOException("Extract the complete setup ZIP.");
                int updateCode = Run(helper, "\"" + plan + "\" --standalone", session);
                if (updateCode != 0) {
                    string error = Path.Combine(session, "error.txt");
                    throw new IOException("UpdateInstaller.exe exited with code " + updateCode + ". " +
                        (File.Exists(error) ? File.ReadAllText(error) : "Close the game and retry setup."));
                }
            } else {
                using (var input = File.Open(source, FileMode.Open, FileAccess.Read, FileShare.Read)) {
                    using (var hash = System.Security.Cryptography.SHA256.Create()) {
                        byte[] value = null;
                        Work(0, .2, () => (double)input.Position / input.Length, () => value = hash.ComputeHash(input));
                        if (BitConverter.ToString(value).Replace("-", "").ToLowerInvariant() != PackageIdentity.Sha)
                            throw new IOException("The Windows archive failed verification. Download the complete setup ZIP again.");
                    }
                    input.Position = 0;
                    InstallFresh(input, root, session);
                }
            }
            logFolder = Path.Combine(root, @"UserData\Logs");
            stage = "Preparing disc assets and player data";
            Console.WriteLine("Preparing the disc assets and portable player data...");
            string launcher = Path.Combine(root, "InitialDUnity.exe");
            string notice = Path.Combine(logFolder, "Launcher-error.txt");
            DateTime previousNotice = File.GetLastWriteTimeUtc(notice);
            // The launcher shows its own window with the next steps.
            if (window != null) window.Hide();
            int setupCode = Run(launcher, "--setup-only", root);
            if (setupCode != 0) {
                if (File.Exists(notice) && File.GetLastWriteTimeUtc(notice) != previousNotice)
                    return ShowFailure(File.ReadAllText(notice), args.Length == 0);
                throw new IOException("Game setup exited with code " + setupCode + ".");
            }
            Console.WriteLine("Installed. Open Initial D Arcade Stage 3 Reimagined.exe to play.");
            if (args.Length == 0 && MessageBox.Show("The game is ready. It is in:" + Environment.NewLine + root + Environment.NewLine + Environment.NewLine + "Start it now?",
                    "Initial D Arcade Stage 3 Reimagined", MessageBoxButtons.YesNo, MessageBoxIcon.Information) == DialogResult.Yes)
                Process.Start(new ProcessStartInfo(launcher) { WorkingDirectory = root, UseShellExecute = false });
            return 0;
        } catch (Exception e) {
            if (window != null) window.Hide();
            string message = e.Message;
            try {
                Idas3UpdateStaging.NoLinks(logFolder);
                Directory.CreateDirectory(logFolder);
                string report = Path.Combine(logFolder, "Setup-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff") +
                    "-" + Process.GetCurrentProcess().Id + ".log");
                File.WriteAllText(report, DateTime.UtcNow.ToString("o") + Environment.NewLine + stage +
                    Environment.NewLine + e.ToString());
                message += Environment.NewLine + report;
            } catch (Exception logError) {
                message += Environment.NewLine + "Could not save the setup log: " + logError.Message;
            }
            return ShowFailure(message, args.Length == 0);
        }
    }

    static int ShowFailure(string message, bool showDialog)
    {
        Console.Error.WriteLine(message);
        if (showDialog) MessageBox.Show(message, "Initial D setup", MessageBoxButtons.OK, MessageBoxIcon.Error);
        return 1;
    }
}
