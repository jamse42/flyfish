#include "cabbird/plugin_support/world_hud.hpp"
#include <map>
#include <optional>

namespace {
using namespace cabbird::plugins;
using namespace cabbird::plugins::world_hud;

constexpr auto kEggRow = "Azur.Gameplay.Table.TDPetEgg";
constexpr auto kEggTable = "Azur.Gameplay.Table.TDPetEggTable";
constexpr auto kSpawnerRow = "Azur.Gameplay.Table.TDWorldSpawner";
constexpr auto kPetRow = "Azur.Gameplay.Table.TDPet";
constexpr auto kDaily = "Azur.Gameplay.Table.WorldMapObjCfgData";

struct Style { std::string name; int quality{}; bool special{}; std::string icon; };
struct EggTemplate { int quality{}, element{}, pet{}; std::string icon; };

// Localized spawn labels in world_spawner, including the JP separator and notes.
struct EggLabel {
    std::string_view suffix, shortName;
    bool element{};
};

EggLabel ParseEggLabel(std::string_view name) {
    using namespace std::string_view_literals;
    for (auto word : {"\u5947\u6ce2\u86cb"sv, "\u30ad\u30dc\u306e\u30bf\u30de\u30b4"sv}) {
        const auto marker = name.find(word);
        if (marker == name.npos) continue;
        auto tail = TrimEgg(name.substr(marker + word.size()));
        for (auto sep : {"-"sv, "\uff0d"sv, "\u2014"sv, "\u30fb"sv}) {
            if (!tail.starts_with(sep)) continue;
            tail.remove_prefix(sep.size());
            tail = TrimEgg(tail.substr(0, std::min(tail.find('('), tail.find("\uff08"))));
            auto shortName = tail;
            for (auto end : {"\u7684\u86cb"sv, "\u86cb"sv}) {
                if (shortName.ends_with(end)) { shortName.remove_suffix(end.size()); break; }
            }
            auto attribute = shortName;
            for (auto end : {"\u5c5e\u6027"sv, "\u5c6c\u6027"sv}) {
                if (attribute.ends_with(end)) { attribute.remove_suffix(end.size()); break; }
            }
            constexpr std::array elements{"\u6c34"sv,"\u706b"sv,"\u6697"sv,"\u51b0"sv,"\u98ce"sv,"\u98a8"sv,
                "\u6728"sv,"\u8349"sv,"\u5730"sv,"\u571f"sv,"\u96f7"sv,"\u5149"sv,"\u95c7"sv,"\u6c37"sv};
            return {tail, shortName, std::find(elements.begin(), elements.end(), attribute) != elements.end()};
        }
    }
    return {};
}

class EggChestHud final {
public:
    static constexpr auto pluginId = "cabbird.egg-chest-hud";
    static constexpr auto title = "Wild Egg & Daily Chest HUD";
    static constexpr auto version = "1.0.0";
    static constexpr auto interval = std::chrono::milliseconds(900);
    static constexpr float defaultRange = 5000, maxRange = 50000;
    static constexpr bool uniqueSpecies = false;
    static constexpr int initialHeight = 250;
    static constexpr std::array kDailyKinds{"Chest", "ChestWooden", "ChestSilver", "ChestIron", "ChestGold",
        "ChestEnemies"};

