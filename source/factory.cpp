// Apollo Bridge — Plugin Factory (modern SDK pattern)
#include "processor.h"
#include "controller.h"
#include "ids.h"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
#include "public.sdk/source/vst/utility/testing.h"

#define stringPluginName "Apollo Bridge"
#define stringCompanyName "Apollo WS-4"
#define stringCompanyWeb "https://ws-4.studio"
#define stringCompanyEmail "apollo@ws-4.studio"

#define MAJOR_VERSION_STR "1"
#define MINOR_VERSION_STR "0"
#define SUB_VERSION_STR "0"
#define FULL_VERSION_STR MAJOR_VERSION_STR "." MINOR_VERSION_STR "." SUB_VERSION_STR

BEGIN_FACTORY_DEF (stringCompanyName, stringCompanyWeb, stringCompanyEmail, 3)

DEF_CLASS (ApolloBridge::kProcessorUID, Steinberg::PClassInfo::kManyInstances,
           kVstAudioEffectClass,
           stringPluginName,
           Steinberg::Vst::kDistributable,
           "Fx|Network",
           FULL_VERSION_STR,
           kVstVersionString,
           ApolloBridge::ApolloProcessor::createInstance,
           nullptr)

DEF_CLASS (ApolloBridge::kControllerUID, Steinberg::PClassInfo::kManyInstances,
           kVstComponentControllerClass,
           stringPluginName " Controller",
           0,
           "",
           FULL_VERSION_STR,
           kVstVersionString,
           ApolloBridge::ApolloController::createInstance,
           nullptr)

END_FACTORY