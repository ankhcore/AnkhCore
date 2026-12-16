// Unit tests for eng_cpu_governor.h, eng_wh_guard.h, eng_dx_anim.h,
// eng_smart_fan.h, eng_ai_assistant.h, eng_win_ai.h
#include "eng_cpu_governor.h"
#include "eng_wh_guard.h"
#include "eng_dx_anim.h"
#include "eng_smart_fan.h"
#include "eng_ai_assistant.h"
#include "eng_win_ai.h"
#include "settings.h"
#include "anubis_voice.h"
#include "eng_anubis_client.h"
#include "eng_anubis_discipline.h"
#include <cassert>
#include <cstdio>

namespace fs = std::filesystem;

static void TestCpuGovernor() {
    ak::CpuGovernor gov;
    assert(gov.IsWhitelisted(L"dwm.exe"));
    assert(gov.IsWhitelisted(L"DWM.EXE"));
    assert(gov.IsWhitelisted(L"audiodg.exe"));
    assert(!gov.IsWhitelisted(L"notepad.exe"));

    gov.AddWhitelist(L"MyCustomApp.exe");
    assert(gov.IsWhitelisted(L"mycustomapp.exe"));
    gov.RemoveWhitelist(L"MyCustomApp.exe");
    assert(!gov.IsWhitelisted(L"mycustomapp.exe"));

    gov.AddGameBoostApp(L"cyberpunk2077.exe");
    assert(gov.IsGameBoostApp(L"Cyberpunk2077.exe"));

    ak::CpuGovConfig cfg{};
    cfg.enabled = true;
    gov.SetConfig(cfg);

    const DWORD selfPid = GetCurrentProcessId();
    assert(gov.OnForegroundPid(selfPid));
    auto st = gov.Stats();
    assert(st.currentForegroundPid == selfPid);
    assert(st.boostedCount == 1);

    gov.RestoreAll();
    st = gov.Stats();
    assert(st.managedCount == 0);
    assert(st.boostedCount == 0);
    std::printf("[PASS] CpuGovernor\n");
}

static void TestWindhawkGuard() {
    ak::WhWindowInfo gui{};
    gui.exeName = L"windhawk.exe";
    gui.className = L"Chrome_WidgetWin_1";
    gui.title = L"Windhawk";
    gui.isVisible = true;
    assert(ak::WindhawkUiGuard::IsWindhawkGuiWindow(gui));

    ak::WhWindowInfo hiddenIpc = gui;
    hiddenIpc.isVisible = false;
    assert(!ak::WindhawkUiGuard::IsWindhawkGuiWindow(hiddenIpc));

    ak::WhWindowInfo otherApp = gui;
    otherApp.exeName = L"notepad.exe";
    assert(!ak::WindhawkUiGuard::IsWindhawkGuiWindow(otherApp));

    assert(ak::WindhawkUiGuard::BuildSilentArgs(false) == L"-tray-only");
    assert(ak::WindhawkUiGuard::BuildSilentArgs(true) == L"-restart -tray-only");
    std::printf("[PASS] WindhawkUiGuard\n");
}

static void TestDxAnimation() {
    const auto cap = ak::DxAnimationEngine::ProbeCapabilities();
    assert(cap.dxgiAvailable); // Windows always has DXGI

    ak::SpringState sp{};
    sp.value = 0.0f;
    sp.target = 100.0f;
    bool moving = true;
    int steps = 0;
    while (moving && steps < 600) {
        moving = ak::DxAnimationEngine::StepSpring(sp, 1.0f / 60.0f);
        ++steps;
    }
    assert(!moving);
    assert(sp.value == 100.0f);
    assert(ak::DxAnimationEngine::EaseOutCubic(0.0f) == 0.0f);
    assert(ak::DxAnimationEngine::EaseOutCubic(1.0f) == 1.0f);
    std::printf("[PASS] DxAnimationEngine\n");
}

static void TestSmartFan() {
    ak::SmartFanPredictor fan;
    fan.SetProfile(ak::SmartFanProfile::Balanced);

    // Steady cool state
    auto d1 = fan.Evaluate({42.0f, 40.0f, 10.0f, 1.0f});
    assert(!d1.safetyOverride);
    assert(d1.targetPercent >= 15 && d1.targetPercent <= 40);

    // Brief 1-second 75C spike should be smoothed by EMA, not jump straight to 70%
    auto d2 = fan.Evaluate({75.0f, 42.0f, 30.0f, 1.0f});
    assert(!d2.safetyOverride);
    assert(d2.smoothedTempC < 60.0f);

    // Critical 92C must trigger immediate 100% safety override
    auto d3 = fan.Evaluate({92.0f, 80.0f, 95.0f, 1.0f});
    assert(d3.safetyOverride);
    assert(d3.targetPercent == 100);
    std::printf("[PASS] SmartFanPredictor\n");
}

