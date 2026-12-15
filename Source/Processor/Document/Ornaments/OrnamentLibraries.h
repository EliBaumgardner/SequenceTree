#pragma once

#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

/*
    The patch's own ornaments, grouped into libraries and saved with the patch. An ornament is a
    short figure played in place of one note: a chain of notes, one of them the host standing for
    the note itself, each with a pitch offset and velocity, the arrows between them dividing the
    note's length, and a drawn symbol shown where it is applied. Playback plays each ornament as it
    is edited, once its figure is complete.

    A new patch has no libraries. A whole library, or one ornament from it, is added from the
    libraries saved on disk, and each ornament taken from disk keeps a copy of the disk version,
    which tells an ornament the patch edited from one it did not. Adding a library again takes the
    disk version of every ornament the patch has not edited and of any ornament new to it, and keeps
    the ones it edited. Removing a library or an ornament removes it from the patch only. It also
    holds which ornament is being edited: an ornament added when none is chosen becomes the chosen
    one, and removing the chosen one moves the choice to the first that is left.

    PluginDocument owns it; the ornament window edits it, the ornament tool picks from it, and the
    audio model reads the figures.
*/

class OrnamentLibraries : public juce::ValueTree::Listener
{
public:

    OrnamentLibraries();
    ~OrnamentLibraries() override;

    void replaceState(const juce::ValueTree& restoredLibraries);
    void addPublished(const juce::ValueTree& publishedLibrary, const juce::ValueTree& publishedOrnament, juce::UndoManager* undoManager);

    void removeLibrary (const juce::String& libraryUid, juce::UndoManager* undoManager);
    void removeOrnament(const juce::String& uid, juce::UndoManager* undoManager);

    juce::ValueTree addLibrary(const juce::String& name, juce::UndoManager* undoManager);

    juce::ValueTree addOrnament      (juce::ValueTree library, juce::UndoManager* undoManager);
    juce::ValueTree duplicateOrnament(const juce::String& uid, juce::UndoManager* undoManager);
    juce::ValueTree findOrnament     (const juce::String& uid) const;

    juce::ValueTree libraries { ValueTreeIdentifiers::OrnamentLibraries };

    juce::CachedValue<juce::String> activeOrnamentUid;

private:

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void mergePublishedOrnaments(std::vector<juce::ValueTree>& takenOrnaments, juce::UndoManager* undoManager, juce::ValueTree& library);
};
