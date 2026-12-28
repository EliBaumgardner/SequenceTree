import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

struct RecordingHost : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override
    {
    }

    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.nonParameterStateChanged) {
            ++stateChanges;
        }
    }

    int stateChanges = 0;
};

TEST_CASE("a restored state with edits its patch file lacks is unsaved without the host being told its project changed", "[processor][state]")
{
    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor processor;

    RecordingHost host;

    juce::MemoryBlock savedState;

    GraphState& graph = processor.document.graphState;

    JuceKit::PatchFiles& patchFiles = processor.document.patchFiles;

    const juce::File patchFile = temporary.folder.getChildFile("Song").withFileExtension(StateJson::patchExtension);

    patchFiles.patchFolder            = temporary.folder;
    patchFiles.recentPatches.listFile = temporary.folder.getChildFile("Recent Patches.txt");

    patchFiles.setCurrentFile(patchFile);

    createRoot(graph, 0, 0);

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    createRoot(graph, 100, 100);

    processor.getStateInformation(savedState);

    patchFiles.unsavedChanges.dispatchPendingMessages();

    const int savedBytes = static_cast<int>(savedState.getSize());

    processor.addListener(&host);

    processor.setStateInformation(savedState.getData(), savedBytes);

    patchFiles.unsavedChanges.dispatchPendingMessages();

    REQUIRE(patchFiles.unsavedChanges.hasChanges.load());

    CHECK(host.stateChanges == 0);
}

TEST_CASE("the host is told its project has something to save after every edit, and not by loading a state", "[processor][state]")
{
    constexpr int childOffset = 100;

    SequenceTreeAudioProcessor processor;

    RecordingHost host;

    juce::MemoryBlock savedState;

    GraphState& graph = processor.document.graphState;

    JuceKit::UnsavedChanges& unsavedChanges = processor.document.patchFiles.unsavedChanges;

    processor.addListener(&host);

    const int rootId = createRoot(graph, 0, 0);

    unsavedChanges.dispatchPendingMessages();

    CHECK(host.stateChanges == 1);

    createChild(graph, rootId, childOffset, 0);

    unsavedChanges.dispatchPendingMessages();

    CHECK(host.stateChanges == 2);

    processor.getStateInformation(savedState);

    const int savedBytes = static_cast<int>(savedState.getSize());

    processor.setStateInformation(savedState.getData(), savedBytes);

    unsavedChanges.dispatchPendingMessages();

    CHECK(host.stateChanges == 2);

    processor.removeListener(&host);
}
