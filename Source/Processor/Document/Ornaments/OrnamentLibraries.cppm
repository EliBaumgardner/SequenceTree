export module SequenceTree.Processor:OrnamentLibraries;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

import :ValueTreeIdentifiers;

/*
    OrnamentLibraries keeps a copy of each imported ornament in the patch so the music can play
    without the original library files. Reimporting a collection updates phrases that still match
    the previous import and keeps any versions the user has changed locally.
*/

export class OrnamentLibraries : public juce::ValueTree::Listener
{
public:

    OrnamentLibraries();

    void replaceState(const juce::ValueTree& restoredLibraries);
    void addPublished(const juce::ValueTree& publishedLibrary, const juce::ValueTree& publishedOrnament, JuceKit::Edit edit);

    void removeLibrary (const juce::String& libraryUid, JuceKit::Edit edit);
    void removeOrnament(const juce::String& uid, JuceKit::Edit edit);

    juce::ValueTree addLibrary(const juce::String& name, JuceKit::Edit edit);

    juce::ValueTree addOrnament      (juce::ValueTree library, JuceKit::Edit edit);
    juce::ValueTree duplicateOrnament(const juce::String& uid, JuceKit::Edit edit);
    juce::ValueTree findOrnament     (const juce::String& uid) const;

    juce::ValueTree libraries { ValueTreeIdentifiers::OrnamentLibraries };

    juce::CachedValue<juce::String> activeOrnamentUid;

private:

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void mergePublishedOrnaments(std::vector<juce::ValueTree>& takenOrnaments, JuceKit::Edit edit, juce::ValueTree& library);

    JuceKit::TreeWatcher librariesWatcher { *this, libraries };
};
