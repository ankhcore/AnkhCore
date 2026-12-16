#pragma once
// ANKH_TEST_BUILD only. Exercise the real rendering and message paths in an isolated namespace.
void FinishContextProbe(HWND h,const std::wstring& filename) {
    std::string report;
    for (const auto& line:g_stReport) report+=WToUtf8(line)+"\r\n";
    WriteAll(filename,reinterpret_cast<const uint8_t*>(report.data()),report.size());
    g_quitting=true;
    PostMessageW(h,WM_COMMAND,103,0);
}
void RunLocalLatency(HWND h,const std::wstring& dir) {
    NavGo(PAnubis); StPump(900); StRepaint(h);
    LARGE_INTEGER frequency{}, begin{}, sent{}, painted{}, end{};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&begin);
    DwmFlush();
    QueryPerformanceCounter(&end);
    g_stReport.push_back(L"INFO  idle DwmFlush ms "+std::to_wstring(1000.0*(end.QuadPart-begin.QuadPart)/frequency.QuadPart));
    std::vector<double> timings;
    bool valid=true;
    const wchar_t* queries[]={L"2+2",L"uptime",L"cpu usage",L"الرامات قد ايه"};
    for (int sample=0; sample<20; ++sample) {
        g_anubisInput=queries[sample%4];
        const auto before=g_anubisChat.size();
        UINT oldCount=0;
        const bool haveCount=g_surf.sc && SUCCEEDED(g_surf.sc->GetLastPresentCount(&oldCount));
        QueryPerformanceCounter(&begin);
        AnubisSend();
        QueryPerformanceCounter(&sent);
        StRepaint(h);
        QueryPerformanceCounter(&painted);
        // Prefer proof that this specific swap-chain frame reached display.
        // Fall back to a full compositor fence when frame statistics are unavailable.
        UINT target=0;
        bool displayed=false;
        if (haveCount && g_surf.sc && SUCCEEDED(g_surf.sc->GetLastPresentCount(&target)) && target!=oldCount) {
            const auto start=GetTickCount64();
            DXGI_FRAME_STATISTICS stats{};
            do {
                if (FAILED(g_surf.sc->GetFrameStatistics(&stats))) break;
                if (stats.PresentCount==target) { displayed=true; break; }
                Sleep(1);
            } while (GetTickCount64()-start<200);
        }
        const auto flushed=displayed ? S_OK : DwmFlush();
        QueryPerformanceCounter(&end);
        const auto ms=[&](LARGE_INTEGER a,LARGE_INTEGER b){return std::to_wstring(1000.0*(b.QuadPart-a.QuadPart)/frequency.QuadPart);};
        g_stReport.push_back(L"INFO  send/paint/display/total ms "+ms(begin,sent)+L" "+ms(sent,painted)+L" "+ms(painted,end)+L" "+ms(begin,end)+(displayed ? L" DXGI" : L" DwmFlush"));
        if (g_anubisChat.size()!=before+2 || g_anubisChat.back().mine || g_anubisChat.back().meta.empty() ||
            g_anubisChat.back().text.empty() || AnubisShown(g_anubisChat.back())!=g_anubisChat.back().text ||
            FAILED(flushed) || g_page!=PAnubis || !IsWindowVisible(h) || IsIconic(h)) {
            valid=false;
            g_stReport.push_back(L"Invalid response at sample "+std::to_wstring(sample));
            break;
        }
        timings.push_back(1000.0*(end.QuadPart-begin.QuadPart)/frequency.QuadPart);
        StPump(160);
    }
    std::sort(timings.begin(),timings.end());
    if (timings.size()==20) g_stReport.push_back(L"INFO  local request through confirmed display, n=20, p95 ms "+
        std::to_wstring(timings[18])+L", maximum "+std::to_wstring(timings.back()));
    StCheck(valid && timings.size()==20 && timings.back()<200,L"Local responses under 200 ms");
    StSavePng(h,dir+L"\\local-response.png");
    FinishContextProbe(h,dir+L"\\latency.txt");
}

