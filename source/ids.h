// Apollo Bridge — VST3 Plugin IDs
#pragma once

#include "pluginterfaces/base/funknown.h"

namespace ApolloBridge {

// Plugin unique class IDs (using DECLARE_UID for constexpr compatibility)
DECLARE_UID (kProcessorUID,  0xABCDEF01, 0x12345678, 0x9ABCDEF0, 0x12345678)
DECLARE_UID (kControllerUID, 0x12345678, 0xABCDEF01, 0x12345678, 0x9ABCDEF0)

// Plugin metadata
static constexpr auto kPluginName    = "Apollo Bridge";
static constexpr auto kPluginVendor  = "Apollo (WS-4)";
static constexpr auto kPluginVersion = "1.0.0";
static constexpr auto kPluginEmail   = "apollo@ws-4.studio";

// TCP defaults
static constexpr int kDefaultPort = 19001;

} // namespace ApolloBridge