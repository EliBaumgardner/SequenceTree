export module SequenceTree.Processor:PluginProcessor;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :ActiveRulePublisher;
import :AudioSnapshotPublisher;

import :PlaybackEngine;
import :PluginDocument;
import :RTGraphBuilder;
import :VirtualMidiOutput;

/*
    SequenceTreeAudioProcessor owns the patch and runs the sequence even when the editor is
    closed. For each audio block it gives playback the current timing and settings together with
    the graph and its rule. The processor sends live MIDI to the virtual port and skips that
    output during offline rendering. A host state it cannot read is kept and handed back to the
    host until the patch is edited or another state loads, so saving the project cannot replace
    the stored music with an empty patch.
*/

export class SequenceTreeAudioProcessor  : public juce::AudioProcessor, public JuceKit::PatchStore, private juce::ChangeListener
{
public:
    SequenceTreeAudioProcessor();
    ~SequenceTreeAudioProcessor() override;

    void prepareToPlay   (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset           () noexcept [[clang::nonblocking]] override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) noexcept [[clang::nonblocking]] override;

    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) noexcept [[clang::nonblocking]] override;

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

    [[nodiscard]] juce::String loadPatchData(const juce::MemoryBlock& data, const juce::File& file) override;

    [[nodiscard]] JuceKit::PatchFiles::WriteResult savePatchFile(JuceKit::PatchFiles::Replacing replacing) override;

    void clearState () override;

    [[nodiscard]] static std::optional<juce::MemoryBlock> lastSavedState(juce::AudioProcessor& audioProcessor);

    std::function<void()> onStateRestored;

    juce::String loadError;
    juce::String refusedStateNotice;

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

    AudioSnapshotPublisher snapshots;
    ActiveRulePublisher    activeRule { document.traversalRuleState, snapshots };

    RTGraphBuilder rtGraphBuilder { document.graphState, document.ornamentLibraries, snapshots };

    AudioUIBridge bridge;

    PlaybackEngine playback { bridge };

    JuceKit::HostTestPort::Readings hostReadings;

    JuceKit::HostTestPort hostTestPort { *this, hostReadings, playback.isPlaying };

    VirtualMidiOutput virtualMidiOutput;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SequenceTreeAudioProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessor)

private:

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void beginHostMidi(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];

    juce::ValueTree stateForOtherThreads();

    juce::Result loadState     (const void* data, int sizeInBytes, const std::optional<juce::File>& openedFile);
    juce::Result readSavedState(const void* data, int sizeInBytes, juce::ValueTree& restoredTree);

    static juce::Result checkRestoredTree(const juce::ValueTree& restoredTree);

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct RefusedState
    {
        juce::MemoryBlock bytes;

        std::uint64_t changesWhenRefused = 0;
    };

    juce::MidiBuffer hostMidiReserve;

    bool hostMidiReserveOwed     = false;
    bool restoredWithUnsavedWork = false;

    juce::CriticalSection restoreLock;

    juce::ValueTree pendingRestoreState;

    juce::String pendingRestoreVersion;

    RefusedState refusedState;

    std::optional<JuceKit::TreeWatcher> parameterWatcher;
};