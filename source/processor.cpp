// Apollo Bridge — Processor Implementation
#include "processor.h"

#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstevents.h"

#include <iostream>
#include <cstring>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <algorithm>
#include <sstream>

namespace fs = std::filesystem;

namespace ApolloBridge {

// Forward declarations
static std::vector<std::string> splitString(const std::string& s, char delim);

ApolloProcessor::ApolloProcessor()
{
    setControllerClass(ApolloBridge::kControllerUID);
    m_server.setCallback([this](const std::string& cmd) { onCommand(cmd); });
}

Steinberg::tresult PLUGIN_API ApolloProcessor::initialize(Steinberg::FUnknown* context)
{
    Steinberg::tresult result = AudioEffect::initialize(context);
    if (result != Steinberg::kResultOk)
        return result;

    addAudioInput(STR16("Stereo In"), Steinberg::Vst::SpeakerArr::kStereo);
    addAudioOutput(STR16("Stereo Out"), Steinberg::Vst::SpeakerArr::kStereo);
    addEventInput(STR16("MIDI In"), 16);
    addEventOutput(STR16("MIDI Out"), 16);

    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API ApolloProcessor::terminate()
{
    stopFileWatcher();
    m_server.stop();
    return AudioEffect::terminate();
}

Steinberg::tresult PLUGIN_API ApolloProcessor::setBusArrangements(
    Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
    Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts)
{
    if (numIns == 1 && numOuts == 1 &&
        inputs[0] == Steinberg::Vst::SpeakerArr::kStereo &&
        outputs[0] == Steinberg::Vst::SpeakerArr::kStereo)
        return Steinberg::kResultOk;
    return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API ApolloProcessor::setActive(Steinberg::TBool state)
{
    if (state)
    {
        std::cout << "[ApolloBridge] Activated on port " << m_port << std::endl;
        m_server.start(m_port);
    }
    else
    {
        std::cout << "[ApolloBridge] Deactivated" << std::endl;
        m_server.stop();
        stopFileWatcher();
    }
    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API ApolloProcessor::process(Steinberg::Vst::ProcessData& data)
{
    // --- Audio pass-through ---
    for (Steinberg::int32 i = 0; i < data.numInputs && i < data.numOutputs; ++i)
    {
        for (Steinberg::int32 ch = 0; ch < data.inputs[i].numChannels && ch < data.outputs[i].numChannels; ++ch)
        {
            const auto* input = data.inputs[i].channelBuffers32[ch];
            auto* output = data.outputs[i].channelBuffers32[ch];
            if (input && output)
                memcpy(output, input, data.numSamples * sizeof(float));
        }
    }

    // --- MIDI injection from queue ---
    processMidiQueue(data);

    // --- Note-off scheduling (auto-release notes) ---
    int sampleRate = data.processContext ? data.processContext->sampleRate : 44100;

    // Process pending note-offs
    for (auto it = m_pendingNoteOffs.begin(); it != m_pendingNoteOffs.end(); )
    {
        it->sampleOffset -= data.numSamples;
        if (it->sampleOffset <= 0)
        {
            // Send note-off now
            if (data.outputEvents)
            {
                Steinberg::Vst::Event event{};
                event.type = Steinberg::Vst::Event::kNoteOffEvent;
                event.noteOff.noteId = -1;
                event.noteOff.pitch = static_cast<Steinberg::int16>(it->pitch);
                event.noteOff.velocity = 0.f;
                event.noteOff.channel = static_cast<Steinberg::int16>(it->channel);
                event.sampleOffset = (std::max)(0, it->sampleOffset + data.numSamples - 1);
                data.outputEvents->addEvent(event);
            }
            it = m_pendingNoteOffs.erase(it);
        }
        else
        {
            ++it;
        }
    }

    return Steinberg::kResultOk;
}

// ============================================================================
// MIDI Queue (thread-safe, called from TCP thread)
// ============================================================================

void ApolloProcessor::queueMidiNote(int pitch, int velocity, int durationSamples, int channel)
{
    std::lock_guard<std::mutex> lock(m_midiMutex);
    MidiQueueEvent ev{};
    ev.type = MidiQueueEvent::kNoteOn;
    ev.pitch = pitch;
    ev.velocity = velocity;
    ev.channel = channel;
    ev.noteOffDelay = durationSamples;
    m_midiQueue.push(ev);
}

void ApolloProcessor::queueMidiCC(int controller, int value, int channel)
{
    std::lock_guard<std::mutex> lock(m_midiMutex);
    MidiQueueEvent ev{};
    ev.type = MidiQueueEvent::kCC;
    ev.controller = controller;
    ev.value = value;
    ev.channel = channel;
    m_midiQueue.push(ev);
}

void ApolloProcessor::queueMidiProgramChange(int program, int channel)
{
    std::lock_guard<std::mutex> lock(m_midiMutex);
    MidiQueueEvent ev{};
    ev.type = MidiQueueEvent::kProgramChange;
    ev.value = program;
    ev.channel = channel;
    m_midiQueue.push(ev);
}

// ============================================================================
// MIDI Injection (called from audio thread - process())
// ============================================================================

bool ApolloProcessor::hasEventOutput() const
{
    return true; // We always have event output bus now
}

void ApolloProcessor::processMidiQueue(Steinberg::Vst::ProcessData& data)
{
    if (!data.outputEvents)
        return;

    std::queue<MidiQueueEvent> localQueue;

    // Swap queue under lock (minimize lock time)
    {
        std::lock_guard<std::mutex> lock(m_midiMutex);
        std::swap(localQueue, m_midiQueue);
    }

    if (localQueue.empty())
        return;

    // Get sample rate for timing calculations
    int sampleRate = data.processContext ? data.processContext->sampleRate : 44100;

    while (!localQueue.empty())
    {
        auto& ev = localQueue.front();

        Steinberg::Vst::Event vstEvent{};
        vstEvent.busIndex = 0;              // first event output bus
        vstEvent.sampleOffset = 0;          // play immediately
        vstEvent.ppqPosition = 0.0;

        switch (ev.type)
        {
        case MidiQueueEvent::kNoteOn:
        {
            // Note On event
            vstEvent.type = Steinberg::Vst::Event::kNoteOnEvent;
            vstEvent.noteOn.noteId = -1;
            vstEvent.noteOn.pitch = static_cast<Steinberg::int16>(ev.pitch);
            vstEvent.noteOn.velocity = static_cast<float>(ev.velocity) / 127.0f;
            vstEvent.noteOn.length = 0;
            vstEvent.noteOn.channel = static_cast<Steinberg::int16>(ev.channel);

            if (data.outputEvents->addEvent(vstEvent) == Steinberg::kResultOk)
            {
                if (ev.noteOffDelay > 0)
                {
                    // Schedule note-off
                    m_pendingNoteOffs.push_back({ev.pitch, ev.channel, ev.noteOffDelay});
                }
                std::cout << "[ApolloBridge] MIDI NoteOn: pitch=" << ev.pitch
                          << " vel=" << ev.velocity << " ch=" << ev.channel << std::endl;
            }
            break;
        }
        case MidiQueueEvent::kNoteOff:
        {
            vstEvent.type = Steinberg::Vst::Event::kNoteOffEvent;
            vstEvent.noteOff.noteId = -1;
            vstEvent.noteOff.pitch = static_cast<Steinberg::int16>(ev.pitch);
            vstEvent.noteOff.velocity = 0.f;
            vstEvent.noteOff.channel = static_cast<Steinberg::int16>(ev.channel);
            data.outputEvents->addEvent(vstEvent);
            std::cout << "[ApolloBridge] MIDI NoteOff: pitch=" << ev.pitch << std::endl;
            break;
        }
        case MidiQueueEvent::kCC:
        {
            // Use LegacyMIDICCOutEvent for MIDI CC output
            Steinberg::Vst::Event ccEvent{};
            ccEvent.busIndex = 0;
            ccEvent.sampleOffset = 0;
            ccEvent.type = Steinberg::Vst::Event::kLegacyMIDICCOutEvent;
            ccEvent.midiCCOut.controlNumber = static_cast<unsigned char>(ev.controller);
            ccEvent.midiCCOut.value = static_cast<signed char>(ev.value);
            ccEvent.midiCCOut.channel = static_cast<signed char>(ev.channel);
            ccEvent.midiCCOut.value2 = 0;
            data.outputEvents->addEvent(ccEvent);
            std::cout << "[ApolloBridge] MIDI CC: ctrl=" << ev.controller
                      << " val=" << ev.value << std::endl;
            break;
        }
        case MidiQueueEvent::kProgramChange:
        {
            // Program change via MIDI CC with controller 0 (bank select MSB) followed by actual PC event
            // For simplicity, use LegacyMIDICCOutEvent with special handling
            Steinberg::Vst::Event pcEvent{};
            pcEvent.busIndex = 0;
            pcEvent.sampleOffset = 0;
            pcEvent.type = Steinberg::Vst::Event::kLegacyMIDICCOutEvent;
            pcEvent.midiCCOut.controlNumber = 0;  // Bank select MSB
            pcEvent.midiCCOut.value = static_cast<signed char>(ev.value);
            pcEvent.midiCCOut.channel = static_cast<signed char>(ev.channel);
            pcEvent.midiCCOut.value2 = static_cast<signed char>(ev.value);  // Program number
            data.outputEvents->addEvent(pcEvent);
            std::cout << "[ApolloBridge] MIDI ProgramChange: " << ev.value << std::endl;
            break;
        }
        }

        localQueue.pop();
    }
}

// ============================================================================
// File Watcher (background thread)
// ============================================================================

void ApolloProcessor::startFileWatcher(const std::string& path)
{
    if (m_watching.load())
        stopFileWatcher();

    if (!fs::exists(path))
    {
        std::cout << "[ApolloBridge] Watch path does not exist: " << path << std::endl;
        return;
    }

    m_watchPath = path;
    m_knownFiles.clear();
    m_newFiles.clear();

    // Scan initial files
    try {
        for (auto& entry : fs::directory_iterator(path))
        {
            if (entry.is_regular_file())
            {
                std::string ext = entry.path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".aif" || ext == ".aiff")
                {
                    m_knownFiles.push_back(entry.path().filename().string());
                }
            }
        }
    } catch (...) {}

    std::cout << "[ApolloBridge] File watcher started: " << path
              << " (" << m_knownFiles.size() << " known files)" << std::endl;

    m_watching.store(true);
    m_watchThread = std::thread(&ApolloProcessor::watchLoop, this);
    m_watchThread.detach();
}

void ApolloProcessor::stopFileWatcher()
{
    m_watching.store(false);
    if (m_watchThread.joinable())
        m_watchThread.join();
}

void ApolloProcessor::watchLoop()
{
    while (m_watching.load())
    {
        std::this_thread::sleep_for(std::chrono::seconds(5));

        try {
            if (!fs::exists(m_watchPath))
                continue;

            std::vector<std::string> currentFiles;
            for (auto& entry : fs::directory_iterator(m_watchPath))
            {
                if (entry.is_regular_file())
                {
                    std::string ext = entry.path().extension().string();
                    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                    if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".aif" || ext == ".aiff")
                    {
                        currentFiles.push_back(entry.path().filename().string());
                    }
                }
            }

            // Check for new files
            std::lock_guard<std::mutex> lock(m_fileMutex);
            for (auto& f : currentFiles)
            {
                if (std::find(m_knownFiles.begin(), m_knownFiles.end(), f) == m_knownFiles.end())
                {
                    m_newFiles.push_back(f);
                    m_knownFiles.push_back(f);
                    std::cout << "[ApolloBridge] New file detected: " << f << std::endl;

                    // Notify controller
                    sendCommandToController("file:" + f);
                }
            }
        } catch (...) {}
    }
}

std::vector<std::string> ApolloProcessor::getFoundFiles() const
{
    std::lock_guard<std::mutex> lock(m_fileMutex);
    return m_newFiles;
}

// ============================================================================
// Command Handler
// ============================================================================

void ApolloProcessor::onCommand(const std::string& cmd)
{
    std::cout << "[ApolloBridge] Command: " << cmd << std::endl;

    auto colonPos = cmd.find(':');
    std::string action = (colonPos != std::string::npos) ? cmd.substr(0, colonPos) : cmd;
    std::string rest = (colonPos != std::string::npos) ? cmd.substr(colonPos + 1) : "";

    // --- MIDI Commands ---
    if (action == "midi")
    {
        // midi:note:pitch:velocity:duration(ch)
        // midi:note:60:100:480
        // midi:cc:controller:value
        // midi:program:value
        auto parts = splitString(rest, ':');
        if (parts.empty()) return;

        std::string sub = parts[0];

        if (sub == "note" && parts.size() >= 3)
        {
            int pitch = std::stoi(parts[1]);
            int vel = (parts.size() > 2) ? std::stoi(parts[2]) : 100;
            int dur = (parts.size() > 3) ? std::stoi(parts[3]) : 240;
            int ch = (parts.size() > 4) ? std::stoi(parts[4]) : 0;
            queueMidiNote(pitch, vel, dur, ch);
        }
        else if (sub == "cc" && parts.size() >= 3)
        {
            int ctrl = std::stoi(parts[1]);
            int val = std::stoi(parts[2]);
            int ch = (parts.size() > 3) ? std::stoi(parts[3]) : 0;
            queueMidiCC(ctrl, val, ch);
        }
        else if (sub == "program" && parts.size() >= 2)
        {
            int prog = std::stoi(parts[1]);
            int ch = (parts.size() > 2) ? std::stoi(parts[2]) : 0;
            queueMidiProgramChange(prog, ch);
        }
        sendCommandToController(cmd + ":ok");
    }
    // --- File Watcher Commands ---
    else if (action == "watch")
    {
        // watch:start:C:\path\to\folder
        // watch:stop
        // watch:status
        if (rest == "stop")
        {
            stopFileWatcher();
            std::cout << "[ApolloBridge] File watcher stopped" << std::endl;
        }
        else if (rest == "status")
        {
            auto files = getFoundFiles();
            std::cout << "[ApolloBridge] Watched files: " << files.size() << std::endl;
            for (auto& f : files)
                std::cout << "  " << f << std::endl;
        }
        else if (rest.substr(0, 5) == "start")
        {
            std::string path = rest.substr(6); // "start:path"
            startFileWatcher(path);
        }
    }
    // --- All other commands forwarded to controller ---
    else
    {
        sendCommandToController(cmd);
    }
}

void ApolloProcessor::sendCommandToController(const std::string& cmd)
{
    auto* msg = allocateMessage();
    if (!msg)
        return;

    msg->setMessageID("ApolloCommand");

    auto* attr = msg->getAttributes();
    if (attr)
    {
        Steinberg::Vst::TChar cmdBuf[256] = {0};
        Steinberg::UString(cmdBuf, 256).fromAscii(cmd.c_str());
        attr->setString("command", cmdBuf);
    }

    sendMessage(msg);
    msg->release();
}

// Helper: split string by delimiter
static std::vector<std::string> splitString(const std::string& s, char delim)
{
    std::vector<std::string> result;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim))
        result.push_back(item);
    return result;
}

} // namespace ApolloBridge