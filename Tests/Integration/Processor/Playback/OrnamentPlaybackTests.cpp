#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include "Processor/Document/StateJson.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/OrnamentFigure.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"
#include "Support/TemporaryFolder.h"
#include "Support/OrnamentFigures.h"

#include <vector>
#include <memory>
#include <cstdlib>
#include <algorithm>
#include <cmath>

static constexpr int ornamentedPitch = 72;

static std::vector<PlayedNote> playLowerGraceChain(bool ornamentsFirstNode)
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const juce::ValueTree ornament = buildLowerGrace(processor.document.ornamentLibraries, {});

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);

    juce::ValueTree first = graph.getNode(firstId);

    createChild(graph, firstId, 220, 0);

    first.getChildWithName(ValueTreeIdentifiers::MidiNotesData).getChild(0).setProperty(ValueTreeIdentifiers::MidiPitch, ornamentedPitch, nullptr);

    if (ornamentsFirstNode) {
        first.setProperty(ValueTreeIdentifiers::OrnamentUid, ornament.getProperty(ValueTreeIdentifiers::OrnamentUid), nullptr);
    }

    rebuildAndPublish(processor);

    processor.snapshots.publishScript(nullptr);

    return playProcessor(processor);
}

TEST_CASE("an ornamented node plays its figure across its own duration, and the walk keeps its rhythm", "[graph][ornament]")
{
    const std::vector<PlayedNote> plain      = playLowerGraceChain(false);
    const std::vector<PlayedNote> ornamented = playLowerGraceChain(true);

    std::vector<PlayedNote> expected;

    REQUIRE(plain.size() > 4);

    CHECK(std::ranges::count(plain, ornamentedPitch, &PlayedNote::pitch) > 1);

    for (std::size_t index = 0; index + 1 < plain.size(); ++index) {
        const PlayedNote& note = plain[index];

        const int length = plain[index + 1].sample - note.sample;

        if (note.pitch != ornamentedPitch) {
            expected.push_back(note);

            continue;
        }

        expected.push_back({ note.pitch - 1, juce::roundToInt(note.velocity * 0.7), note.sample });
        expected.push_back({ note.pitch, note.velocity, note.sample + length / 3 });
    }

    REQUIRE(ornamented.size() >= expected.size());

    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);

        CHECK(ornamented[index].pitch    == expected[index].pitch);
        CHECK(ornamented[index].velocity == expected[index].velocity);
        CHECK(std::abs(ornamented[index].sample - expected[index].sample) <= 1);
    }
}

TEST_CASE("an ornament step at velocity 0 is muted, and the figure's next step still plays", "[playback][ornament]")
{
    constexpr int playedNodeId = 1;
    constexpr int noteDuration = 1000;
    constexpr int stepOffset   = 2;
    constexpr int stepWeight   = 1;

    constexpr int mutedPercent = 0;
    constexpr int fullPercent  = 100;

    constexpr double sampleRate = 48000.0;

    const int secondStepPitch = GraphSnapshot::Note::fallbackValue + stepOffset;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;

    TraversalPool pool(1, 1);

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;

    GraphSnapshot::Node node;

    NoteScheduler::NoteTiming timing;

    NoteScheduler::NoteVoicing voicing;

    std::vector<int> noteOnPitches;

    int noteOffs = 0;

    const DispatchContext context { nodes, pool, midi, sampleRate };

    node.nodeID     = playedNodeId;
    node.ornament   = { { OrnamentInfo::NodeKind::Host, 0, mutedPercent, stepWeight }, { OrnamentInfo::NodeKind::Note, stepOffset, fullPercent, stepWeight } };
    timing.duration = noteDuration;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    scheduler.nextToExpire();

    const NoteScheduler::ActiveNote mutedStep = scheduler.expireNext(midi, 0);

    scheduler.continueOrnament(mutedStep, &node, context, 0.0);

    for (const auto event : midi) {
        const juce::MidiMessage message = event.getMessage();

        if (message.isNoteOn(true)) {
            noteOnPitches.push_back(message.getNoteNumber());
        }

        if (message.isNoteOff(false)) {
            ++noteOffs;
        }
    }

    CHECK(noteOnPitches == std::vector<int> { secondStepPitch });
    CHECK(noteOffs == 0);
}

