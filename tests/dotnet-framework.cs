// A program for the .NET Framework (1.x to 4.x), as those of XP's time: it runs on Wine Mono, which
// scripts/wine-mono.sh installs. Compiled with the C# compiler Wine Mono brings, in the session's prefix:
//   wine 'C:\windows\Microsoft.NET\Framework\v4.0.30319\csc.exe' /target:winexe
//        /r:System.Windows.Forms.dll /r:System.Drawing.dll /out:dotnet.exe dotnet-framework.cs
// Usage: dotnet.exe          shows a Windows Forms window
//        dotnet.exe FILE     writes the runtime's version and a drawn bitmap's pixel to FILE (PASS or FAIL)
using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

class DotNetFramework : Form
{
    int count;

    DotNetFramework()
    {
        Text = ".NET Framework";
        ClientSize = new Size(330, 150);
        Label label = new Label();
        label.Text = "Windows Forms on .NET Framework " + Environment.Version + ",\n" + Environment.OSVersion;
        label.SetBounds(12, 12, 310, 32);
        Button button = new Button();
        button.Text = "Count";
        button.SetBounds(12, 56, 90, 24);
        button.Click += delegate { button.Text = "Count: " + ++count; };
        CheckBox box = new CheckBox();
        box.Text = "A check box";
        box.Checked = true;
        box.SetBounds(120, 56, 150, 24);
        ProgressBar bar = new ProgressBar();
        bar.Value = 60;
        bar.SetBounds(12, 100, 300, 20);
        Controls.AddRange(new Control[] { label, button, box, bar });
    }

    [STAThread]
    static int Main(string[] args)
    {
        if (args.Length > 0)
        {
            Bitmap bitmap = new Bitmap(20, 20);
            using (Graphics graphics = Graphics.FromImage(bitmap)) graphics.Clear(Color.FromArgb(255, 10, 20, 30));
            bool right = bitmap.GetPixel(10, 10).ToArgb() == Color.FromArgb(255, 10, 20, 30).ToArgb();
            File.WriteAllText(args[0], (right ? "PASS" : "FAIL") + ": runtime " + Environment.Version + "\r\n");
            return right ? 0 : 1;
        }
        Application.EnableVisualStyles();
        Application.Run(new DotNetFramework());
        return 0;
    }
}
