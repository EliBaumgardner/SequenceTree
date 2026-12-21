module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :MenuBar;

void MenuBar::configureIcons() {
    treeIcon.icon      = &KitUI::IconLibrary::get().fork;
    settingsIcon.icon  = &KitUI::IconLibrary::get().settings;
    nodeIcon.icon      = &KitUI::IconLibrary::get().ringDot;
    traversalIcon.icon = &KitUI::IconLibrary::get().route;
    terminalIcon.icon  = &KitUI::IconLibrary::get().terminal;

    treeIcon     .setTooltip("Tree");
    settingsIcon .setTooltip("Settings");
    nodeIcon     .setTooltip("Node settings");
    traversalIcon.setTooltip("Traversal settings");
    terminalIcon .setTooltip("Traversal rules");

    treeIcon.setEnabled(false);
}

MenuBar::MenuBar(NodeCanvas& nodeCanvas)
    : KitUI::Bar(nodeCanvas, Orientation::Vertical, iconInsetRatio)
{
    configureIcons();

    addChildComponent(treeIcon);

    addAndMakeVisible(settingsIcon);
    addAndMakeVisible(nodeIcon);
    addAndMakeVisible(traversalIcon);
    addAndMakeVisible(terminalIcon);
}

void MenuBar::paintOverBar(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    graphics.setColour(lookAndFeel.accentColour);

    for (const KitUI::IconButton* icon : { &nodeIcon, &traversalIcon, &terminalIcon }) {
        if (icon->state.isSelected) {
            const auto iconBounds = icon->getBounds().toFloat();

            const float markerInset  = iconBounds.getHeight() * markerInsetRatio;
            const float markerRadius = KitUI::Theme::selectedMarkerWidth * 0.5f;

            const auto marker = juce::Rectangle<float>(0.0f, iconBounds.getY(), KitUI::Theme::selectedMarkerWidth, iconBounds.getHeight())
                                    .reduced(0.0f, markerInset);

            graphics.fillRoundedRectangle(marker, markerRadius);
        }
    }
}

void MenuBar::resized()
{
    const auto bounds = getContentBounds();

    const int iconWidth      = bounds.getWidth();
    const int iconHeight     = juce::roundToInt(iconWidth * KitUI::Theme::buttonAspectRatio);
    const int iconGap        = juce::roundToInt(iconWidth * KitUI::Theme::iconGapRatio);
    const int groupGap       = juce::roundToInt(iconWidth * groupGapRatio);
    const int titlebarInset  = juce::roundToInt(MenuArea::stripHeight * KitUI::Theme::contentInsetRatio);
    const int titlebarButton = MenuArea::stripHeight - titlebarInset * 2;

    int iconY = bounds.getY();

    treeIcon.setBounds(bounds.getX(), titlebarInset, iconWidth, titlebarButton);
    settingsIcon.setBounds(bounds.getX(), titlebarInset, iconWidth, titlebarButton);

    iconY += iconHeight + groupGap;

    nodeIcon.setBounds(bounds.getX(), iconY, iconWidth, iconHeight);

    iconY += iconHeight + iconGap;

    traversalIcon.setBounds(bounds.getX(), iconY, iconWidth, iconHeight);

    iconY += iconHeight + iconGap;

    terminalIcon.setBounds(bounds.getX(), iconY, iconWidth, iconHeight);
}
