#pragma once

#include <algorithm>
#include <cmath>

/*
    The settings of one arrow as a plain value, and the two rules that turn an arrow's length into
    music. An arrow's horizontal and vertical extent can each be bound to pitch, to duration or to
    nothing, with a multiplier for each direction. Its duration is the distance along every
    direction bound to duration, at 250 ms per grid space and capped at an hour, unless the user
    typed a fixed duration; its pitch change is the distance along every direction bound to pitch,
    in whole semitones, rising as the arrow points up. The settings also hold the arrow's type and
    whether an arrow into a modulator is synced.

    ArrowBindingOps keeps the settings in the saved graph, and the canvas, the audio model and the
    clipboard use the two conversions.
*/

namespace ArrowInfo
{

enum class Type    { Node   = 0, Traversal    = 2, CrossRootTree = 3, StepIntoTree = 4 };
enum class Binding { NoBind = 0, PitchBind  = 1, DurationBind = 2 };

inline constexpr int    noDurationOverride             = -1;
inline constexpr float  pixelsPerGridSpace             = 50.0f;
inline constexpr double millisecondsPerGridSpace       = 250.0;
inline constexpr double semitonesPerGridSpace          = 1.0;
inline constexpr double maximumDurationMs              = 3600000.0;
inline constexpr double millisecondsPerSecond          = 1000.0;
inline constexpr int    millisecondsPerDurationPercent = 10;
inline constexpr int    maximumDurationPercent         = 100;
inline constexpr double maximumSemitoneOffset          = 127.0;

struct Settings {
    Type type = Type::Node;

    Binding xBinding = Binding::DurationBind;
    Binding yBinding = Binding::PitchBind;

    double xMultiplier = 1.0;
    double yMultiplier = 1.0;

    bool isSynced = true;

    int durationOverride = noDurationOverride;

    static bool bindsTo(const Settings& info, Binding binding)
    {
        return info.xBinding == binding || info.yBinding == binding;
    }
    //template maybe
    static int durationFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        if (info.durationOverride != noDurationOverride) {
            return info.durationOverride;
        }

        double gridSpaces = 0.0;

        if (info.xBinding == Binding::DurationBind) {
            gridSpaces += std::abs(offsetX) * info.xMultiplier / pixelsPerGridSpace;
        }

        if (info.yBinding == Binding::DurationBind) {
            gridSpaces += std::abs(offsetY) * info.yMultiplier / pixelsPerGridSpace;
        }

        const double durationMs = std::min(gridSpaces * millisecondsPerGridSpace, maximumDurationMs);

        return static_cast<int>(durationMs);
    }

    static int pitchOffsetFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        double semitones = 0.0;

        if (info.xBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetX / pixelsPerGridSpace);

            semitones += wholeGridSpaces * semitonesPerGridSpace * info.xMultiplier;
        }

        if (info.yBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetY / pixelsPerGridSpace);

            semitones -= wholeGridSpaces * semitonesPerGridSpace * info.yMultiplier;
        }

        const double clampedSemitones = std::clamp(semitones, -maximumSemitoneOffset, maximumSemitoneOffset);

        return static_cast<int>(std::round(clampedSemitones));
    }
};

}
