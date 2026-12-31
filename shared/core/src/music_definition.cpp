#include <retroforge/core/music_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_music_data", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

// Written so that NaN fails.
bool within(float value, float low, float high) { return value >= low && value <= high; }

bool read_unsigned(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read_number(const Json& object, const char* key, float& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return false;
    const auto value = it->get<double>();
    // Larger values cannot be converted to float.
    if (!(value >= -1.0e9 && value <= 1.0e9)) return false;
    output = static_cast<float>(value);
    return true;
}

template <class Item, class Read>
bool read_list(const Json& object, const char* key, std::vector<Item>& output, Read read) {
    const auto list = object.find(key);
    if (list == object.end() || !list->is_array()) return false;
    for (const auto& entry : *list) {
        Item item;
        if (!entry.is_object() || !read(entry, item)) return false;
        output.push_back(std::move(item));
    }
    return true;
}

bool read_note(const Json& object, MusicNote& note) {
    return read_unsigned(object, "start", note.start) &&
        read_unsigned(object, "length", note.length) &&
        read_unsigned(object, "note", note.note) &&
        read_unsigned(object, "velocity", note.velocity);
}

bool read_pattern(const Json& object, MusicPattern& pattern) {
    return read_unsigned(object, "length", pattern.length) &&
        read_list(object, "notes", pattern.notes, read_note);
}

bool read_placement(const Json& object, PatternPlacement& placement) {
    return read_unsigned(object, "pattern", placement.pattern) &&
        read_unsigned(object, "start", placement.start);
}

bool read_track(const Json& object, MusicTrack& track) {
    const auto name = object.find("name");
    const auto instrument = object.find("instrument");
    if (name == object.end() || !name->is_string() || instrument == object.end() ||
        !instrument->is_string()) {
        return false;
    }
    const auto id = AssetId::parse(instrument->get<std::string>());
    if (!id) return false;
    track.name = name->get<std::string>();
    track.instrument = id.value();
    return read_number(object, "volume", track.volume) &&
        read_number(object, "pan", track.pan) &&
        read_list(object, "arrangement", track.arrangement, read_placement);
}

bool read_music(const Json& object, MusicData& data) {
    return read_number(object, "tempo_bpm", data.tempo_bpm) &&
        read_unsigned(object, "beats_per_bar", data.beats_per_bar) &&
        read_unsigned(object, "beat_unit", data.beat_unit) &&
        read_unsigned(object, "loop_start", data.loop_start) &&
        read_unsigned(object, "loop_end", data.loop_end) &&
        read_list(object, "patterns", data.patterns, read_pattern) &&
        read_list(object, "tracks", data.tracks, read_track);
}

Json write_music(const MusicData& data) {
    Json patterns = Json::array();
    for (const auto& pattern : data.patterns) {
        Json notes = Json::array();
        for (const auto& note : pattern.notes) {
            notes.push_back({{"start", note.start}, {"length", note.length},
                             {"note", note.note}, {"velocity", note.velocity}});
        }
        patterns.push_back({{"length", pattern.length}, {"notes", std::move(notes)}});
    }
    Json tracks = Json::array();
    for (const auto& track : data.tracks) {
        Json arrangement = Json::array();
        for (const auto& placement : track.arrangement) {
            arrangement.push_back({{"pattern", placement.pattern}, {"start", placement.start}});
        }
        tracks.push_back({{"name", track.name}, {"instrument", track.instrument.to_string()},
                          {"volume", track.volume}, {"pan", track.pan},
                          {"arrangement", std::move(arrangement)}});
    }
    return {{"tempo_bpm", data.tempo_bpm}, {"beats_per_bar", data.beats_per_bar},
            {"beat_unit", data.beat_unit}, {"loop_start", data.loop_start},
            {"loop_end", data.loop_end}, {"patterns", std::move(patterns)},
            {"tracks", std::move(tracks)}};
}

} // namespace

std::uint32_t music_length(const MusicData& data) noexcept {
    std::uint64_t length = 0;
    for (const auto& track : data.tracks) {
        for (const auto& placement : track.arrangement) {
            if (placement.pattern >= data.patterns.size()) continue;
            length = std::max(length, std::uint64_t{placement.start} +
                                          data.patterns[placement.pattern].length);
        }
    }
    return length <= max_music_ticks ? static_cast<std::uint32_t>(length) : 0;
}

