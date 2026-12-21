module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :MenuBar;

MenuArea::MenuArea(NodeCanvas& nodeCanvas, TraversalMenu& traversalMenu, NodeMenu& nodeMenu)
    : resizer      (KitUI::PanelResizer::Edge::Right),
      topBar       (nodeCanvas, KitUI::Bar::Orientation::Horizontal, KitUI::Theme::contentInsetRatio),
      nodeCanvas   (nodeCanvas),
      traversalMenu(traversalMenu),
      nodeMenu     (nodeMenu)
{
    menuBar                        = std::make_unique<MenuBar>(nodeCanvas);
    menuBar->settingsIcon.onClick  = [this] { onSettingsClicked(); };
    menuBar->traversalIcon.onClick = [this] { togglePanel(ActivePanel::Traversal); };
    menuBar->nodeIcon.onClick      = [this] { togglePanel(ActivePanel::Node); };
    menuBar->terminalIcon.onClick  = [this] { toggleRules(); };

    addAndMakeVisible(topBar);
    addAndMakeVisible(menuBar.get());

    addChildComponent(traversalMenu);
    addChildComponent(nodeMenu);

    addAndMakeVisible(resizer);
}

MenuArea::~MenuArea() = default;

void MenuArea::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const juce::Rectangle<int> menuGlass = getLocalBounds().withRight(menuBar->getX()).withTrimmedTop(topBar.getBottom());

    lookAndFeel.drawFrostedGlass(graphics, *this, nodeCanvas, resizer.getBounds());
    lookAndFeel.drawFrostedGlass(graphics, *this, nodeCanvas, menuGlass);
}

void MenuArea::resized()
{
    const int barHeight    = KitUI::Theme::barHeight;
    const int resizerWidth = juce::roundToInt(barHeight * resizerWidthRatio);
    const int menuBarWidth = juce::roundToInt(barHeight * menuBarWidthRatio);

    auto bounds = getLocalBounds();

    resizer.setBounds(bounds.removeFromRight(resizerWidth));

    auto menuColumn = bounds.removeFromRight(menuBarWidth);

    menuBar->setBounds(menuColumn);

    topBar       .setBounds(bounds.withHeight(stripHeight));
    traversalMenu.setBounds(bounds);
    nodeMenu     .setBounds(bounds);
}

void MenuArea::setRulesSelected(bool isSelected)
{
    menuBar->terminalIcon.setSelected(isSelected);

    menuBar->repaint();
}

int MenuArea::narrowestHeight() const
{
    const int barHeight    = KitUI::Theme::barHeight;
    const int menuBarWidth = juce::roundToInt(barHeight * menuBarWidthRatio);
    const int iconInset    = juce::roundToInt(menuBarWidth * MenuBar::iconInsetRatio);
    const int iconWidth    = menuBarWidth - iconInset * 2;
    const int iconHeight   = juce::roundToInt(iconWidth * KitUI::Theme::buttonAspectRatio);
    const int iconGap      = juce::roundToInt(iconWidth * KitUI::Theme::iconGapRatio);
    const int groupGap     = juce::roundToInt(iconWidth * MenuBar::groupGapRatio);
    const int iconGapCount = menuIconCount - 2;
    const int columnHeight = iconInset * 2 + iconHeight * menuIconCount + iconGap * iconGapCount + groupGap;

    return juce::jmax(columnHeight, traversalMenu.narrowestHeight(), nodeMenu.narrowestHeight());
}

void MenuArea::togglePanel(ActivePanel panel)
{
    if (activePanel == panel) {
        activePanel = ActivePanel::None;
    }
    else {
        activePanel = panel;
    }

    traversalMenu.setVisible(activePanel == ActivePanel::Traversal);
    nodeMenu     .setVisible(activePanel == ActivePanel::Node);

    menuBar->traversalIcon.setSelected(activePanel == ActivePanel::Traversal);
    menuBar->nodeIcon     .setSelected(activePanel == ActivePanel::Node);

    resized();
    menuBar->repaint();
}

void MenuArea::toggleRules()
{
    const bool opening = !menuBar->terminalIcon.state.isSelected;

    setRulesSelected(opening);

    if (opening) {
        onRulesOpened();
    }
    else {
        onRulesClosed();
    }
}
