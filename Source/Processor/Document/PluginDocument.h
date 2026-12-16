#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Processor/Document/Graph/Clipboard.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Rules/TraversalRuleState.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/PublishedLibraries.h"
#include "Processor/Document/Rules/ProjectWorkspaceSync.h"
#include "RecentPatches.h"
#include <map>
#include "StateCopy.h"
#include "UnsavedChanges.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

/*
    PluginDocument owns the editable state of a SequenceTree patch on the message thread.
    SequenceTreeAudioProcessor keeps the document alive when the editor closes, so the graph,
    traversal rules, ornament libraries and undo histories remain available when the editor
    reopens.

    PluginDocument::createState collects the data needed to save a patch. PluginDocument::restore
    rebuilds the document from that saved state and can also load an older patch containing only a
    graph.
*/

class PluginDocument : private juce::ValueTree::Listener
{
public:

    PluginDocument();
    ~PluginDocument() override;

    juce::ValueTree createState(const juce::ValueTree& parameters) const;

    [[nodiscard]] juce::File claimUntitledPatch() const;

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

    juce::ValueTree colourPresets  { ArsNovaUI::InterfaceIdentifiers::ColourPresets };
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

    static juce::CriticalSection claimLock;

    static std::map<const PluginDocument*, juce::File> destinations;
};
