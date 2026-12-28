import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

struct LegacyStateWriter : SequenceTreeAudioProcessor
{
    static void write(const juce::XmlElement& element, juce::MemoryBlock& destination)
    {
        copyXmlToBinary(element, destination);
    }
};

static juce::String nodeMapState(const juce::String& nodes)
{
    return "{\"type\":\"PluginState\",\"properties\":{},\"children\":[{\"type\":\"NodeMap\",\"properties\":{},\"children\":[" + nodes + "]}]}";
}

TEST_CASE("restored patches cannot claim an external file or another open instance's destination", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::TemporaryFile external { StateJson::patchExtension };

    juce::MemoryBlock bytes;

    SECTION("the saved path refers outside the patch folder") {
        const auto path = external.getFile().getFullPathName();

        original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, path, nullptr);
    }

    SECTION("an existing document owns the path") {
        REQUIRE(original.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);
    }

    original.getStateInformation(bytes);

    const int size = static_cast<int>(bytes.getSize());

    restored.setStateInformation(bytes.getData(), size);

    const auto path = restored.document.patchFiles.patch.getProperty(JuceKit::PatchIdentifiers::PatchFile).toString();

    CHECK(restored.loadError.isEmpty());
    CHECK(juce::File(path).getParentDirectory() == restored.document.patchFiles.patchFolder);
    CHECK(path != original.document.patchFiles.patch.getProperty(JuceKit::PatchIdentifiers::PatchFile).toString());
    CHECK_FALSE(juce::File(path).exists());
}

TEST_CASE("the plugin state is saved as JSON text", "[graph]")
{
    SequenceTreeAudioProcessor original;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);

    original.getStateInformation(savedState);

    const juce::String savedText = savedState.toString();

    juce::var parsed;

    REQUIRE(juce::JSON::parse(savedText, parsed).wasOk());

    CHECK(parsed.getProperty("type", juce::var()).toString() == ValueTreeIdentifiers::PluginState.toString());
    CHECK(parsed.getProperty("children", juce::var()).size() > 0);
}

TEST_CASE("legacy XML over the depth limit is rejected before restoring the document", "[graph][state]")
{
    constexpr int deepLevels = 300;

    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock bytes;

    juce::XmlElement root("NodeMap");

    auto* parent = &root;

    for (int level = 0; level < deepLevels; ++level) {
        parent = parent->createNewChildElement("NodeData");
    }

    LegacyStateWriter::write(root, bytes);

    const int size = static_cast<int>(bytes.getSize());

    processor.setStateInformation(bytes.getData(), size);

    CHECK(processor.loadError.isNotEmpty());
}

TEST_CASE("a state saved in the old binary format still restores", "[graph]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock jsonState;
    juce::MemoryBlock binaryState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 1.5, nullptr);

    original.getStateInformation(jsonState);

    const int jsonStateSize = static_cast<int>(jsonState.getSize());

    const std::unique_ptr<juce::XmlElement> element = StateJson::read(jsonState.getData(), jsonStateSize);

    REQUIRE(element != nullptr);

    LegacyStateWriter::write(*element, binaryState);

    const int binaryStateSize = static_cast<int>(binaryState.getSize());

    restored.setStateInformation(binaryState.getData(), binaryStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == 1.5);
}

TEST_CASE("a restored grid multiplier outside 1 to 4 is held to that range", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const double tooLarge = 100.0;
    const double tooSmall = 0.0;

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier,    tooLarge, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, tooSmall, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier))    == CanvasSettingsProperties::maximumGridMultiplier);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == CanvasSettingsProperties::minimumGridMultiplier);
}

