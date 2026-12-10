#include "config.h"
#include "discord_ipc.h"
#include "game_state.h"
#include "gta6_vehicle_data.h"
#include "gta6_world_data.h"
#include "lookup_tables.h"
#include "presence_formatter.h"

#include <windows.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_passed = 0;
int g_failed = 0;

void Check(bool cond, const char* expr, int line) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
    }
}

#define EXPECT(expr) Check((expr), #expr, __LINE__)

std::wstring MakeTempIniPath() {
    wchar_t tempDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempDir);
    wchar_t filePath[MAX_PATH] = {};
    std::swprintf(filePath, MAX_PATH, L"%sViceRPC_test_%lu.ini", tempDir, GetCurrentProcessId());
    return filePath;
}

void TestConfigAutoGenAndParse() {
    using namespace vicerpc;
    std::wstring path = MakeTempIniPath();
    DeleteFileW(path.c_str());

    bool generated = false;
    Config defCfg = LoadOrCreateConfig(path, &generated);
    EXPECT(generated == true);
    EXPECT(!defCfg.hasValidClientId());
    EXPECT(defCfg.updateIntervalSec == 15);
    EXPECT(defCfg.minStateChangeSec == 5);
    EXPECT(defCfg.speedUnit == SpeedUnit::MPH);
    EXPECT(defCfg.timeFormat == TimeFormat::Hour12);
    EXPECT(defCfg.showWeapon == false);
    EXPECT(defCfg.showPaused == false);
    EXPECT(defCfg.rotationEnabled == false);

    // Overwrite with custom config including UTF-8 BOM and inline comments.
    const std::string custom =
        "\xEF\xBB\xBF"
        "[Discord]\r\n"
        "ClientId=123456789012345678 ; sample snowflake\r\n"
        "UpdateIntervalSec=20\r\n"
        "MinStateChangeSec=3\r\n"
        "ShowElapsedTimer=false\r\n"
        "[Formatting]\r\n"
        "SpeedUnit=KPH\r\n"
        "TimeFormat=24h\r\n"
        "[Features]\r\n"
        "ShowPaused=false\r\n"
        "[Rotation]\r\n"
        "Enabled=true\r\n"
        "Slides=weather,vehicle,location\r\n"
        "[Assets]\r\n"
        "DefaultLargeImage=custom_logo\r\n";

    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    EXPECT(h != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    WriteFile(h, custom.data(), static_cast<DWORD>(custom.size()), &written, nullptr);
    CloseHandle(h);

    bool gen2 = true;
    Config cfg = LoadOrCreateConfig(path, &gen2);
    EXPECT(gen2 == false);
    EXPECT(cfg.hasValidClientId());
    EXPECT(cfg.clientId == "123456789012345678");
    EXPECT(cfg.updateIntervalSec == 20);
    EXPECT(cfg.minStateChangeSec == 3);
    EXPECT(cfg.showElapsedTimer == false);
    EXPECT(cfg.speedUnit == SpeedUnit::KPH);
    EXPECT(cfg.timeFormat == TimeFormat::Hour24);
    EXPECT(cfg.showPaused == false);
    EXPECT(cfg.slides.size() == 3);
    EXPECT(cfg.slides[0] == "weather");
    EXPECT(cfg.defaultLargeImage == "custom_logo");

    DeleteFileW(path.c_str());

    // ClientId validation edge cases
    Config bad;
    bad.clientId = "not_a_number";
    EXPECT(!bad.hasValidClientId());
    bad.clientId = "12345";
    EXPECT(!bad.hasValidClientId());
}

void TestLookupTables() {
    using namespace vicerpc;

    EXPECT(Joaat("SUNNY") == Joaat("sunny"));
    EXPECT(std::string(LookupWeather(Joaat("sunny"))) == "Sunny");
    EXPECT(std::string(LookupWeather(Joaat("am_thunder_storm"))) == "Thunderstorm");
    EXPECT(std::string(LookupWeather(Joaat("hurricane"))) == "Hurricane");
    EXPECT(LookupWeather(0xDEADBEEF) == nullptr);

    EXPECT(LookupProtagonist(0, Joaat("jason")) == Protagonist::Jason);
    EXPECT(LookupProtagonist(0, Joaat("lucia")) == Protagonist::Lucia);
    EXPECT(LookupProtagonist(0x123456789ABCDEF0ull, 0) == Protagonist::Unknown);

    ZoneInfo z = LookupZoneByCode("vbeach");
    EXPECT(z.name != nullptr && std::string(z.name) == "Vice Beach");
    EXPECT(z.assetKey != nullptr && std::string(z.assetKey) == "zone_vice_beach");

    EXPECT(IsUnarmedWeaponHash(0));
    EXPECT(IsUnarmedWeaponHash(Joaat("WEAPON_UNARMED")));
    EXPECT(!IsUnarmedWeaponHash(Joaat("WEAPON_PISTOL")));
    EXPECT(std::string(LookupWeapon(Joaat("WEAPON_PISTOL"))) == "Pistol");

    // World data: coordinate zone polygons
    const char* z1 = LookupZoneNameByCoords(1463.0f, 2189.7f);
    EXPECT(z1 != nullptr && std::string(z1) == "Washington Beach");
    const char* z2 = LookupZoneNameByCoords(-1197.4f, 93.7f);
    EXPECT(z2 != nullptr && std::string(z2) == "Little Cuba");
    const char* z3 = LookupZoneNameByCoords(-5126.4f, 1676.3f);
    EXPECT(z3 != nullptr && std::string(z3) == "Leonida State Prison");

    // 64-bit vehicle lookup regressions:
    // 1. Captured Cheetah key (cheetah2 -> '95 Cheetah, Grotti; manufacturer kept separate from class)
    VehicleInfo vCheetah = LookupVehicle(0xA7F6AF9F0637077Cull);
    EXPECT(vCheetah.name != nullptr && std::string(vCheetah.name) == "'95 Cheetah");
    EXPECT(vCheetah.manufacturer != nullptr && std::string(vCheetah.manufacturer) == "Grotti");
    EXPECT(vCheetah.className == nullptr);
    EXPECT(vCheetah.kind == VehicleKind::None);

    // 2. Captured Azure key as a second reference (azure -> Azure, Seashark)
    VehicleInfo vAzure = LookupVehicle(0x56A1339AB42CC155ull);
    EXPECT(vAzure.name != nullptr && std::string(vAzure.name) == "Azure");
    EXPECT(vAzure.manufacturer != nullptr && std::string(vAzure.manufacturer) == "Seashark");
    EXPECT(vAzure.className == nullptr);
    EXPECT(vAzure.kind == VehicleKind::None);

    // 3. Keys sharing the low 32 bits of cheetah2 (or its old 32-bit JOAAT) must NOT match
    VehicleInfo vLow32Zero = LookupVehicle(0x000000000637077Cull);
    EXPECT(vLow32Zero.name == nullptr);
    EXPECT(vLow32Zero.manufacturer == nullptr);
    VehicleInfo vLow32Collision = LookupVehicle(0x123456780637077Cull);
    EXPECT(vLow32Collision.name == nullptr);
    EXPECT(vLow32Collision.manufacturer == nullptr);
    VehicleInfo vOldJoaat = LookupVehicle(0x0D4E5F4Dull);
    EXPECT(vOldJoaat.name == nullptr);
    EXPECT(vOldJoaat.manufacturer == nullptr);

    // 4. Rows with empty display_name exist in the generated table, but LookupVehicle returns name == nullptr
    const VehicleDataEntry* rawMuckspreader = LookupVehicleDataByModelKey(0xF3482F1C2BBA4F6Full);
    EXPECT(rawMuckspreader != nullptr && std::string(rawMuckspreader->displayName).empty());
    VehicleInfo vMuckspreader = LookupVehicle(0xF3482F1C2BBA4F6Full);
    EXPECT(vMuckspreader.name == nullptr);
    EXPECT(vMuckspreader.manufacturer != nullptr && std::string(vMuckspreader.manufacturer) == "Jack Sheepe");
    EXPECT(vMuckspreader.className == nullptr);

    const VehicleDataEntry* rawFreightcar = LookupVehicleDataByModelKey(0x9D6CE81487AAFE39ull);
    EXPECT(rawFreightcar != nullptr && std::string(rawFreightcar->displayName).empty());
    VehicleInfo vFreightcar = LookupVehicle(0x9D6CE81487AAFE39ull);
    EXPECT(vFreightcar.name == nullptr);
    EXPECT(vFreightcar.manufacturer == nullptr);
    EXPECT(vFreightcar.className == nullptr);
}

void TestPriorityHierarchy() {
    using namespace vicerpc;
    Config cfg;
    cfg.showPaused = true;
    PresenceFormatter fmt(cfg);

    GameState gs;
    gs.valid = true;
    gs.zoneName = "Vice Beach";
    gs.zoneAssetKey = "zone_vice_beach";
    gs.streetName = "Ocean Drive";
    gs.protagonist = Protagonist::Lucia;
    gs.isPaused = true;
    gs.wantedLevel = 3;
    gs.inMission = true;
    gs.isDead = true;

    // 1. Wanted is ALWAYS top priority when player has stars
    gs.inVehicle = true;
    gs.vehicleName = "Cheetah Classic";
    gs.speedMetersPerSec = 37.55f;  // ~84 MPH
    auto r1 = fmt.Format(gs, 1000, false);
    EXPECT(r1.tier == PriorityTier::Wanted);
    EXPECT(r1.activity.details == "Wanted (\xE2\x98\x85\xE2\x98\x85\xE2\x98\x85\xE2\x98\x86\xE2\x98\x86)");
    EXPECT(r1.activity.state == "Fleeing in Cheetah Classic (84 MPH)");
    EXPECT(r1.activity.smallImageKey == "char_lucia");

    // 2. Dead beats Mission & Paused when not wanted
    gs.wantedLevel = 0;
    auto r2 = fmt.Format(gs, 1000, false);
    EXPECT(r2.tier == PriorityTier::DeadOrBusted);
    EXPECT(r2.activity.details == "Wasted");
    EXPECT(r2.activity.state == "In Vice Beach");
    EXPECT(r2.activity.smallImageKey == "char_lucia");

    // 3. Busted
    gs.isDead = false;
    gs.isBusted = true;
    auto r2b = fmt.Format(gs, 1000, false);
    EXPECT(r2b.tier == PriorityTier::DeadOrBusted);
    EXPECT(r2b.activity.details == "Busted");
    EXPECT(r2b.activity.smallImageKey == "char_lucia");

    // 4. In Mission beats Paused
    gs.isBusted = false;
    auto r3 = fmt.Format(gs, 1000, false);
    EXPECT(r3.tier == PriorityTier::InMission);
    EXPECT(r3.activity.details == "On a Mission");
    EXPECT(r3.activity.smallImageKey == "char_lucia");

    // 5. Paused beats Free Roam
    gs.inMission = false;
    auto r4 = fmt.Format(gs, 1000, false);
    EXPECT(r4.tier == PriorityTier::Paused);
    EXPECT(r4.activity.details == "Paused");
    EXPECT(r4.activity.smallImageKey == "char_lucia");

    // 6. Unified Free Roam (Driving + ambient time/weather)
    gs.isPaused = false;
    gs.hasClock = true;
    gs.clockHours = 14;
    gs.clockMinutes = 40;
    gs.weatherName = "Clear Skies";
    auto r5 = fmt.Format(gs, 1000, false);
    EXPECT(r5.tier == PriorityTier::FreeRoam);
    EXPECT(r5.activity.details == "Driving Cheetah Classic \xE2\x80\xA2 Vice Beach");
    EXPECT(r5.activity.state == "84 MPH \xE2\x80\xA2 2:40 PM \xE2\x80\xA2 Clear Skies");
    EXPECT(r5.activity.largeImageKey == "zone_vice_beach");
    EXPECT(r5.activity.smallImageKey == "char_lucia");
    EXPECT(r5.activity.startTimestamp == 1000);
}

void TestUnifiedFreeRoamLayout() {
    using namespace vicerpc;
    Config cfg;
    cfg.speedUnit = SpeedUnit::KPH;
    cfg.timeFormat = TimeFormat::Hour12;
    PresenceFormatter fmt(cfg);

    // On foot: swimming + ambient time/weather (no "Playing as ..." text clutter)
    GameState gs;
    gs.valid = true;
    gs.zoneName = "Port Gellhorn";
    gs.protagonist = Protagonist::Jason;
    gs.inVehicle = false;
    gs.onFootActivity = OnFootActivity::Swimming;
    gs.hasClock = true;
    gs.clockHours = 0;
    gs.clockMinutes = 5;
    gs.weatherName = "Thunderstorm";

    auto s0 = fmt.Format(gs, 0, false);
    EXPECT(s0.activity.details == "Swimming in Port Gellhorn");
    EXPECT(s0.activity.state == "12:05 AM \xE2\x80\xA2 Thunderstorm");
    EXPECT(s0.activity.smallImageKey == "char_jason");

    // In vehicle (boat): boating + KPH + ambient time/weather
    gs.inVehicle = true;
    gs.vehicleKind = VehicleKind::Boat;
    gs.vehicleName = "Dinghy";
    gs.speedMetersPerSec = 10.0f;  // 36 KPH
    auto s1 = fmt.Format(gs, 0, false);
    EXPECT(s1.activity.details == "Boating Dinghy \xE2\x80\xA2 Port Gellhorn");
    EXPECT(s1.activity.state == "36 KPH \xE2\x80\xA2 12:05 AM \xE2\x80\xA2 Thunderstorm");

    // Parked car (unmapped vehicle)
    gs.vehicleKind = VehicleKind::Car;
    gs.vehicleName = "";
    gs.speedMetersPerSec = 0.0f;
    auto s2 = fmt.Format(gs, 0, false);
    EXPECT(s2.activity.details == "Cruising through Port Gellhorn");
    EXPECT(s2.activity.state == "Parked \xE2\x80\xA2 12:05 AM \xE2\x80\xA2 Thunderstorm");
}

void TestJsonEscaping() {
    using namespace vicerpc;
    std::string raw = "Quote \"here\" \\ slash\nline2\t\x01\xE2\x98\x85";
    std::string esc = DiscordIpcClient::EscapeJson(raw);
    EXPECT(esc == "Quote \\\"here\\\" \\\\ slash\\nline2\\t\\u0001\xE2\x98\x85");
}

int RunLiveIpcPreview(const std::string& clientId) {
    using namespace vicerpc;
    SetConsoleOutputCP(CP_UTF8);

    Config validator;
    validator.clientId = clientId;
    if (!validator.hasValidClientId()) {
        std::cerr << "Invalid ClientId '" << clientId << "'. Pass your numeric Discord Application ID.\n";
        return 1;
    }

    std::cout << "Connecting to local Discord IPC with ClientId=" << clientId << "...\n";
    DiscordIpcClient ipc;
    if (!ipc.Connect(clientId)) {
        std::cerr << "Connection failed: " << ipc.LastError() << "\n";
        return 1;
    }
    std::cout << "Connected on \\\\.\\pipe\\discord-ipc-" << ipc.ConnectedPipeIndex() << "\n";

    Config cfg;
    PresenceFormatter fmt(cfg);
    const uint32_t pid = static_cast<uint32_t>(GetCurrentProcessId());
    const int64_t startEpoch = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    GameState gs;
    gs.valid = true;
    gs.zoneName = "Vice Beach";
    gs.streetName = "Ocean Drive";
    gs.protagonist = Protagonist::Lucia;
    gs.inVehicle = true;
    gs.vehicleName = "Cheetah Classic";
    gs.vehicleClass = "Sports Classic";
    gs.speedMetersPerSec = 37.55f;

    auto sendAndWait = [&](const char* label, const DiscordActivity& act, int seconds) -> bool {
        std::cout << label << ": " << act.details << " | " << act.state
                  << " [large=" << act.largeImageKey << ", small=" << act.smallImageKey << "]\n";
        if (!ipc.SendActivity(act, pid)) {
            std::cerr << "SendActivity failed: " << ipc.LastError() << "\n";
            return false;
        }
        Sleep(250);
        if (!ipc.PumpIncoming()) {
            std::cerr << "IPC closed after SET_ACTIVITY: " << ipc.LastError() << "\n";
            return false;
        }
        if (!ipc.LastError().empty()) {
            std::cerr << ipc.LastError() << "\n";
        }
        std::cout << "  (Check your Discord profile — holding for " << seconds << "s...)\n";
        for (int s = 0; s < seconds; ++s) {
            Sleep(1000);
            if (!ipc.PumpIncoming()) {
                std::cerr << "IPC disconnected: " << ipc.LastError() << "\n";
                return false;
            }
        }
        return true;
    };

    auto p1 = fmt.Format(gs, startEpoch, false);
    if (!sendAndWait("[1/2] Free Roam", p1.activity, 10)) return 1;

    gs.protagonist = Protagonist::Jason;
    gs.wantedLevel = 3;
    auto p2 = fmt.Format(gs, startEpoch, false);
    if (!sendAndWait("[2/2] Wanted", p2.activity, 10)) return 1;

    ipc.ClearActivity(pid);
    Sleep(200);
    ipc.Disconnect();
    std::cout << "Cleared and disconnected cleanly.\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--live-ipc") {
        return RunLiveIpcPreview(argv[2]);
    }

    TestConfigAutoGenAndParse();
    TestLookupTables();
    TestPriorityHierarchy();
    TestUnifiedFreeRoamLayout();
    TestJsonEscaping();

    std::cout << "ViceRPC tests: " << g_passed << " passed, " << g_failed << " failed.\n";
    return (g_failed == 0) ? 0 : 1;
}
