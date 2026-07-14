// Apollo Bridge — Controller Implementation
#include "controller.h"

#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstmessage.h"

#include "pluginterfaces/base/ustring.h"
#include <iostream>
#include <sstream>
#include <string>

// PreSonus interface IID definitions
DEF_CLASS_IID(Presonus::IContextInfoProvider)
DEF_CLASS_IID(Presonus::IContextInfoProvider2)
DEF_CLASS_IID(Presonus::IContextInfoProvider3)
DEF_CLASS_IID(Presonus::IContextInfoHandler2)

namespace ApolloBridge {

ApolloController::ApolloController()
{
}

Steinberg::tresult PLUGIN_API ApolloController::initialize(Steinberg::FUnknown* context)
{
    Steinberg::tresult result = EditController::initialize(context);
    if (result != Steinberg::kResultOk)
        return result;

    // Parameters are registered by the processor via setComponentState-like mechanism
    // For now, no local parameters needed - all control happens via PreSonus extensions

    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API ApolloController::terminate()
{
    return EditController::terminate();
}

Steinberg::tresult PLUGIN_API ApolloController::setComponentState(Steinberg::IBStream* /*state*/)
{
    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API ApolloController::setParamNormalized(
    Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value)
{
    return EditController::setParamNormalized(tag, value);
}

Steinberg::tresult PLUGIN_API ApolloController::getParamStringByValue(
    Steinberg::Vst::ParamID /*tag*/, Steinberg::Vst::ParamValue /*value*/,
    Steinberg::Vst::String128 string)
{
    string[0] = 0;
    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API ApolloController::getParamValueByString(
    Steinberg::Vst::ParamID /*tag*/, Steinberg::Vst::TChar* /*string*/,
    Steinberg::Vst::ParamValue& /*value*/)
{
    return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API ApolloController::queryInterface(const Steinberg::TUID iid, void** obj)
{
    QUERY_INTERFACE(iid, obj, Presonus::IContextInfoHandler2::iid, Presonus::IContextInfoHandler2)
    return EditController::queryInterface(iid, obj);
}

// ============================================================================
// IConnectionPoint::notify - receive messages from processor
// ============================================================================
Steinberg::tresult PLUGIN_API ApolloController::notify(Steinberg::Vst::IMessage* message)
{
    if (!message)
        return Steinberg::kInvalidArgument;

    if (strcmp(message->getMessageID(), "ApolloCommand") == 0)
    {
        auto* attr = message->getAttributes();
        if (attr)
        {
            Steinberg::Vst::String128 cmdStr;
            if (attr->getString("command", cmdStr, 128) == Steinberg::kResultOk)
            {
                char buf[256] = {0};
                Steinberg::UString(cmdStr, 128).toAscii(buf, 256);
                handleCommand(std::string(buf));
            }
        }
        return Steinberg::kResultOk;
    }

    return EditController::notify(message);
}

// ============================================================================
// PreSonus IContextInfoHandler2
// Called by host when context info changes
// ============================================================================
void PLUGIN_API ApolloController::notifyContextInfoChange(Steinberg::FIDString id)
{
    std::cout << "[ApolloBridge] Context changed: " << (id ? id : "(initial)") << std::endl;

    if (componentHandler)
    {
        Steinberg::FUnknownPtr<Presonus::IContextInfoProvider> provider(componentHandler);
        if (provider)
        {
            // Read current channel name
            Steinberg::Vst::TChar name[128] = {0};
            if (provider->getContextInfoString(name, 128, Presonus::ContextInfo::kName) == Steinberg::kResultOk)
            {
                char buf[128] = {0};
                Steinberg::UString(name, 128).toAscii(buf, 128);
                std::cout << "[ApolloBridge]  Channel: " << buf << std::endl;
            }
        }
    }
}

// ============================================================================
// Handle commands from the processor's TCP server
// ============================================================================
void ApolloController::handleCommand(const std::string& cmd)
{
    std::cout << "[ApolloBridge] Handling command: " << cmd << std::endl;

    // Get the PreSonus context info provider
    if (!componentHandler)
    {
        std::cout << "[ApolloBridge] No component handler available" << std::endl;
        return;
    }

    // Check for IContextInfoProvider2 (for writing volume, pan, mute, solo, name)
    Steinberg::FUnknownPtr<Presonus::IContextInfoProvider2> provider2(componentHandler);
    if (!provider2)
    {
        std::cout << "[ApolloBridge] IContextInfoProvider2 not available" << std::endl;
        return;
    }

    auto colonPos = cmd.find(':');
    std::string action = (colonPos != std::string::npos) ? cmd.substr(0, colonPos) : cmd;
    std::string value = (colonPos != std::string::npos) ? cmd.substr(colonPos + 1) : "";

    // Do not check for IContextInfoProvider2 - use IContextInfoProvider3 for begin/end edit
    Steinberg::FUnknownPtr<Presonus::IContextInfoProvider3> provider3(provider2);

    if (action == "mute")
    {
        int val = (value == "1" || value == "true") ? 1 : 0;
        if (provider3) provider3->beginEditContextInfoValue(Presonus::ContextInfo::kMute);
        provider2->setContextInfoValue(Presonus::ContextInfo::kMute, val);
        if (provider3) provider3->endEditContextInfoValue(Presonus::ContextInfo::kMute);
        std::cout << "[ApolloBridge]  -> Mute = " << val << std::endl;
    }
    else if (action == "solo")
    {
        int val = (value == "1" || value == "true") ? 1 : 0;
        if (provider3) provider3->beginEditContextInfoValue(Presonus::ContextInfo::kSolo);
        provider2->setContextInfoValue(Presonus::ContextInfo::kSolo, val);
        if (provider3) provider3->endEditContextInfoValue(Presonus::ContextInfo::kSolo);
        std::cout << "[ApolloBridge]  -> Solo = " << val << std::endl;
    }
    else if (action == "volume")
    {
        double vol = std::stod(value);
        if (provider3) provider3->beginEditContextInfoValue(Presonus::ContextInfo::kVolume);
        provider2->setContextInfoValue(Presonus::ContextInfo::kVolume, vol);
        if (provider3) provider3->endEditContextInfoValue(Presonus::ContextInfo::kVolume);
        std::cout << "[ApolloBridge]  -> Volume = " << vol << std::endl;
    }
    else if (action == "pan")
    {
        double pan = std::stod(value);
        if (provider3) provider3->beginEditContextInfoValue(Presonus::ContextInfo::kPan);
        provider2->setContextInfoValue(Presonus::ContextInfo::kPan, pan);
        if (provider3) provider3->endEditContextInfoValue(Presonus::ContextInfo::kPan);
        std::cout << "[ApolloBridge]  -> Pan = " << pan << std::endl;
    }
    else if (action == "name")
    {
        Steinberg::Vst::TChar nameBuf[128] = {0};
        Steinberg::UString(nameBuf, 128).fromAscii(value.c_str());
        if (provider3) provider3->beginEditContextInfoValue(Presonus::ContextInfo::kName);
        provider2->setContextInfoString(Presonus::ContextInfo::kName, nameBuf);
        if (provider3) provider3->endEditContextInfoValue(Presonus::ContextInfo::kName);
        std::cout << "[ApolloBridge]  -> Name = " << value << std::endl;
    }
    else if (action == "ping")
    {
        std::cout << "[ApolloBridge]  -> Pong!" << std::endl;
    }
    else
    {
        std::cout << "[ApolloBridge]  -> Unknown: " << action << std::endl;
    }
}

} // namespace ApolloBridge