TEST_CASE("processBlock leaves a restore that is still pending for the message thread", "[graph][state]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    createRoot(processor.document.graphState, 0, 0);

    std::thread restore([&processor] { processor.setStateInformation(nullptr, 0); });

    restore.join();

    processor.prepareToPlay(sampleRate, blockSize);
    processor.processBlock(buffer, midi);
    processor.releaseResources();

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);

    processor.applyRestoredState();

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a session saved before the schema version existed still restores and is saved with the current version", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock resavedState;
    juce::MemoryBlock fixtureBytes;

    const juce::File fixture = juce::File(SEQUENCETREE_TEST_FIXTURES).getChildFile("savedBeforeSchemaVersion.sqtree");

    REQUIRE(fixture.existsAsFile());
    REQUIRE(fixture.loadFileAsData(fixtureBytes));

    const int fixtureSize = static_cast<int>(fixtureBytes.getSize());

    processor.setStateInformation(fixtureBytes.getData(), fixtureSize);

    REQUIRE(processor.document.graphState.nodeMap.getNumChildren() == 1);

    CHECK(processor.document.graphState.nodeIndex.find(1).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff993300");
    CHECK(static_cast<double>(processor.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 1.75);

    processor.getStateInformation(resavedState);

    const std::unique_ptr<juce::XmlElement> resaved = StateJson::read(resavedState.getData(), static_cast<int>(resavedState.getSize()));

    REQUIRE(resaved != nullptr);

    CHECK(resaved->getIntAttribute(ValueTreeIdentifiers::SchemaVersion.toString()) == PluginDocument::schemaVersion);
}

TEST_CASE("a session saved by a newer schema version is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String newerState = "{\"type\":\"PluginState\",\"properties\":{\"SchemaVersion\":\"" + juce::String(PluginDocument::schemaVersion + 1)
                                    + "\"},\"children\":[{\"type\":\"NodeMap\",\"properties\":{},\"children\":[{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}]}]}";

    const int newerStateSize = static_cast<int>(newerState.getNumBytesAsUTF8());

    processor.setStateInformation(newerState.toRawUTF8(), newerStateSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a state nested far past any real document is not read, and a shallow one is", "[graph][state]")
{
    constexpr int deepLevels    = 300;
    constexpr int shallowLevels = 10;

    const juce::String opening      = "{\"type\":\"Level\",\"properties\":{},\"children\":[";
    const juce::String closing      = "]}";
    const juce::String deepState    = juce::String::repeatedString(opening, deepLevels) + juce::String::repeatedString(closing, deepLevels);
    const juce::String shallowState = juce::String::repeatedString(opening, shallowLevels) + juce::String::repeatedString(closing, shallowLevels);

    const int deepStateSize    = static_cast<int>(deepState.getNumBytesAsUTF8());
    const int shallowStateSize = static_cast<int>(shallowState.getNumBytesAsUTF8());

    const std::unique_ptr<juce::XmlElement> deepStateElement    = StateJson::read(deepState.toRawUTF8(), deepStateSize);
    const std::unique_ptr<juce::XmlElement> shallowStateElement = StateJson::read(shallowState.toRawUTF8(), shallowStateSize);

    CHECK(deepStateElement == nullptr);
    CHECK(shallowStateElement != nullptr);
}

TEST_CASE("brackets, escaped quotes and non-ASCII text inside a value are not counted as nesting", "[graph][state]")
{
    constexpr int bracketCount = 500;

    const juce::String brackets = juce::String::repeatedString("[", bracketCount);
    const juce::String accent   = juce::String::fromUTF8("\xc3\xa9");
    const juce::String state    = "{\"type\":\"Root\",\"properties\":{\"Label\":\"" + brackets + "\\\" \\\\ " + accent + " " + brackets + "\"},\"children\":[]}";

    const int stateSize = static_cast<int>(state.getNumBytesAsUTF8());

    const std::unique_ptr<juce::XmlElement> element = StateJson::read(state.toRawUTF8(), stateSize);

    REQUIRE(element != nullptr);

    CHECK(element->getStringAttribute("Label").contains(accent));
}

TEST_CASE("a state whose properties or children are not an object and an array is not read", "[graph][state]")
{
    const juce::String propertiesAsText = "{\"type\":\"Root\",\"properties\":\"text\",\"children\":[]}";
    const juce::String childrenAsText   = "{\"type\":\"Root\",\"properties\":{},\"children\":\"text\"}";
    const juce::String emptyRoot        = "{\"type\":\"Root\",\"properties\":{},\"children\":[]}";

    const int propertiesAsTextSize = static_cast<int>(propertiesAsText.getNumBytesAsUTF8());
    const int childrenAsTextSize   = static_cast<int>(childrenAsText.getNumBytesAsUTF8());
    const int emptyRootSize        = static_cast<int>(emptyRoot.getNumBytesAsUTF8());

    const std::unique_ptr<juce::XmlElement> propertiesAsTextElement = StateJson::read(propertiesAsText.toRawUTF8(), propertiesAsTextSize);
    const std::unique_ptr<juce::XmlElement> childrenAsTextElement   = StateJson::read(childrenAsText.toRawUTF8(), childrenAsTextSize);
    const std::unique_ptr<juce::XmlElement> emptyRootElement        = StateJson::read(emptyRoot.toRawUTF8(), emptyRootSize);

    CHECK(propertiesAsTextElement == nullptr);
    CHECK(childrenAsTextElement == nullptr);
    CHECK(emptyRootElement != nullptr);
}

TEST_CASE("a state with two nodes sharing an id is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String duplicated = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");

    const int duplicatedSize = static_cast<int>(duplicated.getNumBytesAsUTF8());

    processor.setStateInformation(duplicated.toRawUTF8(), duplicatedSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a state with a group that contains itself, directly or through another group, is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const auto group = [](int groupId, int memberId) {
        return "{\"type\":\"EncapsulatorData\",\"properties\":{\"Id\":\"" + juce::String(groupId) + "\"},\"children\":[{\"type\":\"EncapsulatedIds\",\"properties\":{},"
               "\"children\":[{\"type\":\"NodeId\",\"properties\":{\"Id\":\"" + juce::String(memberId) + "\"},\"children\":[]}]}]}";
    };

    juce::String nodes;

    bool accepted = false;

    SECTION("directly") {
        nodes = group(1, 1);
    }

    SECTION("through another group") {
        nodes = group(1, 2) + "," + group(2, 1);
    }

    SECTION("a group inside a group is accepted") {
        nodes    = group(1, 2) + "," + group(2, 3);
        accepted = true;
    }

    const juce::String state = nodeMapState(nodes);

    const int stateSize = static_cast<int>(state.getNumBytesAsUTF8());

    processor.setStateInformation(state.toRawUTF8(), stateSize);

    CHECK(processor.loadError.isEmpty() == accepted);
    CHECK((processor.document.graphState.nodeMap.getNumChildren() == 2) == accepted);
}

TEST_CASE("traversal and arrow values outside their ranges, or not a number, play as values inside them", "[graph][state]")
{
    constexpr int hugeTranspose = std::numeric_limits<int>::max();

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    juce::ValueTree arrow     = graph.getConnection(rootId, childId);
    juce::ValueTree traversal = graph.traversals.addTraversalData(1, JuceKit::Edit::untracked);

    arrow    .setProperty(ValueTreeIdentifiers::ArrowDurationRatio, "nan",         nullptr);
    traversal.setProperty(ValueTreeIdentifiers::TraversalChannel,   99,            nullptr);
    traversal.setProperty(ValueTreeIdentifiers::TraversalTranspose, hugeTranspose, nullptr);
    traversal.setProperty(ValueTreeIdentifiers::TraversalVelocity,  "nan",         nullptr);

    const TraversalInfo::Settings settings = graph.traversals.settingsFor({ 1, 0 });

    CHECK(ArrowBindingOps::getArrowInfo(arrow).durationRatio == ArrowInfo::defaultDurationRatio);
    CHECK(settings.channel                                   == NodeInfo::maximumMidiChannel);
    CHECK(settings.transpose                                 == TraversalInfo::Settings::maximumTranspose);
    CHECK(settings.velocityMultiplier                        == TraversalInfo::Settings {}.velocityMultiplier);
}

TEST_CASE("a state with a node type that does not exist is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String unknown = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NotANode\",\"properties\":{\"Id\":\"2\"},\"children\":[]}");

    const int unknownSize = static_cast<int>(unknown.getNumBytesAsUTF8());

    processor.setStateInformation(unknown.toRawUTF8(), unknownSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a refused state leaves its reason in loadError and a later good state clears it", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String duplicated = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");
    const juce::String good       = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");
    const juce::String notAState  = "not a state";

    const int duplicatedSize = static_cast<int>(duplicated.getNumBytesAsUTF8());
    const int goodSize       = static_cast<int>(good.getNumBytesAsUTF8());
    const int notAStateSize  = static_cast<int>(notAState.getNumBytesAsUTF8());

    processor.setStateInformation(duplicated.toRawUTF8(), duplicatedSize);

    CHECK(processor.loadError.contains("share the id 1"));

    processor.setStateInformation(notAState.toRawUTF8(), notAStateSize);

    CHECK(processor.loadError.contains("could not be read"));

    processor.setStateInformation(good.toRawUTF8(), goodSize);

    CHECK(processor.loadError.isEmpty());
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("a host state that was refused is handed back to the host unchanged until the patch is edited or a state loads", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String damaged = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");
    const juce::String good    = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");

    const int damagedSize = static_cast<int>(damaged.getNumBytesAsUTF8());
    const int goodSize    = static_cast<int>(good.getNumBytesAsUTF8());

    juce::MemoryBlock keptForHost;
    juce::MemoryBlock afterwards;

    processor.setStateInformation(damaged.toRawUTF8(), damagedSize);

    processor.getStateInformation(keptForHost);

    SECTION("an edit ends it") {
        createRoot(processor.document.graphState, 0, 0);
    }

    SECTION("a state that loads ends it") {
        processor.setStateInformation(good.toRawUTF8(), goodSize);
    }

    processor.getStateInformation(afterwards);

    CHECK(keptForHost.toString() == damaged);
    CHECK(afterwards.toString() != damaged);
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("a state with a node id that is missing, below 1 or the largest int is refused with the reason in loadError", "[graph][state]")
{
    struct BadId
    {
        const char* property;
        const char* reason;
    };

    SequenceTreeAudioProcessor processor;

    const BadId badIds[] = {
        { "\"Id\":\"0\"",          "has the id 0" },
        { "\"Id\":\"-5\"",         "has the id -5" },
        { "\"Id\":\"2147483647\"", "has the id 2147483647" },
        { "",                      "has the id 0" }
    };

    for (const BadId& badId : badIds) {
        CAPTURE(badId.property);

        const juce::String state = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{" + juce::String(badId.property) + "},\"children\":[]}");

        const int stateSize = static_cast<int>(state.getNumBytesAsUTF8());

        processor.setStateInformation(state.toRawUTF8(), stateSize);

        CHECK(processor.loadError.contains(badId.reason));
        CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
    }
}

TEST_CASE("a file that is not a SequenceTree patch is refused and leaves the open patch as it was", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String otherDocument  = "{\"type\":\"Settings\",\"properties\":{\"Theme\":\"dark\"},\"children\":[]}";
    const juce::String withoutNodeMap = "{\"type\":\"PluginState\",\"properties\":{},\"children\":[{\"type\":\"CanvasSettings\",\"properties\":{},\"children\":[]}]}";

    const int rootId             = createRoot(processor.document.graphState, 0, 0);
    const int otherDocumentSize  = static_cast<int>(otherDocument.getNumBytesAsUTF8());
    const int withoutNodeMapSize = static_cast<int>(withoutNodeMap.getNumBytesAsUTF8());

    processor.setStateInformation(otherDocument.toRawUTF8(), otherDocumentSize);

    CHECK(processor.loadError.contains("not a SequenceTree patch"));
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);

    processor.setStateInformation(withoutNodeMap.toRawUTF8(), withoutNodeMapSize);

    CHECK(processor.loadError.contains("not a SequenceTree patch"));
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
    CHECK(processor.document.graphState.nodeIndex.find(rootId).isValid());
}

TEST_CASE("a saved patch cut off partway is refused and leaves the open patch as it was", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const int originalRootId = createRoot(original.document.graphState, 0, 0);
    const int rootId         = createRoot(processor.document.graphState, 0, 0);

    createChild(original.document.graphState, originalRootId, 100, 0);

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.getStateInformation(savedState);

    const int cutOffSize = static_cast<int>(savedState.getSize()) / 2;

    processor.setStateInformation(savedState.getData(), cutOffSize);

    CHECK(processor.loadError.isNotEmpty());
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
    CHECK(processor.document.graphState.nodeIndex.find(rootId).isValid());
}

TEST_CASE("a patch saved with arrow multipliers keeps each arrow's duration and pitch per grid square, its new arrows start from 250 ms and 1 semitone, and its grid looks as it did", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    GraphState& graph = original.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    juce::ValueTree arrow = graph.getConnection(rootId, childId);

    for (juce::ValueTree holder : { arrow, original.document.canvasSettings }) {
        holder.removeProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, nullptr);
        holder.removeProperty(ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, nullptr);
        holder.removeProperty(ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    nullptr);
        holder.removeProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    nullptr);
        holder.setProperty(ValueTreeIdentifiers::LegacyArrowXMultiplier, 2.0,  nullptr);
        holder.setProperty(ValueTreeIdentifiers::LegacyArrowYMultiplier, 1.5,  nullptr);
    }

    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 2.0, nullptr);

    juce::ValueTree oldState = original.document.createState(original.valueTreeState.copyState());

    oldState.setProperty(ValueTreeIdentifiers::SchemaVersion, 1, nullptr);

    const std::unique_ptr<juce::XmlElement> oldXml = oldState.createXml();

    const juce::String oldText = juce::JSON::toString(StateJson::toVar(*oldXml));

    const int oldSize = static_cast<int>(oldText.getNumBytesAsUTF8());

    restored.setStateInformation(oldText.toRawUTF8(), oldSize);

    REQUIRE(restored.loadError.isEmpty());

    const juce::ValueTree restoredArrow = restored.document.graphState.getConnection(rootId, childId);

    const juce::ValueTree& settings = restored.document.canvasSettings;

    CHECK(static_cast<int>(restoredArrow.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 1000);
    CHECK(static_cast<int>(restoredArrow.getProperty(ValueTreeIdentifiers::ArrowYMillisecondsPerSpace)) == 750);
    CHECK(static_cast<int>(restoredArrow.getProperty(ValueTreeIdentifiers::ArrowXSemitonesPerSpace))    == 4);
    CHECK(static_cast<int>(restoredArrow.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace))    == 3);
    CHECK_FALSE(restoredArrow.hasProperty(ValueTreeIdentifiers::LegacyArrowXMultiplier));

    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == ArrowInfo::defaultMillisecondsPerSpace);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowYMillisecondsPerSpace)) == ArrowInfo::defaultMillisecondsPerSpace);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowXSemitonesPerSpace))    == ArrowInfo::defaultSemitonesPerSpace);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace))    == ArrowInfo::defaultSemitonesPerSpace);
    CHECK_FALSE(settings.hasProperty(ValueTreeIdentifiers::LegacyArrowXMultiplier));

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 1.0);
    CHECK(rebuildAndPublish(restored).find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId })->duration == 1000);
}