static void TestAiAssistantAndWinAi() {
    const auto aiCap = ak::WindowsAiBridge::ProbeCapabilities();
    assert(aiCap.osBuild > 0);
    assert(!aiCap.userLocale.empty());
    assert(ak::WindowsAiBridge::StartupGreeting(L"ar-EG").find(L"أنوبيس") != std::wstring::npos);
    assert(ak::WindowsAiBridge::StartupGreeting(L"en-US").find(L"Anubis") != std::wstring::npos);
    const std::wstring bidi = ak::WindowsAiBridge::FormatBidiText(L"مرحباً في AnkhCore Control Center");
    assert(ak::WindowsAiBridge::HasArabicScript(bidi));
    assert(bidi.find(L'⁦') != std::wstring::npos && bidi.find(L'⁧') != std::wstring::npos);
    assert(ak::WindowsAiBridge::FormatBidiText(L"plain English") == L"plain English");
    assert(!ak::WindowsAiBridge::BuildIntentSystemPrompt().empty());

    // 1. JSON parsing
    const std::string json = R"({"action":"collect_files","source":"C:\\Temp\\Src","destination":"C:\\Temp\\Dst","extensions":"images","mode":"copy"})";
    ak::AiAction a1 = ak::AiCommandAssistant::ParseJsonAction(json);
    assert(a1.kind == ak::AiActionKind::CollectFiles);
    assert(a1.sourceDir == L"C:\\Temp\\Src");
    assert(a1.destDir == L"C:\\Temp\\Dst");

    // 2. Arabic NL intents
    ak::AiAction a2 = ak::AiCommandAssistant::ParseNaturalCommand(L"اجمعلي الصور اللي في Downloads وحطها في Pictures");
    assert(a2.kind == ak::AiActionKind::CollectFiles);
    assert(!a2.sourceDir.empty());
    assert(!a2.destDir.empty());

    ak::AiAction a3 = ak::AiCommandAssistant::ParseNaturalCommand(L"نظم ملفات Downloads");
    assert(a3.kind == ak::AiActionKind::OrganizeByType);

    // 3. Temp dir integration test: CollectFiles, OrganizeByType, FindLargeFiles, CleanTemp
    const fs::path base = fs::temp_directory_path() / L"ak_ai_full_test";
    std::error_code ec;
    fs::remove_all(base, ec);
    const fs::path src = base / L"src";
    const fs::path dst = base / L"dst";
    fs::create_directories(src, ec);

    auto writeDummy = [](const fs::path& p, size_t bytes) {
        std::FILE* f = _wfopen(p.c_str(), L"wb");
        assert(f != nullptr);
        std::vector<char> buf(bytes, 'A');
        std::fwrite(buf.data(), 1, buf.size(), f);
        std::fclose(f);
    };

    writeDummy(src / L"pic1.png", 128);
    writeDummy(src / L"doc1.pdf", 256);
    writeDummy(src / L"big.bin", 2 * 1024 * 1024); // 2 MB

    // Collect images
    ak::AiAction job{};
    job.kind = ak::AiActionKind::CollectFiles;
    job.sourceDir = src.wstring();
    job.destDir = dst.wstring();
    job.extensions = ak::AiCommandAssistant::ImageExtensions();
    assert(ak::AiCommandAssistant::ExecuteAction(job, true).matchedCount == 1);
    assert(ak::AiCommandAssistant::ExecuteAction(job, false).affectedCount == 1);
    assert(fs::exists(dst / L"pic1.png"));

    // Organize remaining files in src
    ak::AiAction org{};
    org.kind = ak::AiActionKind::OrganizeByType;
    org.sourceDir = src.wstring();
    auto orgRes = ak::AiCommandAssistant::ExecuteAction(org, false);
    assert(orgRes.ok && orgRes.affectedCount == 2); // pic1.png + doc1.pdf
    assert(fs::exists(src / L"Images" / L"pic1.png"));
    assert(fs::exists(src / L"Documents" / L"doc1.pdf"));

    // Find large files >= 1 MB
    ak::AiAction large{};
    large.kind = ak::AiActionKind::FindLargeFiles;
    large.sourceDir = src.wstring();
    large.minSizeMB = 1;
    auto largeRes = ak::AiCommandAssistant::ExecuteAction(large, true);
    assert(largeRes.ok && largeRes.matchedCount == 1);

    // CleanTemp on dst
    ak::AiAction cln{};
    cln.kind = ak::AiActionKind::CleanTemp;
    cln.sourceDir = dst.wstring();
    auto clnRes = ak::AiCommandAssistant::ExecuteAction(cln, false);
    assert(clnRes.ok && clnRes.affectedCount == 1);

    fs::remove_all(base, ec);
    std::printf("[PASS] AiCommandAssistant & WindowsAiBridge\n");
}

