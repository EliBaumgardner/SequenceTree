export module SequenceTree.Processor:WorkspaceFiles;

import "JuceKit/JuceProcessor.h";
import std;

import :WorkspacePaths;

/*
    WorkspaceFiles reads and writes the patch's scripts on disk. Before replacing a file it checks
    for changes since the last version SequenceTree wrote or imported. An unexpected change stays
    on disk for the next import so a save from another editor cannot be silently overwritten.
*/

class WorkspaceFiles
{
public:

    struct FoundRule;

    WorkspaceFiles(const juce::File& directory, const WorkspacePaths& paths);

    void removeWritten(const juce::File& folder, const WrittenRules& written) const;

    bool writeRules  (const WrittenRules& projected, const WrittenRules& written, WrittenRules& recorded);
    bool writeGuide  () const;
    bool writeReports(const juce::String& diagnosticsText, const juce::String& consoleText) const;
    bool isRuleFile  (const juce::File& file) const;

    std::vector<FoundRule> findRules(const WrittenRules& written);

    static bool writeText(const juce::File& file, const juce::String& text);

    static juce::Time modificationTime(const juce::File& file);

    struct FoundRule
    {
        juce::String path;
        juce::String source;

        juce::Time modified;

        juce::int64 size = 0;
    };

    static constexpr const char* reportsFolderName = ".sequencetree";
    static constexpr const char* manifestName      = "manifest.json";
    static constexpr const char* guideName         = "CLAUDE.md";
    static constexpr const char* diagnosticsName   = "diagnostics.json";
    static constexpr const char* consoleName       = "console.log";

    std::map<juce::String, FoundRule> readCache;

private:

    enum class FileWrite { Written, KeptEdit, Failed };

    bool removeUnprojected(const WrittenRules& projected, const WrittenRules& written, WrittenRules& recorded) const;

    FileWrite writeRule(const juce::String& path, const juce::String& source, const juce::String& baseline);

    const juce::File&     directory;
    const WorkspacePaths& paths;
};
