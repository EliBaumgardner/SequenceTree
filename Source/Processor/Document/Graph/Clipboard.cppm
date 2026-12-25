export module SequenceTree.Processor:Clipboard;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    Clipboard copies a selection from the patch and reconnects the copied nodes when the user
    pastes. A branch copied without its root may need a new starting node. The clipboard remembers
    the original root's voice assignments so the new root can inherit them even if the original
    tree has since been deleted.
*/

export class GraphState;

export class Clipboard
{
public:

    Clipboard(GraphState& graphState, juce::UndoManager& undoManager)
        : graphState (graphState),
          undoManager(undoManager) {}

    void copy(std::span<const int> selectedIds);

    std::vector<int> pasteAt(juce::Point<int> canvasPoint);

    juce::ValueTree contents;

private:

    struct PasteLayout;

    void insertClipboardNodes (const PasteLayout& layout, juce::Point<int> offset, JuceKit::Edit edit) const;
    void connectClipboardNodes(const PasteLayout& layout, JuceKit::Edit edit) const;
    void restoreDanglingArrows(const PasteLayout& layout, JuceKit::Edit edit) const;

    void addRootTraversals(juce::ValueTree node, int originalRootId, JuceKit::Edit edit) const;

    bool wasChordMember      (const juce::ValueTree& source) const;
    bool hasParentOutsideCopy(int nodeId) const;

    std::optional<int> chooseComponentHead(const PasteLayout& layout, const std::set<int>& component) const;

    PasteLayout buildPasteLayout() const;

    juce::ValueTree buildPastedNode(const juce::ValueTree& source, bool promoteToRoot, JuceKit::Edit edit) const;

    juce::Point<int> pastedCentre(const PasteLayout& layout) const;

    std::vector<int> withEncapsulatedMembers  (std::span<const int> nodeIds) const;
    std::vector<int> createPastedEncapsulators(const PasteLayout& layout, JuceKit::Edit edit) const;

    std::vector<juce::ValueTree> encapsulatorsCovering(std::span<const int> nodeIds) const;
    std::vector<juce::ValueTree> clipboardNodes       () const;
    std::vector<juce::ValueTree> pastedSources        (const PasteLayout& layout) const;

    std::map<int, std::set<int>> mapClipboardParents() const;

    std::map<int,int> allocatePastedIds   (const PasteLayout& layout) const;
    std::map<int,int> resolvePastedRootIds(const PasteLayout& layout) const;

    std::set<int> findDiscardedOrphans(const std::map<int, std::set<int>>& parentsOf) const;
    std::set<int> findOrphansToPromote(const PasteLayout& layout) const;
    std::set<int> findRootlessHeads   (const PasteLayout& layout) const;
    std::set<int> findUnreachedNodes  (const PasteLayout& layout) const;

    struct PasteLayout
    {
        std::map<int, std::set<int>> parentsOf;
        std::map<int,int>            idMap;
        std::map<int,int>            rootIdOf;

        std::set<int> discarded;
        std::set<int> promotedToRoot;
    };

    GraphState&        graphState;
    juce::UndoManager& undoManager;

    std::set<int>                  copiedChordMemberIds;
    std::set<int>                  copiedIdsWithParentOutside;
    std::map<int, juce::ValueTree> copiedRootTraversals;
};
