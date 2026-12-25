export module SequenceTree.Processor:TraversalRuleState;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    TraversalRuleState stores the patch's Luau scripts and their folder hierarchy. It tracks the
    rule selected for playback by its identity so a rename or move leaves the same rule in
    control. If the user deletes a folder containing that rule, the rule moves to the parent
    folder before the other contents are removed.
*/

export class TraversalRuleState {

public:

    TraversalRuleState();

    juce::ValueTree addRule  (int folderId, JuceKit::Edit edit);
    juce::ValueTree addFolder(int parentFolderId, JuceKit::Edit edit);

    void removeRule  (int ruleId, JuceKit::Edit edit);
    void removeFolder(int folderId, JuceKit::Edit edit);

    void setRuleSource(int ruleId, const juce::String& source, JuceKit::Edit edit);
    void setRuleName  (int ruleId, const juce::String& name, JuceKit::Edit edit);
    void setFolderName(int folderId, const juce::String& name, JuceKit::Edit edit);

    void moveRule  (int ruleId, int folderId, std::optional<int> beforeRuleId, JuceKit::Edit edit);
    void moveFolder(int folderId, int parentFolderId, std::optional<int> beforeFolderId, JuceKit::Edit edit);

    void ensureDefaultRule ();
    void replaceState(const juce::ValueTree& restoredRules, const juce::ValueTree& restoredFolders);

    bool isInsideFolder(int folderId, int ancestorId) const;

    int folderOfRule    (int ruleId) const;
    int parentOfFolder  (int folderId) const;
    int countRulesInside(int folderId) const;

    juce::String activeRuleSource() const;

    juce::StringArray pathOf(int ruleId) const;

    juce::ValueTree rules;
    juce::ValueTree folders;

    juce::CachedValue<int> activeRuleId;

private:

    int ruleIdIncrement   = 0;
    int folderIdIncrement = 0;
};
