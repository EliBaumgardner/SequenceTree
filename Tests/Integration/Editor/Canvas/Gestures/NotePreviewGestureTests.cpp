import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("the note preview tool marks the session as previewing from entering it until leaving it for any other tool", "[gestures][preview]")
{
    GestureCanvas fixture;

    const std::atomic<bool>& previewToolActive = fixture.processor.playback.traversalSession.previewToolActive;

    fixture.canvas.tools.select(CanvasTool::NotePreview);

    CHECK(previewToolActive.load());

    fixture.canvas.tools.select(CanvasTool::Span);

    CHECK_FALSE(previewToolActive.load());

    fixture.canvas.tools.select(CanvasTool::NotePreview);
    fixture.canvas.tools.select(CanvasTool::None);

    CHECK_FALSE(previewToolActive.load());
}

TEST_CASE("closing the editor while the note preview tool is selected leaves the tool, so live playback is no longer held and the preview stops", "[gestures][preview]")
{
    GestureCanvas fixture;

    TraversalSession& traversalSession = fixture.processor.playback.traversalSession;

    std::vector<EditorCommands::Preview::Kind> requestKinds;

    auto recordKind = [&requestKinds](const EditorCommands::Preview& request) { requestKinds.push_back(request.kind); };

    {
        NodeController closingController { fixture.canvas, fixture.document, fixture.notePreview, fixture.processor.document.ornamentLibraries, fixture.processor.document.clipboard };

        fixture.canvas.tools.select(CanvasTool::NotePreview);

        REQUIRE(traversalSession.previewToolActive.load());
    }

    traversalSession.previewRequests.drain(recordKind);

    CHECK_FALSE(traversalSession.previewToolActive.load());

    REQUIRE_FALSE(requestKinds.empty());

    CHECK(requestKinds.back() == EditorCommands::Preview::Kind::Stop);
}

TEST_CASE("leaving the note preview tool ends the preview even when the request queue is full", "[gestures][preview]")
{
    constexpr double sampleRate = 48000.0;

    GestureCanvas fixture;

    HostedPlayback host { fixture.processor, sampleRate, playedBlockSize };

    TraversalSession& session = fixture.processor.playback.traversalSession;

    const int rootId = fixture.addRoot(100);

    rebuildAndPublish(fixture.processor);

    host.start(120.0);

    fixture.canvas.tools.select(CanvasTool::NotePreview);

    session.previewRequests.push({ .kind = EditorCommands::Preview::Kind::Start, .nodeId = NodeInfo::Id { rootId }, .traversal = {}, .repeat = true });

    host.play(1);

    REQUIRE_FALSE(session.previewTraversals.empty());
    REQUIRE(host.noteOns == 1);

    while (session.previewRequests.push({ .kind = EditorCommands::Preview::Kind::SetRepeat, .repeat = true })) {}

    fixture.canvas.tools.select(CanvasTool::None);

    host.play(1);

    CHECK(session.previewTraversals.empty());
    CHECK(host.noteOffs == 1);
}

TEST_CASE("the note preview tool repeats by default", "[gestures][preview]")
{
    GestureCanvas fixture;

    CHECK(fixture.notePreview.repeat);
}

TEST_CASE("an option-click on the empty canvas turns the note preview tool on and off and starts no preview", "[gestures][preview]")
{
    GestureCanvas fixture;

    TraversalSession& traversalSession = fixture.processor.playback.traversalSession;

    std::vector<EditorCommands::Preview::Kind> requestKinds;

    auto recordKind = [&requestKinds](const EditorCommands::Preview& request) { requestKinds.push_back(request.kind); };

    const juce::ModifierKeys optionLeftButton { juce::ModifierKeys::altModifier | juce::ModifierKeys::leftButtonModifier };

    const juce::MouseEvent onCanvas = fixture.mouseEventOn(fixture.canvas, { 500.0f, 500.0f }, optionLeftButton);

    fixture.controller.mouseDown(onCanvas);
    fixture.controller.mouseUp(onCanvas);

    CHECK(fixture.canvas.tools.active == CanvasTool::NotePreview);

    fixture.controller.mouseDown(onCanvas);
    fixture.controller.mouseUp(onCanvas);

    CHECK(fixture.canvas.tools.active == CanvasTool::None);

    traversalSession.previewRequests.drain(recordKind);

    CHECK(std::find(requestKinds.begin(), requestKinds.end(), EditorCommands::Preview::Kind::Start) == requestKinds.end());
}

