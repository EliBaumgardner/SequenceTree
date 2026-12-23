export module SequenceTree.Processor:PluginDocument;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :Clipboard;
import :GraphState;
import :OrnamentLibraries;
import :ProjectWorkspaceSync;
import :PublishedLibraries;
import :RecentPatches;
import :StateCopy;
import :TraversalRuleState;
import :UnsavedChanges;
import :ValueTreeIdentifiers;

/*
    PluginDocument owns the editable state of a SequenceTree patch on the message thread.
    SequenceTreeAudioProcessor keeps the document alive when the editor closes, so the graph,
    traversal rules, ornament libraries and undo histories remain available when the editor
    reopens.

    PluginDocument::createState collects the data needed to save a patch. PluginDocument::restore
    rebuilds the document from that saved state and can also load an older patch containing only a
    graph. It clears both undo histories, because their steps belong to the document it replaced.
*/

export struct LegacyArrowAxis
{
    const juce::Identifier& binding;
    const juce::Identifier& multiplier;
    const juce::Identifier& milliseconds;
    const juce::Identifier& semitones;
};

export class PluginDocument : private juce::ValueTree::Listener
{
public:

    PluginDocument();
    ~PluginDocument() override;

    juce::ValueTree createState(const juce::ValueTree& parameters) const;

    [[nodiscard]] juce::File claimUntitledPatch() const;

    [[nodiscard]] bool isOpenElsewhere(const juce::File& patchFile) const;

    void restore(const juce::ValueTree& restoredTree);

    static constexpr int schemaVersion = 2;

    static constexpr int firstSchemaWithSpaceValues = 2;

    juce::UndoManager undoManager;
    juce::UndoManager ornamentUndoManager;

    GraphState         graphState;
    TraversalRuleState traversalRuleState;

    Clipboard clipboard { graphState, undoManager };

    OrnamentLibraries  ornamentLibraries;
    PublishedLibraries publishedLibraries;

    RecentPatches recentPatches;

    juce::ValueTree colourPresets  { KitUI::InterfaceIdentifiers::ColourPresets };
    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };
    juce::ValueTree patch          { ValueTreeIdentifiers::Patch };

    UnsavedChanges unsavedChanges;

    StateCopy stateCopy;

    static juce::File musicFolder;
    static juce::File applicationSupport;

    juce::File userFolder  { musicFolder.getChildFile(JucePlugin_Name) };
    juce::File patchFolder { userFolder.getChildFile("Patches") };

    ProjectWorkspaceSync workspaceSync { traversalRuleState, undoManager, patch, userFolder };

private:

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    void restorePatchFile(const juce::ValueTree& restoredPatch);

    void startUntitledPatch();
    void watchForChanges   ();

    static constexpr std::size_t savedTreeCount = 7;

    const std::array<std::reference_wrapper<juce::ValueTree>, savedTreeCount> savedTrees {
        graphState.nodeMap, graphState.traversals.map, traversalRuleState.rules, traversalRuleState.folders,
        colourPresets, canvasSettings, ornamentLibraries.libraries
    };

    static juce::CriticalSection claimLock;

    static std::map<const PluginDocument*, juce::File> destinations;
};
