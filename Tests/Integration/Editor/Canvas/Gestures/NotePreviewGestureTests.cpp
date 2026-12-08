#include <catch2/catch_test_macros.hpp>

#include "Editor/Canvas/Gestures/NodeController.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Support/GestureCanvas.h"

#include <vector>

TEST_CASE("the note preview tool marks the session as previewing from entering it until leaving it for any other tool", "[gestures][preview]")
{
    GestureCanvas fixture;

    const std::atomic<bool>& previewToolActive = fixture.processor.playback.traversalSession.previewToolActive;

    fixture.canvas.setActiveTool(NodeCanvas::CanvasTool::NotePreview);

    CHECK(previewToolActive.load());

    fixture.canvas.setActiveTool(NodeCanvas::CanvasTool::Span);

    CHECK_FALSE(previewToolActive.load());

    fixture.canvas.setActiveTool(NodeCanvas::CanvasTool::NotePreview);
    fixture.canvas.setActiveTool(NodeCanvas::CanvasTool::None);

    CHECK_FALSE(previewToolActive.load());
}

TEST_CASE("closing the editor while the note preview tool is selected leaves the tool, so live playback is no longer held and the preview stops", "[gestures][preview]")
{
    GestureCanvas fixture;

    TraversalSession& traversalSession = fixture.processor.playback.traversalSession;

    std::vector<EditorCommands::Preview::Kind> requestKinds;

    auto recordKind = [&requestKinds](const EditorCommands::Preview& request) { requestKinds.push_back(request.kind); };

    {
        NodeController closingController { fixture.canvas, fixture.document, fixture.notePreview, fixture.processor.document.ornamentLibraries };

        fixture.canvas.setActiveTool(NodeCanvas::CanvasTool::NotePreview);

        REQUIRE(traversalSession.previewToolActive.load());
    }

    traversalSession.previewRequests.drain(recordKind);

    CHECK_FALSE(traversalSession.previewToolActive.load());

    REQUIRE_FALSE(requestKinds.empty());

    CHECK(requestKinds.back() == EditorCommands::Preview::Kind::Stop);
}
