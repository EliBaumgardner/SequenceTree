module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

PaintSettingsPane::PaintSettingsPane(PaintToolSettings& settings)
    : settings(settings)
{
}

void PaintSettingsPane::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    lookAndFeel.drawPopupMenuBackgroundWithOptions(graphics, getWidth(), getHeight(), juce::PopupMenu::Options());
}

void PaintSettingsPane::resized()
{
    const juce::Rectangle<int> settingsArea = getLocalBounds().reduced(ArsNovaUI::Theme::popupMenuBorderSize);

    settings.setBounds(settingsArea);
}

void PaintSettingsPane::setShown(bool shouldShow)
{
    if (shouldShow) {
        addAndMakeVisible(settings);

        resized();
    }

    setVisible(shouldShow);
}

juce::Rectangle<int> PaintSettingsPane::boundsAbove(juce::Rectangle<int> anchor, juce::Rectangle<int> limits)
{
    const int shadow    = ArsNovaUI::Theme::popupMenuShadowRadius;
    const int boxBottom = anchor.getY() - anchorGap;
    const int paneLeft  = anchor.getX() - shadow;
    const int paneTop   = boxBottom + shadow - paneHeight;

    const juce::Rectangle<int> above(paneLeft, paneTop, paneWidth, paneHeight);

    return above.constrainedWithin(limits);
}