    static std::string Title(const cabbird::sdk::Localizer& text) {
        return text.Text("window.title", "Wild Egg & Daily Chest HUD");
    }
    static std::string RangeLabel(const cabbird::sdk::Localizer& text) {
        return text.Text("range.label", "Range (m)");
    }
    static std::string FontLabel(const cabbird::sdk::Localizer& text) {
        return text.Text("font.label", "Label size (%)");
    }
    static std::string IconLabel(const cabbird::sdk::Localizer& text) {
        return text.Text("icons.label", "Show portraits and egg icons");
    }
    static std::string DebugLabel(const cabbird::sdk::Localizer& text) {
        return text.Text("debug.label", "Log scan results");
    }
    static std::string ChestLabel(const cabbird::sdk::Localizer& text, int type) {
        switch (type) {
            case 1: return text.Text("chest.wooden", "Wooden chest");
            case 2: return text.Text("chest.silver", "Silver chest");
            case 3: return text.Text("chest.iron", "Iron chest");
            case 4: return text.Text("chest.gold", "Gold chest");
            case 5: return text.Text("chest.enemies", "Guarded chest");
            default: return text.Text("chest.plain", "Chest");
        }
    }
    static std::string Summary(const cabbird::sdk::Localizer& text, const Display& display) {
        if (!display.records)
            return display.partial ? text.Text("scan.unavailable", "Could not verify all eggs or daily chests on this map")
                                   : text.Text("scan.empty", "No confirmed eggs or active daily chests on this map");
        return Format(text, "scan.visible", "Eggs: {0} / Daily chests: {1} / In range: {2} / Marked: {3}",
            {std::to_string(display.eggs), std::to_string(display.dailyChests),
             std::to_string(display.inRange), std::to_string(display.rows.size())});
    }
    static std::uint32_t Color(const Mark& mark) {
        if (mark.chest) {
            constexpr std::array<std::uint32_t, 6> color{
                0xfff5f2f0u, 0xffb07b4fu, 0xffd9d9d9u, 0xff9aa4b0u, 0xffffc46bu, 0xffff94c7u};
            return color[static_cast<std::size_t>(std::clamp(mark.type, 0, 5))];
        }
        constexpr std::array<std::uint32_t, 7> color{0xffc2b5abu, 0xfff5f2f0u, 0xff94ed7au, 0xffffc46bu,
            0xffff94c7u, 0xff4dc4ffu, 0xff6b78ffu};
        return color[static_cast<std::size_t>(std::clamp(mark.quality, 0, 6))];
    }
    static std::string Caption(const cabbird::sdk::Localizer& text, const Mark& mark, double distance) {
        const auto metres = Number(std::floor(distance + 0.5), 0);
        if (mark.chest)
            return Format(text, "mark.chest", "{0} ~{1}m", {ChestLabel(text, mark.type), metres});
        return mark.estimated ? Format(text, "mark.map", "~{0}m", {metres})
                              : Format(text, "mark.live", "{0}m", {metres});
    }

    static void AddSchema(Json& schema) {
        schema["properties"]["show_eggs"] = ToggleSchema();
        schema["properties"]["show_daily_chests"] = ToggleSchema();
    }
    void LoadSettings(const Json& value) {
        const auto eggs = value.value("show_eggs", 1);
        const auto chests = value.value("show_daily_chests", 1);
        if (Toggle(eggs)) eggsSetting_ = eggs;
        if (Toggle(chests)) chestsSetting_ = chests;
        eggs_.store(eggsSetting_ != 0);
        chests_.store(chestsSetting_ != 0);
    }
    void DrawSettings(const CabbirdUiServiceV1& ui, const cabbird::sdk::Localizer& text, bool& changed) {
        const bool eggs = ui.checkbox(ui.user, StringView(text.Text("settings.eggs", "Show wild eggs")),
            &eggsSetting_) != 0;
        const bool chests = ui.checkbox(ui.user, StringView(text.Text("settings.chests", "Show daily chests")),
            &chestsSetting_) != 0;
        if (eggs) eggs_.store(eggsSetting_ != 0);
        if (chests) chests_.store(chestsSetting_ != 0);
        changed = eggs || chests;
    }
    void SaveSettings(Json& value) const {
        value["show_eggs"] = eggsSetting_;
        value["show_daily_chests"] = chestsSetting_;
    }

    void OnSceneChange() {
        nextUnits_ = {};
        loaded_.clear();
        dailySeen_.clear();
        current_ = last_ = {};
        lastEggs_ = lastChests_ = dailyIds_ = lastDailyIds_ = 0;
    }
    void OnScanComplete() { last_ = std::exchange(current_, {}); }
    std::size_t VisibleCount() const { return last_; }
    std::string Statistics() const {
        return " loaded_eggs=" + std::to_string(last_) + " eggs=" + std::to_string(lastEggs_) +
            " daily_ids=" + std::to_string(lastDailyIds_) + " daily_chests=" + std::to_string(lastChests_);
    }

