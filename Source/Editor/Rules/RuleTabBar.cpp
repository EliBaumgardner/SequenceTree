module SequenceTree.Editor;

import "Libraries/JuceInterface.h";

RuleTabBar::RuleTabBar()
    : KitUI::Bar(Orientation::Horizontal, KitUI::Theme::contentInsetRatio)
{
    transportPane.look = KitUI::ButtonPane::Look::Flat;
    undoRedoPane.look  = KitUI::ButtonPane::Look::Flat;

    addAndMakeVisible(tabStrip);
    addAndMakeVisible(transportPane);
    addAndMakeVisible(undoRedoPane);
}

void RuleTabBar::resized()
{
    const int paneHeight     = getContentBounds().getHeight();
    const int undoRedoWidth  = undoRedoPane.idealWidth(paneHeight);
    const int transportWidth = transportPane.idealWidth(paneHeight);

    const KitUI::Bar::Group transportGroup { { &transportPane, transportWidth } };
    const KitUI::Bar::Group undoRedoGroup      { { &undoRedoPane, undoRedoWidth } };

    const KitUI::Bar::Layout layout { {}, { transportGroup, undoRedoGroup } };

    placeLayout(layout);

    const int tabStripRight = transportPane.getX() - KitUI::Theme::windowGutter;

    tabStrip.setBounds(getLocalBounds().withRight(tabStripRight));
}

void RuleTabBar::paintOverBar(juce::Graphics& graphics)
{
    const int borderHeight = juce::roundToInt(KitUI::Theme::borderThickness);
    const int borderTop    = getHeight() - borderHeight;

    graphics.setColour(KitUI::CustomLookAndFeel::get(*this).borderColour);
    graphics.fillRect(0, borderTop, getWidth(), borderHeight);
}
