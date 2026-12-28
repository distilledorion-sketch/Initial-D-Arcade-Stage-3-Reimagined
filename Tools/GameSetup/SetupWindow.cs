using System;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Threading;
using System.Windows.Forms;

// What the player sees while files are being made: the steps, how far along it is, and how long it still takes.
// Shared by the launcher and the first-install program.
internal sealed class SetupWindow : Form
{
    readonly Label headline, detail, time, percent;
    readonly ProgressBar bar;
    readonly Panel list;
    readonly Stopwatch clock = Stopwatch.StartNew();
    string[] names = new string[0];
    Label[] marks = new Label[0], texts = new Label[0];
    double shown;
    string left = "";

    internal SetupWindow(string title, string heading, string note)
    {
        Text = title;
        Font = new Font("Segoe UI", 10f);
        BackColor = Color.White;
        ForeColor = Color.FromArgb(32, 32, 32);
        AutoScaleMode = AutoScaleMode.Dpi;
        AutoScaleDimensions = new SizeF(96f, 96f);
        ClientSize = new Size(600, 410);
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch (Exception) { }
        headline = Add(heading, 24, 18, 552, 34, new Font("Segoe UI Semibold", 15f));
        list = new Panel { Location = new Point(24, 62), Size = new Size(552, 186) };
        Controls.Add(list);
        detail = Add("", 24, 256, 552, 24, Font);
        bar = new ProgressBar { Location = new Point(24, 284), Size = new Size(552, 22), Maximum = 1000, Style = ProgressBarStyle.Continuous };
        Controls.Add(bar);
        percent = Add("", 24, 312, 80, 22, Font);
        time = Add("", 110, 312, 466, 22, Font);
        time.TextAlign = ContentAlignment.TopRight;
        var foot = Add(note, 24, 346, 552, 52, new Font("Segoe UI", 9f));
        foot.ForeColor = Color.FromArgb(96, 96, 96);
    }

    Label Add(string text, int x, int y, int width, int height, Font font)
    {
        var label = new Label { Text = text, Location = new Point(x, y), Size = new Size(width, height), Font = font, UseMnemonic = false, AutoEllipsis = true };
        Controls.Add(label);
        return label;
    }

    // No X: closing it halfway would only mean doing that part again. It can be minimised.
    protected override CreateParams CreateParams
    {
        get { var p = base.CreateParams; p.ClassStyle |= 0x200; return p; }
    }

    internal void Steps(params string[] steps)
    {
        names = steps;
        list.Controls.Clear();
        float scale = list.Width / 552f;
        marks = new Label[steps.Length];
        texts = new Label[steps.Length];
        for (int i = 0; i < steps.Length; ++i) {
            int y = (int)(i * 30 * scale), height = (int)(28 * scale);
            marks[i] = new Label { Location = new Point(0, y), Size = new Size((int)(30 * scale), height), Font = new Font("Segoe UI Symbol", 11f) };
            texts[i] = new Label { Text = steps[i], Location = new Point((int)(30 * scale), y), Size = new Size((int)(520 * scale), height), UseMnemonic = false };
            list.Controls.Add(marks[i]);
            list.Controls.Add(texts[i]);
        }
        Step(-1);
    }

    // Everything before it is done; -1 is before the first.
    internal void Step(int current)
    {
        for (int i = 0; i < names.Length; ++i) {
            bool done = i < current, now = i == current;
            marks[i].Text = done ? "\u2714" : now ? "\u25B6" : "\u25CB";
            marks[i].ForeColor = done ? Color.FromArgb(24, 140, 60) : now ? Color.FromArgb(200, 30, 30) : Color.Silver;
            texts[i].Font = new Font("Segoe UI", 10.5f, now ? FontStyle.Bold : FontStyle.Regular);
            texts[i].ForeColor = done || now ? ForeColor : Color.Gray;
        }
    }

    internal void Heading(string text) { headline.Text = text; }
    internal void Detail(string text) { if (detail.Text != text) detail.Text = text; }

    // Never backwards. Minutes: what is left, or negative when that is not known yet.
    internal void Progress(double fraction, double minutes)
    {
        if (bar.Style != ProgressBarStyle.Continuous) bar.Style = ProgressBarStyle.Continuous;
        shown = Math.Max(shown, Math.Min(1, fraction));
        int value = (int)(shown * 1000);
        if (bar.Value != value) bar.Value = value;
        percent.Text = (int)(shown * 100) + "%";
        left = minutes < 0 ? "" : minutes < 1 ? "Less than a minute left" : "About " + Math.Ceiling(minutes) + (Math.Ceiling(minutes) == 1 ? " minute left" : " minutes left");
        Tick();
    }

    // Before the plan is known, or for work without one.
    internal void Waiting()
    {
        if (bar.Style != ProgressBarStyle.Marquee) { bar.Style = ProgressBarStyle.Marquee; bar.MarqueeAnimationSpeed = 30; }
        Tick();
    }

    internal void Done(string text)
    {
        Step(names.Length);
        Detail(text);
        Progress(1, -1);
    }

    // The running clock shows that it is still working even when a step takes long.
    internal void Tick()
    {
        string text = String.Format("{0}:{1:00} so far", (int)clock.Elapsed.TotalMinutes, clock.Elapsed.Seconds);
        if (left.Length > 0) text = left + "  \u00B7  " + text;
        if (time.Text != text) time.Text = text;
        Application.DoEvents();
    }

    // Keeps the window alive while something slow runs on another thread.
    internal static void Work(SetupWindow window, Action action)
    {
        Exception failed = null;
        var thread = new Thread(() => { try { action(); } catch (Exception e) { failed = e; } });
        thread.Start();
        while (!thread.Join(80)) if (window != null) window.Tick();
        if (failed != null) System.Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(failed).Throw();
    }
}