    // Loaded units may reach the scene before their map record is published.
    // The loaded-unit scan shares the same per-frame budget as the map lists.
    std::vector<std::int32_t> LoadedIds(Runtime& r, const Scene& scene, Clock::time_point now) {
        if (!scene.manager) return {};
        if (now < nextUnits_) return std::exchange(loaded_, {});
        nextUnits_ = now + std::chrono::milliseconds(2700);
        loaded_.clear();
        if (!scene.units) return {};
        // Dictionary keys are read from a stable snapshot per scan. This only
        // copies native integer IDs; engine objects never survive the callback.
        return CopyIds(r, Ref(r, scene.units, "get_Keys", "@ref"));
    }
    bool ReadLoaded(Runtime& r, const Scene& scene, std::vector<Mark>& pending, std::int32_t id,
                    std::int32_t kind, bool mapListed) {
        const auto egg = ReadWorldEgg(r, scene, id, kind, mapListed);
        if (!egg) return false;
        if (egg->visible) {
            loaded_.push_back(id);
            ++current_;
        }
        const auto& style = SpawnStyle(r, egg->spawner);
        pending.push_back({id, egg->position, style.name, 0, 0, style.quality, !egg->visible, style.special, style.icon});
        return egg->visible;
    }

    bool Prepare(Runtime& r) {
        if (!eggs_.load()) return true;
        if (portraitsReady_) return true;
        constexpr auto petTable = "Azur.Gameplay.Table.TDPetTable";
        if (keys_.empty()) {
            const auto type = qualityReady_ ? petTable : kEggTable;
            keys_ = TableIds(r, type);
            if (keys_.empty()) return true;
        }
        const auto deadline = Clock::now() + std::chrono::microseconds(650);
        for (int rows{}; rows < 12 && cursor_ < keys_.size() && (!rows || Clock::now() < deadline); ++rows) {
            const auto id = keys_[cursor_++];
            if (qualityReady_) {
                auto* pet = TableRow(r, petTable, kPetRow, id);
                if (!pet || Get<int>(r, pet, "get_id") != id) continue;
                const auto name = Name(r, pet);
                const auto icon = IconPath(r, pet, "get_petIcon", "UI/Icon/Pet/");
                if (name.empty() || icon.empty()) continue;
                auto [found, inserted] = portraits_.try_emplace(name, icon);
                if (!inserted && found->second != icon) found->second.clear();
                continue;
            }
            auto* row = TableRow(r, kEggTable, kEggRow, id);
            if (!row || Get<std::int32_t>(r, row, "get_id") != id) continue;
            const auto item = Get<std::int32_t>(r, row, "get_worldItemId");
            if (item <= 0) continue;
            auto* possibilities = Ref(r, row, "get_petProb", "System.Collections.Generic.Dictionary<System.Int32,System.Int32>");
            int pet{};
            if (possibilities && Get<int>(r, possibilities, "get_Count") == 1) {
                const auto keys = r.Keys(possibilities, 1);
                if (!keys.empty()) pet = r.Value<int>(keys.front());
            }
            const auto rarity = Get<int>(r, row, "get_rarity");
            EggTemplate next{rarity >= 1 && rarity <= 6 ? rarity : 0, Get<int>(r, row, "get_element"), pet,
                IconPath(r, row, "get_eggImg", "UI/Icon/PetEgg/")};
            if (next.element > 0 && !next.icon.empty()) {
                auto [best, added] = elementIcons_.try_emplace(next.element, next);
                if (!added && std::tie(next.quality, next.icon) < std::tie(best->second.quality, best->second.icon))
                    best->second = next;
            }
            const auto [match, inserted] = templates_.try_emplace(item, next);
            if (!inserted) {
                auto& known = match->second;
                if (known.quality != next.quality) known.quality = 0;
                if (known.element != next.element) known.element = 0;
                if (known.pet != next.pet) known.pet = 0;
                if (known.icon != next.icon) known.icon.clear();
            }
        }
        if (cursor_ == keys_.size()) {
            keys_.clear();
            cursor_ = 0;
            if (qualityReady_) portraitsReady_ = true;
            else qualityReady_ = true;
            styles_.clear();
        }
        return qualityReady_;
    }

