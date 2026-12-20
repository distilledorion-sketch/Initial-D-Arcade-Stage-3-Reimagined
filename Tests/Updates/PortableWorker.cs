using System.Diagnostics;
using System.IO;
using System.Threading;

// Stand in for the bundled Python process that launches Unity and drains after it exits.
internal static class PortableWorker
{
    static int Main(string[] args)
    {
        // Only the first setup call simulates the old worker -> player tree.
        // Stop subsequent setup requests before a second child can be started.
        if (System.Array.IndexOf(args, "runtime") < 0) return 1;
        using (var game = Process.Start(new ProcessStartInfo(Path.GetFullPath("InitialDUnity.bin"), "-wait") { UseShellExecute = false }))
            game.WaitForExit();
        File.WriteAllText("worker-draining", "");
        for (int i = 0; i < 600 && !File.Exists("release-worker"); ++i)
            Thread.Sleep(50);
        return File.Exists("release-worker") ? 0 : 1;
    }
}
