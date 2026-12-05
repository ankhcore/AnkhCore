// Unit tests for AnkhSensors.FanPolicy (pure logic; no hardware, no driver, no files).
// Build + run: tools\test_fanpolicy.cmd
using System;
using AnkhSensors;

static class FanPolicyTests
{
    static int fails = 0, passes = 0;
    static void Check(bool ok, string name) { if (ok) passes++; else { fails++; Console.WriteLine("FAIL  " + name); } }

    static int Main()
    {
        DateTime t0 = new DateTime(2026, 11, 7, 12, 0, 0, DateTimeKind.Utc);
        Func<int, DateTime> at = s => t0.AddSeconds(s);

        // F2: a command written before the helper started is ignored -> stays automatic
        var p = new FanPolicy(t0);
        var d = p.Tick(at(1), "manual 80", at(-5), true, 50, true);
        Check(d.Mode == FanMode.Auto, "stale pre-start command ignored");

        // manual accepted, clamped to minimum, ramped
        p = new FanPolicy(t0);
        d = p.Tick(at(1), "manual 10", at(1), true, 50, true);
        Check(d.Mode == FanMode.Manual && d.Percent == FanPolicy.MinPercent && d.Percent == 40f, "manual 10% raised to the 40% minimum (D23/F4)");
        d = p.Tick(at(2), "manual 90", at(2), true, 50, true);
        Check(d.Percent == 50, "ramp +10 per tick (40 -> 50)");
        for (int i = 3; i < 12; i++) d = p.Tick(at(i), "manual 90", at(i), true, 50, true);
        Check(d.Percent == 90, "ramp reaches target 90");
        d = p.Tick(at(12), "manual 150", at(12), true, 50, true);
        d = p.Tick(at(13), "manual 150", at(13), true, 50, true);
        Check(d.Percent == 100, "manual 150% clamped to 100%");

        // F3/F1: lease expiry -> automatic
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 50", at(1), true, 50, true);
        d = p.Tick(at(1 + (int)FanPolicy.LeaseSeconds + 1), "manual 50", at(1), true, 50, true);
        Check(d.Mode == FanMode.Auto && d.Reason.Contains("lease"), "lease expired -> automatic");

        // lease renewal keeps manual (same content, newer timestamp)
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 50", at(1), true, 50, true);
        d = p.Tick(at(9), "manual 50", at(8), true, 50, true);
        d = p.Tick(at(17), "manual 50", at(16), true, 50, true);
        Check(d.Mode == FanMode.Manual, "renewed lease keeps manual");

        // command file deleted while manual -> automatic
        d = p.Tick(at(18), null, DateTime.MinValue, true, 50, true);
        Check(d.Mode == FanMode.Auto, "missing command file -> automatic");

        // thermal override: brief Turbo spikes (100 C for a few seconds) keep manual; sustained heat does not
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 40", at(1), true, 50, true);
        d = p.Tick(at(2), "manual 40", at(2), true, 100, true);
        d = p.Tick(at(4), "manual 40", at(4), true, 100, true);
        Check(d.Mode == FanMode.Manual, "3 s Turbo spike at 100 C does not drop manual");
        d = p.Tick(at(5), "manual 40", at(5), true, 65, true);
        d = p.Tick(at(6), "manual 40", at(6), true, 99, true);
        d = p.Tick(at(12), "manual 40", at(12), true, 99, true);
        Check(d.Mode == FanMode.Manual, "spike timer resets when the temperature falls");
        for (int s = 14; s <= 95; s += 3) d = p.Tick(at(s), "manual 40", at(s), true, 96, true);
        Check(d.Mode == FanMode.Manual, "backstop waits while AnkhCore's own stages act (under 90 s at 95 C or more)");
        for (int s = 98; s <= 107; s += 3) d = p.Tick(at(s), "manual 40", at(s), true, 96, true);
        Check(d.Reason.Contains("thermal"), "sustained heat (90 s >= 95 C) -> automatic");

        // no controllable fan: manual refused (never a false success)
        p = new FanPolicy(t0);
        d = p.Tick(at(1), "manual 60", at(1), true, 50, false);
        Check(d.Mode == FanMode.Auto && d.Reason.Contains("refused"), "manual refused when nothing is controllable");

        // invalid percentage refused
        p = new FanPolicy(t0);
        d = p.Tick(at(1), "manual abc", at(1), true, 50, true);
        Check(d.Mode == FanMode.Auto && d.Reason.Contains("invalid"), "invalid percentage refused");

        // explicit auto and quit
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 60", at(1), true, 50, true);
        d = p.Tick(at(2), "auto", at(2), true, 50, true);
        Check(d.Mode == FanMode.Auto, "auto command -> automatic");
        d = p.Tick(at(3), "quit", at(3), true, 50, true);
        Check(d.Mode == FanMode.Auto && d.Quit, "quit -> automatic and exit");

        // F1/F6: AnkhCore gone -> automatic and exit
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 60", at(1), true, 50, true);
        d = p.Tick(at(5), "manual 60", at(5), false, 50, true);
        Check(d.Mode == FanMode.Manual && !d.Quit, "short owner gap tolerated");
        d = p.Tick(at(1 + (int)FanPolicy.OrphanSeconds + 2), "manual 60", at(15), false, 50, true);
        Check(d.Mode == FanMode.Auto && d.Quit, "owner gone -> automatic and exit");

        // hardware rejection: automatic, and the same command is not retried
        p = new FanPolicy(t0);
        p.Tick(at(1), "manual 60", at(1), true, 50, true);
        d = p.Reject("hardware rejected the command: test");
        Check(d.Mode == FanMode.Auto, "reject -> automatic");
        d = p.Tick(at(2), "manual 60", at(1), true, 50, true);
        Check(d.Mode == FanMode.Auto, "rejected command not retried");

        // vendor reading liveness: frozen values are never reported as live
        var lv = new FanLiveness();
        lv.Observe("HP BIOS:CPU Fan", 4819); lv.Observe("HP BIOS:CPU Fan", 4819); lv.Observe("HP BIOS:CPU Fan", 4819.4f);
        Check(!lv.IsLive("HP BIOS:CPU Fan"), "constant vendor reading not live");
        lv.Observe("HP BIOS:CPU Fan", 3100);
        Check(lv.IsLive("HP BIOS:CPU Fan"), "changed vendor reading becomes live");
        Check(!lv.IsLive("HP BIOS:GPU Fan"), "unseen fan not live");

        // HWiNFO Gadget values: only usable fan speeds are taken
        var reg = new System.Collections.Generic.Dictionary<string, string>();
        Action<int, string, string, string, string> add = delegate(int i, string sensor, string label, string shown, string raw)
        { reg["Sensor" + i] = sensor; reg["Label" + i] = label; reg["Value" + i] = shown; if (raw != null) reg["ValueRaw" + i] = raw; };
        add(0, "EC", "CPU Fan", "2100 RPM", "2100");
        add(1, "EC", "CPU", "55 °C", "55");
        add(2, "GPU", "CPU Fan", "1800 RPM", "1800,0");
        add(3, "EC", "CPU Fan", "2100 RPM", "2100");
        add(4, "EC", "Too fast", "90000 RPM", "90000");
        add(5, "EC", "No raw", "1500 RPM", null);
        add(6, "EC", "Bad raw", "1500 RPM", "NaN");
        add(10, "EC", "Stopped", "0 RPM", "0");
        var names = new System.Collections.Generic.List<string>(reg.Keys).ToArray();
        Func<string, string> get = delegate(string n) { string s; return reg.TryGetValue(n, out s) ? s : null; };
        var hw = HwinfoFans.Parse(names, get);
        Check(hw.Count == 3, "hwinfo: temperatures, duplicates and unusable values are skipped");
        Check(hw.Count == 3 && hw[0].Name == "CPU Fan" && hw[0].Rpm == 2100 && hw[0].Source == "HWiNFO", "hwinfo: label, speed and source");
        Check(hw.Count == 3 && hw[1].Name == "CPU Fan - GPU" && hw[1].Rpm == 1800, "hwinfo: comma decimals parse and a repeated label names its sensor");
        Check(hw.Count == 3 && hw[2].Name == "Stopped" && hw[2].Rpm == 0, "hwinfo: a stopped fan is a real value");
        reg.Clear();
        for (int i = 0; i < 40; ++i) add(i, "S", "Fan " + i, "1000 RPM", "1000");
        Check(HwinfoFans.Parse(new System.Collections.Generic.List<string>(reg.Keys).ToArray(), get).Count == HwinfoFans.MaxFans, "hwinfo: the list is capped");

        // "watch only": a register value outside the configuration's range gives no number
        var wf = new EcFanCfg(); wf.Min = wf.MinRead = 0; wf.Max = wf.MaxRead = 100;
        Check(EcEngine.WatchValue(wf, 45) == 45f && EcEngine.WatchValue(wf, 200) == -1 && EcEngine.WatchValue(wf, -3) == -1, "watch: in range is a percentage, out of range is no value");
        wf.MinRead = 255; wf.MaxRead = 0;
        Check(Math.Abs(EcEngine.WatchValue(wf, 0) - 100f) < .01f && Math.Abs(EcEngine.WatchValue(wf, 255)) < .01f, "watch: an inverted register range reads correctly");
        wf.ReadOverrides[300] = 77;
        Check(EcEngine.WatchValue(wf, 300) == 77f, "watch: the configuration's own override value is honoured");

        // FCD-01: per-fan capability assessment
        var capNone = FanCapabilityDetector.Assess(false, -1f, -1f, "", false);
        Check(!capNone.Controllable && capNone.Kind == FanCapabilityKind.MonitorOnly && capNone.WireName == "monitor_only", "no IControl -> monitor_only");
        var capVendor = FanCapabilityDetector.Assess(false, -1f, -1f, "", true);
        Check(!capVendor.Controllable && capVendor.Kind == FanCapabilityKind.VendorReadOnly && capVendor.WireName == "vendor_readonly", "vendor WMI -> vendor_readonly");
        var capGood = FanCapabilityDetector.Assess(true, 0f, 100f, "software", false);
        Check(capGood.Controllable && capGood.Kind == FanCapabilityKind.Controllable && capGood.WireName == "controllable" && capGood.MinPercent == 0f && capGood.MaxPercent == 100f, "valid IControl -> controllable");
        var capBadRange = FanCapabilityDetector.Assess(true, 0f, 35f, "default", false);
        Check(!capBadRange.Controllable && capBadRange.Kind == FanCapabilityKind.MonitorOnly, "max < 40% floor -> not controllable");
        var capZeroRange = FanCapabilityDetector.Assess(true, 50f, 50f, "default", false);
        Check(!capZeroRange.Controllable && capZeroRange.Kind == FanCapabilityKind.MonitorOnly, "zero-width range -> not controllable");

        // Per-fan manual & auto commands
        p = new FanPolicy(t0);
        d = p.Tick(at(1), "manual 1 65", at(1), true, 50, true);
        Check(d.Mode == FanMode.Manual && d.TargetFanIndex == 1 && d.Percent == 65f, "per-fan manual 1 65 sets TargetFanIndex=1 and Percent=65");
        p = new FanPolicy(t0);
        d = p.Tick(at(1), "manual 0 15", at(1), true, 50, true);
        Check(d.Mode == FanMode.Manual && d.TargetFanIndex == 0 && d.Percent == 40f, "per-fan manual 0 15 clamped to 40% minimum");
        d = p.Tick(at(2), "auto 1", at(2), true, 50, true);
        Check(d.Mode == FanMode.Auto && d.TargetFanIndex == 1, "per-fan auto 1 targets fan 1");

        Console.WriteLine((fails == 0 ? "ALL PASSED" : fails + " FAILED") + " (" + passes + " passed)");
        return fails == 0 ? 0 : 1;
    }
}