    bool Step(Runtime& r, const Scene& inputScene, Scan& scan, Clock::time_point now) {
        if (now < scan.next) return false;
        Scene scene = inputScene;
        if (scene.manager) {
            if (auto* field = r.TryField(r.Api().v1.il2cpp_object_get_class(scene.manager), "m_AllWorldMapUnits",
                    "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.Units.World.WorldUnit>"))
                scene.units = r.Read<Object*>(scene.manager, field);
        }
        const bool showEggs = eggs_.load();
        const bool showChests = chests_.load();
        constexpr std::size_t kEggStages = 3;
        constexpr std::size_t kDailyStages = kDailyKinds.size();
        constexpr std::size_t kStages = kEggStages + kDailyStages;
        if (scan.category == 0 && scan.index == 0 && scan.ids.empty()) {
            scan.mapError.clear();
            scan.mapIds = scan.rebornIds = scan.loadedIds = scan.loadedMatches = 0;
            dailyIds_ = 0;
        }
        auto remaining = 24;
        const auto deadline = Clock::now() + std::chrono::microseconds(450);
        while (scan.category < kStages && remaining && Clock::now() < deadline) {
            const auto stage = scan.category;
            if ((stage < kEggStages && !showEggs) || (stage >= kEggStages && !showChests)) {
                ++scan.category;
                scan.index = 0;
                scan.ids.clear();
                continue;
            }
            if (stage < 2) {
                const bool reborn = stage == 1;
                if (scan.index == 0 && scan.ids.empty()) {
                    const auto kind = r.Enum(kObjectKind, "KiboEgg");
                    try { scan.ids = EggMapIds(r, scene, kind, reborn); }
                    catch (const std::runtime_error& error) { scan.mapError = error.what(); }
                    (reborn ? scan.rebornIds : scan.mapIds) = scan.ids.size();
                }
                while (scan.index < scan.ids.size() && remaining && Clock::now() < deadline) {
                    --remaining;
                    const auto id = scan.ids[scan.index++];
                    if (id > 0) scan.seen.insert(id);
                }
                if (scan.index < scan.ids.size()) return false;
                ++scan.category;
                scan.index = 0;
                scan.ids.clear();
                continue;
            }
            if (stage == 2) {
                if (scan.index == 0 && scan.ids.empty()) {
                    auto units = LoadedIds(r, scene, now);
                    scan.ids.assign(scan.seen.begin(), scan.seen.end());
                    for (auto id : units)
                        if (!scan.seen.contains(id)) scan.ids.push_back(id);
                    scan.loadedIds = scan.ids.size();
                    scan.loadedMatches = 0;
                }
                const auto kind = r.Enum(kObjectKind, "KiboEgg");
                while (scan.index < scan.ids.size() && remaining && Clock::now() < deadline) {
                    --remaining;
                    const auto id = scan.ids[scan.index++];
                    if (id <= 0) continue;
                    try {
                        if (ReadLoaded(r, scene, scan.pending, id, kind, scan.seen.contains(id)))
                            ++scan.loadedMatches;
                    } catch (const std::runtime_error& error) { scan.mapError = error.what(); }
                }
                if (scan.index < scan.ids.size()) return false;
                ++scan.category;
                scan.index = 0;
                scan.ids.clear();
                continue;
            }
            const auto type = stage - kEggStages;
            if (scan.index == 0 && scan.ids.empty()) {
                try {
                    const auto kind = r.Enum(kObjectKind, kDailyKinds[type]);
                    scan.ids = CopyIds(r, MapIds(r, scene, kind, true));
                } catch (const std::runtime_error& error) { scan.mapError = error.what(); }
                dailyIds_ += static_cast<int>(scan.ids.size());
            }
            while (scan.index < scan.ids.size() && remaining && Clock::now() < deadline) {
                --remaining;
                const auto id = scan.ids[scan.index++];
                if (id <= 0 || !dailySeen_.insert(id).second) continue;
                try {
                    if (auto chest = ReadDailyChest(r, scene, id))
                        scan.pending.push_back({id, chest->position, {}, 0, 0, 0, true, false, {}, -1, {},
                            true, static_cast<int>(type)});
                } catch (const std::runtime_error& error) { scan.mapError = error.what(); }
            }
            if (scan.index < scan.ids.size()) return false;
            ++scan.category;
            scan.index = 0;
            scan.ids.clear();
        }
        if (scan.category < kStages) return false;
        scan.selection = {};
        scan.pending.swap(scan.ready);
        scan.pending.clear();
        scan.category = 0;
        scan.index = 0;
        scan.seen.clear();
        scan.ids.clear();
        dailySeen_.clear();
        scan.next = now + interval;
        lastEggs_ = lastChests_ = 0;
        for (const auto& mark : scan.ready)
            (mark.chest ? lastChests_ : lastEggs_) += 1;
        lastDailyIds_ = dailyIds_;
        OnScanComplete();
        return true;
    }

private:
    struct DailyChest { Point position; };

