export module SequenceTree.Processor:WorkspaceManifest;

import "Libraries/JuceProcessor.h";
import std;

import :TraversalRuleState;
import :WorkspaceFiles;
import :WorkspacePaths;

/*
    WorkspaceManifest keeps manifest.json in a patch's workspace. The file names the patch, the
    rule that is playing and every rule with its id, its file and a hash of the text SequenceTree
    wrote there.

    ProjectWorkspaceSync writes the manifest after each change. When a workspace opens again,
    WorkspaceManifest::read returns the rule files that still match their hash. A file that is
    missing from that result was edited or added while the patch was closed, so
    ProjectWorkspaceSync reads its text into the patch.

    Everything here runs on the message thread.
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
