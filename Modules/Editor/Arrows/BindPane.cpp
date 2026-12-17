module;

#include <cstddef>
#include <initializer_list>
#include <memory>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

BindPane::BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager)
    : canvasSettings(canvasSettings),
      xAxis         { nullptr, SpaceRow(undoManager) },
      yAxis         { nullptr, SpaceRow(undoManager) }
{
    xAxis.properties = { ValueTreeIdentifiers::ArrowXBinding, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace,
                         ValueTreeIdentifiers::ArrowXSemitonesPerSpace, ValueTreeIdentifiers::ArrowXTarget };

    yAxis.properties = { ValueTreeIdentifiers::ArrowYBinding, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace,
                         ValueTreeIdentifiers::ArrowYSemitonesPerSpace, ValueTreeIdentifiers::ArrowYTarget };

    configureAxis(xAxis, "X");
    configureAxis(yAxis, "Y");

    this->canvasSettings.addListener(this);
}

BindPane::~BindPane()
{
    canvasSettings.removeListener(this);
}

void BindPane::configureAxis(BindAxis& axis, const juce::String& text)
{
    axis.button               = &addButton(text + " Binding", [this, &axis]() { toggleAxis(axis); });
    axis.button->onRightClick = [this, &axis]() { showAxisMenu(axis); };
    axis.button->state.look   = ArsNovaUI::ButtonState::Look::Raised;
    axis.button->setText(text);

    configureField(axis.spaceRow.millisecondsField, axis.properties.milliseconds, millisecondsSpec);
    configureField(axis.spaceRow.semitonesField,    axis.properties.semitones,    semitonesSpec);

    valueTreePropertyChanged(canvasSettings, axis.properties.binding);
    valueTreePropertyChanged(canvasSettings, axis.properties.target);
}

void BindPane::configureField(ArsNovaUI::MenuFieldRow& field, const juce::Identifier& property, const FieldSpec& spec)
{
    field.label.setText(spec.label, juce::dontSendNotification);

    field.editor.setTooltip(spec.tooltip);
    field.editor.setFormat(std::make_unique<ArsNovaUI::NumberFormat>(spec.lowest, spec.highest));
    field.editor.boundValue.referTo(canvasSettings.getPropertyAsValue(property, nullptr));
}

void BindPane::toggleAxis(BindAxis& axis)
{
    const int storedBinding = canvasSettings.getProperty(axis.properties.binding);
    const int storedTarget  = canvasSettings.getProperty(axis.properties.target);
    const int noBinding     = static_cast<int>(ArrowInfo::Binding::NoBind);

    int toggledBinding = noBinding;

    if (storedBinding == noBinding) {
        toggledBinding = storedTarget;
    }

    canvasSettings.setProperty(axis.properties.binding, toggledBinding, nullptr);
}

void BindPane::showAxisMenu(BindAxis& axis)
{
    ArsNovaUI::ContextMenu menu;

    for (const BindTarget& target : bindTargets) {
        const int targetBinding = static_cast<int>(target.binding);

        auto chooseTarget = [this, &axis, targetBinding]() {
            canvasSettings.setProperty(axis.properties.target,  targetBinding, nullptr);
            canvasSettings.setProperty(axis.properties.binding, targetBinding, nullptr);
        };

        auto isChosen = [this, &axis, targetBinding]() {
            return static_cast<int>(canvasSettings.getProperty(axis.properties.binding)) == targetBinding;
        };

        menu.addLiveToggle(target.label, chooseTarget, isChosen);
    }

    menu.addSeparator();

    menu.addComponent(axis.spaceRow, ArsNovaUI::Theme::menuContentWidth, ArsNovaUI::Theme::popupMenuItemHeight);

    menu.show(*axis.button);
}

void BindPane::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree != canvasSettings) {
        return;
    }

    for (BindAxis* axis : { &xAxis, &yAxis }) {
        if (property == axis->properties.target) {
            const int storedTarget = canvasSettings.getProperty(property);

            const auto target = static_cast<ArrowInfo::Binding>(storedTarget);

            axis->spaceRow.showTarget(target);
        }

        if (property == axis->properties.binding) {
            const int storedBinding = canvasSettings.getProperty(property);

            const bool isBound = static_cast<ArrowInfo::Binding>(storedBinding) != ArrowInfo::Binding::NoBind;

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