static void TestAnubisClient() {
    {   // the chat travels with every request, in both request shapes; the service that answered goes first
        const std::vector<ak::AnubisTurn> chat = {{false, L"greeting"}, {true, L"my name is Zed"}, {false, L"hi Zed"}, {true, L"one"}, {true, L"two"}};
        const auto kept = ak::AnubisTrimHistory(chat);
        assert(kept.size() == 3 && kept[0].user && !kept[1].user && kept[2].text == L"one\ntwo");
        const std::string g = ak::AnubisClient::BuildGeminiRequestBody("what is my name?", kept);
        assert(g.find("my name is Zed") < g.find("\"role\":\"model\"") && g.find("hi Zed") < g.find("what is my name?"));
        const std::string o = ak::AnubisClient::BuildOpenAiCompatibleBody("what is my name?", "openai", kept);
        assert(o.find("\"role\":\"assistant\"") != std::string::npos && o.find("my name is Zed") < o.find("what is my name?"));
        assert(ak::AnubisClient::BuildOpenAiCompatibleBody("x").find("\"role\":\"assistant\"") == std::string::npos);
        std::vector<ak::AnubisTurn> big; for (int i = 0; i < 60; ++i) big.push_back({i % 2 == 0, std::wstring(500, L'a')});
        const auto cut = ak::AnubisTrimHistory(big); size_t n = 0; for (const auto& t : cut) n += t.text.size();
        assert(!cut.empty() && cut.size() <= 20 && n <= 6000 && cut.front().user);
        const auto order = ak::AnubisClient::ProviderOrder(static_cast<int>(ak::AnubisProvider::FreeKeylessOnline));
        using Provider = ak::AnubisProvider;
        const std::vector<Provider> promoted{Provider::FreeKeylessOnline, Provider::GroqUserKey, Provider::GeminiUserKey, Provider::OpenAiUserKey, Provider::AnubisProxyPool};
        assert(order == promoted);
        assert(ak::AnubisClient::ProviderOrder(-1).front() == Provider::GroqUserKey);
        const std::vector<std::string> audioFallbacks{"gemini-3.5-flash-lite", "gemini-flash-latest"};
        assert(ak::AnubisClient::AudioModels("gemini-flash-latest") == audioFallbacks);
        assert(ak::AnubisClient::AudioModels("") == audioFallbacks);
        const std::vector<std::wstring> defaultVoice{L"gemini"};
        const std::vector<std::wstring> optionalGroqVoice{L"groq", L"gemini"};
        assert(ak::AnubisClient::VoiceProviderOrder(L"auto") == defaultVoice);
        assert(ak::AnubisClient::VoiceProviderOrder(L"gemini") == defaultVoice);
        assert(ak::AnubisClient::VoiceProviderOrder(L"Groq") == optionalGroqVoice);
        assert(ak::AnubisClient::VoiceProviderOrder(L"legacy") == defaultVoice);
        ak::AnubisChatStream stream;
        stream.Consume(R"(data: {"choices":[{"delta":{"reasoning":"private","content":"أه)");
        assert(!stream.Complete() && stream.Text().empty());
        stream.Consume(R"(لاً"}}]})" "\r\n\r\n");
        assert(!stream.Complete() && stream.Text() == "أهلاً");
        stream.Consume("data: [DO");
        assert(!stream.Complete());
        stream.Consume("NE]\n\n");
        assert(stream.Complete());
        ak::AnubisChatStream brokenStream;
        brokenStream.Consume("data: {\"error\":{}}\n\ndata: [DONE]\n\n");
        assert(!brokenStream.Complete());
        ak::AnubisChatStream gemini(true);
        gemini.Consume(R"(data: {"candidates":[{"content":{"parts":[{"text":"internal","thought":true},{"text":"أهلاً"}]}}]})" "\r\n\r\n");
        assert(!gemini.Complete() && gemini.Text() == "أهلاً");
        gemini.Consume(R"(data: {"candidates":[{"content":{"parts":[{"text":" بيك"}]},"finishReason":"STOP"}]})" "\n\n");
        assert(gemini.Complete() && gemini.Text() == "أهلاً بيك");
        ak::AnubisChatStream blockedGemini(true);
        blockedGemini.Consume(R"(data: {"candidates":[{"finishReason":"SAFETY"}]})" "\n\n");
        assert(!blockedGemini.Complete());
        std::string earlySentence;
        ak::AnubisChatStream spokenGemini(true, [&](std::string sentence) { earlySentence = std::move(sentence); });
        spokenGemini.Consume(R"(data: {"candidates":[{"content":{"parts":[{"text":"{\"action\":\"chat_reply\",\"reply\":\"This is the first sentence. Here"}]}}]})" "\n\n");
        assert(!spokenGemini.Complete() && earlySentence == "This is the first sentence.");
        std::string finalOpenAiSentence;
        ak::AnubisChatStream finalOpenAi(false, [&](std::string sentence) { finalOpenAiSentence = std::move(sentence); });
        finalOpenAi.Consume(R"(data: {"choices":[{"delta":{"content":"{\"action\":\"chat_reply\",\"reply\":\"This is the final sentence. More text\"}"}}]}

