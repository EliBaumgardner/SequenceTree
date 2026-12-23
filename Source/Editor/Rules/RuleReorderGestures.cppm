export module SequenceTree.Editor:RuleReorderGestures;

import "Libraries/JuceProcessor.h";
import SequenceTree.Processor;
import std;

/*
    RuleReorderGestures moves rules and folders in RuleTreeView. Each RuleTreeItem records a
    visible row and its depth in the folder hierarchy.

    RuleReorderGestures::press starts a possible drag on the row under the mouse.
    RuleReorderGestures::updateDrop uses the rows to determine the destination and rejects moves
    into the dragged folder or its descendants. When the mouse is released, RuleTreeView calls
    RuleReorderGestures::moveDraggedItem, which applies the move as one undoable change to
    TraversalRuleState and ends the drag. RuleTreeView reads drag to draw the drop marker.
*/

enum class RuleItemKind { Folder, Rule };

struct RuleTreeItem
{
    RuleItemKind kind = RuleItemKind::Rule;

    int id       = -1;
    int parentId = 0;
    int depth    = 0;

    bool expanded = false;
};

class RuleReorderGestures
{
public:

    struct Drag;

    RuleReorderGestures(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager);

    void press          (int itemIndex);
    void updateDrop     (std::span<const RuleTreeItem> items, int targetIndex, float fraction);
    void moveDraggedItem(std::span<const RuleTreeItem> items);

    enum class DropPlacement { None, Before, After, Inside, End };

    struct Drag
    {
        DropPlacement placement = DropPlacement::None;

        int pressedItem = noItem;
        int dropItem    = noItem;

        bool active = false;
    };

    static constexpr int dragThreshold = 4;
    static constexpr int noItem        = -1;

    static constexpr float insideEdge = 0.25f;
    static constexpr float halfway    = 0.5f;

    const Drag& drag = current;

private:

    [[nodiscard]] std::optional<int> followingItemId(std::span<const RuleTreeItem> items, const RuleTreeItem& dragged, const Drag& finished) const;
    [[nodiscard]] std::optional<int> nextSiblingId  (std::span<const RuleTreeItem> items, int itemIndex)                                    const;

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    Drag current;
};
