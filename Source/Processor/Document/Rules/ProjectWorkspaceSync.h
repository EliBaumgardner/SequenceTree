#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include "TraversalRuleState.h"

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

/*
    A folder on disk that mirrors the patch's traversal rules, so a command-line tool such as
    Claude Code, run in the rules window's terminal, can read and edit them as files. Each rule is
    a .luau file under rules/, in folders named like the rules window's folders, beside a
    manifest of which file holds which rule and which rule is playing, and a CLAUDE.md that tells
    such a tool what the folder is and how the scripting language works. The rules window's drawer
    gives it the current problems and Console lines to write under .sequencetree/.

    Nothing is written until the folder is first opened. From then on it keeps both sides in step
    on the message thread: a change in the app is written out once edits pause, and the folder is
    read twice a second, so an edited file changes its rule, a new file adds a rule, a renamed or
    moved file renames or moves its rule, and a deleted one removes its rule, each as a step the
    user can undo. Only files whose time or size changed are read again. The last rule is never
    removed, and when the rules folder or every file in it is gone the folder is written out again
    rather than emptying the patch. It remembers what it last wrote or read for each file, and a
    write that fails is not remembered and is tried again, so its own writes are never read back as
    edits and a failed one never undoes the user's work. Two files whose names differ only in case
    are kept apart, as the disk may not tell them apart.

    A saved patch keeps its folder beside the patch file, unless another plugin instance already
    holds that folder; an unsaved patch, or that second instance, keeps a folder of this instance's
    own in the user folder, named after the patch, which is removed when the instance closes. Saving
    or renaming the patch moves the folder and removes the one left in the user folder.

    PluginDocument owns it, the rules window's drawer opens it when its terminal starts, and the
    processor tells it when a save has written the patch file.

*/

class ProjectWorkspaceSync : private juce::ValueTree::Listener,
                             private juce::Timer
{
public:

    ProjectWorkspaceSync(TraversalRuleState& ruleState, juce::UndoManager& undo, juce::ValueTree patchTree, juce::File userFolder);
    ~ProjectWorkspaceSync() override;

    void open        ();
    void relocate    ();
    void writeRules  ();
    void readRules   ();
    void writeReports(const juce::var& diagnostics, const juce::StringArray& consoleLines);

    juce::String relativePathOf(int ruleId) const;

    std::vector<std::pair<std::string, std::string>> environment() const;

    struct WrittenRule
    {
        int ruleId = -1;

        juce::String source;
    };

    struct FoundRule
    {
        juce::String path;
        juce::String source;

        juce::Time modified;

        juce::int64 size = 0;
    };

    static constexpr int writeDelayMs   = 300;
    static constexpr int readIntervalMs = 500;
    static constexpr int tickMs         = 100;
    static constexpr int rootFolderId   = 0;
    static constexpr int lastPosition   = -1;

    static constexpr const char* rulesFolderName   = "rules";
    static constexpr const char* reportsFolderName = ".sequencetree";
    static constexpr const char* workspacesName    = "Workspaces";
    static constexpr const char* untitledName      = "Untitled";
    static constexpr const char* ruleExtension     = ".luau";
    static constexpr const char* folderExtension   = ".workspace";
    static constexpr const char* manifestName      = "manifest.json";
    static constexpr const char* guideName         = "CLAUDE.md";
    static constexpr const char* diagnosticsName   = "diagnostics.json";
    static constexpr const char* consoleName       = "console.log";

    std::function<void(const juce::String&)> onExternalChange;
    std::function<void()>                    onDirectoryChanged;

    juce::File directory;

    bool opened = false;

private:

    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;

    void timerCallback() override;

    void project          ();
    void claimDirectory   (const juce::File& chosen);
    bool writeManifest() const;
    bool writeGuide   () const;

    bool isRuleFile(const juce::File& file) const;
    void applyEdit        (const FoundRule& found, const WrittenRule& written);

    void compareFoundRules(const std::vector<FoundRule>& foundRules, std::map<juce::String, WrittenRule>& lostRules, std::vector<FoundRule>& newRules);
    void addFoundRule     (const FoundRule& found);
    void renameFoundRule  (const FoundRule& found, const juce::String& lostPath, int ruleId);

    void matchNewRules    (const std::vector<FoundRule>& newRules, std::map<juce::String, WrittenRule>& lostRules);
    void removeLostRule   (const juce::String& path, int ruleId);

    bool writeRuleFiles(const std::map<juce::String, WrittenRule>& projected, std::map<juce::String, WrittenRule>& recorded) const;
    bool writeRuleFile (const juce::String& path, const juce::String& source) const;

    std::map<juce::String, WrittenRule> projectRules() const;
    std::vector<FoundRule> findRules();

    juce::File chooseDirectory() const;

    int folderForPath(const juce::String& path);

    juce::String ruleName(int ruleId) const;

    struct Claims
    {
        juce::StringArray directories;

        juce::CriticalSection lock;
    };

    static inline Claims claims;

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    juce::ValueTree patch;

    juce::File userFolder;

    juce::String instanceId;

    std::map<juce::String, WrittenRule> writtenRules;
    std::map<juce::String, FoundRule>   readCache;

    juce::uint32 lastChangeMs = 0;
    juce::uint32 lastReadMs   = 0;

    std::unique_ptr<juce::InterProcessLock> workspaceLock;

    bool writePending = false;
    bool writeFailed  = false;
};
