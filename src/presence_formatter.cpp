#include "presence_formatter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vicerpc {

namespace {

constexpr const char* kBullet = " \xE2\x80\xA2 ";  // " • "
constexpr const char* kEmDash = " \xE2\x80\x94 ";  // " — "
constexpr const char* kStarFull = "\xE2\x98\x85";  // "★"
constexpr const char* kStarEmpty = "\xE2\x98\x86"; // "☆"

// Truncate UTF-8 string cleanly to at most `maxBytes` without splitting a multi-byte sequence.
std::string TruncateUtf8(const std::string& s, size_t maxBytes = 128) {
    if (s.size() <= maxBytes) return s;
    size_t len = maxBytes;
    while (len > 0 && (static_cast<unsigned char>(s[len]) & 0xC0) == 0x80) {
        --len;
    }
    return s.substr(0, len);
}

void SanitizeActivity(DiscordActivity& act) {
    act.details = TruncateUtf8(act.details, 128);
    act.state = TruncateUtf8(act.state, 128);
    act.largeImageText = TruncateUtf8(act.largeImageText, 128);
    act.smallImageText = TruncateUtf8(act.smallImageText, 128);
}

}  // namespace

PresenceFormatter::PresenceFormatter(const Config& config) : cfg_(config) {}

PriorityTier PresenceFormatter::ClassifyTier(const GameState& gs) const {
    if (!gs.valid) return PriorityTier::FreeRoam;
    if (cfg_.showWanted && gs.wantedLevel > 0) return PriorityTier::Wanted;
    if (gs.isDead || gs.isBusted) return PriorityTier::DeadOrBusted;
    if (gs.inMission) return PriorityTier::InMission;
    if (cfg_.showPaused && gs.isPaused) return PriorityTier::Paused;
    return PriorityTier::FreeRoam;
}

std::string PresenceFormatter::FormatSpeed(float metersPerSec) const {
    float val = (cfg_.speedUnit == SpeedUnit::KPH)
                    ? (metersPerSec * 3.6f)
                    : (metersPerSec * 2.236936f);
    int rounded = static_cast<int>(std::lround(std::max(0.0f, val)));
    const char* unit = (cfg_.speedUnit == SpeedUnit::KPH) ? "KPH" : "MPH";
    return std::to_string(rounded) + " " + unit;
}

std::string PresenceFormatter::FormatClock(int hours, int minutes) const {
    int h = ((hours % 24) + 24) % 24;
    int m = ((minutes % 60) + 60) % 60;
    char buf[16];
    if (cfg_.timeFormat == TimeFormat::Hour24) {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    } else {
        const char* ampm = (h >= 12) ? "PM" : "AM";
        int h12 = h % 12;
        if (h12 == 0) h12 = 12;
        std::snprintf(buf, sizeof(buf), "%d:%02d %s", h12, m, ampm);
    }
    return buf;
}

std::string PresenceFormatter::FormatWantedStars(int stars) const {
    int clamped = std::max(1, std::min(5, stars));
    std::string out = "Wanted (";
    for (int i = 0; i < 5; ++i) {
        out += (i < clamped) ? kStarFull : kStarEmpty;
    }
    out += ")";
    return out;
}

std::string PresenceFormatter::GetZoneOrDefault(const GameState& gs) const {
    if (!gs.zoneName.empty()) return gs.zoneName;
    return "Leonida";
}

std::string PresenceFormatter::GetCharacterName(const GameState& gs) const {
    switch (gs.protagonist) {
        case Protagonist::Jason: return "Jason";
        case Protagonist::Lucia: return "Lucia";
        default: return {};
    }
}

std::string PresenceFormatter::GetVehicleVerb(VehicleKind kind) const {
    switch (kind) {
        case VehicleKind::Boat:       return "Boating";
        case VehicleKind::Helicopter:
        case VehicleKind::Plane:      return "Flying";
        case VehicleKind::Bike:       return "Riding";
        case VehicleKind::Train:      return "Riding";
        default:                      return "Driving";
    }
}

