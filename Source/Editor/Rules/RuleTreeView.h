#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/RowList.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

#include <set>

#include "RuleReorderGestures.h"

/*
    The list of traversal rules in their folders, as the rules window's side panel shows it. Folders
    fold open and closed, a click opens a rule, a double click renames, dragging moves rules and
    folders, and a right-click offers open, make live, new rule, new folder, rename and delete,
    asking before anything is deleted. The rule open in the editor and the rule that plays are both
    marked. While a filter is typed, only the matching rules and the folders that hold them show,
    and dragging is off.

    It changes the rules store through undo steps and tells the rules window when a rule is opened,
    added, removed or made live. RuleTreePanel owns it.
*/

class RuleTreeView : public ArsNovaUI::RowList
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

    ArsNovaUI::ValueEditor renameEditor;
    RuleReorderGestures    reorderGestures;

    std::vector<RuleTreeItem> items;

    std::set<int> collapsedFolders;

    ItemRef selected;
    ItemRef renaming;
};
