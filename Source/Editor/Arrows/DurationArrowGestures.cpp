#include "DurationArrowGestures.h"
#include "DurationArrowView.h"
#include "Processor/Document/Graph/ArrowBindingOps.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include <ArsNovaUI/Canvas/ArrowGestures.h>
#include <cmath>

DurationArrowGestures::DurationArrowGestures(ArsNovaUI::CanvasHitTester& hitTester, DurationArrowView& view, juce::UndoManager& undoManager)
    : hitTester  (hitTester),
      view       (view),
      undoManager(undoManager)
{
}

void DurationArrowGestures::updateHover(juce::Point<float> cursor, bool controlHeld)
{
    Arrow* hoveredArrow = nullptr;

    if (! controlHeld) {
        view.setVisible(false);

        return;
    }

    if (view.isVisible() && view.arrow != nullptr) {
        return;
    }

    hoveredArrow = static_cast<Arrow*>(hitTester.arrowNear(cursor, ArsNovaUI::ArrowGestures::arrowHoverRadius));

    if (hoveredArrow == nullptr || ! hoveredArrow->isNoteArrow()) {
        view.setVisible(false);

        return;
    }

    view.showFor(*hoveredArrow);
}

void DurationArrowGestures::dragTo(juce::Point<float> cursor)
{
    Arrow* const arrow = view.arrow.getComponent();

    if (arrow == nullptr) {
        return;
    }

    const double draggedRatio = ratioAt(*arrow, cursor) + grabOffset;
    const double snapDistance = std::abs(draggedRatio - ArrowInfo::defaultDurationRatio);

    double durationRatio = juce::jmax(ArrowInfo::minimumDurationRatio, draggedRatio);

    ArrowProperties properties(arrow->arrowTree);

    if (snapDistance < fullLengthSnap) {
        durationRatio = ArrowInfo::defaultDurationRatio;
    }

    properties.durationRatio.setValue(durationRatio, &undoManager);

    view.showFor(*arrow);
}

bool DurationArrowGestures::beginDrag(juce::Point<float> cursor)
{
    Arrow* const                        arrow        = view.arrow.getComponent();
    const ArsNovaUI::CanvasArrow* const pressedArrow = hitTester.arrowNear(cursor, ArsNovaUI::ArrowGestures::arrowHoverRadius);

    juce::Point<float> nearestOnDuration;

    view.durationPath.getNearestPoint(cursor, nearestOnDuration);

    const bool grabsDurationArrow = view.isVisible() && arrow != nullptr && cursor.getDistanceFrom(nearestOnDuration) <= ArsNovaUI::ArrowGestures::arrowHoverRadius;

    if (! grabsDurationArrow) {
        if (pressedArrow == nullptr) {
            view.setVisible(false);
        }

        return false;
    }

    const double currentRatio = ArrowBindingOps::getArrowInfo(arrow->arrowTree).durationRatio;

    grabOffset = currentRatio - ratioAt(*arrow, cursor);

    undoManager.beginNewTransaction();

    return true;
}

double DurationArrowGestures::ratioAt(const Arrow& arrow, juce::Point<float> cursor)
{
    const ArsNovaUI::ArrowGeometry geometry = arrow.getGeometry(1.0f);

    const juce::Point<float> chord  = geometry.tip - geometry.start;
    const juce::Point<float> offset = cursor - geometry.start;

    const float chordLengthSquared = chord.getDotProduct(chord);
    const float projected          = offset.getDotProduct(chord);

    if (! geometry.valid || chordLengthSquared <= 0.0f) {
        return ArrowInfo::defaultDurationRatio;
    }

    return projected / chordLengthSquared;
}
