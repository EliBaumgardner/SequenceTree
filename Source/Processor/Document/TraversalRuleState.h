#pragma once

#include <juce_data_structures/juce_data_structures.h>

/*
    The store of traversal rule scripts. A rule is a script that chooses which child a traversal
    moves to next. Rules sit in nested folders in the order the user arranged them, and one of them
    is the rule playback uses. It adds, renames, edits, moves and removes rules and folders while
    keeping one rule playing: removing the playing rule makes another play, and removing a folder
    moves the playing rule out of it rather than deleting it. It can also make sure at least one
    rule exists.

    The processor owns it and saves it beside the graph; the rules window edits it, and
    AudioSnapshotPublisher compiles the playing rule for the audio thread.
*/

class TraversalRuleState {

public:

    TraversalRuleState();

    juce::ValueTree addRule  (int folderId, juce::UndoManager* undoManager);
    juce::ValueTree addFolder(int parentFolderId, juce::UndoManager* undoManager);

    void removeRule  (int ruleId, juce::UndoManager* undoManager);
    void removeFolder(int folderId, juce::UndoManager* undoManager);

    void setRuleSource(int ruleId, const juce::String& source, juce::UndoManager* undoManager);
    void setRuleName  (int ruleId, const juce::String& name, juce::UndoManager* undoManager);
    void setFolderName(int folderId, const juce::String& name, juce::UndoManager* undoManager);

    void moveRule  (int ruleId, int folderId, int beforeRuleId, juce::UndoManager* undoManager);
    void moveFolder(int folderId, int parentFolderId, int beforeFolderId, juce::UndoManager* undoManager);

    void ensureDefaultRule ();
    void replaceState(const juce::ValueTree& restoredRules, const juce::ValueTree& restoredFolders);

    bool isInsideFolder(int folderId, int ancestorId) const;

    int folderOfRule    (int ruleId) const;
    int parentOfFolder  (int folderId) const;
    int countRulesInside(int folderId) const;

    juce::String activeRuleSource() const;

    juce::StringArray pathOf(int ruleId) const;

    static constexpr int noActiveRuleId = -1;

    juce::ValueTree rules;
    juce::ValueTree folders;

    juce::CachedValue<int> activeRuleId;

private:

    int ruleIdIncrement   = 0;
    int folderIdIncrement = 0;
};