data: [DONE]

)");
        assert(finalOpenAi.Complete());
        assert(finalOpenAiSentence == "This is the final sentence.");
        std::string finalGeminiSentence;
        ak::AnubisChatStream finalGemini(true, [&](std::string sentence) { finalGeminiSentence = std::move(sentence); });
        finalGemini.Consume(R"(data: {"candidates":[{"content":{"parts":[{"text":"{\"action\":\"chat_reply\",\"reply\":\"This is the final sentence. More text\"}"}]},"finishReason":"STOP"}]})" "\n\n");
        assert(finalGemini.Complete() && finalGeminiSentence == "This is the final sentence.");
        assert(ak::AnubisFirstChatSentence(R"({"action":"delete","reply":"This must never be read. Wait)").empty());
        assert(ak::AnubisFirstChatSentence(R"({"reply":"This is the reordered first sentence. More text","action":"chat_reply"})") == "This is the reordered first sentence.");
        assert(ak::AnubisFirstChatSentence(R"({"reply":"This must never be read. Wait","action":"delete"})").empty());
        std::string reorderedGeminiSentence;
        ak::AnubisChatStream reorderedGemini(true, [&](std::string sentence) { reorderedGeminiSentence = std::move(sentence); });
        reorderedGemini.Consume(R"(data: {"candidates":[{"content":{"parts":[{"text":"{\"reply\":\"This is the reordered first sentence. More text\",\"action\":\"chat_reply\"}"}]},"finishReason":"STOP"}]})" "\n\n");
        assert(reorderedGemini.Complete() && reorderedGeminiSentence == "This is the reordered first sentence.");
        std::string reorderedEarlyGeminiSentence;
        ak::AnubisChatStream reorderedEarlyGemini(true, [&](std::string sentence) { reorderedEarlyGeminiSentence = std::move(sentence); });
        reorderedEarlyGemini.Consume(R"event(data: {"candidates":[{"content":{"parts":[{"text":"{\"reply\":\"This reordered sentence should be spoken while generation is still running. More text)event"
            "\\\"\"}]}}]}\n\n");
        assert(!reorderedEarlyGemini.Complete() && reorderedEarlyGeminiSentence.empty());
        reorderedEarlyGemini.Consume(R"event(data: {"candidates":[{"content":{"parts":[{"text":",\"action\":\"chat_reply\")event"
            "\\\"\"}]}}]}\n\n");
        assert(!reorderedEarlyGemini.Complete() && reorderedEarlyGeminiSentence == "This reordered sentence should be spoken while generation is still running.");
        std::string reorderedUnsafeSentence;
        ak::AnubisChatStream reorderedUnsafeGemini(true, [&](std::string sentence) { reorderedUnsafeSentence = std::move(sentence); });
        reorderedUnsafeGemini.Consume(R"event(data: {"candidates":[{"content":{"parts":[{"text":"{\"reply\":\"This potentially unsafe sentence must never be spoken. More text)event"
            "\\\"\"}]}}]}\n\n");
        reorderedUnsafeGemini.Consume(R"event(data: {"candidates":[{"content":{"parts":[{"text":",\"action\":\"delete\")event"
            "\\\"\"}]}}]}\n\n");
        assert(reorderedUnsafeSentence.empty());
        const std::vector<ak::AnubisTurn> adjacent{{true, L"ABC"}, {true, L"DEF"}};
        assert(ak::AnubisTrimHistory(adjacent, 2, 6).front().text == L"DEF");
        assert(ak::AnubisTrimHistory(adjacent, 2, 7).front().text == L"ABC\nDEF");
    }
    ak::AnubisConfig cfg{};
    assert(ak::AnubisClient::SelectProvider(cfg, true) == ak::AnubisProvider::AnubisProxyPool);
    assert(ak::AnubisClient::SelectProvider(cfg, false) == ak::AnubisProvider::OfflineLocal);
    cfg.proxyHost.clear();
    assert(ak::AnubisClient::SelectProvider(cfg, true) == ak::AnubisProvider::FreeKeylessOnline);
    cfg.geminiApiKey = L"AIzaTestKey";
    assert(ak::AnubisClient::SelectProvider(cfg, true) == ak::AnubisProvider::GeminiUserKey);

    const std::string fenced = "```json\n{\"action\":\"clean_temp\"}\n```";
    const std::string extracted = ak::AnubisClient::ExtractFirstJsonObject(fenced);
    assert(extracted == "{\"action\":\"clean_temp\"}");

    const std::string fakeGeminiResp = R"({"candidates":[{"content":{"parts":[{"text":"{\"action\":\"set_fan_profile\",\"target\":\"gaming\"}"}]}}]})";
    const std::string textField = ak::AnubisClient::ExtractModelTextField(fakeGeminiResp, "text");
    const auto act = ak::AiCommandAssistant::ParseJsonAction(ak::AnubisClient::ExtractFirstJsonObject(textField));
    assert(act.kind == ak::AiActionKind::SetFanProfile && act.targetName == L"gaming");

    // Offline fallback test
    ak::AnubisConfig offlineCfg{};
    offlineCfg.proxyHost.clear();
    offlineCfg.allowFreeOnlineFallback = false;
    const auto rep = ak::AnubisClient::Ask(offlineCfg, L"افتح اكسبلورر على التنزيلات");
    assert(rep.ok && rep.usedProvider == ak::AnubisProvider::OfflineLocal);
    assert(rep.action.kind == ak::AiActionKind::OpenExplorer);

    // Identity & persona test (offline + JSON chat_reply + Master System Prompt)
    const auto idRep = ak::AnubisClient::Ask(offlineCfg, L"مين عمل البرنامج؟");
    assert(idRep.ok && idRep.action.kind == ak::AiActionKind::ChatReply);
    assert(idRep.action.summary.find(L"أسعد البحري") != std::wstring::npos);   // the team introduction, in the question's language

    const auto selfRep = ak::AnubisClient::Ask(offlineCfg, L"انت مين؟");
    assert(selfRep.ok && selfRep.action.kind == ak::AiActionKind::ChatReply);
    assert(selfRep.action.summary.find(L"أنوبيس") != std::wstring::npos);

    const auto chatJson = ak::AiCommandAssistant::ParseJsonAction(R"({"action":"chat_reply","reply":"أنا أنوبيس مساعد AnkhCore"})");
    assert(chatJson.kind == ak::AiActionKind::ChatReply && !chatJson.summary.empty());
    const std::string sysPrompt = ak::WindowsAiBridge::BuildIntentSystemPrompt();
    assert(sysPrompt.find("Anubis") != std::string::npos);
    assert(sysPrompt.find("As3aD Elbahary") != std::string::npos);
    assert(sysPrompt.find("Never invent features") != std::string::npos);
    assert(sysPrompt.find("Personality Architecture v1.0") != std::string::npos);

    // Internal AnkhCore app commands via AnubisAppHost
    std::wstring openedPage, toggledFeat, ranTask;
    bool toggledState = false;
    ak::AnubisAppHost host{};
    host.openPage = [&](const std::wstring& p) { openedPage = p; return true; };
    host.toggleFeature = [&](const std::wstring& f, bool en) { toggledFeat = f; toggledState = en; return true; };
    host.runTask = [&](const std::wstring& t, std::wstring& msg) { ranTask = t; msg = L"Backup OK"; return true; };

    const auto pageAct = ak::AiCommandAssistant::ParseNaturalCommand(L"افتح صفحة الثيمات");
    assert(pageAct.kind == ak::AiActionKind::OpenAppPage);
    assert(ak::AiCommandAssistant::ExecuteAction(pageAct, false, &host).ok && openedPage == L"themes");

    const auto govAct = ak::AiCommandAssistant::ParseNaturalCommand(L"شغل مدير المعالج cpu");
    assert(govAct.kind == ak::AiActionKind::ToggleAppFeature);
    assert(ak::AiCommandAssistant::ExecuteAction(govAct, false, &host).ok && toggledFeat == L"cpu_governor" && toggledState);

    const auto bakAct = ak::AiCommandAssistant::ParseNaturalCommand(L"اعمل نسخة احتياطية");
    assert(bakAct.kind == ak::AiActionKind::RunAppTask);
    const auto bakRes = ak::AiCommandAssistant::ExecuteAction(bakAct, false, &host);
    assert(bakRes.ok && ranTask == L"create_backup" && bakRes.message == L"Backup OK");
    std::printf("[PASS] AnubisClient\n");
}

