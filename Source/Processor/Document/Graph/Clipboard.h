#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

#include <map>
#include <set>
#include <span>
#include <vector>

/*
    The copy-and-paste buffer for nodes. Copying records the chosen nodes with their notes and
    arrows, and any group whose members were all copied. Pasting is most of the work: each node gets
    a new id, its arrows are reconnected to the new ids and it keeps its own colour, a node none of
    whose parents was copied becomes a root (or is left out when it cannot be one or was part of a
    chord), copied nodes that no root reaches get one of their own or are left out when none of them
    can be one, and groups are rebuilt around their new members. A paste is centred on a point and
    is one undo step.

    PluginDocument owns it, so a copy outlives the editor window, and SelectionGestures copies and
    pastes through it. It works on the graph only, never on the canvas.
*/

class GraphState;

class Clipboard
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

    void insertClipboardNodes (const PasteLayout& layout, juce::Point<int> offset) const;
    void connectClipboardNodes(const PasteLayout& layout) const;
    void restoreDanglingArrows(const PasteLayout& layout) const;

    void addRootTraversals(juce::ValueTree node, int originalRootId) const;

    bool wasChordMember      (const juce::ValueTree& source) const;
    bool hasParentOutsideCopy(int nodeId) const;

    int chooseComponentHead(const PasteLayout& layout, const std::set<int>& component) const;

    PasteLayout buildPasteLayout() const;

    juce::ValueTree buildPastedNode(const juce::ValueTree& source, bool promoteToRoot) const;

    juce::Point<int> pastedCentre(const PasteLayout& layout) const;

    std::vector<int> withEncapsulatedMembers  (std::span<const int> nodeIds) const;
    std::vector<int> createPastedEncapsulators(const PasteLayout& layout) const;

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
