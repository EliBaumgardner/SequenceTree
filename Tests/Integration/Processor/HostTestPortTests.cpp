import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("a state taken through the test port loads into another instance through it", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    const int rootId = createRoot(original.document.graphState, 100, 100);

    createChild(original.document.graphState, rootId, 100, 200);

    const juce::var saved = original.hostTestPort.answer(juce::JSON::parse("{\"command\": \"getState\"}"));

    auto request = std::make_unique<juce::DynamicObject>();

    request->setProperty("command", "setState");
    request->setProperty("state",   saved.getProperty("state", juce::var()));

    const juce::var requestValue(request.release());
    const juce::var loaded = restored.hostTestPort.answer(requestValue);

    CHECK(static_cast<bool>(saved.getProperty("ok", false)));
    CHECK(static_cast<bool>(loaded.getProperty("ok", false)));
    CHECK(restored.document.graphState.nodeMap.getNumChildren() == original.document.graphState.nodeMap.getNumChildren());
    CHECK(restored.document.graphState.nodeMap.getNumChildren() > 0);
}

TEST_CASE("the test port refuses an unknown command and a state that is not base64", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::var unknown = processor.hostTestPort.answer(juce::JSON::parse("{\"command\": \"explode\"}"));
    const juce::var garbled = processor.hostTestPort.answer(juce::JSON::parse("{\"command\": \"setState\", \"state\": \"%%%\"}"));
    const juce::var missing = processor.hostTestPort.answer(juce::JSON::parse("{\"command\": \"setState\"}"));

    CHECK_FALSE(static_cast<bool>(unknown.getProperty("ok", true)));
    CHECK(unknown.getProperty("error", juce::var()).toString().contains("explode"));
    CHECK_FALSE(static_cast<bool>(garbled.getProperty("ok", true)));
    CHECK_FALSE(static_cast<bool>(missing.getProperty("ok", true)));
}

TEST_CASE("the test port's status counts the blocks the host has played", "[graph]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 256;
    constexpr int    blocks     = 3;

    if constexpr (! JuceKit::HostTestPort::listensInThisBuild) {
        SKIP("this build has no test port");
    }

    SequenceTreeAudioProcessor processor;

    HostedPlayback playback { processor, sampleRate, blockSize };

    processor.setPlayHead(&playback.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    playback.play(blocks);

    const juce::var status = processor.hostTestPort.answer(juce::JSON::parse("{\"command\": \"status\"}"));

    CHECK(static_cast<int>(status.getProperty("blocks", 0)) == blocks);
    CHECK(static_cast<int>(status.getProperty("lastBlockSize", 0)) == blockSize);
    CHECK(static_cast<double>(status.getProperty("sampleRate", 0.0)) == sampleRate);
}
