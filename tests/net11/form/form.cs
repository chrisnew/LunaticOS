// A window of .NET 11 (see hello.cs), which says how long its start took.
using System;
using System.Diagnostics;
using System.Windows.Forms;

static class Program
{
    [STAThread]
    static void Main()
    {
        var form = new Form { Text = ".NET " + Environment.Version, Width = 420, Height = 200 };
        var label = new Label { Left = 20, Top = 30, AutoSize = true };
        var button = new Button { Text = "Close", Left = 300, Top = 110 };
        button.Click += (sender, e) => form.Close();
        form.Controls.Add(label);
        form.Controls.Add(button);
        form.Shown += (sender, e) => label.Text = $"Hello from .NET {Environment.Version}, " +
            $"{(DateTime.Now - Process.GetCurrentProcess().StartTime).TotalSeconds:F1} s after the start";
        Application.Run(form);
    }
}
