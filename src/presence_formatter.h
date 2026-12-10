#pragma once

#include "config.h"
#include "game_state.h"

#include <cstdint>
#include <string>

namespace vicerpc {

enum class PriorityTier {
    FreeRoam = 0,
    Paused = 1,
    Wanted = 2,
    InMission = 3,
    DeadOrBusted = 4
};

struct DiscordActivity {
    std::string details;
    std::string state;
    std::string largeImageKey;
    std::string largeImageText;
    std::string smallImageKey;
    std::string smallImageText;
    int64_t startTimestamp = 0;  // Unix epoch seconds (0 = omit)

    bool operator==(const DiscordActivity& o) const {
        return details == o.details &&
               state == o.state &&
               largeImageKey == o.largeImageKey &&
               largeImageText == o.largeImageText &&
               smallImageKey == o.smallImageKey &&
               smallImageText == o.smallImageText &&
               startTimestamp == o.startTimestamp;
    }
    bool operator!=(const DiscordActivity& o) const { return !(*this == o); }
};

struct FormattedPresence {
    DiscordActivity activity;
    PriorityTier tier = PriorityTier::FreeRoam;
};

class PresenceFormatter {
public:
    explicit PresenceFormatter(const Config& config);

    // Evaluates current priority tier and builds a DiscordActivity.
    // Set `advanceSlide = true` when the normal rotation timer has elapsed.
    FormattedPresence Format(const GameState& gs, int64_t sessionStartEpoch, bool advanceSlide);

    // Helper for checking what priority tier a GameState belongs to without mutating slide index.
    PriorityTier ClassifyTier(const GameState& gs) const;

private:
    std::string FormatSpeed(float metersPerSec) const;
    std::string FormatClock(int hours, int minutes) const;
    std::string FormatWantedStars(int stars) const;
    std::string GetZoneOrDefault(const GameState& gs) const;
    std::string GetCharacterName(const GameState& gs) const;
    std::string GetVehicleVerb(VehicleKind kind) const;

    void ApplyLargeImage(const GameState& gs, DiscordActivity& act) const;
    void ApplyCharacterSmallImage(const GameState& gs, DiscordActivity& act) const;

    bool TryFormatSlide(const std::string& slideKey, const GameState& gs,
                        std::string& outDetails, std::string& outState) const;

    Config cfg_;
    size_t slideIndex_ = 0;
};

}  // namespace vicerpc
