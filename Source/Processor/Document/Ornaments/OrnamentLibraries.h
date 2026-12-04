#pragma once

#include "Processor/Document/ValueTreeIdentifiers.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include <limits>
#include <map>
#include <memory>
#include <set>
#include <vector>

/*
    The store of ornaments, grouped into libraries, and the files they are saved in. An ornament is
    a short figure played in place of one note: a chain of notes, one of them the host standing for
    the note itself, each with a pitch offset and velocity, the arrows between them dividing the
    note's length, and a drawn symbol shown where it is applied. Each keeps an editable draft and a
    separate published copy, and playback only ever uses the published copy.

    Each library is a folder with one file per ornament, saved half a second after its last change
    and rescanned for changes made on disk. The processor owns it; the ornament window edits it, the
    ornament tool picks from it, and the audio model reads the published figures.
*/

class OrnamentLibraries : public juce::ValueTree::Listener, private juce::Timer
{
public:

    OrnamentLibraries();
    ~OrnamentLibraries() override;

    void load                 (const juce::File& libraryFolder);
    void importLegacyLibraries(const juce::File& legacyFolder);
    void rescan               (juce::UndoManager& undoManager);

    void removeLibrary (const juce::String& libraryUid, juce::UndoManager& undoManager);
    void removeOrnament(const juce::String& uid, juce::UndoManager* undoManager);

    void timerCallback() override;

    juce::ValueTree addLibrary   (const juce::String& name, juce::UndoManager* undoManager);
    juce::ValueTree importLibrary(const juce::File& source);

    juce::ValueTree addOrnament      (juce::ValueTree library, juce::UndoManager* undoManager);
    juce::ValueTree duplicateOrnament(const juce::String& uid, juce::UndoManager* undoManager);
    juce::ValueTree findOrnament     (const juce::String& uid) const;

    struct OrnamentFile
    {
        juce::String fileName;
        juce::String savedName;
    };

    struct LibraryFolder
    {
        juce::File                           folder;
        juce::Time                           savedAt;
        juce::String                         savedName;
        std::map<juce::String, OrnamentFile> ornamentFiles;
    };

    static constexpr const char* libraryInfoFileName = "Library.ornamentlibrary";
    static constexpr const char* ornamentExtension   = ".ornament";

    juce::ValueTree libraries { ValueTreeIdentifiers::OrnamentLibraries };
    juce::File      folder;

    juce::CachedValue<juce::String> activeOrnamentUid;

    std::map<juce::String, LibraryFolder> libraryFolders;

private:

    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    void markLibraryChanged(juce::ValueTree tree);
    void saveLibrary       (const juce::ValueTree& library, LibraryFolder& libraryFolder);

    void ensureActiveOrnament();

    static juce::Time                    newestChange     (const juce::File& directory);
    [[nodiscard]] static juce::ValueTree readLibraryFolder(const juce::File& directory, LibraryFolder& libraryFolder);
    static juce::ValueTree               readLibraryFile  (const juce::File& file);

    static constexpr int saveDelayMs = 500;

    std::set<juce::String> changedLibraryUids;

    std::unique_ptr<juce::PropertiesFile> settings;
};
