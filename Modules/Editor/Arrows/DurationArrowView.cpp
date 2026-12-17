module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

DurationArrowView::DurationArrowView()
{
    setInterceptsMouseClicks(false, false);
}

void DurationArrowView::paint(juce::Graphics& graphics)
{
    const juce::Colour arrowColour(arrowArgb);

    const juce::Point<float> canvasOffset = getPosition().toFloat();

    const juce::AffineTransform canvasToLocal = juce::AffineTransform::translation(-canvasOffset);

    juce::Path localPath = durationPath;
    juce::Path head;

    if (arrow == nullptr) {
        return;
    }

    localPath.applyTransform(canvasToLocal);

    const float pathLength = localPath.getLength();
    const float headStart  = juce::jmax(0.0f, pathLength - ArsNovaUI::CanvasArrow::arrowHeadLengthHover);

    const juce::Point<float> headTip   = localPath.getPointAlongPath(pathLength);
    const juce::Point<float> headBack  = localPath.getPointAlongPath(headStart);
    const juce::Point<float> headAxis  = (headTip - headBack) / juce::jmax(1.0f, headTip.getDistanceFrom(headBack));
    const juce::Point<float> headSide  = { -headAxis.y * headHalfWidth, headAxis.x * headHalfWidth };
    const juce::Point<float> headLeft  = headBack + headSide;
    const juce::Point<float> headRight = headBack - headSide;

    head.addTriangle(headTip, headLeft, headRight);

    graphics.setColour(arrowColour);
    graphics.strokePath(localPath, juce::PathStrokeType(shaftThickness));
    graphics.fillPath(head);
}

void DurationArrowView::showFor(Arrow& target)
{
    const juce::Point<float> canvasOrigin;

    const double durationRatio = ArrowBindingOps::getArrowInfo(target.arrowTree).durationRatio;

    arrow        = &target;
    durationPath = target.buildDurationPath(durationRatio, canvasOrigin);

    const juce::Rectangle<int> pathBounds = durationPath.getBounds().expanded(boundsPadding).getSmallestIntegerContainer();

    setBounds(pathBounds);

    setVisible(true);

    toFront(false);

    repaint();
}
