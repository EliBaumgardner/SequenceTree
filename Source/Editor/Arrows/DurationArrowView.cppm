export module SequenceTree.Editor:DurationArrowView;

import "JuceKit/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Arrow;

/*
    DurationArrowView draws a second arrow to show when a note stops sounding relative to the
    start of the next note. A shorter arrow shows a gap between notes. An arrow that extends past
    the next node shows an overlap.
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