void RunCardGlassProbe(HWND h,const std::wstring& dir) {
    Cfg().SetStr(L"dashboard.board",L"7:3,0:1,1:1");
    Cfg().SetBool(L"dashboard.circular",false);
    NavGo(PDashboard); StPump(700);
    Cfg().SetInt(L"appearance.motion",MotionFull); UpdateMotion();
    AnubisCardReplay(); StRepaint(h);
    g_stReport.push_back(L"INFO  Board art "+std::to_wstring(g_cardArtReady)+L" D2D "+std::to_wstring(g_surfOn)+L" start "+std::to_wstring(g_cardStart));
    StCheck(g_anubisInTransit,L"Header portrait withheld on opening frame");
    g_cardStart=GetTickCount64()-3500; StRepaint(h);
    StCheck(g_anubisInTransit && !IsRectEmpty(&g_anubisFlightFrom),L"One portrait during flight");
    g_cardStart=GetTickCount64()-4300; StRepaint(h);
    StCheck(!g_anubisInTransit && IsRectEmpty(&g_anubisFlightFrom),L"Header portrait on arrival");
    Cfg().SetBool(L"dashboard.circular",true);
    AnubisCardReplay(); StRepaint(h);
    StCheck(g_anubisInTransit,L"Portrait withheld on cockpit dashboard");
    Cfg().SetInt(L"appearance.motion",MotionOff); UpdateMotion();
    AnubisCardReplay(); StRepaint(h);
    StCheck(!g_anubisInTransit,L"Motion off retains header");
    g_popNow={}; g_popNow.key=L"hunter_report"; g_popNow.seconds=100;
    g_popNow.text=L"البرنامج: "+AnubisLtr(L"ChatGPT.exe")+L" (PID 10844)\nالنافذة: ChatGPT\nالذاكرة: "+AnubisLtr(L"318.9 MB")+L"     •     المعالج: 0%\nموقّع: OpenAI OpCo, LLC";
    g_popNow.process={g_popNow.text,L"ChatGPT.exe",L"10844",L"ChatGPT",L"موقّع: OpenAI OpCo, LLC",L"318.9 MB",L"0%"};
    g_popNow.choices={{L"سيبه",[]{},L"\xE73E",true},{L"التفاصيل الكاملة",[]{},L"\xE9D9"},
        {L"ابحث عنه على النت",[]{},L"\xE721"},{L"وطّي أولويته",[]{},L"\xE74B"},
        {L"افتح مكانه",[]{},L"\xE838"},{L"اقفله",[]{},L"\xE8BB",false,true}};
    AnubisPopCreate();
    if (g_popWnd) {
        StPump(300); StRepaint(g_popWnd);
        StCheck(StSavePng(g_popWnd,dir+L"\\glass.png"),L"Captured notification");
        BYTE alpha=0; DWORD flags=0;
        StCheck(GetLayeredWindowAttributes(g_popWnd,nullptr,&alpha,&flags) && alpha<255 && (flags&LWA_ALPHA),L"Transparency active");
        StCheck(g_popHits.size()==6 && g_popHits.back().bottom<g_popField.top,L"Action grid fits");
        SendMessageW(g_popWnd,WM_COMMAND,PopPin,0);
        StCheck(g_popPinned,L"Pin button");
        SendMessageW(g_popWnd,WM_COMMAND,PopGlassSolid,0);
        StCheck(GetLayeredWindowAttributes(g_popWnd,nullptr,&alpha,&flags) && alpha==255,L"Opaque option");
        SendMessageW(g_popWnd,WM_COMMAND,PopGlassNormal,0);
        int lastWidth=0;
        for (int command:{PopSmall,PopMedium,PopLarge}) {
            SendMessageW(g_popWnd,WM_COMMAND,command,0);
            RECT w{}; GetClientRect(g_popWnd,&w);
            StCheck(w.right>lastWidth && g_popField.bottom<w.bottom && g_popMic.right<g_popField.left &&
                g_popHits.size()==6 && g_popHits.back().bottom<g_popField.top,L"Preview fits and preserves controls");
            lastWidth=w.right;
        }
        SendMessageW(g_popWnd,WM_COMMAND,PopSaveSize,0);
        StCheck(PopSize()==2 && g_popPreview<0,L"Size saved");
        SendMessageW(g_popWnd,WM_EXITSIZEMOVE,0,0); StPump(80);
        StCheck(!Cfg().Str(L"anubis.monitor",L"").empty(),L"Position persisted");
        SendMessageW(g_popWnd,WM_COMMAND,PopResetPosition,0);
        StCheck(Cfg().Str(L"anubis.monitor",L"").empty(),L"Position reset");
        g_popQuickSummon=true;
        SendMessageW(g_popWnd,WM_COMMAND,0,0);
        StCheck(!g_popWnd && !g_popAwait,L"Dismiss without waiting or acting");
    } else StCheck(false,L"Popup creation");
    AnubisPop ordinary; ordinary.key=L"net"; ordinary.warn=false;
    Cfg().SetBool(L"anubis.silent.net",true);
    StCheck(PopIgnored(ordinary),L"Suppressed ordinary type");
    ordinary.warn=true;
    StCheck(!PopIgnored(ordinary),L"Warning remains visible");
    g_meetingMode=true; StCheck(PopQuiet(),L"Meeting mode"); g_meetingMode=false;
    AnubisSelfSample(); StPump(1300); AnubisSelfSample();
    StCheck(g_selfLoad.cpu>=0,L"Combined CPU sample with engine identity");
    Cfg().SetInt(L"anubis.noticeSize",1); Cfg().SetBool(L"anubis.silent.net",false);
    NavGo(PAnubis); StRepaint(h);
    StCheck(!g_anubisBusy && g_page==PAnubis,L"Suggestions draw without execution");
    auto task=ak::finalRegistry.Start(L"probe",L"Short test");
    StCheck(task && !ak::finalRegistry.Start(L"probe",L"Duplicate"),L"Duplicate operation blocked");
    ak::finalRegistry.Step(task,0,3);
    StCheck(ak::CancelFinalTask(task) && !ak::finalRegistry.Step(task,1,3),L"Cancel at next safe boundary");
    auto ended=ak::finalRegistry.Finish(task);
    StCheck(ended.done==1 && ended.total==3 && !ak::CancelFinalTask(task),L"No stale cancellation handle");
    g_openNoticeHistory=true;
    g_notices.Add(L"net",0,GetTickCount64(),true);
    NavOpenAnubisSettings(); StRepaint(h);
    StCheck(!g_openNoticeHistory && g_page==PSettings,L"Open notice history in settings");
    g_notices={};
    NavGo(PMonitor); StPump(250);
    const auto visiblePaints=g_paints;
    StPump(2400);
    g_stReport.push_back(L"INFO  Visible paints "+std::to_wstring(g_paints-visiblePaints));
    const auto seq=g_snapSeq, paints=g_paints;
    ShowWindow(h,SW_HIDE); StPump(2400);
    StCheck(!NeedTick() && g_snapSeq>seq,L"Hidden sensors continue");
    g_stReport.push_back(L"INFO  Hidden paints "+std::to_wstring(g_paints-paints));
    ShowWindow(h,SW_SHOW); StPump(250);
    StCheck(g_paints>paints,L"Paint resumed");
    g_meetingMode=true;
    StCheck(PopQuiet(),L"Meeting deferral stays enabled after restore");
    g_meetingMode=false;
    for (const auto page:{PAppsInstalled,PAppsBuiltin}) {
        NavGo(page); StRepaint(h);
        for (int i=0;i<100 && !g_appsLoaded;++i) StPump(100);
        StCheck(g_appsLoaded && g_page==page,L"Inventory published for requested page");
        StRepaint(h);
        LARGE_INTEGER freq{},start{},end{};
        QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start);
        StRepaint(h); QueryPerformanceCounter(&end);
        g_stReport.push_back(L"INFO  Warm page "+std::to_wstring(static_cast<int>(page))+L" ms "+
            std::to_wstring(1000.0*(end.QuadPart-start.QuadPart)/freq.QuadPart));
    }
    FinishContextProbe(h,dir+L"\\glass.txt");
}