static void TestAnubisDiscipline() {
    for (const wchar_t* s : {L"يا عرص", L"ياعرص", L"يا متناك", L"كسمك", L"يا ابن الوسخه", L"ابن الوسخة", L"يابن الوسخه", L"كس امك", L"كسم", L"كُسّمّك", L"كسسسسمك", L"ده كس"})
        assert(ak::AnubisDisciplineController::IsSevereInsult(s));
    for (const wchar_t* s : {L"كسر الملف", L"اعكس الترتيب", L"المكسب كبير", L"انا كسلان", L"نضف الملفات الوسخه", L"ابن خالتي", L"كسبت", L"الجهاز اتكسر", L"عرض الصفحة", L"hello"})
        assert(!ak::AnubisDisciplineController::IsSevereInsult(s));
    {
        std::unordered_map<std::wstring, bool> on = {{L"windhawk_effects", true}, {L"sidebar", true}};
        ak::AnubisDisciplineController c(5000);
        c.SetCallbacks({[&](const std::wstring& id) { return on[id]; }, [&](const std::wstring& id, bool v) { on[id] = v; return true; }});
        const auto first = c.ProcessMessage(L"يا عرص", 1000);
        assert(first.stateChanged && !first.reply.empty() && on[L"sidebar"] && on[L"windhawk_effects"]);
        const auto second = c.ProcessMessage(L"كسمك", 2000);
        assert(second.level == ak::DisciplineLevel::RestrictedCosmetic && !on[L"sidebar"] && !on[L"windhawk_effects"]);
        assert(c.TickAutoExpire(8000) && on[L"sidebar"] && on[L"windhawk_effects"]);
        c.ProcessMessage(L"يا متناك", 9000);   // already warned: after the timed restore the next one punishes at once
        assert(!on[L"sidebar"] && !on[L"windhawk_effects"]);
        assert(c.ProcessMessage(L"انا اسف", 9100).apologyAccepted && on[L"sidebar"] && on[L"windhawk_effects"] && c.SevereCount() == 0);
    }
    assert(ak::AnubisDisciplineController::IsCosmeticAllowlisted(L"windhawk_effects"));
    assert(ak::AnubisDisciplineController::IsCosmeticAllowlisted(L"sidebar"));
    assert(!ak::AnubisDisciplineController::IsCosmeticAllowlisted(L"windows_defender"));
    assert(!ak::AnubisDisciplineController::IsCosmeticAllowlisted(L"firewall"));

    std::unordered_map<std::wstring, bool> state = {
        {L"windhawk_effects", true},
        {L"sidebar", true},
        {L"desktop_animations", false} // already false before punishment
    };

    ak::AnubisDisciplineController ctrl(5000);
    ctrl.SetCallbacks({
        [&](const std::wstring& id) { return state[id]; },
        [&](const std::wstring& id, bool en) { state[id] = en; return true; }
    });

    // Strike 1 -> Level 1 Verbal Warning (cosmetics untouched)
    auto o1 = ctrl.ProcessMessage(L"انت غبي", 1000);
    assert(o1.level == ak::DisciplineLevel::VerbalWarning && state[L"windhawk_effects"] == true);

    // Strike 2 -> Level 2 PlayfulCosmetic (windhawk_effects disabled)
    auto o2 = ctrl.ProcessMessage(L"انت تافه", 2000);
    assert(o2.level == ak::DisciplineLevel::PlayfulCosmetic && state[L"windhawk_effects"] == false);
    assert(state[L"sidebar"] == true);

    // Strike 3 -> Level 3 RestrictedCosmetic (sidebar also disabled)
    auto o3 = ctrl.ProcessMessage(L"يا فاشل", 3000);
    assert(o3.level == ak::DisciplineLevel::RestrictedCosmetic && state[L"sidebar"] == false);

    // Apology restores exact previous snapshots (including desktop_animations staying false!)
    auto o4 = ctrl.ProcessMessage(L"خلاص يا أنوبيس أنا آسف", 3500);
    assert(o4.apologyAccepted && o4.level == ak::DisciplineLevel::Normal);
    assert(state[L"windhawk_effects"] == true);
    assert(state[L"sidebar"] == true);
    assert(state[L"desktop_animations"] == false);

    // Auto-expire test
    ctrl.ProcessMessage(L"غبي", 10000);
    ctrl.ProcessMessage(L"غبي", 10500);
    assert(state[L"windhawk_effects"] == false);
    assert(ctrl.TickAutoExpire(16000));
    assert(ctrl.Level() == ak::DisciplineLevel::Normal && state[L"windhawk_effects"] == true);

    std::printf("[PASS] AnubisDisciplineController\n");
}

