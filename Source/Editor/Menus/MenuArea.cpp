module SequenceTree.Editor;

import :MenuBar;

MenuArea::MenuArea(NodeCanvas& nodeCanvas, TraversalMenu& traversalMenu, NodeMenu& nodeMenu)
    : resizer      (KitUI::PanelResizer::Edge::Right),
      topBar       (nodeCanvas, KitUI::Bar::Orientation::Horizontal, KitUI::Theme::contentInsetRatio),
      nodeCanvas   (nodeCanvas),
      traversalMenu(traversalMenu),
      nodeMenu     (nodeMenu)
{
    resizer.limits = { narrowestWidth, widestWidth };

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

    lookAndFeel.frostedGlass.draw(graphics, *this, nodeCanvas, resizer.getBounds());
    lookAndFeel.frostedGlass.draw(graphics, *this, nodeCanvas, menuGlass);
}

void MenuArea::resized()
{
    auto bounds = getLocalBounds();

    resizer.setBounds(bounds.removeFromRight(KitUI::PanelResizer::thickness));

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
    return juce::jmax(menuBar->narrowestHeight(), traversalMenu.narrowestHeight(), nodeMenu.narrowestHeight());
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
