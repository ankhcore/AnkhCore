// eng_dev_env.h - 4.0: Developer Environment helpers (Windows Sandbox .wsb generator & hosts path/backup).
#pragma once
#include "base.h"
#include <string>

namespace ak {

inline std::wstring HostsFilePath() {
    return SysDir() + L"\\drivers\\etc\\hosts";
}

inline std::wstring BuildWindowsSandboxWsb(const std::wstring& hostFolder, bool readOnly = true) {
    std::wstring w = L"<Configuration>\r\n"
                     L"  <VGpu>Enable</VGpu>\r\n"
                     L"  <Networking>Enable</Networking>\r\n";
    if (!hostFolder.empty()) {
        w += L"  <MappedFolders>\r\n"
             L"    <MappedFolder>\r\n"
             L"      <HostFolder>" + hostFolder + L"</HostFolder>\r\n"
             L"      <ReadOnly>" + std::wstring(readOnly ? L"true" : L"false") + L"</ReadOnly>\r\n"
             L"    </MappedFolder>\r\n"
             L"  </MappedFolders>\r\n";
    }
    w += L"</Configuration>\r\n";
    return w;
}

}  // namespace ak