TEST_CASE("an edit to an ornament's figure reaches playback without publishing it", "[graph][ornament]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const juce::ValueTree ornament = buildLowerGrace(processor.document.ornamentLibraries, {});

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    juce::ValueTree grace = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0);

    graph.getNode(childId).setProperty(ValueTreeIdentifiers::OrnamentUid, ornament.getProperty(ValueTreeIdentifiers::OrnamentUid), nullptr);

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    REQUIRE(built.find(childId) != nullptr);
    REQUIRE(built.find(childId)->ornament.size() == 2);

    CHECK(built.find(childId)->ornament[0].offset == -1);

    grace.setProperty(ValueTreeIdentifiers::OrnamentOffset, -2, nullptr);

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    const GraphSnapshot::NodeMap& edited = *processor.snapshots.getPublished()->globalNodes;

    REQUIRE(edited.find(childId) != nullptr);
    REQUIRE(edited.find(childId)->ornament.size() == 2);

    CHECK(edited.find(childId)->ornament[0].offset == -2);
}

TEST_CASE("a patch saved before it kept its ornaments loads with the ornaments its nodes use, taken from the libraries on disk", "[graph][ornament][patch]")
{
    TemporaryFolder temporary;

    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    GraphState& graph = original.document.graphState;

    original.document.publishedLibraries.load(temporary.folder);
    restored.document.publishedLibraries.load(temporary.folder);

    const juce::ValueTree used       = buildLowerGrace(original.document.ornamentLibraries, {});
    const juce::ValueTree unused     = buildLowerGrace(original.document.ornamentLibraries, {});
    const juce::ValueTree parameters = original.valueTreeState.copyState();

    const juce::String usedUid   = used.getProperty(ValueTreeIdentifiers::OrnamentUid);
    const juce::String unusedUid = unused.getProperty(ValueTreeIdentifiers::OrnamentUid);

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    REQUIRE(original.document.publishedLibraries.publish(used));
    REQUIRE(original.document.publishedLibraries.publish(unused));

    restored.document.publishedLibraries.rescan();

    graph.getNode(childId).setProperty(ValueTreeIdentifiers::OrnamentUid, usedUid, nullptr);

    juce::ValueTree oldState = original.document.createState(parameters);

    oldState.removeChild(oldState.getChildWithName(ValueTreeIdentifiers::OrnamentLibraries), nullptr);

    const std::unique_ptr<juce::XmlElement> oldXml = oldState.createXml();

    const juce::String oldText = juce::JSON::toString(StateJson::toVar(*oldXml));

    const int oldSize = static_cast<int>(oldText.getNumBytesAsUTF8());

    restored.setStateInformation(oldText.toRawUTF8(), oldSize);

    const juce::ValueTree taken = restored.document.ornamentLibraries.findOrnament(usedUid);

    REQUIRE(taken.isValid());

    CHECK(restored.loadError.isEmpty());
    CHECK(! restored.document.ornamentLibraries.findOrnament(unusedUid).isValid());
    CHECK(taken.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isEquivalentTo(used.getChildWithName(ValueTreeIdentifiers::OrnamentFigure)));
    CHECK(OrnamentFigure::statusOf(taken) == OrnamentStatus::Published);
    CHECK(rebuildAndPublish(restored).find(childId)->ornament.size() == 2);
}

TEST_CASE("a new patch starts with no ornament libraries, and the patch's ornaments are saved with it but never published on their own", "[graph][ornament][patch]")
{
    TemporaryFolder temporary;

    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.publishedLibraries.load(temporary.folder);

    CHECK(original.document.ornamentLibraries.libraries.getNumChildren() == 0);

    const juce::ValueTree ornament = buildLowerGrace(original.document.ornamentLibraries, {});

    const juce::String uid = ornament.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(original.document.publishedLibraries.publish(ornament));

    original.document.unsavedChanges.setHasChanges(false);

    original.document.ornamentLibraries.activeOrnamentUid = juce::String();
    original.document.ornamentLibraries.activeOrnamentUid = uid;

    CHECK_FALSE(original.document.unsavedChanges.hasChanges.load());

    ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).setProperty(ValueTreeIdentifiers::OrnamentOffset, -2, nullptr);

    CHECK(original.document.unsavedChanges.hasChanges.load());

    original.getStateInformation(savedState);

    const int savedSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedSize);

    const juce::ValueTree restoredOrnament = restored.document.ornamentLibraries.findOrnament(uid);
    const juce::ValueTree diskOrnament     = original.document.publishedLibraries.libraries.getChild(0).getChild(0);

    CHECK(restored.document.ornamentLibraries.libraries.isEquivalentTo(original.document.ornamentLibraries.libraries));
    CHECK(OrnamentFigure::statusOf(restoredOrnament) == OrnamentStatus::ChangesPending);
    CHECK(diskOrnament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-1));

    restored.setStateInformation(nullptr, 0);

    CHECK(restored.document.ornamentLibraries.libraries.getNumChildren() == 0);
}
