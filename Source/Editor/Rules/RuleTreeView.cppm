export module SequenceTree.Editor:RuleTreeView;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

import :RuleReorderGestures;

/*
    RuleTreeView displays the patch's scripts in their folders and lets the user rearrange them.
    Dragging is disabled while a search hides rows because two visible neighbours may be far apart
    in the saved order.
*/

class RuleTreeView : public KitUI::RowList
{
public:

    enum class FolderDisplay;

    RuleTreeView(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager);

    void paintOverChildren(juce::Graphics& graphics) override;
    void resized () override;

    void mouseDown       (const juce::MouseEvent& event) override;
    void mouseDrag       (const juce::MouseEvent& event) override;
    void mouseUp         (const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;

    void rebuild ();
    void revealRule (int ruleId);
    void beginRename(RuleItemKind kind, int id);
    void addFolder  (int parentFolderId);
    void showFolders(FolderDisplay display);

    int folderForNewItem() const;

    enum class FolderDisplay { Expanded, Collapsed };

    static constexpr int dropLineHeight  = 2;
    static constexpr int autoScrollEdge  = 20;
    static constexpr int autoScrollSpeed = 6;

    std::function<void(int)> onRuleOpened;
    std::function<void(int)> onRuleAdded;
    std::function<void(int)> onRuleRemoved;
    std::function<void(int)> onFolderRemoved;
    std::function<void(int)> onRuleMadeLive;

    juce::String filterText;

    int viewedRuleId = -1;
    int liveRuleId   = -1;

private:

    void configureRenameEditor();

    void addItems      (int parentId, int depth);
    void styleRows ();
    void showRowMenu   (int itemIndex);
    void confirmRemoval(const RuleTreeItem& item);

    bool folderHasMatch(int folderId) const;
    void addRuleItems(const juce::ValueTree& rules, int parentId, const bool filtering, int depth);
    void addFolderItems(const juce::ValueTree& folders, int parentId, const bool filtering, int depth);

    struct ItemRef
    {
        bool operator==(const ItemRef&) const = default;

        RuleItemKind kind = RuleItemKind::Rule;

        int id = -1;
    };

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    KitUI::ValueEditor  renameEditor;
    RuleReorderGestures reorderGestures;

    std::vector<RuleTreeItem> items;

    std::set<int> collapsedFolders;

    ItemRef selected;
    std::optional<ItemRef> renaming {};
};
