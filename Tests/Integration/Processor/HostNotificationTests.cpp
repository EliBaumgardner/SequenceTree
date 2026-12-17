#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import SequenceTree.Standard;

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

TEST_CASE("the host is told its project has something to save after every edit, and not by loading a state", "[processor][state]")
{
    constexpr int childOffset = 100;

    SequenceTreeAudioProcessor processor;

    RecordingHost host;

    juce::MemoryBlock savedState;

    GraphState&     graph          = processor.document.graphState;
    UnsavedChanges& unsavedChanges = processor.document.unsavedChanges;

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