void RunRecentProbe(HWND h,const std::wstring& dir) {
    NavGo(PAnubis);
    StPump(1200);
    StCheck(g_recentPressure.Read(GetTickCount64()).samples>=2,L"Live engine feeds recent readings");
    ClearRecentPressure();
    const auto now=GetTickCount64();
    for (int i=40;i>=0;--i) g_recentPressure.Push(now-i*1000,now-i*1000,96,40);
    const auto original=AnubisExportText();
    g_anubisInput=L"Why was my PC slow earlier?";
    AnubisSend();
    StRepaint(h);
    const auto local=[] { return !g_anubisBusy && !g_anubisChat.empty() && g_anubisChat.back().temporaryPerf &&
        g_anubisChat.back().share.empty() && g_anubisChat.back().note.empty(); };
    StCheck(local() && g_anubisChat.back().text.find(L"96%")!=std::wstring::npos,L"English local pressure evidence");
    g_anubisInput=L"translate"; AnubisSend();
    StCheck(local() && WindowsAiBridge::HasArabicScript(g_anubisChat.back().text),L"Translation stays local");
    g_anubisInput=L"الجهاز كان بطيء ليه من شوية؟"; AnubisSend();
    StCheck(local() && g_anubisChat.back().text.find(L"ضغط مستمر")!=std::wstring::npos,L"Arabic local pressure evidence");
    StCheck(AnubisExportText()==original,L"Temporary messages excluded from export");
    StCheck(g_anubisQuick.size()==1 && g_page==PAnubis,L"Only one explicit action");
    AnubisQuick(0);
    StCheck(g_page==PMonitor,L"Opens Monitor on request");
    ClearRecentPressure();
    StCheck(!g_recentPressure.Read(now).samples && std::none_of(g_anubisChat.begin(),g_anubisChat.end(),
        [](const auto& m){return m.temporaryPerf;}),L"Clear removes recent data and replies");
    Cfg().SetBool(L"anubis.recentPressure",false);
    const auto seq=g_snapSeq; StPump(2200);
    StCheck(g_snapSeq>seq && !g_recentPressure.Enabled() && !g_recentPressure.Read(GetTickCount64()).samples,
        L"Disabling history does not stop sensors");
    FinishContextProbe(h,dir+L"\\recent.txt");
}

