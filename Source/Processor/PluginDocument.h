#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/TraversalRuleState.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/RecentPatches.h"
#include "Processor/Document/UnsavedChanges.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

/*
    The saved document of the plugin: the graph, its traversals, the traversal rules, colour
    presets, canvas settings and the patch's name and file, which a save writes as one tree,
    together with the ornament libraries (kept in files of their own), the undo histories for the
    graph and for ornaments, and the record of unsaved changes. It sets up a new document with a
    fresh "Untitled" patch, a default rule and the canvas defaults, builds the tree a save writes,
    and restores the document from a loaded one, which may be a full saved state or an older bare
    graph. It also knows the folders that patches and ornament libraries are kept in, under the
    user's Music folder.

    The processor owns it, and it is used on the message thread.
*/

class PluginDocument
{
public:

    PluginDocument();

    juce::ValueTree createState(const juce::ValueTree& parameters) const;

    [[nodiscard]] juce::File claimUntitledPatch() const;

    void restore(const juce::ValueTree& restoredTree);

    static constexpr int schemaVersion = 1;

    juce::UndoManager undoManager;
    juce::UndoManager ornamentUndoManager;

    GraphState         graphState;
    TraversalRuleState traversalRuleState;

    OrnamentLibraries ornamentLibraries;
    RecentPatches     recentPatches;

    juce::ValueTree colourPresets  { ArsNovaUI::InterfaceIdentifiers::ColourPresets };
    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };
    juce::ValueTree patch          { ValueTreeIdentifiers::Patch };

    UnsavedChanges unsavedChanges;

    juce::File userFolder;
    juce::File patchFolder;
};
