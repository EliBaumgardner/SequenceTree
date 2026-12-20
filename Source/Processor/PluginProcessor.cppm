module;

#include <juce_audio_processors/juce_audio_processors.h>

export module SequenceTree.Processor:PluginProcessor;

import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :HostTestPort;
import :PlaybackEngine;
import :PluginDocument;
import :RTGraphBuilder;
import :VirtualMidiOutput;

/*
    SequenceTreeAudioProcessor is a plugin instance without its editor. The processor owns
    PluginDocument and the playback engine, so the sequence can continue playing after the user
    closes the editor. The host creates SequenceTreePlugin, which derives from the processor and
    adds the editor, so the processor builds and links without any editor code.

    Each call to SequenceTreeAudioProcessor::processBlock covers one interval of audio. The
    processor reads the graph and traversal rule published by AudioSnapshotPublisher and asks
    PlaybackEngine to fill the host's MIDI buffer for that interval.

    During playback and note previews, VirtualMidiOutput also sends the notes to applications
    listening to SequenceTree's virtual MIDI port. When a host exports a song to a file, the host
    can process the song faster than listeners would hear it. When the host signals this mode
    through isNonRealtime, processBlock skips the virtual port.

    SequenceTreeAudioProcessor::lastSavedState gives the state as the user last saved it: the
    current state when nothing is unsaved, otherwise the open patch's file, or no data for a patch
    never saved. The standalone application stores it when the user quits without saving, so the
    discarded edits do not come back on the next launch. lastSavedState is static and takes the
    standalone's juce::AudioProcessor, giving nothing when that is not a SequenceTree processor,
    because clang 21 crashes laying out this class for a member call from StandaloneApp.
*/

export class SequenceTreeAudioProcessor  : public juce::AudioProcessor, private juce::ChangeListener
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

    int getNumPrograms    ()          override;
    int getCurrentProgram ()          override;
    void setCurrentProgram(int index) override;

    const juce::String getProgramName (int index)                              override;
    void changeProgramName            (int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData)       override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    void applyRestoredState ();

    [[nodiscard]] juce::String loadPatchData(const juce::MemoryBlock& data);

    [[nodiscard]] bool savePatchFile ();

    [[nodiscard]] static std::optional<juce::MemoryBlock> lastSavedState(juce::AudioProcessor& audioProcessor);

    struct BlockScope
    {
        AudioSnapshotPublisher& publisher;

        const Snapshot* snapshot = publisher.beginBlock();

        ~BlockScope() noexcept [[clang::nonblocking]]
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

    HostTestPort::Readings hostReadings;

#if SEQUENCETREE_HOST_TEST_PORT
    HostTestPort hostTestPort { *this, hostReadings, playback.isPlaying };
#endif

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