void RunContextProbe(HWND h,const std::wstring& dir) {
    NavGo(PAnubis);
    for (int choice : {1,0}) {
        g_anubisInput=choice ? L"Why is my laptop slow?" : L"\x0644\x064a\x0647 \x0627\x0644\x062c\x0647\x0627\x0632 \x062a\x0642\x064a\x0644\x061f";
        AnubisSend();
        const auto start=GetTickCount64();
        while (g_anubisBusy && GetTickCount64()-start<30000) StPump(100);
        const bool offered=!g_anubisBusy && g_page==PAnubis && g_anubisQuick.size()==2 &&
            !g_anubisChat.empty() && !g_anubisChat.back().meta.empty() &&
            g_anubisQuick[1].label==(choice ? L"Cancel" : L"\x0625\x0644\x063a\x0627\x0621");
        StCheck(offered,L"Diagnosis awaits a choice and labels the source");
        if (!offered) break;
        AnubisQuick(choice);
        StCheck(g_anubisQuick.empty() && (choice ? g_page==PAnubis && g_anubisChat.back().text==L"No changes made." :
            g_page==PStorageRadar || g_page==PProcMgr || g_page==PSystemCare || g_page==PMonitor),
            choice ? L"Cancel keeps chat open" : L"Details opens an allowed page");
    }
    const auto saved=CtxEngine();
    const auto originalMotion=Cfg().Int(L"appearance.motion",MotionFull,MotionFull,MotionOff);
    Cfg().SetBool(L"context.calmGaming",true);
    Cfg().SetBool(L"context.quietBattery",true);
    Cfg().SetBool(L"context.auto",false);
    PowerSync(h);
    NavGo(PDashboard); StPump(800);
    const auto cpu=[]() {
        FILETIME created{},exited{},kernel{},user{};
        if (!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)) return 0ull;
        const auto ticks=[](FILETIME v){return (static_cast<unsigned long long>(v.dwHighDateTime)<<32)|v.dwLowDateTime;};
        return ticks(kernel)+ticks(user);
    };
    for (auto mode:{ContextMode::Default,ContextMode::Gaming,ContextMode::Default,ContextMode::Battery,
                    ContextMode::Creative,ContextMode::Cinema,ContextMode::Streaming,ContextMode::Silent,ContextMode::Default}) {
        CtxEngine().SetManualLock(mode!=ContextMode::Default,mode);
        ApplyContextEffects(); StRepaint(h); StPump(450);
        const auto effects=ContextEffectsNow();
        StCheck(g_profileQuiet==effects.suppressToasts && g_profileCalm==effects.reduceMotion &&
                (!g_profileCalm || g_anim.level!=MotionFull) &&
                Cfg().Int(L"appearance.motion",MotionFull,MotionFull,MotionOff)==originalMotion,
                L"Applied without rewriting motion preference: "+std::wstring(ContextModeName(mode)));
        const auto start=GetTickCount64(), before=cpu();
        StPump(3500);
        const auto end=GetTickCount64(), after=cpu();
        StCheck(before>0 && after>=before && end>start,L"Process time available");
        g_stReport.push_back(std::wstring(L"INFO  ")+ContextModeName(mode)+L" visible UI CPU percent of one core: "+
            std::to_wstring(double(after-before)/(100.0*(end-start)))+L", window ms "+std::to_wstring(end-start));
    }
    const auto seq=g_snapSeq;
    ShowWindow(h,SW_HIDE); StPump(4200);
    StCheck(!NeedTick() && g_snapSeq>seq,L"Tray stops rendering ticks while sensor frames continue");
    ShowWindow(h,SW_SHOW); StPump(500);
    StCheck(IsWindowVisible(h) && !g_profileCalm && !g_profileQuiet,L"Show restores normal mode");
    CtxEngine()=saved;
    ApplyContextEffects();
    FinishContextProbe(h,dir+L"\\profiles.txt");
}
