export module SequenceTree.Processor:WorkspacePaths;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :TraversalRuleState;

/*
    WorkspacePaths maps the patch's rule folders and script names to paths on disk and matches
    imported files back to the patch. It assigns distinct paths even when two names differ only in
    capitalisation, so both scripts survive on a case-insensitive disk. A WrittenRule is the text
    last written to or read from one rule's file, and says whether that text was written outside
    SequenceTree and no save of the patch holds it yet.
*/

enum class TextOrigin { SequenceTree, Outside };

struct WrittenRule
{
    int ruleId = TraversalInfo::noActiveRuleId;

    juce::String source;

    TextOrigin origin = TextOrigin::SequenceTree;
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
