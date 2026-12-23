// .NET 11 on a processor without SSE4.1, SSE4.2 and POPCNT (Wine patch L0021): it refuses to start
// there without the word CPU=v2. tests/net11/build.sh builds it.
using System;
using System.Diagnostics;
using System.Runtime.Intrinsics.X86;

Console.WriteLine($"Hello from .NET {Environment.Version} on {Environment.OSVersion}");
Console.WriteLine($"SSE4.1 {Sse41.IsSupported}, SSE4.2 {Sse42.IsSupported}, POPCNT {Popcnt.IsSupported}, AVX {Avx.IsSupported}");
Console.WriteLine($"POPCNT of 0xFF00FF: {(Popcnt.IsSupported ? Popcnt.PopCount(0xFF00FF) : 0)} (16 is right)");
Console.WriteLine($"started {(DateTime.Now - Process.GetCurrentProcess().StartTime).TotalSeconds:F1} s ago");
