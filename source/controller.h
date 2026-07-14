// Apollo Bridge — Edit Controller with PreSonus Extensions
#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "ids.h"

// PreSonus extensions
#include "ipslcontextinfo.h"

namespace ApolloBridge {

class ApolloController : public Steinberg::Vst::EditController,
                         public Presonus::IContextInfoHandler2
{
public:
    ApolloController();
    ~ApolloController() override = default;

    static Steinberg::FUnknown* createInstance(void* /*context*/)
    {
        return static_cast<Steinberg::Vst::IEditController*>(new ApolloController());
    }

    // IEditController
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
    Steinberg::tresult PLUGIN_API terminate() override;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) override;
    Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value) override;
    Steinberg::tresult PLUGIN_API getParamStringByValue(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value, Steinberg::Vst::String128 string) override;
    Steinberg::tresult PLUGIN_API getParamValueByString(Steinberg::Vst::ParamID tag, Steinberg::Vst::TChar* string, Steinberg::Vst::ParamValue& value) override;

    // IConnectionPoint - receive messages from processor
    Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;

    // FUnknown / QueryInterface
    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID iid, void** obj) override;
    Steinberg::uint32 PLUGIN_API addRef() override { return EditController::addRef(); }
    Steinberg::uint32 PLUGIN_API release() override { return EditController::release(); }

    // IContextInfoHandler2 (PreSonus)
    void PLUGIN_API notifyContextInfoChange(Steinberg::FIDString id) override;

    // Handle commands from the processor
    void handleCommand(const std::string& cmd);
};

} // namespace ApolloBridge