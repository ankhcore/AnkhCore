#pragma once
#include "settings.h"

namespace ak {

// One privacy gate for content retention and cloud-content paths. Off by default.
inline bool PrivacyOn() { return Cfg().Bool(L"privacy.mode", false); }

} // namespace ak
