module;

#include <functional>
#include <memory>

export module SequenceTree.Editor:MenuArea;

import SequenceTree.Interface;

/*
    MenuArea manages the side panel of EditorWorkspace. MenuArea::togglePanel shows the node or
    traversal settings selected on MenuBar. Selecting the open panel again hides it. The terminal
    button opens the separate TraversalRulesWindow.
*/

class MenuBar;
export class NodeCanvas;
export class TraversalMenu;
export class NodeMenu;

class MenuArea : public juce::Component
{
public:

    MenuArea(NodeCanvas& nodeCanvas, TraversalMenu& traversalMenu, NodeMenu& nodeMenu);

    ~MenuArea() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void setRulesSelected(bool isSelected);

    int narrowestHeight() const;

    static constexpr int menuIconCount = 4;
    static constexpr int stripHeight   = 20;

    static constexpr float resizerWidthRatio = 0.167f;
    static constexpr float menuBarWidthRatio = 1.0f;

    std::function<void()> onSettingsClicked;
    std::function<void()> onRulesOpened;
    std::function<void()> onRulesClosed;

    ArsNovaUI::PanelResizer resizer;

private:

    enum class ActivePanel;

    void togglePanel(ActivePanel panel);
    void toggleRules ();

    enum class ActivePanel { None, Traversal, Node };

    ArsNovaUI::Bar topBar;

    NodeCanvas&    nodeCanvas;
    TraversalMenu& traversalMenu;
    NodeMenu&      nodeMenu;

    std::unique_ptr<MenuBar> menuBar;

    ActivePanel activePanel = ActivePanel::None;
};
