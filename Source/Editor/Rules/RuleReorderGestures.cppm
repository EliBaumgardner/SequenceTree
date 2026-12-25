export module SequenceTree.Editor:RuleReorderGestures;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Processor;
import std;

/*
    RuleReorderGestures decides where a script or folder belongs after a drag in the rule browser.
    Dropping beside a folder changes the order. Dropping inside it changes the parent. A folder
    cannot move into one of its own descendants.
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