void PresenceFormatter::ApplyLargeImage(const GameState& gs, DiscordActivity& act) const {
    if (cfg_.showLocation && !gs.zoneAssetKey.empty()) {
        act.largeImageKey = gs.zoneAssetKey;
    } else {
        act.largeImageKey = cfg_.defaultLargeImage;
    }

    if (cfg_.showLocation && !gs.zoneName.empty()) {
        if (!gs.streetName.empty()) {
            act.largeImageText = gs.zoneName + kEmDash + gs.streetName;
        } else {
            act.largeImageText = gs.zoneName;
        }
    } else if (cfg_.showLocation && !gs.streetName.empty()) {
        act.largeImageText = gs.streetName;
    } else {
        act.largeImageText = "Grand Theft Auto VI";
    }
}

void PresenceFormatter::ApplyCharacterSmallImage(const GameState& gs, DiscordActivity& act) const {
    if (!cfg_.showCharacter) return;

    switch (gs.protagonist) {
        case Protagonist::Jason:
            if (!cfg_.jasonIcon.empty()) {
                act.smallImageKey = cfg_.jasonIcon;
                act.smallImageText = "Playing as Jason";
            }
            break;
        case Protagonist::Lucia:
            if (!cfg_.luciaIcon.empty()) {
                act.smallImageKey = cfg_.luciaIcon;
                act.smallImageText = "Playing as Lucia";
            }
            break;
        default:
            if (!cfg_.unknownCharIcon.empty()) {
                act.smallImageKey = cfg_.unknownCharIcon;
                act.smallImageText = "Grand Theft Auto VI";
            }
            break;
    }
}

bool PresenceFormatter::TryFormatSlide(const std::string& slideKey, const GameState& gs,
                                       std::string& outDetails, std::string& outState) const {
    const std::string zone = GetZoneOrDefault(gs);

    if (slideKey == "location") {
        if (!cfg_.showLocation) return false;
        if (gs.inVehicle) {
            outDetails = "Cruising through " + zone;
        } else {
            outDetails = "Exploring " + zone;
        }
        if (!gs.streetName.empty()) {
            outState = gs.streetName;
        } else {
            std::string charName = GetCharacterName(gs);
            outState = !charName.empty() ? ("Playing as " + charName) : "Free Roam";
        }
        return true;
    }

    if (slideKey == "vehicle") {
        if (!cfg_.showVehicle || !gs.inVehicle) return false;
        std::string verb = GetVehicleVerb(gs.vehicleKind);
        if (!gs.vehicleName.empty()) {
            outDetails = verb + " " + gs.vehicleName;
        } else {
            switch (gs.vehicleKind) {
                case VehicleKind::Boat:       outDetails = "Out on the water"; break;
                case VehicleKind::Helicopter: outDetails = "Flying a Helicopter"; break;
                case VehicleKind::Plane:      outDetails = "Flying an Aircraft"; break;
                case VehicleKind::Bike:       outDetails = "Riding a Bike"; break;
                case VehicleKind::Train:      outDetails = "Riding a Train"; break;
                default:                      outDetails = "Cruising through " + zone; break;
            }
        }
        const bool isMoving = (gs.speedMetersPerSec >= 0.45f);
        std::string speedStr = isMoving ? FormatSpeed(gs.speedMetersPerSec) : "Parked";
        std::string charName = GetCharacterName(gs);
        if (!gs.vehicleClass.empty()) {
            outState = speedStr + kBullet + gs.vehicleClass;
        } else if (!gs.vehicleName.empty()) {
            outState = speedStr + kBullet + zone;
        } else if (!charName.empty()) {
            outState = speedStr + kBullet + "Playing as " + charName;
        } else {
            outState = speedStr;
        }
        return true;
    }

    if (slideKey == "activity") {
        if (!cfg_.showActivity || gs.inVehicle) return false;
        switch (gs.onFootActivity) {
            case OnFootActivity::Diving:
                outDetails = "Diving in " + zone;
                break;
            case OnFootActivity::Swimming:
                outDetails = "Swimming in " + zone;
                break;
            case OnFootActivity::Parachuting:
                outDetails = "Skydiving over " + zone;
                break;
            case OnFootActivity::Falling:
                outDetails = "Freefalling in " + zone;
                break;
            case OnFootActivity::Sprinting:
                outDetails = "Sprinting through " + zone;
                break;
            case OnFootActivity::Running:
                outDetails = "Running through " + zone;
                break;
            case OnFootActivity::Walking:
                outDetails = "Walking through " + zone;
                break;
            default:
                outDetails = "Exploring " + zone;
                break;
        }
        std::string charName = GetCharacterName(gs);
        if (!charName.empty()) {
            outState = "Playing as " + charName;
        } else if (!gs.streetName.empty()) {
            outState = gs.streetName;
        } else {
            outState = "On Foot";
        }
        return true;
    }

    if (slideKey == "weapon") {
        if (!cfg_.showWeapon) return false;
        // Skip cleanly if weapon is neither unarmed nor mapped/classified.
        if (!gs.isUnarmed && gs.weaponName.empty()) return false;
        if (gs.isUnarmed) {
            outDetails = "Unarmed";
        } else {
            outDetails = "Armed with " + gs.weaponName;
        }
        if (gs.armorPercent >= 0) {
            outState = "Health " + std::to_string(gs.healthPercent) + "%" +
                       kBullet + "Armor " + std::to_string(gs.armorPercent) + "%";
        } else {
            outState = "Health " + std::to_string(gs.healthPercent) + "%";
        }
        return true;
    }

    if (slideKey == "weather") {
        if (!cfg_.showTimeWeather) return false;
        if (!gs.hasClock && gs.weatherName.empty()) return false;
        if (gs.hasClock) {
            outDetails = zone + kBullet + FormatClock(gs.clockHours, gs.clockMinutes);
        } else {
            outDetails = zone;
        }
        if (!gs.weatherName.empty()) {
            outState = gs.weatherName;
        } else {
            outState = "Free Roam";
        }
        return true;
    }

    return false;
}

