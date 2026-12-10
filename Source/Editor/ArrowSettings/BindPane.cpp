#include "BindPane.h"
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

BindPane::BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager)
    : canvasSettings(canvasSettings),
      xAxis         { nullptr, SpaceRow(undoManager), ValueTreeIdentifiers::ArrowXBinding,
                      ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, ValueTreeIdentifiers::ArrowXSemitonesPerSpace, ValueTreeIdentifiers::ArrowXTarget },
      yAxis         { nullptr, SpaceRow(undoManager), ValueTreeIdentifiers::ArrowYBinding,
                      ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, ValueTreeIdentifiers::ArrowYSemitonesPerSpace, ValueTreeIdentifiers::ArrowYTarget }
{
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

    configureField(axis.spaceRow.millisecondsField, axis.millisecondsProperty, "ms / grid", "Milliseconds of duration one grid square adds",
                   ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace);
    configureField(axis.spaceRow.semitonesField,    axis.semitonesProperty,    "semitones / grid", "Semitones of pitch one grid square adds",
                   ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace);

    valueTreePropertyChanged(canvasSettings, axis.bindingProperty);
    valueTreePropertyChanged(canvasSettings, axis.targetProperty);
}

void BindPane::configureField(MenuFieldRow& field, const juce::Identifier& property, const juce::String& label,
                              const juce::String& tooltip, int lowest, int highest)
{
    field.label.setText(label, juce::dontSendNotification);
    field.editor.setTooltip(tooltip);

    field.editor.setFormat(std::make_unique<ArsNovaUI::NumberFormat>(lowest, highest));

    field.editor.boundValue.referTo(canvasSettings.getPropertyAsValue(property, nullptr));
}

void BindPane::toggleAxis(BindAxis& axis)
{
    const int storedBinding = canvasSettings.getProperty(axis.bindingProperty);
    const int storedTarget  = canvasSettings.getProperty(axis.targetProperty);
    const int noBinding     = static_cast<int>(ArrowInfo::Binding::NoBind);

    int toggledBinding = noBinding;

    if (storedBinding == noBinding) {
        toggledBinding = storedTarget;
    }

    canvasSettings.setProperty(axis.bindingProperty, toggledBinding, nullptr);
}

void BindPane::showAxisMenu(BindAxis& axis)
{
    ArsNovaUI::ContextMenu menu;

    for (const BindTarget& target : bindTargets) {
        const int targetBinding = static_cast<int>(target.binding);

        auto chooseTarget = [this, &axis, targetBinding]() {
            canvasSettings.setProperty(axis.targetProperty,  targetBinding, nullptr);
            canvasSettings.setProperty(axis.bindingProperty, targetBinding, nullptr);
        };

        auto isChosen = [this, &axis, targetBinding]() {
            return static_cast<int>(canvasSettings.getProperty(axis.bindingProperty)) == targetBinding;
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
        if (property == axis->targetProperty) {
            const int storedTarget = canvasSettings.getProperty(property);

            axis->spaceRow.showTarget(static_cast<ArrowInfo::Binding>(storedTarget));
        }

        if (property == axis->bindingProperty) {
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
