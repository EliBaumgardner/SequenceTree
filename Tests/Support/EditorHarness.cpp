#include "Support/EditorHarness.h"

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
