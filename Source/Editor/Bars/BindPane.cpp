module SequenceTree.Editor;

BindPane::BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager)
    : canvasSettings(canvasSettings),
      xAxis         { nullptr, SpaceRow(undoManager), { settings.xBinding, settings.xMillisecondsPerSpace, settings.xSemitonesPerSpace, settings.xTarget } },
      yAxis         { nullptr, SpaceRow(undoManager), { settings.yBinding, settings.yMillisecondsPerSpace, settings.ySemitonesPerSpace, settings.yTarget } }
{
    configureAxis(xAxis, "X");
    configureAxis(yAxis, "Y");
}

void BindPane::configureAxis(BindAxis& axis, const juce::String& text)
{
    axis.button               = &addButton(text + " Binding", [this, &axis]() { toggleAxis(axis); });
    axis.button->onRightClick = [this, &axis]() { showAxisMenu(axis); };
    axis.button->state.look   = KitUI::ButtonState::Look::Raised;
    axis.button->setText(text);

    configureField(axis.spaceRow.millisecondsField, axis.properties.milliseconds, millisecondsSpec);
    configureField(axis.spaceRow.semitonesField,    axis.properties.semitones,    semitonesSpec);

    valueTreePropertyChanged(canvasSettings, axis.properties.binding.getPropertyID());
    valueTreePropertyChanged(canvasSettings, axis.properties.target.getPropertyID());
}

void BindPane::configureField(KitUI::MenuFieldRow& field, juce::CachedValue<int>& property, const FieldSpec& spec)
{
    field.label.setText(spec.label, juce::dontSendNotification);

    field.editor.setTooltip(spec.tooltip);
    field.editor.setFormat(std::make_unique<KitUI::NumberFormat>(spec.minimum, spec.maximum));

    field.editor.boundValue.referTo(property.getPropertyAsValue());
}

void BindPane::toggleAxis(BindAxis& axis)
{
    const int noBinding = static_cast<int>(ArrowInfo::Binding::NoBind);

    int toggledBinding = noBinding;

    if (axis.properties.binding == noBinding) {
        toggledBinding = axis.properties.target;
    }

    axis.properties.binding.setValue(toggledBinding, JuceKit::Edit::untracked);
}

void BindPane::showAxisMenu(BindAxis& axis)
{
    KitUI::ContextMenu menu;

    for (const BindTarget& target : bindTargets) {
        const int targetBinding = static_cast<int>(target.binding);

        auto chooseTarget = [&axis, targetBinding]() {
            axis.properties.target .setValue(targetBinding, JuceKit::Edit::untracked);
            axis.properties.binding.setValue(targetBinding, JuceKit::Edit::untracked);
        };

        auto isChosen = [&axis, targetBinding]() { return axis.properties.binding == targetBinding; };

        menu.addLiveToggle(target.label, chooseTarget, isChosen);
    }

    menu.addSeparator();

    menu.addComponent(axis.spaceRow, KitUI::Theme::menuContentWidth, KitUI::Theme::popupMenuItemHeight);

    menu.show(*axis.button);
}

void BindPane::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree != canvasSettings) {
        return;
    }

    for (BindAxis* axis : { &xAxis, &yAxis }) {
        axis->properties.target .forceUpdateOfCachedValue();
        axis->properties.binding.forceUpdateOfCachedValue();

        if (property == axis->properties.target.getPropertyID()) {
            const auto target = static_cast<ArrowInfo::Binding>(axis->properties.target.get());

            axis->spaceRow.showTarget(target);
        }

        if (property == axis->properties.binding.getPropertyID()) {
            const bool isBound = static_cast<ArrowInfo::Binding>(axis->properties.binding.get()) != ArrowInfo::Binding::NoBind;

            axis->button->setSelected(isBound);
        }
    }
}

BindPane::SpaceRow::SpaceRow(juce::UndoManager& undoManager)
    : millisecondsField(undoManager),
      semitonesField   (undoManager)
{
    addChildComponent(millisecondsField);
    addChildComponent(semitonesField);
}

void BindPane::SpaceRow::resized()
{
    millisecondsField.setBounds(getLocalBounds());
    semitonesField.setBounds(getLocalBounds());
}

void BindPane::SpaceRow::showTarget(ArrowInfo::Binding target)
{
    const bool targetsPitch = target == ArrowInfo::Binding::PitchBind;

    semitonesField.setVisible(targetsPitch);
    millisecondsField.setVisible(! targetsPitch);
}
