module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

CanvasFrame::CanvasFrame(NodeCanvas& nodeCanvas, juce::Component& menuArea, juce::Component& titleBar, juce::Component& bottomBar)
    : nodeCanvas(nodeCanvas),
      menuArea  (menuArea),
      titleBar  (titleBar),
      bottomBar (bottomBar)
{
    setInterceptsMouseClicks(false, false);
}

void CanvasFrame::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float halfBorder = ArsNovaUI::Theme::borderThickness * 0.5f;

    const int cornerReach = juce::roundToInt(ArsNovaUI::Theme::canvasCornerRadius) + borderReach;

    const juce::Rectangle<float> frame = canvasArea.toFloat().reduced(halfBorder);

    const juce::Rectangle<int> wideInterior = canvasArea.reduced(cornerReach, borderReach);
    const juce::Rectangle<int> tallInterior = canvasArea.reduced(borderReach, cornerReach);

    const juce::Rectangle<int> menuAreaBounds  = menuArea.getBounds()  - getPosition();
    const juce::Rectangle<int> titleBarBounds  = titleBar.getBounds()  - getPosition();
    const juce::Rectangle<int> bottomBarBounds = bottomBar.getBounds() - getPosition();

    juce::RectangleList<int> gutters(getLocalBounds());

    juce::Path surround;

    surround.addRectangle(getLocalBounds().toFloat());
    surround.addRoundedRectangle(frame, ArsNovaUI::Theme::canvasCornerRadius);
    surround.setUsingNonZeroWinding(false);

    gutters.subtract(wideInterior);
    gutters.subtract(tallInterior);

    gutters.consolidate();

    for (const juce::Rectangle<int>& gutter : gutters) {
        juce::Graphics::ScopedSaveState savedState(graphics);

        graphics.excludeClipRegion(menuAreaBounds);
        graphics.excludeClipRegion(titleBarBounds);
        graphics.excludeClipRegion(bottomBarBounds);
        graphics.reduceClipRegion(gutter);
        graphics.reduceClipRegion(surround);

        if (! graphics.isClipEmpty()) {
            lookAndFeel.drawFrostedGlass(graphics, *this, nodeCanvas, graphics.getClipBounds());
        }
    }

    graphics.setColour(lookAndFeel.borderColour);
    graphics.drawRoundedRectangle(frame, ArsNovaUI::Theme::canvasCornerRadius, ArsNovaUI::Theme::borderThickness);
}