// 3.7.0 review: the guards added around model replies, the guard's window match and the discipline claims.
// check() instead of assert(): it also holds in a build with NDEBUG.
static int g_reviewFails = 0;
static void check(bool ok, const char* what) { if (!ok) { std::printf("[FAIL] %s\n", what); ++g_reviewFails; } }
static void TestReviewGuards() {
    using A = ak::AiCommandAssistant;
    const auto clean = A::ParseJsonAction(R"({"action":"clean_temp","source":"C:\\Users\\Public\\Documents"})");
    check(clean.sourceDir == A::ResolveKnownPath(L"temp"), "clean_temp ignores a folder named by the reply");

    ak::AiAction bad{};
    bad.kind = ak::AiActionKind::CleanTemp;
    bad.sourceDir = L"C:\\Windows";
    check(!A::ExecuteAction(bad, true).ok, "cleaning outside temp is refused");
    wchar_t profile[MAX_PATH]{};
    GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
    const std::wstring home = profile;
    check(!A::IsSafeUserFolder(L"C:\\"), "drive root refused");
    check(!A::IsSafeUserFolder(L"C:\\Windows\\System32"), "System32 refused");
    check(!A::IsSafeUserFolder(L"C:\\Program Files"), "Program Files refused");
    check(!A::IsSafeUserFolder(home), "the whole profile refused");
    check(!A::IsSafeUserFolder(home + L"\\AppData\\Roaming"), "AppData refused");
    check(!A::IsSafeUserFolder(home + L"\\Downloads\\..\\..\\..\\Windows"), "dot-dot escape refused");
    check(!A::IsSafeUserFolder(L"\\\\server\\share\\x"), "network path refused");
    check(!A::IsSafeUserFolder(L"Downloads\\x"), "relative path refused");
    check(A::IsSafeUserFolder(home + L"\\Downloads"), "Downloads allowed");

    ak::AiAction org{};
    org.kind = ak::AiActionKind::OrganizeByType;
    org.sourceDir = L"C:\\Windows";
    check(!A::ExecuteAction(org, true).ok, "organizing Windows is refused");

    ak::AiAction exe{};
    exe.kind = ak::AiActionKind::OpenExplorer;
    exe.sourceDir = L"C:\\Windows\\System32\\cmd.exe";
    check(!A::ExecuteAction(exe, true).ok, "open_explorer never opens (runs) a file");

    // escaped replies: Arabic as \u, a surrogate pair, an escaped quote and a brace inside a string
    const std::string esc = R"({"action":"chat_reply","reply":"\u0623\u0647\u0644\u0627 \ud83d\ude02 \"}\" ok"})";
    check(ak::AnubisClient::ExtractFirstJsonObject(esc) == esc, "a brace inside a string does not end the object");
    check(A::ParseJsonAction(esc).summary == L"\x0623\x0647\x0644\x0627 \xD83D\xDE02 \"}\" ok", "\\u escapes are decoded");

    ak::AnubisConfig off{};
    off.allowOnline = false;
    off.geminiApiKey = L"AIzaTestKey";
    check(ak::AnubisClient::Ask(off, L"organize downloads").usedProvider == ak::AnubisProvider::OfflineLocal, "offline means offline");

    ak::WhWindowInfo w{};
    w.isVisible = true; w.exeName = L"windhawk-ui.exe"; w.title = L"Windhawk";
    check(ak::WindhawkUiGuard::IsWindhawkGuiWindow(w), "the Windhawk 2.x window matches");
    w.title = L"net.windhawk.ui-siw";
    check(!ak::WindhawkUiGuard::IsWindhawkGuiWindow(w), "its single-instance helper does not");
    w.exeName = L"VSCodium.exe"; w.title = L"mod.wh.cpp - Windhawk";
    check(ak::WindhawkUiGuard::IsWindhawkGuiWindow(w), "the mod editor matches");
    w.title = L"notes.txt - VSCodium";
    check(!ak::WindhawkUiGuard::IsWindhawkGuiWindow(w), "a person's own VSCodium does not");
    w.exeName = L"windhawk-mod.exe"; w.title = L"Dynamic Island for Windows";
    check(!ak::WindhawkUiGuard::IsWindhawkGuiWindow(w), "a running mod's window is never closed");

    check(!ak::AnubisDisciplineController::IsInsultOrProvocation(L"empty the trash"), "'trash' is a command word");
    bool sidebar = true;
    ak::AnubisDisciplineController c(5000);
    c.SetCallbacks({[&](const std::wstring& id) { return id == L"sidebar" && sidebar; },
                    [&](const std::wstring& id, bool on) { if (id != L"sidebar") return false; sidebar = on; return true; }});
    c.ProcessMessage(L"stupid", 100);
    c.ProcessMessage(L"stupid", 200);
    check(!sidebar, "strike 2 turns off what the host really controls");
    c.ProcessMessage(L"sorry", 300);
    check(sidebar, "an apology restores it");

    // the governor leaves a priority somebody chose alone and hands the process back as it found it
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    wchar_t cmd[] = L"cmd.exe /c ping -n 20 127.0.0.1 >nul";
    check(CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW | NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi) != FALSE, "child process started");
    if (pi.hProcess) {
        ak::CpuGovernor gov;
        ak::CpuGovConfig cfg{};
        cfg.enabled = true;
        gov.SetConfig(cfg);
        gov.OnForegroundPid(pi.dwProcessId);
        check(GetPriorityClass(pi.hProcess) == ABOVE_NORMAL_PRIORITY_CLASS, "foreground is raised");
        gov.RestoreAll();
        check(GetPriorityClass(pi.hProcess) == NORMAL_PRIORITY_CLASS, "restore returns the original priority");
        PROCESS_POWER_THROTTLING_STATE st{};
        st.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        if (GetProcessInformation(pi.hProcess, ProcessPowerThrottling, &st, sizeof(st)))
            check(st.ControlMask == 0, "power throttling is handed back to Windows");
        for (DWORD priority : { BELOW_NORMAL_PRIORITY_CLASS, IDLE_PRIORITY_CLASS }) {
            check(SetPriorityClass(pi.hProcess, priority) != FALSE, "set custom starting priority");
            gov.OnForegroundPid(pi.dwProcessId);
            check(GetPriorityClass(pi.hProcess) == priority, "custom foreground priority survives");
            gov.OnForegroundPid(GetCurrentProcessId());
            gov.RestoreAll();
            check(GetPriorityClass(pi.hProcess) == priority, "custom priority survives restore");
        }
        TerminateProcess(pi.hProcess, 0);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (g_reviewFails) std::exit(1);
    std::printf("[PASS] Review guards (3.7.0)\n");
}

int wmain() {
    TestReviewGuards();
    TestCpuGovernor();
    TestWindhawkGuard();
    TestDxAnimation();
    TestSmartFan();
    TestAiAssistantAndWinAi();
    TestAnubisClient();
    TestAnubisDiscipline();
    std::printf("ALL 7 SMART ENGINE SUITES PASSED\n");
    return 0;
}