TEST_CASE("a new patch starts its arrows at 250 ms and 1 semitone per grid square and its grid at 1x, whatever the last patch used", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    juce::ValueTree settings = processor.document.canvasSettings;

    settings.setProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, 500, nullptr);
    settings.setProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    3,   nullptr);
    settings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier,        3.0, nullptr);

    processor.setStateInformation(nullptr, 0);

    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 250);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowYMillisecondsPerSpace)) == 250);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowXSemitonesPerSpace))    == 1);
    CHECK(static_cast<int>(settings.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace))    == 1);
    CHECK(static_cast<double>(settings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier))     == 1.0);
}

TEST_CASE("a save the host asks for on another thread while the message thread is busy writes the document as it was last copied, not as it is mid-edit", "[graph][state]")
{
    constexpr int childOffset = 100;

    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock copiedState;
    juce::MemoryBlock otherThreadState;

    GraphState& graph = processor.document.graphState;

    const int rootId = createRoot(graph, 0, 0);

    processor.document.stateCopy.handleAsyncUpdate();
    processor.getStateInformation(copiedState);

    createChild(graph, rootId, childOffset, 0);

    std::thread hostThread([&processor, &otherThreadState] { processor.getStateInformation(otherThreadState); });

    hostThread.join();

    CHECK(otherThreadState == copiedState);
}

