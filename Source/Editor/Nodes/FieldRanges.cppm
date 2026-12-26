export module SequenceTree.Editor:FieldRanges;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    FieldRanges gives the node on the canvas and its settings panel the same input limits and
    units. For example, both present a branch's probability as a percentage.
*/

namespace FieldRanges
{

inline constexpr int minimumEditableSwitchCountLimit = 1;

inline const KitUI::NumberRange countLimit        { .minimum = NodeInfo::minimumCountLimit,       .maximum = NodeInfo::maximumCountLimit };
inline const KitUI::NumberRange switchCountLimit  { .minimum = minimumEditableSwitchCountLimit,   .maximum = NodeInfo::maximumSwitchCountLimit };
inline const KitUI::NumberRange subLoopCountLimit { .minimum = NodeInfo::minimumSubLoopLimit,     .maximum = NodeInfo::maximumSubLoopLimit };

inline const KitUI::NumberRange repeatValue { .minimum = NodeInfo::minimumRepeatValue, .maximum = NodeInfo::maximumRepeatValue, .prefix = "x" };
inline const KitUI::NumberRange probability { .minimum = NodeInfo::minimumProbability, .maximum = NodeInfo::maximumProbability, .suffix = "%" };

inline const KitUI::NumberRange midiVelocity { .minimum = NodeInfo::silentMidiVelocity, .maximum = NodeInfo::maximumMidiVelocity };
inline const KitUI::NumberRange midiPitch    { .minimum = NodeInfo::minimumMidiPitch,   .maximum = NodeInfo::maximumMidiPitch };
inline const KitUI::NumberRange midiChannel  { .minimum = NodeInfo::minimumMidiChannel, .maximum = NodeInfo::maximumMidiChannel };

}
