export module SequenceTree.Editor:DurationArrowGestures;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :Arrow;

/*
    DurationArrowGestures lets the user hold Control and drag a second arrow to set how long a
    note sounds. NodeController routes the drag to DurationArrowGestures::dragTo, which changes
    the fraction of the arrow's time for which the note sounds.

    The next note starts at the same time as before the drag. Extending the duration past the
    arrowhead lets the notes overlap.
*/

export class DurationArrowView;

class DurationArrowGestures
{
public:

    DurationArrowGestures(ArsNovaUI::CanvasHitTester& hitTester, DurationArrowView& view, juce::UndoManager& undoManager);

    void updateHover(juce::Point<float> cursor, bool controlHeld);
    void dragTo     (juce::Point<float> cursor);

    bool beginDrag(juce::Point<float> cursor);

    static constexpr double fullLengthSnap = 0.03;

private:

    static double ratioAt(const Arrow& arrow, juce::Point<float> cursor);

    ArsNovaUI::CanvasHitTester& hitTester;
    DurationArrowView&          view;
    juce::UndoManager&          undoManager;

    double grabOffset = 0.0;
};