TEST_CASE("a save on another thread carries a parameter that changed after the document was last copied", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock otherThreadState;
    juce::MemoryBlock messageThreadState;

    juce::RangedAudioParameter* const transpose = processor.valueTreeState.getParameter(SequenceTreeAudioProcessor::transposeParameterId);

    REQUIRE(transpose != nullptr);

    transpose->setValueNotifyingHost(1.0f);

    std::thread hostThread([&processor, &otherThreadState] { processor.getStateInformation(otherThreadState); });

    hostThread.join();

    processor.getStateInformation(messageThreadState);

    CHECK(otherThreadState == messageThreadState);
}

TEST_CASE("a save on another thread while the message thread is free carries an edit made just before it", "[graph][state]")
{
    constexpr int childOffset = 100;
    constexpr int pollMs      = 1;

    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock otherThreadState;
    juce::MemoryBlock messageThreadState;

    std::atomic<bool> saved { false };

    GraphState& graph = processor.document.graphState;
    JuceKit::StateCopy& copy = processor.document.stateCopy;

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    std::thread hostThread([&processor, &otherThreadState, &saved] {
        processor.getStateInformation(otherThreadState);

        saved.store(true);
    });

    while (! saved.load()) {
        copy.handleUpdateNowIfNeeded();

        juce::Thread::sleep(pollMs);
    }

    hostThread.join();

    processor.getStateInformation(messageThreadState);

    CHECK(otherThreadState == messageThreadState);
}

