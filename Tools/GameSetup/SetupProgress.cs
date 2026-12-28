using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

// Turns the lines that the setup tools print into progress. progress.json holds, for every task, the seconds at which each
// line came on a test PC; this PC's own speed corrects them as it goes.
internal sealed class SetupProgress
{
    sealed class Mark { public string line, text; public double at; public int step; public bool seen; }
    sealed class Work { public List<Mark> marks = new List<Mark>(); public double total; public int step; }
    readonly Dictionary<string, Work> known = new Dictionary<string, Work>();
    readonly List<Work> plan = new List<Work>();
    readonly SetupWindow window;
    readonly Stopwatch clock = new Stopwatch();
    Work now;
    int next; // How many of the lines have come. Work that runs side by side does not always end in the same order.
    double finished, begun, shownLeft = -1, shownAt;

    internal SetupProgress(SetupWindow window, string file)
    {
        this.window = window;
        try {
            var all = (Dictionary<string, object>)new JavaScriptSerializer().DeserializeObject(File.ReadAllText(file));
            foreach (var pair in all) {
                var value = (Dictionary<string, object>)pair.Value;
                var work = new Work { total = Convert.ToDouble(value["total"]) };
                foreach (object[] row in (IEnumerable)value["marks"])
                    work.marks.Add(new Mark { line = (string)row[0], at = Convert.ToDouble(row[1]), text = (string)row[2], step = Convert.ToInt32(row[3]) });
                known[pair.Key] = work;
            }
        } catch (Exception) { known.Clear(); } // Only the numbers are lost. The steps still show.
    }

    // The tasks still to come, each as "step|task". Two steps' worth of names may share one step.
    internal void Plan(string[] steps, params string[] tasks)
    {
        plan.Clear();
        foreach (string task in tasks) {
            string[] parts = task.Split('|');
            Work work;
            if (!known.TryGetValue(parts[1], out work)) known[parts[1]] = work = new Work { total = 5 };
            work.step = Int32.Parse(parts[0]);
            plan.Add(work);
        }
        window.Steps(steps);
        clock.Restart();
        finished = 0;
    }

    // Work that turned out to be needed only on the way.
    internal void Add(int step, string task)
    {
        Work work;
        if (!known.TryGetValue(task, out work)) known[task] = work = new Work { total = 60 };
        work.step = step;
        if (!plan.Contains(work)) plan.Add(work);
    }

    internal void Begin(string task)
    {
        Work work;
        now = known.TryGetValue(task, out work) && plan.Contains(work) ? work : null;
        next = 0;
        if (now != null) foreach (var mark in now.marks) mark.seen = false;
        begun = clock.Elapsed.TotalSeconds;
        if (now == null) { window.Detail(task); return; }
        window.Step(now.step);
        window.Detail(task);
    }

    internal void Line(string line)
    {
        if (now == null) return;
        // Numbers in a line can differ from one PC to the next.
        line = Regex.Replace(line.Trim(), "[0-9]+", "#");
        var mark = now.marks.FirstOrDefault(m => !m.seen && m.line == line);
        if (mark == null) return;
        mark.seen = true;
        ++next;
        begun = clock.Elapsed.TotalSeconds;
        if (mark.text.Length > 0) {
            var alike = now.marks.Where(m => m.text == mark.text).ToArray();
            window.Detail(String.Format(mark.text, alike.Count(m => m.seen), alike.Length));
        }
        window.Step(now.step + now.marks.Where(m => m.seen).Max(m => m.step));
    }

    internal void End()
    {
        if (now != null) { finished += now.total; plan.Remove(now); now = null; }
        Show();
    }

    internal void Show()
    {
        double total = finished + plan.Sum(w => w.total), done = finished, seconds = clock.Elapsed.TotalSeconds;
        if (now != null) {
            // Between two lines it moves on by the expected time, slower and slower, and never past the next line.
            double from = next == 0 ? 0 : now.marks[next - 1].at, to = next < now.marks.Count ? now.marks[next].at : now.total;
            double length = Math.Max(0.1, to - from);
            done += from + length * (1 - Math.Exp(-(seconds - begun) / (length * Math.Max(0.2, Pace(seconds, done + from)))));
        }
        if (total <= 0) { window.Waiting(); return; }
        double left = (total - done) * Pace(seconds, done) / 60;
        // Changing it every moment would look like guessing.
        if (shownLeft < 0 || seconds - shownAt > 10 || left < shownLeft - 1) { shownLeft = left; shownAt = seconds; }
        window.Progress(done / total, seconds < 4 ? -1 : shownLeft);
    }

    // How much slower this PC is than the test PC, with the first half minute counted as normal.
    static double Pace(double seconds, double done) { return (seconds + 30) / (done + 30); }
}
