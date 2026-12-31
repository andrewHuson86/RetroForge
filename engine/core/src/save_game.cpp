#include <retroforge/engine/save_game.hpp>

#include <retroforge/core/filesystem.hpp>

#include <cmath>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::ordered_json;
using Done = core::Result<void>;
using Text = core::Result<std::string>;
using Loaded = core::Result<LoadedGame>;

constexpr std::string_view format_name = "retroforge.save";
constexpr std::size_t max_bytes = 64U * 1024U * 1024U;
constexpr int max_nesting = 96;

core::Error error(const char* code, const char* message) {
    return {core::ErrorCategory::serialization, code, message};
}
core::Error corrupted() { return error("save.corrupted", "The save file is damaged."); }
core::Error busy() {
    return error("save.busy", "Events are running or waiting; try again later.");
}
core::Error mismatch() {
    return error("save.mismatch", "The save does not have the stores this game uses.");
}

// FNV-1a. It finds accidental damage, not deliberate edits.
std::string checksum(std::string_view text) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const char c : text) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    }
    std::string hex(16, '0');
    for (std::size_t i = 16; i-- > 0; hash >>= 4U) hex[i] = "0123456789abcdef"[hash & 15U];
    return hex;
}

// Refuses nesting that would exhaust the stack when the document is written out.
bool too_deep(std::string_view text) {
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '\\') ++i;
            else if (c == '"') quoted = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == '{' || c == '[') {
            if (++depth > max_nesting) return true;
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return false;
}

// Comparing JSON with a string directly is ambiguous to MSVC.
bool is_text(const Json& value, std::string_view text) {
    return value.is_string() && value.get_ref<const std::string&>() == text;
}

std::string id_text(const core::AssetId& id) { return id.is_null() ? "" : id.to_string(); }

// Throws for a value that is not an ID; "" is the null ID if allowed.
core::AssetId read_id(const Json& value, bool optional = false) {
    const auto text = value.get<std::string>();
    if (optional && text.empty()) return {};
    const auto id = core::AssetId::parse(text);
    if (!id || id.value().is_null()) throw std::invalid_argument("id");
    return id.value();
}

float read_float(const Json& value) {
    if (!value.is_number()) throw std::invalid_argument("number");
    const auto number = value.get<float>();
    if (!std::isfinite(number)) throw std::invalid_argument("number");
    return number;
}

bool read_bool(const Json& value) {
    if (!value.is_boolean()) throw std::invalid_argument("boolean");
    return value.get<bool>();
}

// Variables are tagged with their type, which JSON alone would lose.
Json write_value(const core::EventValue& value) {
    if (const auto* flag = std::get_if<bool>(&value)) return {{"boolean", *flag}};
    if (const auto* whole = std::get_if<std::int64_t>(&value)) return {{"integer", *whole}};
    if (const auto* real = std::get_if<double>(&value)) {
        if (!std::isfinite(*real)) throw std::invalid_argument("number");
        return {{"number", *real}};
    }
    if (const auto* text = std::get_if<std::string>(&value)) return {{"string", *text}};
    if (const auto* id = std::get_if<core::AssetId>(&value)) return {{"id", id_text(*id)}};
    return {{"document", std::get<core::Document>(value).json}};
}

core::EventValue read_value(const Json& value) {
    if (!value.is_object() || value.size() != 1) throw std::invalid_argument("value");
    const std::string type = value.begin().key();
    const Json& held = value.begin().value();
    if (type == "boolean") return read_bool(held);
    if (type == "integer" && held.is_number_integer()) return held.get<std::int64_t>();
    if (type == "number" && held.is_number()) return held.get<double>();
    if (type == "string") return held.get<std::string>();
    if (type == "id") return read_id(held, true);
    if (type == "document") return core::Document{held.get<std::string>()};
    throw std::invalid_argument("value");
}

Json write_world(const WorldState& state) {
    Json visited = Json::object();
    for (const auto& [name, objects] : state.visited) {
        Json saved = Json::object();
        for (const auto& [object, item] : objects) {
            saved[object] = {{"x", item.position.x}, {"y", item.position.y},
                             {"active", item.active}};
        }
        visited[name] = std::move(saved);
    }
    return {{"current", state.current}, {"visited", std::move(visited)}};
}

WorldState read_world(const Json& saved) {
    WorldState state;
    state.current = saved.at("current").get<std::string>();
    for (const auto& [name, objects] : saved.at("visited").items()) {
        auto& section = state.visited[name];
        if (!objects.is_object()) throw std::invalid_argument("world");
        for (const auto& [object, item] : objects.items()) {
            section[object] = {{read_float(item.at("x")), read_float(item.at("y"))},
                               read_bool(item.at("active"))};
        }
    }
    return state;
}