    std::optional<DailyChest> ReadDailyChest(Runtime& r, const Scene& scene, std::int32_t id) {
        auto* server = Ref(r, scene.map, "GetServerData", kObjectData, {kInt}, {&id});
        if (!server || !r.Read<bool>(server, "active", kBool) || r.Read<bool>(server, "complete", kBool))
            return std::nullopt;
        auto* dynamic = Ref(r, scene.map, "GetDynamicData", kDaily, {kInt}, {&id});
        if (!dynamic || r.Read<std::int32_t>(dynamic, "worldMapId", kInt) != id ||
            r.Read<std::int32_t>(dynamic, "mapId", kInt) != scene.id)
            return std::nullopt;
        auto point = r.Read<Point>(dynamic, "pos", kVector);
        if (r.Read<bool>(server, "hasBornPositionSet", kBool))
            point = r.Read<Point>(server, "bornPosition", kVector);
        if (!Valid(point)) return std::nullopt;
        return DailyChest{point};
    }

    int current_{}, last_{};
    int lastEggs_{}, lastChests_{}, dailyIds_{}, lastDailyIds_{};
    const Style& SpawnStyle(Runtime& r, std::int32_t spawnerId) {
        auto style = styles_.find(spawnerId);
        if (style == styles_.end()) {
            Style next{};
            auto resourceId = spawnerId;
            if (spawnerId > 0) {
                auto* row = TableRow(r, "Azur.Gameplay.Table.TDWorldSpawnerTable", kSpawnerRow, spawnerId);
                if (row && Get<std::int32_t>(r, row, "get_id") == spawnerId) {
                    next.name = Name(r, row);
                    next.special = IsSpecialEgg(next.name);
                    resourceId = Get<std::int32_t>(r, row, "get_resourceId");
                }
            }
            const auto label = ParseEggLabel(next.name);
            if (!label.element && !label.suffix.empty() && portraitsReady_) {
                auto portrait = portraits_.find(label.suffix);
                if (portrait == portraits_.end()) portrait = portraits_.find(label.shortName);
                if (portrait != portraits_.end()) next.icon = portrait->second;
            }
            if (const auto found = templates_.find(resourceId); found != templates_.end()) {
                const auto& item = found->second;
                next.quality = item.quality;
                if (label.suffix.empty() && item.pet > 0) {
                    auto* pet = TableRow(r, "Azur.Gameplay.Table.TDPetTable", kPetRow, item.pet);
                    if (pet && Get<std::int32_t>(r, pet, "get_id") == item.pet)
                        next.icon = IconPath(r, pet, "get_petIcon", "UI/Icon/Pet/");
                }
                if (next.icon.empty() && item.element > 0) next.icon = item.icon;
                if (const auto element = elementIcons_.find(item.element); next.icon.empty() && element != elementIcons_.end())
                    next.icon = element->second.icon;
            }
            style = styles_.emplace(spawnerId, std::move(next)).first;
        }
        return style->second;
    }

    std::unordered_map<std::int32_t, Style> styles_;
    std::unordered_map<std::int32_t, EggTemplate> templates_, elementIcons_;
    std::vector<int> keys_;
    std::vector<std::int32_t> loaded_;
    std::unordered_set<std::int32_t> dailySeen_;
    Clock::time_point nextUnits_{};
    std::size_t cursor_{};
    std::map<std::string, std::string, std::less<>> portraits_;
    bool qualityReady_{}, portraitsReady_{};
    std::atomic_bool eggs_{true}, chests_{true};
    int eggsSetting_{1}, chestsSetting_{1};
};
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    return Plugin<EggChestHud>::Entry(descriptor);
}
