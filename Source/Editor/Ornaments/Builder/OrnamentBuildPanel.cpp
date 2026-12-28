module SequenceTree.Editor;

OrnamentBuildPanel::OrnamentBuildPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::ValueTree canvasSettings,
                                       juce::UndoManager& undoManager, OrnamentToolBar& toolBar)
    : document          (undoManager),
      canvas            (document, canvasSettings),
      port              (canvas),
      controller        (canvas, document),
      ornamentLibraries (ornamentLibraries),
      publishedLibraries(publishedLibraries),
      toolBar           (toolBar),
      symbolEditor      (undoManager),
      nameEditor        (undoManager)
{
    configureNameAndPort();

    wireToolBar();

    wireToolSelection();

    addChildComponent(port);
    addChildComponent(symbolEditor);
    addChildComponent(nameEditor);

    showActiveOrnament();
}

OrnamentBuildPanel::~OrnamentBuildPanel()
{
    canvas.removeMouseListener(&controller);
}

void OrnamentBuildPanel::paint(juce::Graphics& graphics)
{
    const KitUI::Theme& theme = KitUI::CustomLookAndFeel::get(*this);

    const auto body = getLocalBounds();

    graphics.setColour(theme.canvasColour);
    graphics.fillRect(body);

    if (ornament.isValid()) {
        return;
    }

    graphics.setColour(theme.mutedTextColour);
    graphics.setFont(theme.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::labelFontHeight));
    graphics.drawText("Choose an ornament, or add one to a library", body, juce::Justification::centred, true);
}

void OrnamentBuildPanel::resized()
{
    const auto bounds = getLocalBounds();

    const int ratioWidth = juce::roundToInt(bounds.getWidth() * nameWidthRatio);
    const int nameWidth  = juce::jmax(minimumNameWidth, ratioWidth);
    const int nameX    = bounds.getX() + nameInset;
    const int nameY     = bounds.getBottom() - nameInset - nameHeight;

    port.setBounds(bounds);
    symbolEditor.setBounds(bounds);
    nameEditor.setBounds(nameX, nameY, nameWidth, nameHeight);
}

int OrnamentBuildPanel::minimumWidth() const
{
    return minimumNameWidth + nameInset * 2;
}

void OrnamentBuildPanel::applyView()
{
    toolBar.nodePane.setVisible(ornament.isValid() && view == BuildView::Figure);
    port.setVisible(ornament.isValid() && view == BuildView::Figure);
    nameEditor.setVisible(ornament.isValid() && view == BuildView::Figure);
    symbolEditor.setVisible(ornament.isValid() && view == BuildView::Symbol);

    toolBar.symbolButton->setSelected(view == BuildView::Symbol);

    controller.switchClickMode(OrnamentFigureController::ClickMode::Build);
    controller.setArrowMode(false);

    toolBar.resized();
}

void OrnamentBuildPanel::showActiveOrnament()
{
    const juce::String activeUid = ornamentLibraries.activeOrnamentUid;

    ornament              = ornamentLibraries.findOrnament(activeUid);
    document.ornament     = ornament;
    document.nodes        = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    symbolEditor.ornament = ornament;

    canvas.rebuildRequested = true;

    toolBar.symbolPane.setVisible(ornament.isValid());
    toolBar.publishPane.setVisible(ornament.isValid());

    applyView();

    if (ornament.isValid()) {
        nameEditor.bindEditor(ornament, ValueTreeIdentifiers::OrnamentName);
    }

    refreshFigure();

    repaint();
}

void OrnamentBuildPanel::refreshFigure()
{
    const bool canPublish = OrnamentFigure::isComplete(ornament) && OrnamentFigure::statusOf(ornament) != OrnamentStatus::Published;

    toolBar.publishButton->setEnabled(ornament.isValid() && canPublish);

    canvas.refreshHost();
}

