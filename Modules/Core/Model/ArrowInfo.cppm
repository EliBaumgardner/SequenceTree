module;

#include <algorithm>
#include <cmath>
#include <cstddef>

export module SequenceTree.Core:ArrowInfo;

import :NodeInfo;

/*
    ArrowInfo::Settings describes how an arrow changes the pitch and timing of notes. The user can
    assign the horizontal and vertical distances between nodes to pitch or duration independently.

    pitchOffsetFromDelta converts signed distances to semitones. durationFromDelta uses absolute
    distances unless the user specified a fixed duration. The fraction of that duration for which
    a note sounds can change without moving the next note.
*/

export namespace ArrowInfo
{

enum class Type    { Node   = 0, Traversal = 2, CrossRootTree = 3, StepIntoTree = 4 };
enum class Binding { NoBind = 0, PitchBind = 1, DurationBind  = 2 };

inline constexpr int    defaultMillisecondsPerSpace = 250;
inline constexpr int    defaultSemitonesPerSpace    = 1;

inline constexpr int    minimumMillisecondsPerSpace = 1;
inline constexpr int    minimumSemitonesPerSpace    = 1;

inline constexpr int    maximumMillisecondsPerSpace = 60000;
inline constexpr int    maximumSemitonesPerSpace    = 24;

inline constexpr int    noDurationOverride    = -1;

inline constexpr double maximumSemitoneOffset = 127.0;

inline constexpr double defaultDurationRatio = 1.0;
inline constexpr double minimumDurationRatio = 0.0;

inline constexpr float pixelsPerGridSpace = 100.0f;

struct Settings {
    Type type = Type::Node;

    Binding xBinding = Binding::DurationBind;
    Binding yBinding = Binding::PitchBind;

    int xMillisecondsPerSpace = defaultMillisecondsPerSpace;
    int yMillisecondsPerSpace = defaultMillisecondsPerSpace;

    int xSemitonesPerSpace = defaultSemitonesPerSpace;
    int ySemitonesPerSpace = defaultSemitonesPerSpace;

    int durationOverride = noDurationOverride;

    double durationRatio = defaultDurationRatio;

    bool isSynced = true;

    static bool bindsTo(const Settings& info, Binding binding)
    {
        return info.xBinding == binding || info.yBinding == binding;
    }

    static double durationFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        double milliseconds = 0.0;

        if (info.durationOverride != noDurationOverride) {
            return std::clamp<double>(info.durationOverride, 0.0, NodeInfo::maximumDurationMs);
        }

        if (info.xBinding == Binding::DurationBind) {
            milliseconds += std::abs(offsetX) / pixelsPerGridSpace * info.xMillisecondsPerSpace;
        }

        if (info.yBinding == Binding::DurationBind) {
            milliseconds += std::abs(offsetY) / pixelsPerGridSpace * info.yMillisecondsPerSpace;
        }

        const double durationMs = std::min(milliseconds, NodeInfo::maximumDurationMs);

        return durationMs;
    }

    static int pitchOffsetFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        double semitones = 0.0;

        if (info.xBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetX / pixelsPerGridSpace);

            semitones += wholeGridSpaces * info.xSemitonesPerSpace;
        }

        if (info.yBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetY / pixelsPerGridSpace);

            semitones -= wholeGridSpaces * info.ySemitonesPerSpace;
        }

        const double clampedSemitones = std::clamp(semitones, -maximumSemitoneOffset, maximumSemitoneOffset);

        return static_cast<int>(std::round(clampedSemitones));
    }
};

}
