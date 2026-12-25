export module SequenceTree.Editor:DurationArrowGestures;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Arrow;

/*
    DurationArrowGestures turns a drag on the duration arrow into a change in how long the
    starting note sounds. The next note still begins at the same time. Measuring from the point
    the user grabbed prevents the length from jumping at the start of the drag.
*/

export class DurationArrowView;

class DurationArrowGestures
{
public:

    DurationArrowGestures(KitUI::CanvasHitTester& hitTester, DurationArrowView& view, juce::UndoManager& undoManager);

    void updateHover(juce::Point<float> cursor, bool controlHeld);
    void dragTo     (juce::Point<float> cursor);

    bool beginDrag(juce::Point<float> cursor);

    static constexpr double fullLengthSnap = 0.03;

private:

    static double ratioAt(const Arrow& arrow, juce::Point<float> cursor);

    KitUI::CanvasHitTester& hitTester;
    DurationArrowView&      view;
    juce::UndoManager&      undoManager;

    double grabOffset = 0.0;
};
