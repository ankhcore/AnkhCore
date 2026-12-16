// Unit tests for AnkhSensors.CpuHeatGuard (pure logic; no hardware, no power plan).
// Build + run: tools\test_heatguard.cmd
using System;
using AnkhSensors;

static class HeatGuardTests
{
    static int fails = 0, passes = 0;
    static void Check(bool ok, string name) { if (ok) passes++; else { fails++; Console.WriteLine("FAIL  " + name); } }

    // crude thermal model: temperature moves toward a steady state set by clock and load (i7-8850H like: 3.9 GHz full load ~ 95 C, 2.6 GHz ~ 70 C)
    static double Steady(int mhz, double load) { return 40 + load * (mhz - 800) * 0.0185; }

    static int Main()
    {
        var g = new CpuHeatGuard { Limit = 85, BaseMhz = 2592 };
        Check(!g.Tick(60, 4300) && g.Cap == 0, "cool CPU: no cap");
        Check(!g.Tick(-1, 4300) && g.Cap == 0, "no reading: nothing changes");
        Check(g.Tick(86, 4300) && g.Cap == 4100, "hot: first step from the live clock (4300 -> 4100)");
        Check(!g.Tick(86, 4100) && g.Cap == 4100, "no second step within 2 s");
        Check(g.Tick(86, 4100) && g.Cap == 3900, "second step after 2 s");
        g.Tick(92, 3900); g.Tick(92, 3900);
        Check(g.Cap <= 3500, "far above the limit: double step");
        for (int i = 0; i < 40; i++) g.Tick(95, 2600);
        Check(g.Cap == 2592 && g.BoostOff, "never below base clock; at the floor and still hot -> turbo off");
        for (int i = 0; i < 6; i++) g.Tick(70, 2600);
        Check(!g.BoostOff, "cool again: turbo comes back first");
        for (int i = 0; i < 7 * 6; i++) g.Tick(70, 2600);
        Check(g.Cap > 2592, "cool: cap rises");
        var g2 = new CpuHeatGuard { Limit = 85, BaseMhz = 2592 };
        g2.Tick(86, 3900); int c1 = g2.Cap;
        for (int i = 0; i < 20; i++) g2.Tick(80, c1);   // inside the dead band (77..85): holds
        Check(g2.Cap == c1, "dead band holds the cap");

        // closed loop: full load for 120 s, then idle 120 s
        var s = new CpuHeatGuard { Limit = 85, BaseMhz = 2592 };
        double temp = 70; int mhz = 3900, maxT = 0, minCap = 99999;
        for (int t = 0; t < 240; t++)
        {
            double load = t < 120 ? 1.0 : 0.15;
            if (s.Tick(temp, mhz)) { }
            mhz = s.Cap == 0 ? 4300 : s.Cap;
            if (s.BoostOff) mhz = Math.Min(mhz, 2592);
            double target = Steady(mhz, load);
            temp += (target - temp) * 0.25;   // 4 s time constant
            if (t > 20 && t < 120) maxT = Math.Max(maxT, (int)temp);
            if (t < 120 && s.Cap > 0) minCap = Math.Min(minCap, s.Cap);
        }
        Console.WriteLine("closed loop: peak " + maxT + " C after warm-up, lowest cap " + minCap + " MHz, final cap " + s.Cap);
        Check(maxT <= 88, "closed loop: stays within 3 C of the limit under full load (peak " + maxT + ")");
        Check(s.Cap == 0 || s.Cap > minCap, "closed loop: cap recovers after the load ends");
        Console.WriteLine("HeatGuard tests: " + passes + " passed, " + fails + " failed");
        return fails == 0 ? 0 : 1;
    }
}
