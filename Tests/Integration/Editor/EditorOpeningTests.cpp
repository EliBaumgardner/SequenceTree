import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

static constexpr int noticeLimitMs = 2000;

TEST_CASE("restores follow the open editor across a queued host load and a reopen", "[editor][state]")
{
    const auto processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    GraphState& graph = processor->document.graphState;

    juce::MemoryBlock saved;

    const int rootId = createRoot(graph, firstColumn, firstRow);

    processor->getStateInformation(saved);
    processor->setStateInformation(nullptr, 0);

    const int savedSize = static_cast<int>(saved.getSize());

    auto load = [&]() {
        processor->setStateInformation(saved.getData(), savedSize);
    };

    std::thread pending(load);

    pending.join();

    {
        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        NodeCanvas& canvas = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace.nodeCanvas;

        REQUIRE(canvas.nodeManager.find(rootId) != nullptr);

        processor->setStateInformation(nullptr, 0);

        CHECK(canvas.nodeManager.all().empty());

        std::thread queued(load);

        queued.join();
    }

    processor->applyRestoredState();

    const std::unique_ptr<juce::AudioProcessorEditor> reopened(processor->createEditor());

    NodeCanvas& canvas = static_cast<SequenceTreeAudioProcessorEditor&>(*reopened).workspace.nodeCanvas;

    CHECK(canvas.nodeManager.find(rootId) != nullptr);
}

static void addVariedGraph(GraphState& graph, const juce::Point<int>& origin)
{
    const int firstX  = origin.x + firstColumn;
    const int secondX = origin.x + secondColumn;
    const int firstY  = origin.y + firstRow;
    const int secondY = origin.y + secondRow;

    NodeFactory(graph, JuceKit::Edit::untracked).createRootNode({ origin.x, origin.y, nodeRadius });

    const juce::ValueTree root = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);

    const int rootId = root.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree first = NodeFactory(graph, JuceKit::Edit::untracked).createNode(rootId, ValueTreeIdentifiers::NodeData, { firstX, origin.y, nodeRadius });

    const int firstId = first.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree second        = NodeFactory(graph, JuceKit::Edit::untracked).createNode(firstId, ValueTreeIdentifiers::NodeData, { secondX, origin.y, nodeRadius });
    const juce::ValueTree modulatorRoot = NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, { origin.x, secondY, nodeRadius });

    const int secondId        = second.getProperty(JuceKit::CanvasIdentifiers::Id);
    const int modulatorRootId = modulatorRoot.getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::vector<int> members { firstId, secondId };

    NodeFactory(graph, JuceKit::Edit::untracked).createTraversalFlagNode(rootId, { firstX, firstY, nodeRadius });
    NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, { firstX, secondY, nodeRadius });
    NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(members);
}

static int countDistinctColours(const juce::Image& image)
{
    std::set<juce::uint32> colours;

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            colours.insert(pixels.getPixelColour(x, y).getARGB());
        }
    }

    return static_cast<int>(colours.size());
}

static bool imagesDiffer(const juce::Image& first, const juce::Image& second)
{
    if (first.getBounds() != second.getBounds()) {
        return true;
    }

    const juce::Image::BitmapData firstPixels(first, juce::Image::BitmapData::readOnly);
    const juce::Image::BitmapData secondPixels(second, juce::Image::BitmapData::readOnly);

    for (int y = 0; y < first.getHeight(); ++y) {
        for (int x = 0; x < first.getWidth(); ++x) {
            if (firstPixels.getPixelColour(x, y) != secondPixels.getPixelColour(x, y)) {
                return true;
            }
        }
    }

    return false;
}

TEST_CASE("the editor opens and draws under every plugin format, at its opening size and at its smallest", "[editor]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);

        REQUIRE(processor->wrapperType == format.wrapperType);

        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        const int minimumWidth  = editor->getConstrainer()->getMinimumWidth();
        const int minimumHeight = editor->getConstrainer()->getMinimumHeight();

        const juce::Image openingImage = drawEditor(*editor);

        CHECK(minimumWidth > 0);
        CHECK(minimumHeight > 0);
        CHECK(editor->getWidth() >= minimumWidth);
        CHECK(editor->getHeight() >= minimumHeight);
        CHECK(countDistinctColours(openingImage) > 1);

        editor->setSize(minimumWidth, minimumHeight);

        const juce::Image smallestImage = drawEditor(*editor);

        CHECK(smallestImage.getWidth() == minimumWidth);
        CHECK(smallestImage.getHeight() == minimumHeight);
        CHECK(countDistinctColours(smallestImage) > 1);
    }
}

TEST_CASE("nodes, flags, modulators and groups added to the graph show up in the drawn editor under every plugin format", "[editor]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);
        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

        const juce::Point<int> origin = visibleWorldOrigin(sequenceTreeEditor.workspace.nodeCanvas);

        const juce::Image emptyImage = drawEditor(*editor);

        addVariedGraph(processor->document.graphState, origin);

        sequenceTreeEditor.workspace.nodeCanvas.handleAsyncUpdate();

        const juce::Image graphImage = drawEditor(*editor);

        CHECK(imagesDiffer(emptyImage, graphImage));
    }
}

TEST_CASE("opening the editor leaves the patch without unsaved changes under every plugin format", "[editor][patch]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);
        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        CHECK_FALSE(processor->document.patchFiles.unsavedChanges.hasChanges.load());
    }
}

TEST_CASE("opening the editor on a refused host state says why, and the host still gets that state back", "[editor][state]")
{
    const auto processor = makeProcessor(juce::AudioProcessor::wrapperType_VST3);

    const juce::String damaged = "not a state";

    const int damagedSize = static_cast<int>(damaged.getNumBytesAsUTF8());

    juce::MemoryBlock keptForHost;

    processor->setStateInformation(damaged.toRawUTF8(), damagedSize);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    const bool explained = JuceKit::MessageLoop::pumpUntil([] { return juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0; }, noticeLimitMs);

    processor->getStateInformation(keptForHost);

    juce::ModalComponentManager::getInstance()->cancelAllModalComponents();

    CHECK(explained);
    CHECK(keptForHost.toString() == damaged);
}

TEST_CASE("the plugin formats reserve room for the host sync button that the standalone does not show", "[editor]")
{
    std::vector<int> minimumWidths;

    for (const EditorFormat& format : editorFormats) {
        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);
        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        minimumWidths.push_back(editor->getConstrainer()->getMinimumWidth());
    }

    CHECK(minimumWidths[1] > minimumWidths[0]);
    CHECK(minimumWidths[2] > minimumWidths[0]);
}
