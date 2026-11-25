#include "RuleTabBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

RuleTabBar::RuleTabBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio)
{
    transportPane.look = ArsNovaUI::ButtonPane::Look::Flat;
    undoRedoPane.look  = ArsNovaUI::ButtonPane::Look::Flat;

    addAndMakeVisible(tabStrip);
    addAndMakeVisible(transportPane);
    addAndMakeVisible(undoRedoPane);
}

void RuleTabBar::resized()
{
    const int paneHeight     = getContentBounds().getHeight();
    const int undoRedoWidth  = undoRedoPane.idealWidth(paneHeight);
    const int transportWidth = transportPane.idealWidth(paneHeight);

    const ArsNovaUI::Bar::Group transportGroup { { &transportPane, transportWidth } };
    const ArsNovaUI::Bar::Group undoRedoGroup  { { &undoRedoPane, undoRedoWidth } };

    const ArsNovaUI::Bar::Layout layout { {}, { transportGroup, undoRedoGroup } };

    placeLayout(layout);

    const int tabStripRight = transportPane.getX() - ArsNovaUI::Theme::windowGutter;

    tabStrip.setBounds(getLocalBounds().withRight(tabStripRight));
}

void RuleTabBar::paintOverBar(juce::Graphics& graphics)
{
    const int borderHeight = juce::roundToInt(ArsNovaUI::Theme::borderThickness);
    const int borderTop    = getHeight() - borderHeight;

    graphics.setColour(ArsNovaUI::CustomLookAndFeel::get(*this).borderColour);
    graphics.fillRect(0, borderTop, getWidth(), borderHeight);
}
