module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import std;

PaintSettingsPane::PaintSettingsPane(PaintToolSettings& settings)
    : settings(settings)
{
}

void PaintSettingsPane::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    lookAndFeel.drawPopupMenuBackgroundWithOptions(graphics, getWidth(), getHeight(), juce::PopupMenu::Options());
}

void PaintSettingsPane::resized()
{
    const juce::Rectangle<int> settingsArea = getLocalBounds().reduced(KitUI::Theme::popupMenuBorderSize);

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
    const int shadow    = KitUI::Theme::popupMenuShadowRadius;
    const int boxBottom = anchor.getY() - anchorGap;
    const int paneLeft  = anchor.getX() - shadow;
    const int paneTop   = boxBottom + shadow - paneHeight;

    const juce::Rectangle<int> above(paneLeft, paneTop, paneWidth, paneHeight);

    return above.constrainedWithin(limits);
}
