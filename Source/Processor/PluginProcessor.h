#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include <atomic>
#include <vector>
#include <functional>
#include "Processor/AudioModel/RTGraphBuilder.h"
#include "Processor/Playback/PlaybackEngine.h"
#include "Processor/Channels/VirtualMidiOutput.h"
#include "Processor/Channels/HostTestPort.h"
#include "Processor/AudioModel/AudioSnapshotPublisher.h"
#include "Processor/Document/PluginDocument.h"

#include <ArsNovaUI/Terminal/TerminalSession.h>

/*
    The plugin as the host sees it, and the owner of everything the sound depends on: the saved
    document (graph, rules, ornaments, undo history, patch and canvas settings, beside the host
    parameters), the copy of it the audio thread plays, playback itself, and the outputs to the
    canvas and to a virtual MIDI port. It also owns the shell that runs in the rules window's
    terminal, so the shell and its screen outlive the window, and, in a debug build inside a DAW,
    a test port that tells a test script how the host is running it. The editor window is separate and
    optional, so closing it loses nothing.

    Each audio block it outputs only MIDI: it reads the current snapshot, the parameters and the
    host's transport, follows the host's play state, tempo and position (catching up silently after
    a jump), plays, and copies the block's MIDI to the virtual port unless the block is rendered
    offline. The first block after the host prepares it gives the host's MIDI buffer the room
    playback counts on, so a host that hands over a buffer with none does not make it grow there.

    It saves and loads the whole document as one state, refusing a state from a newer version, one
    it cannot read, or one with a broken graph, and says why in words. Parameters are restored at
    once on the host's thread; the rest is applied on the message thread, which rebuilds playback
    and the open canvas. A save the host asks for on another thread is written from a copy of the
    state that the message thread keeps, which the save first asks it to bring up to date, so the
    document is only read on its own thread. While the document has unsaved changes the host is
    told after each one, so its project knows it has something to save. The patch file is written
    only when the user saves.
*/

class SequenceTreeAudioProcessor  : public juce::AudioProcessor, private juce::ChangeListener
{
public:
    SequenceTreeAudioProcessor();
    ~SequenceTreeAudioProcessor() override;

    void prepareToPlay   (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) noexcept [[clang::nonblocking]] override;

    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool                        hasEditor   () const override;

    bool acceptsMidi () const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;

    const juce::String getName() const override;

    double getTailLengthSeconds() const override;

    int getNumPrograms    () override;
    int getCurrentProgram () override;
    void setCurrentProgram(int index) override;

    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData)       override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    void applyRestoredState ();

    [[nodiscard]] juce::String loadPatchData(const juce::MemoryBlock& data);

    [[nodiscard]] bool savePatchFile ();

    struct BlockScope
    {
        AudioSnapshotPublisher& publisher;

        const Snapshot* snapshot = publisher.beginBlock();

        ~BlockScope()
        {
            publisher.endBlock();
        }
    };

    std::function<void()> onStateRestored;

    juce::String loadError;

    juce::MidiBuffer hostMidiReserve;

    bool hostMidiReserveOwed = false;

    static constexpr const char* tempoParameterId     = "tempoMultiplier";
    static constexpr const char* velocityParameterId  = "velocity";
    static constexpr const char* transposeParameterId = "transpose";
    static constexpr const char* hostSyncParameterId  = "hostSync";

    static constexpr int parameterVersion = 1;

    static constexpr int minimumGlobalTranspose = -48;
    static constexpr int maximumGlobalTranspose =  48;

    juce::AudioProcessorValueTreeState valueTreeState;

    std::atomic<float>& tempoParameter     = *valueTreeState.getRawParameterValue(tempoParameterId);
    std::atomic<float>& velocityParameter  = *valueTreeState.getRawParameterValue(velocityParameterId);
    std::atomic<float>& transposeParameter = *valueTreeState.getRawParameterValue(transposeParameterId);
    std::atomic<float>& hostSyncParameter  = *valueTreeState.getRawParameterValue(hostSyncParameterId);

    PluginDocument document;

    AudioSnapshotPublisher snapshots { document.traversalRuleState };

    RTGraphBuilder rtGraphBuilder { document.graphState, document.ornamentLibraries, snapshots };

    AudioUIBridge bridge;

    PlaybackEngine playback { bridge };

    VirtualMidiOutput virtualMidiOutput;

    ArsNovaUI::TerminalSession projectTerminal;

    HostTestPort::Readings hostReadings;

    HostTestPort hostTestPort { *this, hostReadings, playback.isPlaying };

    JUCE_DECLARE_WEAK_REFERENCEABLE (SequenceTreeAudioProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessor)

private:

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    juce::ValueTree stateForOtherThreads();

    bool acceptsRestoredTree(const juce::ValueTree& restoredTree);
    bool readSavedState     (const void* data, int sizeInBytes);

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::CriticalSection restoreLock;

    juce::ValueTree pendingRestoreState;
};