Json write_players(const PlayerState& state) {
    Json seats = Json::array();
    for (const auto& seat : state.seats) seats.push_back(seat ? id_text(*seat) : "");
    Json companions = Json::array();
    for (const auto& [character, setting] : state.companions) {
        companions.push_back({{"character", id_text(character)},
                              {"follow", setting.mode == CharacterAiMode::follow},
                              {"target", setting.target ? id_text(*setting.target) : ""}});
    }
    return {{"seats", std::move(seats)}, {"companions", std::move(companions)}};
}

// Every character named must be a saved one.
PlayerState read_players(const Json& saved, const std::set<core::AssetId>& characters) {
    const auto known = [&](const Json& value) {
        const auto id = read_id(value);
        if (!characters.contains(id)) throw std::invalid_argument("character");
        return id;
    };
    PlayerState state;
    std::set<core::AssetId> seated;
    for (const auto& seat : saved.at("seats")) {
        if (is_text(seat, "")) {
            state.seats.emplace_back();
            continue;
        }
        const auto id = known(seat);
        if (!seated.insert(id).second) throw std::invalid_argument("seat");
        state.seats.emplace_back(id);
    }
    if (state.seats.size() > max_human_players) throw std::invalid_argument("seats");
    for (const auto& entry : saved.at("companions")) {
        const auto id = known(entry.at("character"));
        CompanionSetting setting;
        setting.mode = read_bool(entry.at("follow")) ? CharacterAiMode::follow
                                                     : CharacterAiMode::stay;
        if (!is_text(entry.at("target"), "")) setting.target = known(entry.at("target"));
        if (setting.target &&
            (setting.mode != CharacterAiMode::follow || *setting.target == id)) {
            throw std::invalid_argument("companion");
        }
        if (!state.companions.emplace(id, setting).second) {
            throw std::invalid_argument("companion");
        }
    }
    return state;
}

// The serialized state of each store, by its name in the file.
using Sections = std::map<std::string, std::string>;

core::Result<Sections> read_stores(const SaveStores& stores) {
    Sections sections;
    std::optional<core::Error> failed;
    const auto read = [&](const char* name, const auto* store) {
        if (!store || failed) return;
        auto text = store->serialize();
        if (!text) failed = text.error();
        else sections.emplace(name, std::move(text.value()));
    };
    read("reputation", &stores.reputation);
    read("quests", &stores.quests);
    read("progression", stores.progression);
    read("skills", stores.skills);
    read("spells", stores.spells);
    read("effects", stores.effects);
    read("triggers", &stores.triggers);
    if (failed) return core::Result<Sections>::failure(*failed);
    return core::Result<Sections>::success(std::move(sections));
}

// All stores but the triggers, whose snapshot would lose transient definitions.
Done load_stores(const SaveStores& stores, const Sections& sections,
                 const std::map<core::AssetId, std::string>& wallets) {
    Done result = Done::success();
    const auto load = [&](const char* name, auto* store) {
        if (!store || !result) return;
        result = store->load(sections.at(name));
    };
    load("reputation", &stores.reputation);
    load("quests", &stores.quests);
    load("progression", stores.progression);
    load("skills", stores.skills);
    load("spells", stores.spells);
    load("effects", stores.effects);
    for (const auto& [owner, wallet] : stores.wallets) {
        if (result) result = wallet->load(wallets.at(owner));
    }
    return result;
}

} // namespace

core::Result<void> SaveMigrations::add(std::uint32_t from, Step step) {
    if (from >= save_format_version || !step || !steps_.emplace(from, std::move(step)).second) {
        return Done::failure(error("save.invalid_migration",
                                   "A migration needs a step and an unused older version."));
    }
    return Done::success();
}

core::Result<std::string> SaveMigrations::migrate(std::uint32_t version,
                                                  std::string payload) const {
    if (version > save_format_version) {
        return Text::failure(
            error("save.unsupported_version", "The save is from a newer version."));
    }
    for (; version < save_format_version; ++version) {
        const auto step = steps_.find(version);
        if (step == steps_.end()) {
            return Text::failure(
                error("save.no_migration", "There is no migration for this old save."));
        }
        auto next = step->second(payload);
        if (!next) return next;
        payload = std::move(next.value());
    }
    return Text::success(std::move(payload));
}

