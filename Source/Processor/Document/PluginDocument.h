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
    The saved document of the plugin: the graph, its traversals, the traversal rules, colour
    presets, canvas settings, the patch's own ornament libraries and the patch's name and file,
    which a save writes as one tree, together with the ornament libraries on disk that the patch
    adds from and publishes to, the undo histories for the graph and for ornaments, the record of
    unsaved changes, and a copy of the saved state that a host may read from another thread. It
    sets up a new document with a fresh "Untitled" patch, no ornaments, a default rule and the
    canvas defaults, builds the tree a save writes, and restores the document from a loaded one,
    which may be a full saved state or an older bare graph. A state saved before patches kept
    their ornaments gets each ornament its nodes use from the libraries on disk. It also knows the
    folders that patches and ornament libraries are kept in, under the user's Music folder. It
    owns the folder on disk that mirrors the rules for a terminal in the rules window, which stays
    unwritten until that terminal first starts. It holds the clipboard of copied nodes as well, so
    what was copied is still there to paste after the editor window is closed and opened again.

    The processor owns it, and it is used on the message thread.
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
