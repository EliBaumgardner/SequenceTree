export module SequenceTree.Processor:OrnamentLibraries;

import "Libraries/JuceProcessor.h";
import std;

import :ValueTreeIdentifiers;

/*
    OrnamentLibraries stores the patch's editable copies of ornaments and records which ornament
    the user has selected. OrnamentWindow edits these copies and RTGraphConverter turns completed
    figures into playback data.

    OrnamentLibraries::addPublished can refresh a library from disk while keeping changes made in
    the patch. Removing an ornament from the patch leaves the published file in place.

    PluginDocument owns the OrnamentLibraries. They are read and changed on the message thread.
*/

export class OrnamentLibraries : public juce::ValueTree::Listener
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
