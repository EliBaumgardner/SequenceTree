#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/PanelResizer.h>

/*
    The panel down the side of the editor: the bar of icons and the node and traversal menus they
    open. Choosing the node or traversal icon shows that menu and hides the other, and choosing it
    again hides it; the terminal icon opens and closes the rules window, and the settings icon opens
    the settings. A handle on its inner edge resizes it, and it is drawn as frosted glass over the
    canvas.

    EditorWorkspace owns it and the two menus inside it.
*/

class MenuBar;
class NodeCanvas;
class TraversalMenu;
class NodeMenu;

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
