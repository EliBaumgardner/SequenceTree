export module SequenceTree.Processor:WorkspacePaths;

import "Libraries/JuceProcessor.h";
import std;

import :TraversalRuleState;

/*
    WorkspacePaths matches the rules and folders of a patch with the files and folders of its
    workspace. WorkspacePaths::projectRules gives every rule the path its file should have, and
    WorkspacePaths::folderForPath finds the rule folder a file on disk belongs to, adding the ones
    the patch does not have yet.

    A disk may ignore letter case, so a name read from it can be spelled differently from the one
    SequenceTree wrote. WorkspacePaths::isSameFile is the one place that decides: two paths are the
    same when they are spelled the same or when the disk says they are one file or folder.
    Everything that compares a path from the disk with one from the patch goes through it, so
    renaming "Bass" to "bass" never makes a second folder or deletes the renamed file.

    ProjectWorkspaceSync owns the WorkspacePaths and uses it on the message thread.
*/

struct WrittenRule
{
    int ruleId = -1;

    juce::String source;
};

using WrittenRules = std::map<juce::String, WrittenRule>;

class WorkspacePaths
{
public:

    WorkspacePaths(const juce::File& directory, TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager);

    WrittenRules projectRules() const;

    juce::String writtenPathOf(const juce::File& file, const WrittenRules& written) const;

    int folderForPath(const juce::String& path);

    static bool isSameFile(const juce::File& first, const juce::File& second);

    static juce::String diskNameOf(const juce::String& name);

    static constexpr int rootFolderId = 0;

    static constexpr const char* rulesFolderName = "rules";
    static constexpr const char* ruleExtension   = ".luau";

private:

    [[nodiscard]] std::optional<int> folderShownAs(const juce::File& folderOnDisk, int parentId) const;

    const juce::File& directory;

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;
};
