export module SequenceTree.Processor:PublishedLibraries;

import "JuceKit/JuceProcessor.h";
import std;

import :ValueTreeIdentifiers;

/*
    PublishedLibraries manages the ornament collections on disk that patches can share. Publishing
    saves the phrase, name and symbol together and records that version in the current patch.
    Other patches continue to use their own copies until the user imports the library again. A
    patch can ask whether the library holds another version of an ornament than the one it last
    published or took, so the panel can ask before a version published elsewhere is replaced.
*/

export class PublishedLibraries
{
public:

    void load                 (const juce::File& libraryFolder);
    void importLegacyLibraries(const juce::File& legacyFolder);
    void rescan ();

    bool publish          (juce::ValueTree ornament);
    bool holdsOtherVersion(const juce::ValueTree& ornament);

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

    bool saveLibraryInfo    (const juce::ValueTree& library, LibraryFolder& libraryFolder);
    bool saveImportedLibrary(const juce::ValueTree& library);

    static bool                                       saveOrnamentFile    (const juce::ValueTree& ornament, int index, LibraryFolder& libraryFolder);
    static void                                       takePublishedFigures(const juce::ValueTree& library);
    static juce::Time                                 newestChange        (const juce::File& directory);
    [[nodiscard]] static juce::ValueTree              readLibraryFolder   (const juce::File& directory, LibraryFolder& libraryFolder);
    static juce::ValueTree                            readLibraryFile     (const juce::File& file);
    [[nodiscard]] static std::vector<juce::ValueTree> readOrnamentFiles   (const juce::Array<juce::File>& fileList, LibraryFolder& libraryFolder);

    std::unique_ptr<juce::PropertiesFile> settings;
};
