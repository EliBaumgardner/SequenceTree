module SequenceTree.Editor;

PlaybackOverlay::PlaybackOverlay(const KitUI::NodeManager& nodes, const KitUI::ArrowManager& arrows, const CanvasTools& tools)
    : nodes (nodes),
      arrows(arrows),
      tools (tools)
{
}

void PlaybackOverlay::setPlaybackActive(bool shouldPlay)
{
    const bool previewing = tools.active == CanvasTool::NotePreview;

    playbackActive = shouldPlay;

    if (shouldPlay && ! previewing) {
        resumeAllProgress();
    }
    else {
        pauseAllProgress();
    }
}

void PlaybackOverlay::clearHighlights()
{
    for (const auto& [nodeId, node] : nodes.all()) {
        if (node != nullptr) {
            static_cast<Node*>(node.get())->setHighlightVisual(std::nullopt, false, juce::Colours::white);
        }
    }
}

void PlaybackOverlay::resetTrail(int trailId)
{
    for (KitUI::CanvasArrow* const arrow : arrows.all()) {
        if (arrow != nullptr) {
            static_cast<Arrow*>(arrow)->resetProgress(trailId);
        }
    }
}

void PlaybackOverlay::resetAllProgress()
{
    for (KitUI::CanvasArrow* const arrow : arrows.all()) {
        if (arrow != nullptr) {
            static_cast<Arrow*>(arrow)->resetProgress();
        }
    }
}

void PlaybackOverlay::pauseAllProgress()
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    for (KitUI::CanvasArrow* const arrow : arrows.all()) {
        Arrow* const trailArrow = static_cast<Arrow*>(arrow);

        if (trailArrow == nullptr || trailArrow->trailsPaused) {
            continue;
        }

        trailArrow->trailsPaused = true;
        trailArrow->pausedAtMs   = nowMs;
    }
}

void PlaybackOverlay::resumeAllProgress()
{
    for (KitUI::CanvasArrow* const arrow : arrows.all()) {
        if (arrow != nullptr) {
            static_cast<Arrow*>(arrow)->resumeProgress();
        }
    }
}

void PlaybackOverlay::hideLiveTrails(bool hidden)
{
    liveTrailsHidden = hidden;

    for (KitUI::CanvasArrow* const arrow : arrows.all()) {
        if (arrow != nullptr) {
            static_cast<Arrow*>(arrow)->hideLiveTrails(hidden);
        }
    }
}
