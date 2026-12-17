export module SequenceTree.Editor:DurationArrowView;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :Arrow;

/*
    DurationArrowView draws a second arrow over the connection chosen by DurationArrowGestures.
    The second arrow ends where the note stops sounding. An endpoint beyond the original arrowhead
    means the note continues after the traversal reaches the next node.
*/

export class DurationArrowView : public juce::Component
{
public:

    DurationArrowView();

    void paint(juce::Graphics& graphics) override;

    void showFor(Arrow& target);

    juce::Component::SafePointer<Arrow> arrow;

    juce::Path durationPath;

    static constexpr float shaftThickness = 2.5f;
    static constexpr float headHalfWidth  = 5.25f;

    static constexpr juce::uint32 arrowArgb = 0xff282828;

    static constexpr int boundsPadding = 16;
};