void OrnamentBuildPanel::publishOrnament(Replacing replacing)
{
    const juce::Component::SafePointer<OrnamentBuildPanel> safeThis(this);

    const OrnamentProperties ornamentInfo(ornament);

    const juce::String ornamentName = ornamentInfo.ornamentName;

    KitUI::Dialog dialog;

    if (replacing == Replacing::AnyVersion || ! publishedLibraries.holdsOtherVersion(ornament)) {
        if (! publishedLibraries.publish(ornament)) {
            KitUI::Dialog::showNotice(*this, "Not published", "The ornament could not be written to its library's folder on disk.");
        }

        return;
    }

    dialog.title   = "Ornament changed in its library";
    dialog.message = ornamentName + " was published from another patch after this patch last took its library. Replace that version with this one?";

    dialog.addButton("Replace", [safeThis]() {
        if (safeThis != nullptr) {
            safeThis->publishOrnament(Replacing::AnyVersion);
        }
    });

    dialog.addButton("Cancel", nullptr);

    dialog.show(*this);
}

void OrnamentBuildPanel::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property == ValueTreeIdentifiers::ActiveOrnamentUid) {
        showActiveOrnament();

        return;
    }

    if (tree == ornament && property == ValueTreeIdentifiers::OrnamentSymbol) {
        symbolEditor.repaint();
    }

    if (tree == ornament || tree.isAChildOf(ornament)) {
        refreshFigure();
    }
}

void OrnamentBuildPanel::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    const bool figureReplaced = parent == ornament && child.getType() == ValueTreeIdentifiers::OrnamentFigure;

    if (child.getType() == ValueTreeIdentifiers::OrnamentLibrary || figureReplaced) {
        showActiveOrnament();

        return;
    }

    if (parent == ornament || parent.isAChildOf(ornament)) {
        refreshFigure();
    }
}

void OrnamentBuildPanel::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int index)
{
    const bool figureReplaced = parent == ornament && child.getType() == ValueTreeIdentifiers::OrnamentFigure;

    if (child.getType() == ValueTreeIdentifiers::OrnamentLibrary || figureReplaced) {
        showActiveOrnament();

        return;
    }

    if (parent == ornament || parent.isAChildOf(ornament)) {
        refreshFigure();
    }
}

void OrnamentBuildPanel::configureNameAndPort()
{
    nameEditor.autoFitText = true;
    nameEditor.fontStyle   = KitUI::Theme::FontStyle::SemiBold;
    port.initialViewCentre = { OrnamentCanvas::initialViewColumns * OrnamentInfo::pixelsPerRow, 0.0f };

    nameEditor.setFormat(std::make_unique<KitUI::TextFormat>(KitUI::TextFormat::labelTextLength, KitUI::TextFormat::labelCharacters));
    nameEditor.setJustification(juce::Justification::centredLeft);
    nameEditor.setTooltip("Ornament name");

    port.onTransformChanged = [this](const juce::AffineTransform& viewTransform, float) {
        canvas.viewTransform  = viewTransform;
        canvas.modelTransform = viewTransform.inverted();
    };

    canvas.addMouseListener(&controller, true);
}

void OrnamentBuildPanel::wireToolBar()
{
    toolBar.publishButton->onClick = [this]() { publishOrnament(Replacing::TakenVersion); };

    toolBar.symbolButton->onClick = [this]() {
        if (view == BuildView::Figure) {
            view = BuildView::Symbol;
        }
        else {
            view = BuildView::Figure;
        }

        applyView();
    };
}

void OrnamentBuildPanel::wireToolSelection()
{
    toolBar.nodePane.onSelectionChanged = [this](const KitUI::IconButton* selected) {
        if (selected == toolBar.hostButton) {
            controller.switchClickMode(OrnamentFigureController::ClickMode::PickHost);
        }
        else if (selected == toolBar.nodeButton) {
            controller.setArrowMode(false);
            controller.switchClickMode(OrnamentFigureController::ClickMode::Build);
        }
        else {
            controller.setArrowMode(true);
        }
    };

    controller.onClickModeChanged = [this]() { showSelectedTool(); };
    controller.onArrowModeChanged = [this]() { showSelectedTool(); };
}

void OrnamentBuildPanel::showSelectedTool()
{
    KitUI::IconButton* selectedButton = toolBar.nodeButton;

    if (controller.arrowGestures.arrowMode) {
        selectedButton = nullptr;
    }

    if (controller.clickMode == OrnamentFigureController::ClickMode::PickHost) {
        selectedButton = toolBar.hostButton;
    }

    toolBar.nodePane.setSelectedButton(selectedButton);
}
