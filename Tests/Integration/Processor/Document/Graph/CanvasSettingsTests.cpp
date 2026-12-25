import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

TEST_CASE("the grid multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 1.5, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == 1.5);
}

TEST_CASE("an arrow type or binding outside its enum reads as the default", "[graph][canvas]")
{
    constexpr int outOfRangeType    = 9;
    constexpr int outOfRangeBinding = -4;

    const ArrowInfo::Settings defaults;

    juce::ValueTree arrow { "Arrow" };

    arrow.setProperty(ValueTreeIdentifiers::ArrowType,     outOfRangeType,    nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowXBinding, outOfRangeBinding, nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowYBinding, outOfRangeBinding, nullptr);

    const ArrowInfo::Settings read = ArrowBindingOps::getArrowInfo(arrow);

    CHECK(read.type == defaults.type);
    CHECK(read.xBinding == defaults.xBinding);
    CHECK(read.yBinding == defaults.yBinding);
}

TEST_CASE("the arrow binding multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, 125, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace, 7, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding,    durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding,    pitchBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXTarget,     durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYTarget,     pitchBinding, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 125);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace)) == 7);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXBinding)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYBinding)) == pitchBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXTarget)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYTarget)) == pitchBinding);
}