core::Result<std::string> write_save(const SaveStores& stores, const SaveContents& contents) {
    if (!stores.events.idle()) return Text::failure(busy());
    const auto invalid = [] {
        return Text::failure(error("save.invalid_contents", "The game state cannot be saved."));
    };
    const auto sections = read_stores(stores);
    if (!sections) return Text::failure(sections.error());
    try {
        Json payload = Json::object();
        Json characters = Json::array();
        std::set<core::AssetId> ids;
        for (const Character* character : contents.characters) {
            if (!character || !ids.insert(character->instance_id()).second) return invalid();
            const auto text = character->serialize();
            if (!text) return text;
            characters.push_back(Json::parse(text.value()));
        }
        Json containers = Json::array();
        std::set<core::AssetId> container_ids;
        for (const Container* container : contents.containers) {
            if (!container || !container_ids.insert(container->instance_id()).second) {
                return invalid();
            }
            const auto text = container->serialize();
            if (!text) return text;
            containers.push_back(Json::parse(text.value()));
        }
        payload["characters"] = std::move(characters);
        payload["containers"] = std::move(containers);

        Json store_data = Json::object();
        for (const auto& [name, text] : sections.value()) store_data[name] = Json::parse(text);
        payload["stores"] = std::move(store_data);

        Json wallets = Json::object();
        for (const auto& [owner, wallet] : stores.wallets) {
            if (!wallet || owner.is_null()) return invalid();
            const auto text = wallet->serialize();
            if (!text) return text;
            wallets[owner.to_string()] = Json::parse(text.value());
        }
        payload["wallets"] = std::move(wallets);
        payload["world"] =
            stores.world ? write_world(stores.world->capture()) : Json(nullptr);

        const SaveExtras& extras = contents.extras;
        Json positions = Json::object();
        for (const auto& [character, saved] : extras.positions) {
            if (!ids.contains(character) || !std::isfinite(saved.position.x) ||
                !std::isfinite(saved.position.y)) {
                return invalid();
            }
            positions[character.to_string()] = {{"instance", saved.instance},
                                                {"x", saved.position.x},
                                                {"y", saved.position.y}};
        }
        payload["positions"] = std::move(positions);
        Json variables = Json::array();
        for (const auto& [key, value] : extras.variables) {
            variables.push_back({{"actor", id_text(key.first)},
                                 {"name", key.second},
                                 {"value", write_value(value)}});
        }
        payload["variables"] = std::move(variables);
        Json settings = Json::object();
        if (!extras.settings.empty()) settings = Json::parse(extras.settings);
        if (!settings.is_object()) return invalid();
        payload["settings"] = std::move(settings);
        payload["players"] = write_players(extras.players);
        // Refuses seats or companions that loading would reject.
        static_cast<void>(read_players(payload["players"], ids));

        const Json document = {{"format", format_name},
                               {"version", save_format_version},
                               {"checksum", checksum(payload.dump())},
                               {"payload", payload}};
        std::string text = document.dump();
        if (text.size() > max_bytes || too_deep(text)) return invalid();
        return Text::success(std::move(text));
    } catch (const std::exception&) {
        return invalid(); // Invalid UTF-8, JSON or references.
    }
}

