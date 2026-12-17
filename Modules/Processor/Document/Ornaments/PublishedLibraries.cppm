module;

#include <map>
#include <memory>
#include <vector>

export module SequenceTree.Processor:PublishedLibraries;

import SequenceTree.Libraries;

import :ValueTreeIdentifiers;

/*
    PublishedLibraries manages the ornament files shared by plugin instances. Each library
    occupies a folder on disk. OrnamentLibraries holds the copies edited within one patch.

    PublishedLibraries::publish writes the selected ornament to disk and records which version the
    patch published. PublishedLibraries::rescan finds changes made by other instances.
*/

export class PublishedLibraries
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
