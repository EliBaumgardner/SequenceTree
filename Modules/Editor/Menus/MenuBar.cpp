module;

#include <cstddef>
#include <initializer_list>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :MenuBar;

void MenuBar::configureIcons() {
    treeIcon.icon      = &ArsNovaUI::IconLibrary::get().fork;
    settingsIcon.icon  = &ArsNovaUI::IconLibrary::get().settings;
    nodeIcon.icon      = &ArsNovaUI::IconLibrary::get().ringDot;
    traversalIcon.icon = &ArsNovaUI::IconLibrary::get().route;
    terminalIcon.icon  = &ArsNovaUI::IconLibrary::get().terminal;

    treeIcon     .setTooltip("Tree");
    settingsIcon .setTooltip("Settings");
    nodeIcon     .setTooltip("Node settings");
    traversalIcon.setTooltip("Traversal settings");
    terminalIcon .setTooltip("Traversal rules");

    treeIcon.setEnabled(false);
}

MenuBar::MenuBar(NodeCanvas& nodeCanvas)
    : ArsNovaUI::Bar(nodeCanvas, Orientation::Vertical, iconInsetRatio)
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
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    graphics.setColour(lookAndFeel.accentColour);

    for (const ArsNovaUI::IconButton* icon : { &nodeIcon, &traversalIcon, &terminalIcon }) {
        if (icon->state.isSelected) {
            const auto iconBounds = icon->getBounds().toFloat();

            const float markerInset  = iconBounds.getHeight() * markerInsetRatio;
            const float markerRadius = ArsNovaUI::Theme::selectedMarkerWidth * 0.5f;

            const auto marker = juce::Rectangle<float>(0.0f, iconBounds.getY(), ArsNovaUI::Theme::selectedMarkerWidth, iconBounds.getHeight())
                                    .reduced(0.0f, markerInset);

            graphics.fillRoundedRectangle(marker, markerRadius);
        }
    }
}

void MenuBar::resized()
{
    const auto bounds = getContentBounds();

    const int iconWidth      = bounds.getWidth();
    const int iconHeight     = juce::roundToInt(iconWidth * ArsNovaUI::Theme::buttonAspectRatio);
    const int iconGap        = juce::roundToInt(iconWidth * ArsNovaUI::Theme::iconGapRatio);
    const int groupGap       = juce::roundToInt(iconWidth * groupGapRatio);
    const int titlebarInset  = juce::roundToInt(MenuArea::stripHeight * ArsNovaUI::Theme::contentInsetRatio);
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
