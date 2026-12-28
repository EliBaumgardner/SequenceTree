export module SequenceTree.Processor:WorkspaceManifest;

import "JuceKit/JuceProcessor.h";
import std;

import :TraversalRuleState;
import :WorkspaceFiles;
import :WorkspacePaths;

/*
    WorkspaceManifest records which script files SequenceTree last wrote or imported and which
    rules they belong to. On reopening the patch, the workspace compares each file with that
    record to distinguish its own output from changes made while the patch was closed. An entry
    whose text was written outside and that no save holds is not counted as its own output, so
    reopening the patch reads that file in again instead of overwriting it.
*/

class WorkspaceManifest
{
public:

    WorkspaceManifest(const juce::File& directory, const WorkspaceFiles& files, const TraversalRuleState& traversalRuleState, const juce::ValueTree& patch);

    bool write(const WrittenRules& written) const;

    WrittenRules read() const;

private:

    const juce::File&         directory;
    const WorkspaceFiles&     files;
    const TraversalRuleState& traversalRuleState;
    const juce::ValueTree&    patch;
};
