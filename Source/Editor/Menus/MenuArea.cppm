export module SequenceTree.Editor:MenuArea;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    MenuArea gives the node and voice settings panels a shared, resizable space beside the graph.
    It opens traversal rules in a separate window so the user can keep either panel visible while
    writing a script.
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

    static constexpr int stripHeight  = 20;
    static constexpr int menuBarWidth = KitUI::Theme::barHeight;

    static constexpr int narrowestWidth = menuBarWidth + KitUI::PanelResizer::thickness;
    static constexpr int widestWidth    = narrowestWidth + KitUI::Theme::menuContentWidth + KitUI::PropertyPanel::rowInset * 2;

    std::function<void()> onSettingsClicked;
    std::function<void()> onRulesOpened;
    std::function<void()> onRulesClosed;

    KitUI::PanelResizer resizer;

private:

    enum class ActivePanel;

    void togglePanel(ActivePanel panel);
    void toggleRules ();

    enum class ActivePanel { None, Traversal, Node };

    KitUI::Bar topBar;

    NodeCanvas&    nodeCanvas;
    TraversalMenu& traversalMenu;
    NodeMenu&      nodeMenu;

    std::unique_ptr<MenuBar> menuBar;

    ActivePanel activePanel = ActivePanel::None;
};
