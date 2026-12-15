#pragma once

#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

#include <juce_data_structures/juce_data_structures.h>

#include <map>
#include <memory>

/*
    The ornament libraries saved on disk, which a patch adds its libraries and ornaments from. Each
    library is a folder in the user's ornament folder holding one file per ornament, and every
    instance of the plugin reads the same folders. The disk changes only when an ornament is
    published or a library imported: publishing writes the patch's copy of one ornament into its
    library's folder, making the folder when the library was started in the patch and renaming it
    when the library was renamed, and records on the patch's copy what was published. A rescan,
    run before each publish and whenever the libraries are offered, rereads the folders another
    instance changed. Files written by older versions, which kept an unpublished draft beside the
    published figure, are read as their published figure.

    PluginDocument owns it, and it is used on the message thread.
*/

class PublishedLibraries
{
public:

    void load                 (const juce::File& libraryFolder);
    void importLegacyLibraries(const juce::File& legacyFolder);
    void rescan ();

    bool publish(juce::ValueTree ornament);

    juce::ValueTree importLibrary(const juce::File& source);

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

    std::map<juce::String, LibraryFolder> libraryFolders;

private:

    bool saveLibraryInfo(const juce::ValueTree& library, LibraryFolder& libraryFolder);

    static bool                                       saveOrnamentFile    (const juce::ValueTree& ornament, int index, LibraryFolder& libraryFolder);
    static void                                       takePublishedFigures(const juce::ValueTree& library);
    static juce::Time                                 newestChange        (const juce::File& directory);
    [[nodiscard]] static juce::ValueTree              readLibraryFolder   (const juce::File& directory, LibraryFolder& libraryFolder);
    static juce::ValueTree                            readLibraryFile     (const juce::File& file);
    [[nodiscard]] static std::vector<juce::ValueTree> readOrnamentFiles   (const juce::Array<juce::File>& fileList, LibraryFolder& libraryFolder);

    std::unique_ptr<juce::PropertiesFile> settings;
};
