export module SequenceTree.Processor:TraversalRuleState;

import "Libraries/JuceProcessor.h";
import std;

/*
    TraversalRuleState stores the patch's Luau rules and their folder hierarchy.
    TraversalRulesWindow edits the rules. ActiveRulePublisher compiles the rule identified by
    activeRuleId for playback.

    Removing the active rule selects a replacement. Removing a folder preserves the active rule by
    moving it outside the folder.

    PluginDocument owns the TraversalRuleState. It is read and changed on the message thread.
*/

export class TraversalRuleState {

public:

    TraversalRuleState();

    juce::ValueTree addRule  (int folderId, juce::UndoManager* undoManager);
    juce::ValueTree addFolder(int parentFolderId, juce::UndoManager* undoManager);

    void removeRule  (int ruleId, juce::UndoManager* undoManager);
    void removeFolder(int folderId, juce::UndoManager* undoManager);

    void setRuleSource(int ruleId, const juce::String& source, juce::UndoManager* undoManager);
    void setRuleName  (int ruleId, const juce::String& name, juce::UndoManager* undoManager);
    void setFolderName(int folderId, const juce::String& name, juce::UndoManager* undoManager);

    void moveRule  (int ruleId, int folderId, std::optional<int> beforeRuleId, juce::UndoManager* undoManager);
    void moveFolder(int folderId, int parentFolderId, std::optional<int> beforeFolderId, juce::UndoManager* undoManager);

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