TEST_CASE("an option-click on a node turns the note preview tool on and starts a preview from that node, and does so again while the tool is on", "[gestures][preview]")
{
    GestureCanvas fixture;

    TraversalSession& traversalSession = fixture.processor.playback.traversalSession;

    std::vector<std::optional<NodeInfo::Id>> startedNodeIds;

    auto recordStart = [&startedNodeIds](const EditorCommands::Preview& request) {
        if (request.kind == EditorCommands::Preview::Kind::Start) {
            startedNodeIds.push_back(request.nodeId);
        }
    };

    const juce::ModifierKeys optionLeftButton { juce::ModifierKeys::altModifier | juce::ModifierKeys::leftButtonModifier };

    const int rootId  = fixture.addRoot(100);
    const int childId = fixture.addChild(rootId, 300);

    const std::vector<std::optional<NodeInfo::Id>> expectedStarts { NodeInfo::Id { rootId }, NodeInfo::Id { childId } };

    fixture.canvas.handleAsyncUpdate();

    const juce::MouseEvent onRoot  = fixture.mouseEventOn(fixture.nodeComponent(rootId),  {}, optionLeftButton);
    const juce::MouseEvent onChild = fixture.mouseEventOn(fixture.nodeComponent(childId), {}, optionLeftButton);

    fixture.controller.mouseDown(onRoot);
    fixture.controller.mouseUp(onRoot);

    CHECK(fixture.canvas.tools.active == CanvasTool::NotePreview);

    fixture.controller.mouseDown(onChild);
    fixture.controller.mouseUp(onChild);

    CHECK(fixture.canvas.tools.active == CanvasTool::NotePreview);

    traversalSession.previewRequests.drain(recordStart);

    CHECK(startedNodeIds == expectedStarts);
}

TEST_CASE("while the note preview tool is on, nodes are added and selected as without it, the tool stays on and no preview starts", "[gestures][preview]")
{
    GestureCanvas fixture;

    TraversalSession& traversalSession = fixture.processor.playback.traversalSession;

    std::vector<EditorCommands::Preview::Kind> requestKinds;

    auto recordKind = [&requestKinds](const EditorCommands::Preview& request) { requestKinds.push_back(request.kind); };

    const juce::ModifierKeys leftButton { juce::ModifierKeys::leftButtonModifier };

    const juce::Point<float> emptyCanvasPoint { 500.0f, 500.0f };

    const int rootId = fixture.addRoot(100);

    fixture.canvas.handleAsyncUpdate();

    fixture.canvas.tools.select(CanvasTool::NotePreview);

    const int childId = fixture.dragOutChild(rootId);

    fixture.canvas.handleAsyncUpdate();

    const juce::MouseEvent onCanvas = fixture.mouseEventOn(fixture.canvas, emptyCanvasPoint, leftButton);
    const juce::MouseEvent onRoot   = fixture.mouseEventOn(fixture.nodeComponent(rootId), {}, leftButton);

    fixture.controller.mouseDown(onCanvas);
    fixture.controller.mouseUp(onCanvas);

    fixture.controller.mouseDown(onRoot);
    fixture.controller.mouseUp(onRoot);

    traversalSession.previewRequests.drain(recordKind);

    CHECK(childId != rootId);
    CHECK(fixture.selectedIds() == std::vector<int> { rootId });
    CHECK(fixture.canvas.tools.active == CanvasTool::NotePreview);
    CHECK(std::find(requestKinds.begin(), requestKinds.end(), EditorCommands::Preview::Kind::Start) == requestKinds.end());
}

TEST_CASE("while the note preview tool is in use, playback's trails are hidden and the preview's still show; leaving it shows playback's again", "[gestures][preview]")
{
    GestureCanvas fixture;

    constexpr int liveTrailId    = 1;
    constexpr int previewTrailId = 2;
    constexpr int trailMs        = 1000;

    const int rootId = fixture.addRoot(100);

    fixture.addChild(rootId, 300);

    fixture.canvas.handleAsyncUpdate();

    REQUIRE_FALSE(fixture.canvas.arrowManager.all().isEmpty());

    Arrow& arrow = *static_cast<Arrow*>(fixture.canvas.arrowManager.all().getFirst());

    arrow.startProgress(liveTrailId,    trailMs, 0, juce::Colours::red,  false, BridgeCommands::TrailSource::Live);
    arrow.startProgress(previewTrailId, trailMs, 0, juce::Colours::blue, false, BridgeCommands::TrailSource::Preview);

    CHECK(arrow.getArrowVisual().trails.size() == 2);

    fixture.canvas.tools.select(CanvasTool::NotePreview);

    REQUIRE(arrow.getArrowVisual().trails.size() == 1);
    CHECK(arrow.getArrowVisual().trails.front().stroke == KitUI::ArrowTrail::Stroke::Dashed);
    CHECK(arrow.trails.count(liveTrailId) == 1);

    fixture.canvas.tools.select(CanvasTool::None);

    CHECK(arrow.getArrowVisual().trails.size() == 2);
}
