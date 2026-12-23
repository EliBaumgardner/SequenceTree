module SequenceTree.Editor;

OrnamentTile::OrnamentTile(OrnamentLibraries& ornamentLibraries, juce::ValueTree ornament, juce::UndoManager& undoManager)
    : ornament         (ornament),
      ornamentLibraries(ornamentLibraries),
      undoManager      (undoManager),
      nameTag          (undoManager)
{
    nameTag.autoFitText = true;
    nameTag.fontStyle   = KitUI::Theme::FontStyle::Regular;

    nameTag.setFormat(std::make_unique<KitUI::TextFormat>(KitUI::TextFormat::labelTextLength, KitUI::TextFormat::labelCharacters));
    nameTag.bindEditor(ornament, ValueTreeIdentifiers::OrnamentName);
    nameTag.setTooltip("Ornament name");
    setTooltip("Select ornament");

    setSize(tileWidth, tileHeight);

    nameTag.setBounds(getLocalBounds().removeFromBottom(nameTagHeight).reduced(nameTagInset, 0));

    addAndMakeVisible(nameTag);

    this->ornament.addListener(this);
}

OrnamentTile::~OrnamentTile()
{
    ornament.removeListener(this);
}

void OrnamentTile::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const auto bounds = getLocalBounds().toFloat().reduced(KitUI::Theme::borderThickness);
    const auto symbol = getLocalBounds().withTrimmedTop(markerHeight).withTrimmedBottom(nameTagHeight).reduced(nameTagInset).toFloat();
    const auto marker = getLocalBounds().removeFromTop(markerHeight).reduced(nameTagInset, 0);

    const juce::String activeUid = ornamentLibraries.activeOrnamentUid;

    juce::Colour fill   = lookAndFeel.raisedColour;
    juce::Colour border = lookAndFeel.borderColour;

    const OrnamentProperties properties(ornament);

    const juce::String ornamentUid = properties.ornamentUid;

    if (! appearance.has_value()) {
        readAppearance();
    }

    if (activeUid == ornamentUid) {
        fill   = lookAndFeel.selectedColour;
        border = lookAndFeel.accentColour;
    }

    graphics.setColour(fill);
    graphics.fillRoundedRectangle(bounds, KitUI::Theme::paneCornerRadius);

    graphics.setColour(border);
    graphics.drawRoundedRectangle(bounds, KitUI::Theme::paneCornerRadius, KitUI::Theme::borderThickness);

    graphics.setColour(lookAndFeel.mutedTextColour);
    graphics.setFont(lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::labelFontHeight));
    graphics.drawText(appearance->status, marker, juce::Justification::centredRight, true);

    graphics.setColour(lookAndFeel.textColour);

    lookAndFeel.drawStrokeSymbol(graphics, symbol, appearance->symbolStrokes);
}

void OrnamentTile::mouseDown(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu()) {
        confirmRemove();

        return;
    }

    const OrnamentProperties properties(ornament);

    ornamentLibraries.activeOrnamentUid.setValue(properties.ornamentUid, nullptr);
}

void OrnamentTile::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&)
{
    forgetAppearance();
}

void OrnamentTile::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&)
{
    forgetAppearance();
}

void OrnamentTile::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    forgetAppearance();
}

void OrnamentTile::readAppearance()
{
    const OrnamentProperties properties(ornament);

    const juce::String storedSymbol = properties.symbol;

    Appearance current;

    current.symbolStrokes = OrnamentSymbol::read(storedSymbol);

    switch (OrnamentFigure::statusOf(ornament)) {
        case OrnamentStatus::Draft:          current.status = "draft";       break;
        case OrnamentStatus::ChangesPending: current.status = "unpublished"; break;
        case OrnamentStatus::Published:                                      break;
    }

    appearance = std::move(current);
}

void OrnamentTile::forgetAppearance()
{
    appearance.reset();

    repaint();
}

void OrnamentTile::confirmRemove()
{
    const OrnamentProperties properties(ornament);

    const juce::String uid = properties.ornamentUid;

    KitUI::ContextMenu menu;

    menu.addItem("duplicate", KitUI::ContextMenu::ItemKind::Action, [this, uid]() {
        undoManager.beginNewTransaction();

        ornamentLibraries.duplicateOrnament(uid, &undoManager);
    });

    menu.addItem("remove...", KitUI::ContextMenu::ItemKind::Action, [this]() { confirmDelete(); });

    menu.show(*this);
}

void OrnamentTile::confirmDelete()
{
    const OrnamentProperties properties(ornament);

    const juce::String uid  = properties.ornamentUid;
    const juce::String name = properties.ornamentName;

    KitUI::Dialog dialog;

    dialog.title   = "Remove ornament";
    dialog.message = "Remove \"" + name + "\" from this patch? A copy published to its library stays on disk.";

    dialog.addButton("Remove", [&libraries = ornamentLibraries, &undoManager = undoManager, uid]() {
        undoManager.beginNewTransaction();

        libraries.removeOrnament(uid, &undoManager);
    });

    dialog.addButton("Cancel", nullptr);
    dialog.show(*this);
}