Result<void> validate_music(const MusicData& data) {
    if (!within(data.tempo_bpm, min_music_tempo, max_music_tempo)) {
        return reject("invalid_tempo", "Tempo must be from 20 to 400 beats a minute.");
    }
    const auto unit = data.beat_unit;
    if (data.beats_per_bar == 0 || data.beats_per_bar > 32 ||
        (unit != 1 && unit != 2 && unit != 4 && unit != 8 && unit != 16)) {
        return reject("invalid_time_signature",
                      "A bar has 1 to 32 beats of 1, 2, 4, 8 or 16.");
    }
    if (data.patterns.empty() || data.patterns.size() > max_music_patterns) {
        return reject("invalid_pattern_count", "A song needs 1 to 256 patterns.");
    }
    for (const auto& pattern : data.patterns) {
        if (pattern.length == 0 || pattern.length > max_music_ticks ||
            pattern.notes.size() > max_music_notes) {
            return reject("invalid_pattern", "A pattern's length or note count is out of range.");
        }
        for (const auto& note : pattern.notes) {
            if (note.length == 0 || note.start >= pattern.length ||
                note.length > pattern.length - note.start || note.note > 127 ||
                note.velocity == 0 || note.velocity > 127) {
                return reject("invalid_note",
                              "A note is outside its pattern, or its pitch or velocity is invalid.");
            }
        }
    }
    if (data.tracks.empty() || data.tracks.size() > max_music_tracks) {
        return reject("invalid_track_count", "A song needs 1 to 64 tracks.");
    }
    std::size_t notes = 0;
    for (const auto& track : data.tracks) {
        if (track.instrument.is_null() || !within(track.volume, 0.0F, 1.0F) ||
            !within(track.pan, -1.0F, 1.0F)) {
            return reject("invalid_track", "A track needs an instrument, volume and pan in range.");
        }
        for (const auto& placement : track.arrangement) {
            if (placement.pattern >= data.patterns.size() ||
                std::uint64_t{placement.start} + data.patterns[placement.pattern].length >
                    max_music_ticks) {
                return reject("invalid_arrangement",
                              "A placement names no pattern or ends too late.");
            }
            notes += data.patterns[placement.pattern].notes.size();
            if (notes > max_music_notes) {
                return reject("too_many_notes", "A song can play at most 65536 notes.");
            }
        }
    }
    const auto length = music_length(data);
    if (length == 0) {
        return reject("empty_arrangement", "No pattern is placed in the song.");
    }
    const bool no_loop = data.loop_start == 0 && data.loop_end == 0;
    if (!no_loop && (data.loop_start >= data.loop_end || data.loop_end > length)) {
        return reject("invalid_loop", "The loop must start before it ends, within the song.");
    }
    return Result<void>::success();
}

Result<void> MusicDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::music_definition) {
        return reject("invalid_asset_kind", "Music must have the music_definition kind.");
    }
    if (const auto valid = validate_music(data_); !valid) return valid;
    for (const auto& track : data_.tracks) {
        const AssetDependency needed{track.instrument, std::string{music_instrument_role}};
        const auto& listed = metadata().dependencies;
        if (std::find(listed.begin(), listed.end(), needed) == listed.end()) {
            return reject("missing_instrument_dependency",
                          "A track's instrument is not an instrument dependency.");
        }
    }
    return Result<void>::success();
}

ValidationResult MusicDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* music = dynamic_cast<const MusicDefinition*>(&asset);
    if (music == nullptr || !asset.metadata().validate()) return result;
    if (const auto valid = music->validate(); !valid) {
        ValidationMessage diagnostic;
        diagnostic.code = "asset.music." + valid.error().code;
        diagnostic.message = valid.error().message;
        diagnostic.asset_id = asset.id();
        diagnostic.object_type = "MusicDefinition";
        result.add(std::move(diagnostic));
    }
    return result;
}

ValidationResult MusicReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(),
              [](const auto& lhs, const auto& rhs) { return lhs->id() < rhs->id(); });
    for (const auto& asset : assets) {
        if (dynamic_cast<const MusicDefinition*>(asset.get()) == nullptr) continue;
        for (const auto& dependency : asset->metadata().dependencies) {
            if (dependency.role != music_instrument_role) continue;
            const auto found = registry.find(dependency.asset_id);
            if (found && found.value()->kind() != AssetKind::instrument_definition) {
                ValidationMessage diagnostic;
                diagnostic.code = "asset.music.wrong_instrument_kind";
                diagnostic.message = "An instrument dependency is not an instrument.";
                diagnostic.asset_id = asset->id();
                diagnostic.object_type = "MusicDefinition";
                result.add(std::move(diagnostic));
            }
        }
    }
    return result;
}

AssetKind JsonMusicDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::music_definition;
}

Result<std::string> JsonMusicDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* music = dynamic_cast<const MusicDefinition*>(&definition);
    if (music == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not music."));
    }
    if (const auto valid = music->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{definition.kind()}.serialize(definition);
    if (!envelope) return envelope;
    Json document = Json::parse(envelope.value());
    document["asset"]["music"] = write_music(music->data());
    return Result<std::string>::success(document.dump(2));
}

Result<Definition> JsonMusicDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("music");
    MusicData data;
    if (object == asset.end() || !object->is_object() || !read_music(*object, data)) {
        return Result<Definition>::failure(unreadable("A music field is missing or invalid."));
    }
    auto definition = std::make_shared<MusicDefinition>(envelope.value()->metadata(),
                                                        std::move(data));
    if (const auto valid = definition->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(definition));
}

} // namespace retroforge::core