TEST_CASE("once editing pauses, a save on another thread carries the edits without the message thread's help", "[graph][state]")
{
    constexpr int childOffset   = 100;

    constexpr int settleLimitMs = 5000;

    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock otherThreadState;
    juce::MemoryBlock messageThreadState;

    GraphState&         graph = processor.document.graphState;
    JuceKit::StateCopy& copy  = processor.document.stateCopy;

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    REQUIRE(JuceKit::MessageLoop::pumpUntil([&copy] { return copy.copiedChanges.load() == copy.changes.load(); }, settleLimitMs));

    std::thread hostThread([&processor, &otherThreadState] { processor.getStateInformation(otherThreadState); });

    hostThread.join();

    processor.getStateInformation(messageThreadState);

    CHECK(otherThreadState == messageThreadState);
}

TEST_CASE("a restored patch whose root plays a voice with no settings of its own gets them", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    GraphState& graph = original.document.graphState;

    constexpr int voiceId = 4;

    const std::vector<TraversalInfo::Key> voices { { voiceId, 0 } };

    const int rootId = createRoot(graph, 0, 0);

    juce::MemoryBlock state;

    graph.traversals.equipRoot(graph.nodeIndex.find(rootId), voices, JuceKit::Edit::untracked);

    graph.traversals.map.removeChild(graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, voiceId), nullptr);

    original.getStateInformation(state);

    const int stateSize = static_cast<int>(state.getSize());

    restored.setStateInformation(state.getData(), stateSize);

    CHECK(restored.document.graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, voiceId).isValid());
}