core::Result<LoadedGame> read_save(const core::AssetRegistry& registry, const SaveStores& stores,
                                   std::string_view document, const SaveMigrations& migrations) {
    if (!stores.events.idle() || stores.events.updating()) return Loaded::failure(busy());
    const auto fail = [](core::Error cause) { return Loaded::failure(std::move(cause)); };
    if (document.size() > max_bytes || too_deep(document)) return fail(corrupted());
    try {
        const Json file = Json::parse(document.begin(), document.end(), nullptr, false);
        if (!file.is_object() || !file.contains("format") || !is_text(file["format"], format_name) ||
            !file.contains("version") || !file["version"].is_number_unsigned()) {
            return fail(corrupted());
        }
        const auto version = file["version"].get<std::uint64_t>();
        // The version comes first: a newer file may be laid out differently.
        if (version > save_format_version) {
            return fail(error("save.unsupported_version", "The save is from a newer version."));
        }
        const std::string text = file.at("payload").dump();
        if (!is_text(file.at("checksum"), checksum(text))) return fail(corrupted());
        const auto migrated = migrations.migrate(static_cast<std::uint32_t>(version), text);
        if (!migrated) return fail(migrated.error());
        if (too_deep(migrated.value())) return fail(corrupted());
        const Json payload = Json::parse(migrated.value());

        // Read and check everything before any store changes.
        LoadedGame game;
        std::set<core::AssetId> ids;
        for (const auto& entry : payload.at("characters")) {
            auto made = Character::restore(registry, entry.dump());
            if (!made) return fail(made.error());
            if (!ids.insert(made.value()->instance_id()).second) return fail(corrupted());
            game.characters.push_back(std::move(made.value()));
        }
        std::set<core::AssetId> container_ids;
        for (const auto& entry : payload.at("containers")) {
            auto made = Container::restore(registry, entry.dump());
            if (!made) return fail(made.error());
            if (!container_ids.insert(made.value()->instance_id()).second) {
                return fail(corrupted());
            }
            game.containers.push_back(std::move(made.value()));
        }
        for (const auto& [name, saved] : payload.at("positions").items()) {
            const auto id = read_id(Json(name));
            if (!ids.contains(id)) return fail(corrupted());
            game.extras.positions[id] = {saved.at("instance").get<std::string>(),
                                         {read_float(saved.at("x")), read_float(saved.at("y"))}};
        }
        for (const auto& entry : payload.at("variables")) {
            SaveVariableKey key{read_id(entry.at("actor"), true),
                                entry.at("name").get<std::string>()};
            if (!game.extras.variables.emplace(std::move(key), read_value(entry.at("value")))
                     .second) {
                return fail(corrupted());
            }
        }
        if (!payload.at("settings").is_object()) return fail(corrupted());
        game.extras.settings = payload.at("settings").dump();
        game.extras.players = read_players(payload.at("players"), ids);

        const auto before = read_stores(stores);
        if (!before) return fail(before.error());
        const Json& store_data = payload.at("stores");
        if (!store_data.is_object() || store_data.size() != before.value().size()) {
            return fail(mismatch());
        }
        Sections after;
        for (const auto& [name, unused] : before.value()) {
            if (!store_data.contains(name)) return fail(mismatch());
            after.emplace(name, store_data.at(name).dump());
        }

        const Json& saved_wallets = payload.at("wallets");
        if (!saved_wallets.is_object() || saved_wallets.size() != stores.wallets.size()) {
            return fail(mismatch());
        }
        std::map<core::AssetId, std::string> old_wallets;
        std::map<core::AssetId, std::string> new_wallets;
        for (const auto& [owner, wallet] : stores.wallets) {
            const auto name = owner.to_string();
            if (!wallet || !saved_wallets.contains(name)) return fail(mismatch());
            const auto old = wallet->serialize();
            if (!old) return fail(old.error());
            old_wallets.emplace(owner, old.value());
            new_wallets.emplace(owner, saved_wallets.at(name).dump());
        }

        std::optional<WorldState> world;
        if (payload.at("world").is_null() != (stores.world == nullptr)) return fail(mismatch());
        if (stores.world) {
            world = read_world(payload.at("world"));
            if (const auto valid = stores.world->check(*world); !valid) {
                return fail(valid.error());
            }
        }
        if (const auto valid = stores.triggers.check(after.at("triggers")); !valid) {
            return fail(valid.error());
        }

        // Each load is all or nothing; a later failure puts the earlier ones back.
        const auto undo = [&](const core::Error& cause) {
            if (!load_stores(stores, before.value(), old_wallets)) {
                return fail(error("save.rollback_failed",
                                  "Loading failed and the old state could not be put back."));
            }
            return fail(cause);
        };
        if (const auto loaded = load_stores(stores, after, new_wallets); !loaded) {
            return undo(loaded.error());
        }
        if (world) {
            if (const auto loaded = stores.world->restore(*world); !loaded) {
                return undo(loaded.error());
            }
        }
        // Checked above, so this succeeds.
        if (const auto loaded = stores.triggers.load(after.at("triggers")); !loaded) {
            return fail(loaded.error());
        }
        return Loaded::success(std::move(game));
    } catch (const std::exception&) {
        return fail(corrupted()); // A missing field or a wrong type.
    }
}

core::Result<void> save_game(const std::filesystem::path& path, const SaveStores& stores,
                             const SaveContents& contents) {
    const auto document = write_save(stores, contents);
    if (!document) return Done::failure(document.error());
    return core::FileSystem::atomic_write_text_file(path, document.value());
}

core::Result<LoadedGame> load_game(const std::filesystem::path& path,
                                   const core::AssetRegistry& registry, const SaveStores& stores,
                                   const SaveMigrations& migrations) {
    const auto document = core::FileSystem::read_text_file(path);
    if (!document) return Loaded::failure(document.error());
    return read_save(registry, stores, document.value(), migrations);
}

} // namespace retroforge::engine
