#pragma once
#include "anubis_u30.h"
#include <sstream>
#include <fstream>

namespace ak {
struct AnubisTestCase { std::wstring expected, phrase; };
struct AnubisTestResult { size_t passed=0, total=0; std::vector<std::wstring> failures; };
inline AnubisU30Intent SelfTestIntent(const std::wstring& s) {
    if(s==L"software_inventory")return AnubisU30Intent::SoftwareInventory;
    if(s==L"driver_status")return AnubisU30Intent::DriverStatus;
    if(s==L"windows_updates")return AnubisU30Intent::WindowsUpdates;
    if(s==L"leftovers")return AnubisU30Intent::LeftoversPreview;
    if(s==L"health_trends")return AnubisU30Intent::HealthTrends;
    if(s==L"behavior_review")return AnubisU30Intent::BehaviorReview;
    if(s==L"file_search")return AnubisU30Intent::FileContentSearch;
    return AnubisU30Intent::Unknown;
}
inline std::vector<AnubisTestCase> SelfTestParseTsv(const std::wstring& tsv) {
    std::vector<AnubisTestCase> out; std::wistringstream in(tsv); std::wstring line;
    while(std::getline(in,line)) { auto p=line.find(L'\t'); if(p==std::wstring::npos || p==0 || p+1>=line.size() || line[0]==L'#')continue; out.push_back({line.substr(0,p),line.substr(p+1)}); }
    return out;
}
inline std::vector<AnubisTestCase> SelfTestLoadTsvFile(const std::wstring& path) {
    std::ifstream f(path, std::ios::binary); if(!f)return {};
    std::string bytes((std::istreambuf_iterator<char>(f)),{}); if(bytes.size()>1024*1024 || bytes.size()>INT_MAX)return {};
    int n=MultiByteToWideChar(CP_UTF8,0,bytes.data(),static_cast<int>(bytes.size()),nullptr,0); if(n<=0)return {};
    std::wstring text(n,L'\0'); MultiByteToWideChar(CP_UTF8,0,bytes.data(),static_cast<int>(bytes.size()),text.data(),n); return SelfTestParseTsv(text);
}
inline AnubisTestResult SelfTestRun(const std::vector<AnubisTestCase>& cases) {
    AnubisTestResult r; AnubisConvContext ctx{}; r.total=cases.size();
    for(const auto& c:cases) if(SelfTestIntent(c.expected)!=AnubisU30Intent::Unknown && AnubisClassifyEgyptian(c.phrase,ctx).intent==SelfTestIntent(c.expected)) ++r.passed; else r.failures.push_back(c.phrase);
    return r;
}
inline unsigned SelfTestSuccessPercent(const AnubisTestResult& r) { return r.total ? static_cast<unsigned>((100*r.passed)/r.total) : 0; }
inline std::wstring SelfTestReportText(const AnubisTestResult& r) {
    std::wstring out=L"Self-Test Lab: "+std::to_wstring(r.passed)+L"/"+std::to_wstring(r.total)+L" passed ("+std::to_wstring(SelfTestSuccessPercent(r))+L"%).\r\n";
    for(const auto& f:r.failures)out+=L"FAIL — "+f+L"\r\n"; return out;
}
}
