export module SequenceTree.Processor:WorkspaceFiles;

import "Libraries/JuceProcessor.h";
import std;

import :WorkspacePaths;

/*
    WorkspaceFiles reads and writes the files of a patch's workspace for ProjectWorkspaceSync,
    which decides when. It writes one .luau file per traversal rule, a guide to the folder and the
    reports of the rules window, and finds the rule files that are on disk.

    WorkspaceFiles::writeRules never overwrites an edit nobody has read: when a file no longer
    holds the text SequenceTree last wrote, the file stays and its old text is recorded, so
    ProjectWorkspaceSync still sees the difference and reads the edit in. Links are neither
    followed nor written, so the workspace cannot reach files outside its folder.

    Everything here runs on the message thread.
*/

class WorkspaceFiles
{
public:

    struct FoundRule;

    WorkspaceFiles(const juce::File& directory, const WorkspacePaths& paths);

    void removeWritten(const juce::File& folder, const WrittenRules& written) const;

    bool writeRules  (const WrittenRules& projected, const WrittenRules& written, WrittenRules& recorded) const;
    bool writeGuide  () const;
    bool writeReports(const juce::String& diagnosticsText, const juce::String& consoleText) const;
    bool isRuleFile  (const juce::File& file) const;

    std::vector<FoundRule> findRules(const WrittenRules& written);

    static bool writeText(const juce::File& file, const juce::String& text);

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

    FileWrite writeRule(const juce::String& path, const juce::String& source, const juce::String& baseline) const;

    const juce::File&     directory;
    const WorkspacePaths& paths;
};