FormattedPresence PresenceFormatter::Format(const GameState& gs, int64_t sessionStartEpoch, bool advanceSlide) {
    FormattedPresence result;
    DiscordActivity& act = result.activity;

    if (cfg_.showElapsedTimer && sessionStartEpoch > 0) {
        act.startTimestamp = sessionStartEpoch;
    }

    if (!gs.valid) {
        act.details = "In Leonida";
        act.state = "Loading...";
        act.largeImageKey = cfg_.defaultLargeImage;
        act.largeImageText = "Grand Theft Auto VI";
        SanitizeActivity(act);
        return result;
    }

    ApplyLargeImage(gs, act);
    result.tier = ClassifyTier(gs);

    const std::string zone = GetZoneOrDefault(gs);

    auto buildAmbientContext = [&]() -> std::string {
        if (!cfg_.showTimeWeather) return {};
        std::string ctx;
        if (gs.hasClock) {
            ctx = FormatClock(gs.clockHours, gs.clockMinutes);
        }
        if (!gs.weatherName.empty()) {
            if (!ctx.empty()) ctx += kBullet;
            ctx += gs.weatherName;
        }
        return ctx;
    };

    // 1. Wanted (Top priority — ALWAYS shown whenever player has stars)
    if (result.tier == PriorityTier::Wanted) {
        int clamped = std::max(1, std::min(5, gs.wantedLevel));
        act.details = FormatWantedStars(clamped);
        if (gs.inVehicle) {
            if (!gs.vehicleName.empty()) {
                act.state = "Fleeing in " + gs.vehicleName + " (" + FormatSpeed(gs.speedMetersPerSec) + ")";
            } else if (gs.speedMetersPerSec >= 0.45f) {
                act.state = "Fleeing through " + zone + " (" + FormatSpeed(gs.speedMetersPerSec) + ")";
            } else {
                act.state = "In a vehicle in " + zone;
            }
        } else {
            act.state = "On foot in " + zone;
        }
        ApplyCharacterSmallImage(gs, act);
        SanitizeActivity(act);
        return result;
    }

    // 2. Dead / Wasted or Busted
    if (result.tier == PriorityTier::DeadOrBusted) {
        if (gs.isBusted) {
            act.details = "Busted";
            if (!cfg_.bustedIcon.empty()) {
                act.smallImageKey = cfg_.bustedIcon;
                act.smallImageText = "Busted";
            } else {
                ApplyCharacterSmallImage(gs, act);
            }
        } else {
            act.details = "Wasted";
            if (!cfg_.wastedIcon.empty()) {
                act.smallImageKey = cfg_.wastedIcon;
                act.smallImageText = "Wasted";
            } else {
                ApplyCharacterSmallImage(gs, act);
            }
        }
        act.state = "In " + zone;
        SanitizeActivity(act);
        return result;
    }

    // 3. In Mission
    if (result.tier == PriorityTier::InMission) {
        act.details = "On a Mission";
        std::string ambient = buildAmbientContext();
        act.state = !ambient.empty() ? (zone + kBullet + ambient) : zone;
        ApplyCharacterSmallImage(gs, act);
        SanitizeActivity(act);
        return result;
    }

    // 4. Paused (optional)
    if (result.tier == PriorityTier::Paused) {
        act.details = "Paused";
        act.state = "In " + zone;
        if (!cfg_.pausedIcon.empty()) {
            act.smallImageKey = cfg_.pausedIcon;
            act.smallImageText = "Game Paused";
        } else {
            ApplyCharacterSmallImage(gs, act);
        }
        SanitizeActivity(act);
        return result;
    }

    // 5. Free Roam — Unified Live Layout (default) or Optional Rotating Slides
    ApplyCharacterSmallImage(gs, act);

    if (cfg_.rotationEnabled && !cfg_.slides.empty()) {
        if (advanceSlide) {
            slideIndex_ = (slideIndex_ + 1) % cfg_.slides.size();
        }
        bool found = false;
        for (size_t offset = 0; offset < cfg_.slides.size(); ++offset) {
            size_t idx = (slideIndex_ + offset) % cfg_.slides.size();
            if (TryFormatSlide(cfg_.slides[idx], gs, act.details, act.state)) {
                slideIndex_ = idx;
                found = true;
                break;
            }
        }
        if (found) {
            SanitizeActivity(act);
            return result;
        }
    }

    // Unified live Free Roam layout:
    // Line 1: Action + Location
    // Line 2: Speed (if driving) + Time + Weather (ambient context; portrait icon already shows character)
    std::string ambient = buildAmbientContext();

    if (cfg_.showVehicle && gs.inVehicle) {
        if (!gs.vehicleName.empty()) {
            std::string verb = GetVehicleVerb(gs.vehicleKind);
            act.details = verb + " " + gs.vehicleName + (cfg_.showLocation ? (kBullet + zone) : "");
        } else {
            switch (gs.vehicleKind) {
                case VehicleKind::Boat:       act.details = "Boating in " + zone; break;
                case VehicleKind::Helicopter: act.details = "Flying over " + zone; break;
                case VehicleKind::Plane:      act.details = "Flying over " + zone; break;
                case VehicleKind::Bike:       act.details = "Riding through " + zone; break;
                case VehicleKind::Train:      act.details = "Riding a Train through " + zone; break;
                default:                      act.details = "Cruising through " + zone; break;
            }
        }
        const bool isMoving = (gs.speedMetersPerSec >= 0.45f);
        std::string speedStr = isMoving ? FormatSpeed(gs.speedMetersPerSec) : "Parked";
        if (!ambient.empty()) {
            act.state = speedStr + kBullet + ambient;
        } else if (!gs.vehicleClass.empty()) {
            act.state = speedStr + kBullet + gs.vehicleClass;
        } else {
            act.state = speedStr;
        }
    } else {
        if (cfg_.showActivity) {
            switch (gs.onFootActivity) {
                case OnFootActivity::Diving:      act.details = "Diving in " + zone; break;
                case OnFootActivity::Swimming:    act.details = "Swimming in " + zone; break;
                case OnFootActivity::Parachuting: act.details = "Skydiving over " + zone; break;
                case OnFootActivity::Falling:     act.details = "Freefalling in " + zone; break;
                case OnFootActivity::Sprinting:   act.details = "Sprinting through " + zone; break;
                case OnFootActivity::Running:     act.details = "Running through " + zone; break;
                case OnFootActivity::Walking:     act.details = "Walking through " + zone; break;
                default:                          act.details = "Exploring " + zone; break;
            }
        } else {
            act.details = "Exploring " + zone;
        }

        if (!gs.streetName.empty() && !ambient.empty()) {
            act.state = gs.streetName + kBullet + ambient;
        } else if (!ambient.empty()) {
            act.state = ambient;
        } else if (!gs.streetName.empty()) {
            act.state = gs.streetName;
        } else {
            act.state = "Free Roam";
        }
    }

    SanitizeActivity(act);
    return result;
}

}  // namespace vicerpc
