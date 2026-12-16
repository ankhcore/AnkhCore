#pragma once
#include "base.h"
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devpropdef.h>
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")

namespace ak {

// The four properties read here, under our own names: <initguid.h> + <devpkey.h> redefines every key when another SDK
// header brings devpkey.h in again.
inline const GUID kDevFmt = {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}};
inline const DEVPROPKEY kDevDesc{kDevFmt, 2}, kDevMaker{kDevFmt, 13}, kDevFriendly{kDevFmt, 14};
inline const DEVPROPKEY kDevDriverVersion{{0xa8b865dd, 0x2e3d, 0x4094, {0xad, 0x97, 0xe5, 0x93, 0xa7, 0x0c, 0x75, 0xd6}}, 3};

struct DriverDevice {
    std::wstring name, manufacturer, version, instanceId;
    DWORD problemCode = 0;
    bool problemKnown = false;
};
struct DriverInventory { std::vector<DriverDevice> devices, problems; bool enumerationSucceeded = false; };

inline std::wstring DriverDeviceString(HDEVINFO set, SP_DEVINFO_DATA& device, const DEVPROPKEY& key) {
    DEVPROPTYPE type = 0; DWORD bytes = 0;
    SetupDiGetDevicePropertyW(set, &device, &key, &type, nullptr, 0, &bytes, 0);
    if (!bytes || bytes > 65536 || type != DEVPROP_TYPE_STRING) return {};
    std::vector<wchar_t> value(bytes / sizeof(wchar_t) + 1, L'\0');
    if (!SetupDiGetDevicePropertyW(set, &device, &key, &type, reinterpret_cast<PBYTE>(value.data()), bytes, &bytes, 0)) return {};
    return value.data();
}

inline DriverInventory DriverInventoryCollectLive(size_t maxDevices = 5000) {
    DriverInventory result;
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return result;
    result.enumerationSucceeded = true;
    for (DWORD i = 0; i < maxDevices; ++i) {
        SP_DEVINFO_DATA device{}; device.cbSize = sizeof(device);
        if (!SetupDiEnumDeviceInfo(set, i, &device)) { if (GetLastError() == ERROR_NO_MORE_ITEMS) break; continue; }
        DriverDevice row;
        row.name = DriverDeviceString(set, device, kDevFriendly);
        if (row.name.empty()) row.name = DriverDeviceString(set, device, kDevDesc);
        row.manufacturer = DriverDeviceString(set, device, kDevMaker);
        row.version = DriverDeviceString(set, device, kDevDriverVersion);
        wchar_t instance[MAX_DEVICE_ID_LEN]{};
        if (SetupDiGetDeviceInstanceIdW(set, &device, instance, static_cast<DWORD>(std::size(instance)), nullptr)) row.instanceId = instance;
        ULONG status = 0, problem = 0;
        if (CM_Get_DevNode_Status(&status, &problem, device.DevInst, 0) == CR_SUCCESS) { row.problemKnown = true; row.problemCode = problem; }
        if (row.name.empty()) row.name = row.instanceId.empty() ? L"(unnamed device)" : row.instanceId;
        result.devices.push_back(row);
        if (row.problemKnown && row.problemCode) result.problems.push_back(std::move(row));
    }
    SetupDiDestroyDeviceInfoList(set);
    return result;
}

inline std::wstring DriverInventoryText(const DriverInventory& report, bool arabic) {
    if (!report.enumerationSucceeded) return arabic ? L"تعذر قراءة قائمة الأجهزة." : L"Device Manager inventory could not be read.";
    std::wstring out = arabic ? L"التعريفات والأجهزة الحالية:\r\n" : L"Present device drivers:\r\n";
    out += (arabic ? L"عدد الأجهزة: " : L"Devices: ") + std::to_wstring(report.devices.size()) + L"\r\n";
    for (const auto& d : report.devices) {
        out += d.name;
        if (!d.manufacturer.empty()) out += L" — " + d.manufacturer;
        if (!d.version.empty()) out += L" — " + d.version;
        out += L"\r\n";
    }
    out += arabic ? L"مشكلات Device Manager:\r\n" : L"Device Manager problems:\r\n";
    if (report.problems.empty()) out += arabic ? L"لم تُرصد مشكلة برمز PnP.\r\n" : L"No nonzero PnP problem codes were reported.\r\n";
    for (const auto& d : report.problems) out += d.name + L" — problem code " + std::to_wstring(d.problemCode) + L"\r\n";
    return out;
}

} // namespace ak
