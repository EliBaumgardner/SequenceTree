export module SequenceTree.Processor:PluginDocument;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :Clipboard;
import :GraphState;
import :OrnamentLibraries;
import :ProjectWorkspaceSync;
import :PublishedLibraries;
import :StateJson;
import :TraversalRuleState;
import :ValueTreeIdentifiers;

/*
    PluginDocument holds the editable patch for the lifetime of the processor. It saves and
    restores the graph, rules, ornaments and settings together. The graph, the rules and the
    ornaments each have an undo history of their own, so undo on the canvas never removes a rule
    or its text. Loading another patch clears all three so an old action cannot change an
    unrelated note or phrase in the new patch.
*/

export class PluginDocument
{
public:

    PluginDocument();

    juce::ValueTree createState(const juce::ValueTree& parameters) const;

    void restore(const juce::ValueTree& restoredTree);

    static constexpr int schemaVersion = 2;

    static constexpr int firstSchemaWithSpaceValues = 2;

    juce::UndoManager undoManager;
    juce::UndoManager ruleUndoManager;
    juce::UndoManager ornamentUndoManager;

    GraphState         graphState;
    TraversalRuleState traversalRuleState;

    Clipboard clipboard { graphState, undoManager };

    OrnamentLibraries  ornamentLibraries;
    PublishedLibraries publishedLibraries;

    juce::ValueTree colourPresets  { JuceKit::InterfaceIdentifiers::ColourPresets };
    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };

    JuceKit::PatchFiles patchFiles { JucePlugin_Name, StateJson::patchExtension, JuceKit::PatchFiles::SharedFiles::Refused };

    JuceKit::StateCopy stateCopy;

    ProjectWorkspaceSync workspaceSync { traversalRuleState, ruleUndoManager, patchFiles.patch, patchFiles.userFolder };

private:

    static constexpr std::size_t savedTreeCount = 7;

    const std::array<std::reference_wrapper<juce::ValueTree>, savedTreeCount> savedTrees {
        graphState.nodeMap, graphState.traversals.map, traversalRuleState.rules, traversalRuleState.folders,
        colourPresets, canvasSettings, ornamentLibraries.libraries
    };

    std::deque<JuceKit::TreeWatcher> changeWatchers;
};
