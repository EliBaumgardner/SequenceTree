module;

#include <array>
#include <cstddef>
#include <memory>

module SequenceTree.EditorTestSupport;

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Interface;
import SequenceTree.Plugin;
import SequenceTree.Processor;

const std::array<EditorFormat, 3> editorFormats { {
    { "Standalone", juce::AudioProcessor::wrapperType_Standalone },
    { "VST3",       juce::AudioProcessor::wrapperType_VST3 },
    { "AU",         juce::AudioProcessor::wrapperType_AudioUnit }
} };

juce::Point<int> visibleWorldOrigin(const NodeCanvas& canvas)
{
    const juce::AffineTransform screenToWorld = canvas.viewTransform.inverted();

    const juce::Point<float> screenPoint { visibleInset, visibleInset };

    return screenPoint.transformedBy(screenToWorld).toInt();
}

juce::Image drawEditor(juce::AudioProcessorEditor& editor)
{
    return editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
}

std::unique_ptr<SequenceTreeAudioProcessor> makeProcessor(juce::AudioProcessor::WrapperType wrapperType)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(wrapperType);

    auto processor = std::make_unique<SequenceTreePlugin>();

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);

    return processor;
}
