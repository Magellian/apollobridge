// Apollo Bridge — Audio Processor
#pragma once

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "tcp_server.h"
#include "ids.h"
#include <queue>
#include <mutex>
#include <thread>
#include <atomic>
#include <string>
#include <vector>

namespace ApolloBridge {

// MIDI event to be injected on next audio callback
struct MidiQueueEvent
{
    enum Type { kNoteOn, kNoteOff, kCC, kProgramChange };

    Type type;
    int pitch{60};
    int velocity{100};
    int controller{0};
    int value{0};
    int channel{0};
    int delaySamples{0};     // delay in sample frames
    int noteOffDelay{480};   // samples until note-off (for note-on events)
};

class ApolloProcessor : public Steinberg::Vst::AudioEffect
{
public:
    ApolloProcessor();
    ~ApolloProcessor() override = default;

    static Steinberg::FUnknown* createInstance(void* /*context*/)
    {
        return static_cast<Steinberg::Vst::IAudioProcessor*>(new ApolloProcessor());
    }

    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
    Steinberg::tresult PLUGIN_API terminate() override;
    Steinberg::tresult PLUGIN_API setBusArrangements(
        Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
        Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) override;
    Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override;
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;

    // TCP server access
    TCPServer& getServer() { return m_server; }

    // MIDI injection (thread-safe)
    void queueMidiNote(int pitch, int velocity, int durationSamples, int channel = 0);
    void queueMidiCC(int controller, int value, int channel = 0);
    void queueMidiProgramChange(int program, int channel = 0);

    // File watching
    void startFileWatcher(const std::string& path);
    void stopFileWatcher();
    bool isWatching() const { return m_watching.load(); }
    std::vector<std::string> getFoundFiles() const;

    // Communication with controller
    void sendCommandToController(const std::string& cmd);

private:
    void onCommand(const std::string& cmd);
    void watchLoop();
    void processMidiQueue(Steinberg::Vst::ProcessData& data);
    bool hasEventOutput() const;

    TCPServer m_server;
    Steinberg::int32 m_port{ kDefaultPort };

    // MIDI queue (producer: TCP thread, consumer: audio thread)
    std::queue<MidiQueueEvent> m_midiQueue;
    mutable std::mutex m_midiMutex;

    // File watcher
    std::thread m_watchThread;
    std::atomic<bool> m_watching{false};
    std::string m_watchPath;
    std::vector<std::string> m_knownFiles;
    std::vector<std::string> m_newFiles;
    mutable std::mutex m_fileMutex;

    // Note-off scheduler (for auto note-off after duration)
    struct ScheduledNoteOff {
        int pitch;
        int channel;
        int sampleOffset;
    };
    std::vector<ScheduledNoteOff> m_pendingNoteOffs;
};

} // namespace ApolloBridge