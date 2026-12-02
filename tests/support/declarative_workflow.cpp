#include "declarative_workflow.hpp"
#include "audio_analysis.hpp"
#include "virtual_peripherals.hpp"
#include "neurogenic/application/controller_v2_protocol.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <set>
#include <sstream>
#include <type_traits>
#include <variant>

#ifndef NEUROGENIC_TEST_BUILD_REVISION
#define NEUROGENIC_TEST_BUILD_REVISION "source-snapshot"
#endif

namespace neurogenic::testing {
namespace {
struct Json;
using Object = std::map<std::string, Json>;
using Array = std::vector<Json>;
struct Number { double value{}; bool integer_syntax{true}; std::string lexeme; };
struct Json {
    std::variant<std::nullptr_t, bool, Number, std::string, Array, Object> value;
    template <class T> const T *get() const { return std::get_if<T>(&value); }
};

class Reader {
  public:
    Reader(std::string text, std::size_t depth) : text_(std::move(text)), maximum_depth_(depth) {}
    bool parse(Json &out, std::string &error) {
        skip();
        if (!value(out, 0, error)) return false;
        skip();
        if (position_ != text_.size()) return fail(error, "unexpected trailing data");
        return true;
    }
  private:
    bool fail(std::string &error, std::string reason) {
        error = std::move(reason) + " at byte " + std::to_string(position_); return false;
    }
    void skip() { while (position_ < text_.size() &&
        (text_[position_] == ' ' || text_[position_] == '\n' ||
         text_[position_] == '\r' || text_[position_] == '\t')) ++position_; }
    bool value(Json &out, std::size_t depth, std::string &error) {
        if (depth > maximum_depth_) return fail(error, "maximum JSON nesting exceeded");
        skip(); if (position_ >= text_.size()) return fail(error, "unexpected end of input");
        const char current = text_[position_];
        if (current == '{') return object(out, depth, error);
        if (current == '[') return array(out, depth, error);
        if (current == '"') { std::string result; if (!string(result, error)) return false;
            out.value = std::move(result); return true; }
        if (current == 't' && literal("true")) { out.value = true; return true; }
        if (current == 'f' && literal("false")) { out.value = false; return true; }
        if (current == 'n' && literal("null")) { out.value = nullptr; return true; }
        if (current == '-' || (current >= '0' && current <= '9')) {
            Number result{}; if (!number(result, error)) return false; out.value = result; return true;
        }
        return fail(error, "unexpected JSON token");
    }
    bool literal(std::string_view expected) {
        if (text_.substr(position_, expected.size()) != expected) return false;
        position_ += expected.size(); return true;
    }
    bool hex(char value, unsigned &out) {
        if (value >= '0' && value <= '9') out = unsigned(value - '0');
        else if (value >= 'a' && value <= 'f') out = unsigned(value - 'a' + 10);
        else if (value >= 'A' && value <= 'F') out = unsigned(value - 'A' + 10);
        else return false; return true;
    }
    void utf8(std::string &out, unsigned code) {
        if (code <= 0x7f) out.push_back(char(code));
        else if (code <= 0x7ff) { out.push_back(char(0xc0 | code >> 6)); out.push_back(char(0x80 | code & 0x3f)); }
        else if (code <= 0xffff) { out.push_back(char(0xe0 | code >> 12)); out.push_back(char(0x80 | code >> 6 & 0x3f)); out.push_back(char(0x80 | code & 0x3f)); }
        else { out.push_back(char(0xf0 | code >> 18)); out.push_back(char(0x80 | code >> 12 & 0x3f)); out.push_back(char(0x80 | code >> 6 & 0x3f)); out.push_back(char(0x80 | code & 0x3f)); }
    }
    bool string(std::string &out, std::string &error) {
        if (text_[position_++] != '"') return fail(error, "expected string");
        while (position_ < text_.size()) {
            const unsigned char value = text_[position_++];
            if (value == '"') return true;
            if (value < 0x20) return fail(error, "unescaped control character");
            if (value != '\\') { out.push_back(char(value)); continue; }
            if (position_ >= text_.size()) return fail(error, "incomplete escape");
            const char escaped = text_[position_++];
            switch (escaped) {
            case '"': case '\\': case '/': out.push_back(escaped); break;
            case 'b': out.push_back('\b'); break; case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break; case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                if (position_ + 4 > text_.size()) return fail(error, "incomplete unicode escape");
                unsigned code{};
                for (int digit = 0; digit < 4; ++digit) { unsigned part{};
                    if (!hex(text_[position_++], part)) return fail(error, "invalid unicode escape");
                    code = code * 16 + part; }
                if (code >= 0xd800 && code <= 0xdbff) {
                    if (position_ + 6 > text_.size() || text_[position_] != '\\' ||
                        text_[position_ + 1] != 'u')
                        return fail(error, "high surrogate requires a low surrogate");
                    position_ += 2;
                    unsigned low{};
                    for (int digit = 0; digit < 4; ++digit) { unsigned part{};
                        if (!hex(text_[position_++], part)) return fail(error, "invalid low surrogate");
                        low = low * 16 + part; }
                    if (low < 0xdc00 || low > 0xdfff) return fail(error, "invalid low surrogate");
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                } else if (code >= 0xdc00 && code <= 0xdfff)
                    return fail(error, "unpaired low surrogate");
                utf8(out, code); break;
            }
            default: return fail(error, "unknown escape");
            }
        }
        return fail(error, "unterminated string");
    }
    bool number(Number &out, std::string &error) {
        const auto start = position_;
        if (text_[position_] == '-') ++position_;
        if (position_ >= text_.size()) return fail(error, "invalid number");
        if (text_[position_] == '0') ++position_;
        else { if (text_[position_] < '1' || text_[position_] > '9') return fail(error, "invalid number");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_; }
        if (position_ < text_.size() && text_[position_] == '.') { out.integer_syntax = false; ++position_;
            const auto digits = position_; while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
            if (digits == position_) return fail(error, "invalid fraction"); }
        if (position_ < text_.size() && (text_[position_] == 'e' || text_[position_] == 'E')) { out.integer_syntax = false; ++position_;
            if (position_ < text_.size() && (text_[position_] == '+' || text_[position_] == '-')) ++position_;
            const auto digits = position_; while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
            if (digits == position_) return fail(error, "invalid exponent"); }
        out.lexeme = text_.substr(start, position_ - start);
        try { out.value = std::stod(out.lexeme); }
        catch (...) { return fail(error, "invalid number"); }
        return std::isfinite(out.value) || fail(error, "non-finite number");
    }
    bool object(Json &out, std::size_t depth, std::string &error) {
        ++position_; Object result; skip();
        if (position_ < text_.size() && text_[position_] == '}') { ++position_; out.value = std::move(result); return true; }
        for (;;) { skip(); if (position_ >= text_.size() || text_[position_] != '"') return fail(error, "expected object key");
            std::string key; if (!string(key, error)) return false; skip();
            if (position_ >= text_.size() || text_[position_++] != ':') return fail(error, "expected colon");
            Json child; if (!value(child, depth + 1, error)) return false;
            if (!result.emplace(std::move(key), std::move(child)).second) return fail(error, "duplicate object key");
            skip(); if (position_ >= text_.size()) return fail(error, "unterminated object");
            if (text_[position_] == '}') { ++position_; out.value = std::move(result); return true; }
            if (text_[position_++] != ',') return fail(error, "expected comma"); }
    }
    bool array(Json &out, std::size_t depth, std::string &error) {
        ++position_; Array result; skip();
        if (position_ < text_.size() && text_[position_] == ']') { ++position_; out.value = std::move(result); return true; }
        for (;;) { Json child; if (!value(child, depth + 1, error)) return false;
            result.push_back(std::move(child)); skip(); if (position_ >= text_.size()) return fail(error, "unterminated array");
            if (text_[position_] == ']') { ++position_; out.value = std::move(result); return true; }
            if (text_[position_++] != ',') return fail(error, "expected comma"); }
    }
    std::string text_; std::size_t position_{}, maximum_depth_{};
};

bool fields(const Object &object, std::initializer_list<std::string_view> allowed,
            WorkflowDiagnostic &diagnostic, std::string path) {
    for (const auto &[name, value] : object) {
        (void)value;
        if (std::find(allowed.begin(), allowed.end(), name) == allowed.end()) {
            diagnostic.path = path + "." + name; diagnostic.reason = "unknown field"; return false;
        }
    }
    return true;
}
const Json *required(const Object &object, std::string_view name,
                     WorkflowDiagnostic &diagnostic, std::string path) {
    const auto found = object.find(std::string(name));
    if (found == object.end()) { diagnostic.path = path + "." + std::string(name);
        diagnostic.reason = "required field is missing"; return nullptr; }
    return &found->second;
}
bool string_value(const Json *json, std::string &out, WorkflowDiagnostic &diagnostic,
                  std::string path) {
    if (!json || !json->get<std::string>()) { diagnostic.path = std::move(path);
        diagnostic.reason = "expected string"; return false; }
    out = *json->get<std::string>(); return true;
}
bool unsigned_value(const Json *json, std::uint64_t &out, WorkflowDiagnostic &diagnostic,
                    std::string path, bool allow_zero = true) {
    const auto number = json ? json->get<Number>() : nullptr;
    if (!number || !number->integer_syntax || number->lexeme.starts_with('-')) {
        diagnostic.path = std::move(path); diagnostic.reason = "expected bounded non-negative integer"; return false;
    }
    std::uint64_t parsed{};
    const auto parsed_result = std::from_chars(number->lexeme.data(),
        number->lexeme.data() + number->lexeme.size(), parsed);
    if (parsed_result.ec != std::errc{} ||
        parsed_result.ptr != number->lexeme.data() + number->lexeme.size() || (!allow_zero && parsed == 0)) {
        diagnostic.path = std::move(path); diagnostic.reason = "expected bounded non-negative integer"; return false; }
    out = parsed; return true;
}
std::optional<ApplicationValue> application_value(const Json &json,
                                                   std::string_view) {
    if (const auto value = json.get<bool>()) return *value;
    if (const auto value = json.get<std::string>()) return *value;
    if (const auto value = json.get<Number>()) {
        if (value->integer_syntax) {
            std::int64_t parsed{};
            const auto result = std::from_chars(value->lexeme.data(),
                value->lexeme.data() + value->lexeme.size(), parsed);
            if (result.ec != std::errc{} || result.ptr != value->lexeme.data() + value->lexeme.size())
                return {};
            return parsed;
        }
        return value->value;
    }
    return {};
}
bool bool_arg(const WorkflowStep &step, std::string_view name, bool fallback = false) {
    const auto found = step.arguments.find(std::string(name));
    if (found == step.arguments.end()) return fallback;
    if (const auto value = std::get_if<bool>(&found->second)) return *value;
    return fallback;
}
std::string string_arg(const WorkflowStep &step, std::string_view name, std::string fallback = {}) {
    const auto found = step.arguments.find(std::string(name));
    if (found == step.arguments.end()) return fallback;
    if (const auto value = std::get_if<std::string>(&found->second)) return *value;
    return fallback;
}
std::int64_t integer_arg(const WorkflowStep &step, std::string_view name, std::int64_t fallback = 0) {
    const auto found = step.arguments.find(std::string(name));
    if (found == step.arguments.end()) return fallback;
    if (const auto value = std::get_if<std::int64_t>(&found->second)) return *value;
    if (const auto value = std::get_if<double>(&found->second)) return std::int64_t(*value);
    return fallback;
}
double numeric_arg(const WorkflowStep &step, std::string_view name, double fallback = 0) {
    const auto found = step.arguments.find(std::string(name));
    if (found == step.arguments.end()) return fallback;
    if (const auto value = std::get_if<double>(&found->second)) return *value;
    if (const auto value = std::get_if<std::int64_t>(&found->second)) return double(*value);
    return fallback;
}
std::string json_escape(std::string_view input) {
    std::ostringstream out;
    for (const unsigned char value : input) switch (value) {
    case '"': out << "\\\""; break; case '\\': out << "\\\\"; break;
    case '\b': out << "\\b"; break; case '\f': out << "\\f"; break;
    case '\n': out << "\\n"; break; case '\r': out << "\\r"; break; case '\t': out << "\\t"; break;
    default: if (value < 0x20) { const char *digits = "0123456789abcdef";
        out << "\\u00" << digits[value >> 4] << digits[value & 15]; } else out << char(value); }
    return out.str();
}
ReferenceV2Personality personality(std::string_view value) {
    if (value == "baseline-1.3") return ReferenceV2Personality::baseline_1_3;
    if (value == "push-1.4") return ReferenceV2Personality::push_only;
    if (value == "rgb-1.4") return ReferenceV2Personality::rgb_only;
    return ReferenceV2Personality::push_and_rgb;
}
ScenarioInputBoundary boundary(std::string_view operation) {
    if (operation.starts_with("controller.")) return ScenarioInputBoundary::protocol_controller;
    if (operation.starts_with("midi.")) return ScenarioInputBoundary::midi_bytes;
    if (operation.starts_with("audio.")) return ScenarioInputBoundary::audio;
    if (operation.starts_with("assert.")) return ScenarioInputBoundary::assertion;
    if (operation.starts_with("project.")) return ScenarioInputBoundary::persistence;
    return ScenarioInputBoundary::application_command;
}
std::string boundary_text(ScenarioInputBoundary value) {
    switch (value) {
    case ScenarioInputBoundary::fixture: return "fixture";
    case ScenarioInputBoundary::application_command: return "application-command";
    case ScenarioInputBoundary::semantic_controller: return "semantic-controller";
    case ScenarioInputBoundary::protocol_controller: return "protocol-controller";
    case ScenarioInputBoundary::midi_bytes: return "midi-bytes";
    case ScenarioInputBoundary::audio: return "audio";
    case ScenarioInputBoundary::persistence: return "persistence";
    case ScenarioInputBoundary::assertion: return "assertion";
    }
    return "unknown";
}
std::string value_text(const ApplicationValue &value) {
    return std::visit([](const auto &item) {
        using T = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T, std::monostate>) return std::string("null");
        else if constexpr (std::is_same_v<T, bool>) return std::string(item ? "true" : "false");
        else if constexpr (std::is_same_v<T, std::string>) return item;
        else if constexpr (std::is_same_v<T, NormalizedXY>)
            return std::to_string(item.x) + "," + std::to_string(item.y);
        else return std::to_string(item);
    }, value);
}
bool valid_control(std::string_view identity, bool encoder) {
    const auto &controls = reference_v2_wire_controls();
    const auto found = std::find_if(controls.begin(), controls.end(),
        [&](const auto &control) { return control.id == identity; });
    if (found != controls.end())
        return encoder ? found->type == V2WireControlType::relative_encoder
                       : found->type == V2WireControlType::button;
    if (!encoder) {
        const auto &pushes = reference_v2_optional_push_controls();
        return std::any_of(pushes.begin(), pushes.end(),
            [&](const auto &control) { return control.id == identity; });
    }
    return false;
}
bool safe_relative_path(std::string_view value) {
    const std::filesystem::path path(value);
    if (value.empty() || path.is_absolute()) return false;
    return std::none_of(path.begin(), path.end(),
        [](const auto &part) { return part == ".."; });
}
} // namespace

std::string WorkflowDiagnostic::message() const {
    std::ostringstream out; out << file.string();
    if (step) out << ": step " << *step;
    if (!path.empty()) out << ": " << path;
    if (!reason.empty()) out << ": " << reason;
    return out.str();
}

bool load_workflow(const std::filesystem::path &path, DeclarativeWorkflow &workflow,
                   WorkflowDiagnostic &diagnostic, WorkflowBounds bounds) {
    diagnostic = {.file = path}; workflow = {}; workflow.source = path;
    workflow.bounds = bounds;
    std::error_code file_error; const auto size = std::filesystem::file_size(path, file_error);
    if (file_error) { diagnostic.reason = "cannot stat workflow: " + file_error.message(); return false; }
    if (size > bounds.maximum_file_bytes) { diagnostic.reason = "workflow exceeds file-size bound"; return false; }
    std::ifstream input(path, std::ios::binary); std::string text((std::istreambuf_iterator<char>(input)), {});
    if (!input.good() && !input.eof()) { diagnostic.reason = "cannot read workflow"; return false; }
    Json root; std::string parse_error; Reader reader(std::move(text), bounds.maximum_nesting);
    if (!reader.parse(root, parse_error)) { diagnostic.reason = std::move(parse_error); return false; }
    const auto object = root.get<Object>();
    if (!object) { diagnostic.path = "$"; diagnostic.reason = "workflow root must be an object"; return false; }
    if (!fields(*object, {"schema", "id", "name", "description", "group", "seed", "fixture",
                          "peripherals", "expected_unsupported", "steps", "artifacts"}, diagnostic, "$")) return false;
    std::string schema;
    if (!string_value(required(*object, "schema", diagnostic, "$"), schema, diagnostic, "$.schema")) return false;
    if (schema != workflow_schema_v1) { diagnostic.path = "$.schema"; diagnostic.reason = "unsupported workflow schema"; return false; }
    if (!string_value(required(*object, "id", diagnostic, "$"), workflow.identity, diagnostic, "$.id") ||
        !string_value(required(*object, "name", diagnostic, "$"), workflow.name, diagnostic, "$.name")) return false;
    if (workflow.identity.empty() || workflow.identity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-_") != std::string::npos) {
        diagnostic.path = "$.id"; diagnostic.reason = "identity must use lowercase stable identifier characters"; return false; }
    if (const auto found = object->find("description"); found != object->end() &&
        !string_value(&found->second, workflow.description, diagnostic, "$.description")) return false;
    workflow.group = "commit";
    if (const auto found = object->find("group"); found != object->end() &&
        !string_value(&found->second, workflow.group, diagnostic, "$.group")) return false;
    if (const auto found = object->find("seed"); found != object->end() &&
        !unsigned_value(&found->second, workflow.seed, diagnostic, "$.seed")) return false;
    workflow.fixture.seed = workflow.seed;
    if (const auto found = object->find("fixture"); found != object->end()) {
        const auto fixture = found->second.get<Object>();
        if (!fixture || !fields(*fixture, {"sample_rate", "engine_block_size", "callback_partitions"}, diagnostic, "$.fixture")) {
            if (!fixture) { diagnostic.path = "$.fixture"; diagnostic.reason = "expected object"; } return false; }
        std::uint64_t value{};
        if (const auto item = fixture->find("sample_rate"); item != fixture->end()) { if (!unsigned_value(&item->second, value, diagnostic, "$.fixture.sample_rate", false) || value > 384'000) return false; workflow.fixture.sample_rate = std::uint32_t(value); }
        if (const auto item = fixture->find("engine_block_size"); item != fixture->end()) { if (!unsigned_value(&item->second, value, diagnostic, "$.fixture.engine_block_size", false) || value > 8192) return false; workflow.fixture.engine_block_size = std::size_t(value); }
        if (const auto item = fixture->find("callback_partitions"); item != fixture->end()) {
            const auto partitions = item->second.get<Array>(); if (!partitions || partitions->empty()) { diagnostic.path = "$.fixture.callback_partitions"; diagnostic.reason = "expected non-empty array"; return false; }
            workflow.fixture.callback_partitions.clear();
            for (std::size_t index = 0; index < partitions->size(); ++index) { if (!unsigned_value(&(*partitions)[index], value, diagnostic, "$.fixture.callback_partitions[" + std::to_string(index) + "]", false) || value > workflow.fixture.engine_block_size) return false; workflow.fixture.callback_partitions.push_back(std::size_t(value)); }
        }
    }
    if (const auto found = object->find("peripherals"); found != object->end()) {
        const auto peripherals = found->second.get<Object>();
        if (!peripherals || !fields(*peripherals, {"controller", "midi"}, diagnostic, "$.peripherals")) { if (!peripherals) { diagnostic.path = "$.peripherals"; diagnostic.reason = "expected object"; } return false; }
        if (const auto item = peripherals->find("controller"); item != peripherals->end()) {
            const auto controller = item->second.get<Object>(); if (!controller || !fields(*controller, {"personality"}, diagnostic, "$.peripherals.controller")) return false;
            std::string selected; if (!string_value(required(*controller, "personality", diagnostic, "$.peripherals.controller"), selected, diagnostic, "$.peripherals.controller.personality")) return false;
            const std::set<std::string> supported{"baseline-1.3", "push-1.4", "rgb-1.4", "push-rgb-1.4"};
            if (!supported.contains(selected)) { diagnostic.path = "$.peripherals.controller.personality"; diagnostic.reason = "unsupported personality"; return false; }
            workflow.controller_personality = std::move(selected);
        }
        if (const auto item = peripherals->find("midi"); item != peripherals->end()) {
            const auto endpoints = item->second.get<Array>(); if (!endpoints) { diagnostic.path = "$.peripherals.midi"; diagnostic.reason = "expected array"; return false; }
            for (std::size_t index = 0; index < endpoints->size(); ++index) {
                const auto endpoint = (*endpoints)[index].get<Object>(); const auto base = "$.peripherals.midi[" + std::to_string(index) + "]";
                if (!endpoint || !fields(*endpoint, {"id", "port"}, diagnostic, base)) return false;
                std::string id; std::uint64_t port{};
                if (!string_value(required(*endpoint, "id", diagnostic, base), id, diagnostic, base + ".id") || id.empty() ||
                    !unsigned_value(required(*endpoint, "port", diagnostic, base), port, diagnostic, base + ".port") || port >= maximum_midi_ports || !workflow.midi_endpoints.emplace(id, MidiPortId(port)).second) { if (diagnostic.reason.empty()) { diagnostic.path = base; diagnostic.reason = "invalid or duplicate MIDI endpoint"; } return false; }
            }
        }
    }
    if (const auto found = object->find("expected_unsupported"); found != object->end()) {
        const auto entries = found->second.get<Array>(); if (!entries) { diagnostic.path = "$.expected_unsupported"; diagnostic.reason = "expected array"; return false; }
        for (std::size_t index = 0; index < entries->size(); ++index) { std::string value;
            if (!string_value(&(*entries)[index], value, diagnostic, "$.expected_unsupported[" + std::to_string(index) + "]")) return false;
            workflow.expected_unsupported.push_back(std::move(value)); }
    }
    if (const auto found = object->find("artifacts"); found != object->end()) {
        const auto policy = found->second.get<Object>();
        if (!policy || !fields(*policy, {"failure_audio"}, diagnostic, "$.artifacts")) {
            if (!policy) { diagnostic.path = "$.artifacts"; diagnostic.reason = "expected object"; }
            return false;
        }
        if (const auto audio = policy->find("failure_audio"); audio != policy->end() && !audio->second.get<bool>()) {
            diagnostic.path = "$.artifacts.failure_audio"; diagnostic.reason = "expected boolean"; return false;
        }
        if (const auto audio = policy->find("failure_audio"); audio != policy->end())
            workflow.failure_audio_artifact = *audio->second.get<bool>();
    }
    const auto steps_json = required(*object, "steps", diagnostic, "$"); if (!steps_json) return false;
    const auto steps = steps_json->get<Array>(); if (!steps || steps->size() > bounds.maximum_steps) { diagnostic.path = "$.steps"; diagnostic.reason = "steps must be an array within the operation bound"; return false; }
    static const std::set<std::string> operations{
        "application.command", "control.cycle", "control.cycles", "publication.cycle", "publication.cycles", "wait.idle",
        "audio.advance_frames", "audio.advance_ms", "audio.advance_ticks", "audio.advance_beats", "audio.advance_bars",
        "audio.capture", "audio.export", "asset.generate", "asset.import",
        "project.save", "project.open", "project.reopen_fresh", "controller.connect", "controller.disconnect", "controller.reconnect",
        "controller.reset", "controller.press", "controller.release", "controller.tap", "controller.hold",
        "controller.rotate", "controller.push", "controller.sync", "controller.fault",
        "midi.connect", "midi.disconnect", "midi.note_on", "midi.note_off", "midi.cc", "midi.pitch_bend",
        "midi.clock", "midi.start", "midi.continue", "midi.stop", "assert.state", "assert.audio", "assert.audio_equal", "assert.audio_ratio",
        "assert.midi_output", "unsupported"};
    std::set<std::string> ids;
    std::uint64_t aggregate_frames{}, generated_bytes{}, retained_pcm_bytes{};
    std::uint64_t control_cycles{}, synchronization_cycles{};
    for (std::size_t index = 0; index < steps->size(); ++index) {
        diagnostic.step = index; const auto step = (*steps)[index].get<Object>(); const auto base = "$.steps[" + std::to_string(index) + "]";
        if (!step) { diagnostic.path = base; diagnostic.reason = "expected object"; return false; }
        WorkflowStep parsed;
        if (!string_value(required(*step, "id", diagnostic, base), parsed.id, diagnostic, base + ".id") ||
            !string_value(required(*step, "op", diagnostic, base), parsed.operation, diagnostic, base + ".op")) return false;
        if (!ids.emplace(parsed.id).second) { diagnostic.path = base + ".id"; diagnostic.reason = "duplicate step identity"; return false; }
        if (!operations.contains(parsed.operation)) { diagnostic.path = base + ".op"; diagnostic.reason = "unknown operation"; return false; }
        static const std::map<std::string, std::set<std::string>> operation_fields{
            {"control.cycle", {}}, {"control.cycles", {"count"}},
            {"publication.cycle", {}}, {"publication.cycles", {"count"}}, {"wait.idle", {"maximum_cycles"}},
            {"audio.advance_frames", {"frames"}}, {"audio.advance_ms", {"milliseconds"}},
            {"audio.advance_ticks", {"ticks"}}, {"audio.advance_beats", {"beats"}},
            {"audio.advance_bars", {"bars"}},
            {"audio.capture", {"name", "frames"}},
            {"audio.export", {"capture", "path"}},
            {"asset.generate", {"name", "frames", "channels", "frequency"}},
            {"asset.import", {"asset", "slot"}}, {"project.save", {"path", "name"}},
            {"project.open", {"path"}}, {"project.reopen_fresh", {"path"}}, {"controller.connect", {}},
            {"controller.disconnect", {}}, {"controller.reconnect", {}},
            {"controller.reset", {}},
            {"controller.press", {"control"}}, {"controller.release", {"control"}},
            {"controller.tap", {"control"}}, {"controller.hold", {"control", "milliseconds"}},
            {"controller.rotate", {"control", "delta"}}, {"controller.push", {"index"}},
            {"controller.sync", {}}, {"controller.fault", {"sequence", "fragments", "corrupt_crc", "duplicate", "drop", "maximum_bytes"}},
            {"midi.connect", {"endpoint"}},
            {"midi.disconnect", {"endpoint"}},
            {"midi.note_on", {"endpoint", "channel", "note", "velocity"}},
            {"midi.note_off", {"endpoint", "channel", "note", "velocity"}},
            {"midi.cc", {"endpoint", "channel", "number", "value"}},
            {"midi.pitch_bend", {"endpoint", "channel", "value"}},
            {"midi.clock", {"endpoint"}}, {"midi.start", {"endpoint"}},
            {"midi.continue", {"endpoint"}}, {"midi.stop", {"endpoint"}},
            {"assert.state", {"field", "equals", "tolerance", "minimum", "maximum", "instance_id", "slot_index", "region"}},
            {"assert.audio", {"capture", "predicate", "equals", "threshold", "release_threshold", "minimum", "maximum", "tolerance", "start_frame", "frame_count", "minimum_separation", "fft_size", "channel", "minimum_hz", "maximum_hz"}},
            {"assert.audio_equal", {"left", "right", "tolerance", "relative_tolerance"}},
            {"assert.audio_ratio", {"numerator", "denominator", "metric", "minimum", "maximum", "fft_size", "channel", "minimum_hz", "maximum_hz"}},
            {"assert.midi_output", {"endpoint", "minimum"}},
            {"unsupported", {"capability"}}
        };
        if (parsed.operation != "application.command") {
            const auto allowed = operation_fields.find(parsed.operation);
            for (const auto &[name, value] : *step) {
                (void)value;
                if (name != "id" && name != "op" &&
                    (allowed == operation_fields.end() || !allowed->second.contains(name))) {
                    diagnostic.path = base + "." + name; diagnostic.reason = "unknown field for operation"; return false;
                }
            }
        }
        for (const auto &[name, json] : *step) {
            if (name == "id" || name == "op") continue;
            const auto converted = application_value(json, name); if (!converted) { diagnostic.path = base + "." + name; diagnostic.reason = "operation arguments must be scalar"; return false; }
            parsed.arguments.emplace(name, *converted);
        }
        auto require_argument = [&](std::string_view name) { if (parsed.arguments.contains(std::string(name))) return true;
            diagnostic.path = base + "." + std::string(name); diagnostic.reason = "required operation argument is missing"; return false; };
        if ((parsed.operation == "application.command" && !require_argument("action")) ||
            (parsed.operation.starts_with("controller.") && parsed.operation != "controller.connect" && parsed.operation != "controller.disconnect" && parsed.operation != "controller.reconnect" && parsed.operation != "controller.reset" && parsed.operation != "controller.sync" && parsed.operation != "controller.push" && parsed.operation != "controller.fault" && !require_argument("control")) ||
            (parsed.operation.starts_with("midi.") && !require_argument("endpoint")) ||
            (parsed.operation.starts_with("assert.") && parsed.operation != "assert.midi_output" &&
             parsed.operation != "assert.audio_equal" && parsed.operation != "assert.audio_ratio" &&
             !require_argument(parsed.operation == "assert.state" ? "field" : "capture"))) return false;
        if ((parsed.operation == "audio.advance_frames" && !require_argument("frames")) ||
            (parsed.operation == "audio.advance_ms" && !require_argument("milliseconds")) ||
            (parsed.operation == "audio.advance_ticks" && !require_argument("ticks")) ||
            (parsed.operation == "audio.advance_beats" && !require_argument("beats")) ||
            (parsed.operation == "audio.advance_bars" && !require_argument("bars")) ||
            (parsed.operation == "audio.capture" && (!require_argument("name") || !require_argument("frames"))) ||
            (parsed.operation == "audio.export" && (!require_argument("capture") || !require_argument("path"))) ||
            (parsed.operation == "asset.generate" && (!require_argument("name") || !require_argument("frames") || !require_argument("channels"))) ||
            (parsed.operation == "asset.import" && (!require_argument("asset") || !require_argument("slot"))) ||
            ((parsed.operation == "project.save" || parsed.operation == "project.open" || parsed.operation == "project.reopen_fresh") && !require_argument("path")) ||
            (parsed.operation == "unsupported" && !require_argument("capability"))) return false;
        if (parsed.operation == "application.command" && string_arg(parsed, "action").empty()) {
            diagnostic.path = base + ".action"; diagnostic.reason = "application action must be a non-empty string"; return false;
        }
        if (parsed.operation == "audio.capture" && string_arg(parsed, "name").empty()) {
            diagnostic.path = base + ".name"; diagnostic.reason = "capture identity must be a non-empty string"; return false;
        }
        if (parsed.operation == "audio.export") {
            const std::filesystem::path path{string_arg(parsed, "path")};
            if (string_arg(parsed, "capture").empty() || path.empty() ||
                path.is_absolute() || path.has_parent_path()) {
                diagnostic.path = base + ".path";
                diagnostic.reason = "audio export requires a capture and one safe filename";
                return false;
            }
        }
        if (parsed.operation.starts_with("controller.") && !workflow.controller_personality) {
            diagnostic.path = base; diagnostic.reason = "controller operation requires a declared personality"; return false;
        }
        if (parsed.operation == "assert.midi_output" && !require_argument("endpoint")) return false;
        if (parsed.operation.starts_with("midi.") &&
            !workflow.midi_endpoints.contains(string_arg(parsed, "endpoint"))) {
            diagnostic.path = base + ".endpoint"; diagnostic.reason = "unknown MIDI endpoint identity"; return false;
        }
        if (parsed.operation == "assert.state") {
            static const std::set<std::string> supported{"track_count", "selected_track", "playing",
                "project_dirty", "can_undo", "can_redo", "project_name", "controller_connected",
                "device_count", "device_present", "selected_track_muted", "selected_track_solo",
                "selected_track_armed", "device_asset", "capture_status",
                "capture_retained", "capture_valid_frames",
                "capture_source_available", "capture_commit_status"};
            if (!supported.contains(string_arg(parsed, "field")) || !require_argument("equals")) {
                diagnostic.path = base + ".field"; diagnostic.reason = "unsupported state assertion field"; return false;
            }
            const auto field = string_arg(parsed, "field");
            const auto expected = parsed.arguments.find("equals");
            const bool integer_expected = field == "track_count" || field == "selected_track" || field == "device_count" || field == "device_asset" || field == "capture_retained" || field == "capture_valid_frames";
            const bool boolean_expected = field == "playing" || field == "project_dirty" || field == "can_undo" ||
                field == "can_redo" || field == "controller_connected" || field == "device_present" ||
                field == "selected_track_muted" || field == "selected_track_solo" || field == "selected_track_armed" || field == "capture_source_available";
            if ((integer_expected && !std::holds_alternative<std::int64_t>(expected->second)) ||
                (boolean_expected && !std::holds_alternative<bool>(expected->second)) ||
                ((field == "project_name" || field == "capture_status" || field == "capture_commit_status") && !std::holds_alternative<std::string>(expected->second))) {
                diagnostic.path = base + ".equals"; diagnostic.reason = "assertion value type does not match the state field"; return false;
            }
            if (field == "device_present" && !require_argument("instance_id")) return false;
            if (field == "device_asset" && (!require_argument("instance_id") || !require_argument("slot_index"))) return false;
            if ((field == "capture_status" || field == "capture_retained") &&
                !require_argument("region")) return false;
        }
        if (parsed.operation == "assert.audio") {
            static const std::set<std::string> supported{"finite", "silence", "non_silence", "frame_count", "rms_range", "peak_range", "mean_range", "energy_range", "onset_frame", "onset_count", "last_non_silent", "dominant_frequency", "band_energy", "stereo_correlation", "maximum_discontinuity", "clipped_count"};
            if (!require_argument("predicate") || !supported.contains(string_arg(parsed, "predicate"))) {
                diagnostic.path = base + ".predicate"; diagnostic.reason = "unsupported audio assertion predicate"; return false;
            }
            const auto predicate = string_arg(parsed, "predicate");
            if (predicate == "frame_count" && (!require_argument("equals") || integer_arg(parsed, "equals", -1) < 0)) {
                diagnostic.path = base + ".equals"; diagnostic.reason = "frame-count assertion requires a non-negative integer"; return false;
            }
            const bool range = predicate == "rms_range" || predicate == "peak_range" || predicate == "mean_range" || predicate == "energy_range" || predicate == "dominant_frequency" || predicate == "band_energy" || predicate == "stereo_correlation" || predicate == "maximum_discontinuity";
            if (range && (!require_argument("minimum") || !require_argument("maximum") ||
                !std::isfinite(numeric_arg(parsed, "minimum", -1)) || !std::isfinite(numeric_arg(parsed, "maximum", -1)) ||
                numeric_arg(parsed, "maximum", -1) < numeric_arg(parsed, "minimum", -1))) {
                diagnostic.path = base; diagnostic.reason = "audio range assertion is invalid"; return false;
            }
            if ((predicate == "onset_frame" || predicate == "onset_count" || predicate == "last_non_silent" || predicate == "clipped_count") &&
                (!require_argument("equals") || integer_arg(parsed, "equals", -1) < 0)) { diagnostic.path = base + ".equals"; diagnostic.reason = "audio count/frame assertion requires a non-negative integer"; return false; }
            for (const auto name : {"threshold", "release_threshold", "tolerance", "minimum_hz", "maximum_hz"})
                if (parsed.arguments.contains(name) && (!std::isfinite(numeric_arg(parsed, name)) || numeric_arg(parsed, name) < 0)) { diagnostic.path = base + "." + name; diagnostic.reason = "audio assertion value must be finite and non-negative"; return false; }
            if (parsed.arguments.contains("start_frame") && integer_arg(parsed, "start_frame", -1) < 0) { diagnostic.path = base + ".start_frame"; diagnostic.reason = "analysis window start must be non-negative"; return false; }
            if (parsed.arguments.contains("frame_count") && integer_arg(parsed, "frame_count", -1) <= 0) { diagnostic.path = base + ".frame_count"; diagnostic.reason = "analysis window must contain frames"; return false; }
            if ((predicate == "dominant_frequency" || predicate == "band_energy") && (!require_argument("fft_size") || integer_arg(parsed, "fft_size", -1) < 2)) { diagnostic.path = base + ".fft_size"; diagnostic.reason = "spectral assertion requires an FFT size"; return false; }
            if (predicate == "band_energy" && (!require_argument("minimum_hz") || !require_argument("maximum_hz"))) return false;
        }
        if (parsed.operation == "assert.audio_equal" &&
            (!require_argument("left") || !require_argument("right") ||
             !std::isfinite(numeric_arg(parsed, "tolerance", 0)) || numeric_arg(parsed, "tolerance", 0) < 0 ||
             !std::isfinite(numeric_arg(parsed, "relative_tolerance", 0)) || numeric_arg(parsed, "relative_tolerance", 0) < 0)) {
            diagnostic.path = base; diagnostic.reason = "audio equality requires captures and a finite non-negative tolerance"; return false;
        }
        if (parsed.operation == "assert.audio_ratio") {
            if (!require_argument("numerator") || !require_argument("denominator") ||
                !require_argument("metric") || !require_argument("minimum") ||
                !require_argument("maximum") ||
                (string_arg(parsed, "metric") != "rms" &&
                 string_arg(parsed, "metric") != "band_energy") ||
                !std::isfinite(numeric_arg(parsed, "minimum")) ||
                !std::isfinite(numeric_arg(parsed, "maximum")) ||
                numeric_arg(parsed, "minimum") < 0 ||
                numeric_arg(parsed, "maximum") < numeric_arg(parsed, "minimum")) {
                diagnostic.path = base;
                diagnostic.reason = "audio ratio assertion is invalid";
                return false;
            }
            if (string_arg(parsed, "metric") == "band_energy" &&
                (!require_argument("fft_size") || integer_arg(parsed, "fft_size") < 2 ||
                 !require_argument("minimum_hz") || !require_argument("maximum_hz") ||
                 numeric_arg(parsed, "minimum_hz") < 0 ||
                 numeric_arg(parsed, "maximum_hz") <= numeric_arg(parsed, "minimum_hz")))
                return false;
        }
        if (parsed.operation.starts_with("controller.") && parsed.arguments.contains("control") &&
            !valid_control(string_arg(parsed, "control"), parsed.operation == "controller.rotate")) {
            diagnostic.path = base + ".control"; diagnostic.reason = "unknown or incompatible controller identity"; return false;
        }
        if (parsed.operation == "controller.push" &&
            (integer_arg(parsed, "index", -1) < 1 || integer_arg(parsed, "index") > 8)) {
            diagnostic.path = base + ".index"; diagnostic.reason = "contextual encoder index must be 1..8"; return false;
        }
        if (parsed.operation == "controller.hold" &&
            (integer_arg(parsed, "milliseconds", -1) < 0 || integer_arg(parsed, "milliseconds") > 600'000)) {
            diagnostic.path = base + ".milliseconds"; diagnostic.reason = "controller hold duration exceeds bound"; return false;
        }
        if (parsed.operation == "controller.fault") {
            const auto maximum = integer_arg(parsed, "maximum_bytes", controller_maximum_frame * 4);
            if (maximum <= 0 || maximum > 4 * 1024 * 1024) { diagnostic.path = base + ".maximum_bytes"; diagnostic.reason = "fault byte budget exceeds bound"; return false; }
            std::stringstream fragments(string_arg(parsed, "fragments")); std::string fragment;
            while (std::getline(fragments, fragment, ',')) {
                try { std::size_t parsed_characters{}; const auto size = std::stoull(fragment, &parsed_characters);
                    if (fragment.empty() || !size || parsed_characters != fragment.size()) throw std::invalid_argument("invalid"); }
                catch (...) { diagnostic.path = base + ".fragments"; diagnostic.reason = "fault fragments must be comma-separated positive integers"; return false; }
            }
        }
        if (parsed.operation == "audio.advance_frames" || parsed.operation == "audio.capture") {
            const auto frames = integer_arg(parsed, "frames", -1);
            if (frames < 0 || std::uint64_t(frames) > (parsed.operation == "audio.capture" ? bounds.maximum_capture_frames : bounds.maximum_advance_frames)) { diagnostic.path = base + ".frames"; diagnostic.reason = "frame count exceeds bound"; return false; }
        }
        if ((parsed.operation == "control.cycles" || parsed.operation == "publication.cycles") &&
            (integer_arg(parsed, "count", -1) < 0 || integer_arg(parsed, "count") > 10'000)) {
            diagnostic.path = base + ".count"; diagnostic.reason = "cycle count exceeds bound"; return false;
        }
        if (parsed.operation == "audio.advance_ms") {
            const auto milliseconds = integer_arg(parsed, "milliseconds", -1);
            if (milliseconds < 0 || std::uint64_t(milliseconds) > bounds.maximum_advance_frames * 1000 / workflow.fixture.sample_rate) {
                diagnostic.path = base + ".milliseconds"; diagnostic.reason = "duration exceeds bound"; return false;
            }
        }
        if (parsed.operation == "audio.advance_ticks" &&
            (integer_arg(parsed, "ticks", -1) < 0 || std::uint64_t(integer_arg(parsed, "ticks")) > ticks_per_quarter * 4ULL * 10 * 120)) {
            diagnostic.path = base + ".ticks"; diagnostic.reason = "musical tick advance exceeds bound"; return false;
        }
        if ((parsed.operation == "audio.advance_beats" || parsed.operation == "audio.advance_bars") &&
            (!std::isfinite(numeric_arg(parsed, parsed.operation == "audio.advance_beats" ? "beats" : "bars", -1)) ||
             numeric_arg(parsed, parsed.operation == "audio.advance_beats" ? "beats" : "bars", -1) < 0 ||
             numeric_arg(parsed, parsed.operation == "audio.advance_beats" ? "beats" : "bars", -1) > 10'000)) {
            diagnostic.path = base; diagnostic.reason = "musical duration is outside bound"; return false;
        }
        if (parsed.operation == "asset.generate") {
            const auto frames = integer_arg(parsed, "frames", -1), channels = integer_arg(parsed, "channels", -1);
            const auto frequency = numeric_arg(parsed, "frequency", 220);
            const std::filesystem::path asset_name(string_arg(parsed, "name"));
            if (asset_name.empty() || asset_name.is_absolute() || asset_name.has_parent_path() ||
                frames < 0 || std::size_t(frames) > bounds.maximum_generated_frames ||
                (channels != 1 && channels != 2) || !std::isfinite(frequency) || frequency <= 0) {
                diagnostic.path = base; diagnostic.reason = "generated asset is outside bounded mono/stereo limits"; return false;
            }
            const auto bytes = std::uint64_t(frames) * std::uint64_t(channels) * sizeof(float);
            if (bytes > bounds.maximum_generated_asset_bytes - generated_bytes) {
                diagnostic.path = base; diagnostic.reason = "generated asset byte budget exceeded"; return false;
            }
            generated_bytes += bytes;
        }
        std::uint64_t step_frames{};
        if (parsed.operation == "audio.advance_frames" || parsed.operation == "audio.capture")
            step_frames = std::uint64_t(integer_arg(parsed, "frames"));
        else if (parsed.operation == "audio.advance_ms")
            step_frames = (std::uint64_t(integer_arg(parsed, "milliseconds")) * workflow.fixture.sample_rate + 999) / 1000;
        else if (parsed.operation == "audio.advance_ticks")
            step_frames = (std::uint64_t(integer_arg(parsed, "ticks")) * workflow.fixture.sample_rate +
                           (ticks_per_quarter * 2 - 1)) / (ticks_per_quarter * 2);
        else if (parsed.operation == "audio.advance_beats" || parsed.operation == "audio.advance_bars") {
            const auto beats = numeric_arg(parsed, parsed.operation == "audio.advance_beats" ? "beats" : "bars") *
                (parsed.operation == "audio.advance_bars" ? 4.0 : 1.0);
            step_frames = std::uint64_t(std::ceil(beats * double(workflow.fixture.sample_rate) / 2.0));
        }
        if (step_frames > bounds.maximum_total_audio_frames - aggregate_frames) {
            diagnostic.path = base; diagnostic.reason = "aggregate audio-frame budget exceeded"; return false;
        }
        aggregate_frames += step_frames;
        if (parsed.operation == "audio.capture") {
            const auto bytes = step_frames * 2 * sizeof(float);
            if (bytes > bounds.maximum_retained_pcm_bytes - retained_pcm_bytes) {
                diagnostic.path = base; diagnostic.reason = "retained PCM byte budget exceeded"; return false;
            }
            retained_pcm_bytes += bytes;
        }
        if (parsed.operation == "control.cycle") ++control_cycles;
        else if (parsed.operation == "control.cycles") control_cycles += std::uint64_t(integer_arg(parsed, "count"));
        else if (parsed.operation == "wait.idle") synchronization_cycles += std::uint64_t(integer_arg(parsed, "maximum_cycles", 256));
        if (control_cycles > bounds.maximum_control_cycles) { diagnostic.path = base; diagnostic.reason = "control-cycle budget exceeded"; return false; }
        if (synchronization_cycles > bounds.maximum_synchronization_cycles) { diagnostic.path = base; diagnostic.reason = "synchronization budget exceeded"; return false; }
        if ((parsed.operation == "project.save" || parsed.operation == "project.open" || parsed.operation == "project.reopen_fresh") &&
            !safe_relative_path(string_arg(parsed, "path"))) {
            diagnostic.path = base + ".path"; diagnostic.reason = "project path must remain below the fixture root"; return false;
        }
        if (parsed.operation == "midi.note_on" || parsed.operation == "midi.note_off" || parsed.operation == "midi.cc") {
            const auto channel = integer_arg(parsed, "channel", -1);
            const auto first = integer_arg(parsed, parsed.operation == "midi.cc" ? "number" : "note", -1);
            const auto second = integer_arg(parsed, parsed.operation == "midi.cc" ? "value" : "velocity", -1);
            if (channel < 0 || channel > 15 || first < 0 || first > 127 || second < 0 || second > 127) {
                diagnostic.path = base; diagnostic.reason = "MIDI channel/data byte is outside its domain"; return false;
            }
        }
        if (parsed.operation == "midi.pitch_bend" &&
            (integer_arg(parsed, "channel", -1) < 0 || integer_arg(parsed, "channel", -1) > 15 ||
             integer_arg(parsed, "value", -1) < 0 || integer_arg(parsed, "value", -1) > 16'383)) {
            diagnostic.path = base; diagnostic.reason = "MIDI pitch bend is outside its domain"; return false;
        }
        if (parsed.operation == "unsupported" &&
            std::find(workflow.expected_unsupported.begin(), workflow.expected_unsupported.end(),
                      string_arg(parsed, "capability")) == workflow.expected_unsupported.end()) {
            diagnostic.path = base + ".capability"; diagnostic.reason = "capability was not declared expected_unsupported"; return false;
        }
        workflow.steps.push_back(std::move(parsed));
    }
    diagnostic.step.reset(); return true;
}

std::vector<std::filesystem::path> discover_workflows(const std::filesystem::path &path,
                                                       std::string &error) {
    std::vector<std::filesystem::path> result; std::error_code ec;
    if (std::filesystem::is_regular_file(path, ec)) { if (path.extension() == ".json") result.push_back(path); return result; }
    if (!std::filesystem::is_directory(path, ec)) { error = "workflow path is not a file or directory"; return {}; }
    for (const auto &entry : std::filesystem::recursive_directory_iterator(path, ec))
        if (!ec && entry.is_regular_file() && entry.path().extension() == ".json") result.push_back(entry.path());
    if (ec) { error = "workflow discovery failed: " + ec.message(); return {}; }
    std::sort(result.begin(), result.end()); return result;
}

WorkflowRunResult run_workflow(const DeclarativeWorkflow &workflow,
    const std::filesystem::path &output, std::optional<std::uint64_t> seed_override,
    std::optional<std::vector<std::size_t>> partition_override) {
    WorkflowRunResult result{.identity = workflow.identity};
    ScenarioContext scenario{workflow.identity, seed_override.value_or(workflow.seed), output};
    auto configuration = workflow.fixture; configuration.seed = scenario.seed;
    if (partition_override) configuration.callback_partitions = *partition_override;
    std::filesystem::create_directories(output);
    std::error_code cleanup_error;
    std::filesystem::remove(output / (workflow.identity + ".failure.json"), cleanup_error);
    std::filesystem::remove(output / (workflow.identity + ".failure.wav"), cleanup_error);
    std::map<std::string, PcmCapture> captures;
    const auto deadline = std::chrono::steady_clock::now() + workflow.bounds.maximum_execution_time;
    std::uint64_t retained_trace_bytes{};
    try {
        auto fixture = std::make_unique<ApplicationFixture>(configuration);
        auto *current = fixture.get();
        std::unique_ptr<VirtualReferenceController> controller;
        std::map<std::string, std::unique_ptr<VirtualMidiEndpoint>> midi;
        for (const auto &[identity, port] : workflow.midi_endpoints)
            midi.emplace(identity, std::make_unique<VirtualMidiEndpoint>(*current, port, identity));
        std::map<std::string, std::filesystem::path> assets;
        std::string error;
        auto endpoint = [&](const WorkflowStep &step) -> VirtualMidiEndpoint & {
            const auto identity = string_arg(step, "endpoint"); const auto found = midi.find(identity);
            if (found == midi.end()) throw std::runtime_error("unknown MIDI endpoint: " + identity); return *found->second;
        };
        auto ensure_controller = [&]() -> VirtualReferenceController & {
            if (!workflow.controller_personality) throw std::runtime_error("workflow has no controller personality");
            if (!controller) controller = std::make_unique<VirtualReferenceController>(*current, personality(*workflow.controller_personality));
            return *controller;
        };
        for (const auto &step : workflow.steps) {
            if (std::chrono::steady_clock::now() >= deadline)
                throw std::runtime_error("workflow execution-time budget exceeded before step " + step.id);
            std::map<std::string, std::string> trace_arguments;
            for (const auto &[name, value] : step.arguments) trace_arguments.emplace(name, value_text(value));
            std::uint64_t step_trace_bytes = step.id.size() + step.operation.size() + 64;
            for (const auto &[name, value] : trace_arguments)
                step_trace_bytes += name.size() + value.size() + 16;
            if (step_trace_bytes > workflow.bounds.maximum_trace_bytes - retained_trace_bytes)
                throw std::runtime_error("workflow trace byte budget exceeded before step " + step.id);
            retained_trace_bytes += step_trace_bytes;
            ++result.operations; scenario.observe(*current, boundary(step.operation), step.id, step.operation,
                                                   trace_arguments, "started");
            bool accepted = true; std::string observed;
            if (step.operation == "application.command") {
                auto arguments = step.arguments; const auto action = std::get<std::string>(arguments.extract("action").mapped());
                const auto command = current->command(action, std::move(arguments)); accepted = command.accepted; observed = command.error;
            } else if (step.operation == "control.cycle") (void)current->process_control_cycle();
            else if (step.operation == "control.cycles") for (std::int64_t count = 0; count < integer_arg(step, "count"); ++count) (void)current->process_control_cycle();
            else if (step.operation == "publication.cycle") (void)current->process_publication_cycle();
            else if (step.operation == "publication.cycles") for (std::int64_t count = 0; count < integer_arg(step, "count"); ++count) (void)current->process_publication_cycle();
            else if (step.operation == "wait.idle") accepted = current->wait_for_idle(observed, std::size_t(integer_arg(step, "maximum_cycles", 256)));
            else if (step.operation == "audio.advance_frames") (void)current->advance_frames(std::uint64_t(integer_arg(step, "frames")));
            else if (step.operation == "audio.advance_ms") (void)current->advance_duration(std::chrono::milliseconds(integer_arg(step, "milliseconds")));
            else if (step.operation == "audio.advance_ticks") (void)current->advance_ticks(MusicalTick(integer_arg(step, "ticks")));
            else if (step.operation == "audio.advance_beats") (void)current->advance_beats(numeric_arg(step, "beats"));
            else if (step.operation == "audio.advance_bars") (void)current->advance_bars(numeric_arg(step, "bars"));
            else if (step.operation == "audio.capture") {
                auto capture = current->advance_frames(std::uint64_t(integer_arg(step, "frames")));
                capture.workflow_step = step.id;
                capture.musical_position = current->application().snapshot().transport_tick;
                captures[string_arg(step, "name")] = std::move(capture);
            }
            else if (step.operation == "audio.export") {
                const auto found = captures.find(string_arg(step, "capture"));
                const std::filesystem::path relative{string_arg(step, "path")};
                if (found == captures.end()) throw std::runtime_error("unknown PCM capture");
                if (relative.empty() || relative.is_absolute() || relative.has_parent_path())
                    throw std::runtime_error("audio export path must be one filename");
                std::filesystem::create_directories(output);
                accepted = found->second.write_wav(output / relative,
                                                    configuration.sample_rate,
                                                    observed);
            }
            else if (step.operation == "asset.generate") {
                std::filesystem::path path;
                accepted = current->generate_sample(string_arg(step, "name"),
                    std::size_t(integer_arg(step, "frames")),
                    std::uint16_t(integer_arg(step, "channels", 1)),
                    float(numeric_arg(step, "frequency", 220)), path, observed);
                if (accepted) {
                    const auto retained = output / "generated-assets" /
                        workflow.identity / path.filename();
                    std::filesystem::create_directories(retained.parent_path());
                    std::error_code copy_error;
                    std::filesystem::copy_file(path, retained,
                        std::filesystem::copy_options::overwrite_existing,
                        copy_error);
                    if (copy_error) {
                        accepted = false;
                        observed = "cannot retain generated asset: " + copy_error.message();
                    } else
                        assets[string_arg(step, "name")] = retained;
                }
            }
            else if (step.operation == "asset.import") { const auto found = assets.find(string_arg(step, "asset")); if (found == assets.end()) throw std::runtime_error("unknown generated asset"); accepted = current->import_sample({std::uint32_t(integer_arg(step, "slot"))}, found->second, observed); }
            else if (step.operation == "project.save") {
                const auto project = output / "projects" / workflow.identity / string_arg(step, "path");
                std::filesystem::create_directories(project.parent_path());
                accepted = current->save_as(project, string_arg(step, "name", workflow.name), observed);
            } else if (step.operation == "project.open")
                accepted = current->open(output / "projects" / workflow.identity / string_arg(step, "path"), observed);
            else if (step.operation == "project.reopen_fresh") {
                controller.reset(); midi.clear(); fixture = std::make_unique<ApplicationFixture>(configuration);
                current = fixture.get();
                for (const auto &[identity, port] : workflow.midi_endpoints)
                    midi.emplace(identity, std::make_unique<VirtualMidiEndpoint>(*current, port, identity));
                accepted = current->open(output / "projects" / workflow.identity / string_arg(step, "path"), observed);
            }
            else if (step.operation == "controller.connect") accepted = ensure_controller().connect(observed);
            else if (step.operation == "controller.disconnect") ensure_controller().disconnect();
            else if (step.operation == "controller.reconnect") accepted = ensure_controller().reconnect(observed);
            else if (step.operation == "controller.reset") accepted = ensure_controller().reset(observed);
            else if (step.operation == "controller.press") accepted = ensure_controller().press(string_arg(step, "control"), observed);
            else if (step.operation == "controller.release") accepted = ensure_controller().release(string_arg(step, "control"), observed);
            else if (step.operation == "controller.tap") accepted = ensure_controller().tap(string_arg(step, "control"), observed);
            else if (step.operation == "controller.hold") accepted = ensure_controller().hold(string_arg(step, "control"), std::chrono::milliseconds(integer_arg(step, "milliseconds")), observed);
            else if (step.operation == "controller.rotate") accepted = ensure_controller().rotate(string_arg(step, "control"), std::int16_t(integer_arg(step, "delta")), observed);
            else if (step.operation == "controller.push") accepted = ensure_controller().push_encoder(std::size_t(integer_arg(step, "index")), observed);
            else if (step.operation == "controller.sync") accepted = ensure_controller().synchronize(observed);
            else if (step.operation == "controller.fault") {
                ControllerFaultPlan fault{.corrupt_crc = bool_arg(step, "corrupt_crc"),
                    .duplicate = bool_arg(step, "duplicate"), .drop = bool_arg(step, "drop"),
                    .maximum_delivered_bytes = std::size_t(integer_arg(step, "maximum_bytes", controller_maximum_frame * 4))};
                std::stringstream fragments(string_arg(step, "fragments")); std::string fragment;
                while (std::getline(fragments, fragment, ',')) if (!fragment.empty()) fault.fragments.push_back(std::stoull(fragment));
                accepted = ensure_controller().deliver({ControllerMessageType::heartbeat,
                    std::uint32_t(integer_arg(step, "sequence", 1)), std::vector<std::uint8_t>(8)}, fault, observed);
            }
            else if (step.operation == "midi.connect") accepted = endpoint(step).connect(observed);
            else if (step.operation == "midi.disconnect") endpoint(step).disconnect();
            else if (step.operation == "midi.note_on") accepted = endpoint(step).note_on(std::uint8_t(integer_arg(step, "channel")), std::uint8_t(integer_arg(step, "note")), std::uint8_t(integer_arg(step, "velocity")), current->audio_frame(), observed);
            else if (step.operation == "midi.note_off") accepted = endpoint(step).note_off(std::uint8_t(integer_arg(step, "channel")), std::uint8_t(integer_arg(step, "note")), std::uint8_t(integer_arg(step, "velocity")), current->audio_frame(), observed);
            else if (step.operation == "midi.cc") accepted = endpoint(step).control_change(std::uint8_t(integer_arg(step, "channel")), std::uint8_t(integer_arg(step, "number")), std::uint8_t(integer_arg(step, "value")), current->audio_frame(), observed);
            else if (step.operation == "midi.pitch_bend") accepted = endpoint(step).pitch_bend(std::uint8_t(integer_arg(step, "channel")), std::uint16_t(integer_arg(step, "value")), current->audio_frame(), observed);
            else if (step.operation.starts_with("midi.") && step.operation != "midi.connect" && step.operation != "midi.disconnect") { const std::map<std::string, std::uint8_t> status{{"midi.clock", 0xf8}, {"midi.start", 0xfa}, {"midi.continue", 0xfb}, {"midi.stop", 0xfc}}; accepted = endpoint(step).realtime(status.at(step.operation), current->audio_frame(), observed); }
            else if (step.operation == "assert.state") {
                ++result.assertions; const auto state = current->application().snapshot(); const auto field = string_arg(step, "field");
                const auto expected = step.arguments.find("equals"); if (expected == step.arguments.end()) throw std::runtime_error("state assertion requires equals");
                if (field == "track_count") accepted = std::get<std::int64_t>(expected->second) == std::int64_t(state.tracks.size());
                else if (field == "selected_track") accepted = std::get<std::int64_t>(expected->second) == std::int64_t(state.selected_track);
                else if (field == "playing") accepted = std::get<bool>(expected->second) == state.playing;
                else if (field == "project_dirty") accepted = std::get<bool>(expected->second) == state.project_dirty;
                else if (field == "can_undo") accepted = std::get<bool>(expected->second) == state.can_undo;
                else if (field == "can_redo") accepted = std::get<bool>(expected->second) == state.can_redo;
                else if (field == "project_name") accepted = std::get<std::string>(expected->second) == state.project_name;
                else if (field == "controller_connected") accepted = controller && std::get<bool>(expected->second) == controller->connected();
                else if (field == "device_count") accepted = std::get<std::int64_t>(expected->second) == std::int64_t(state.generic_devices.instances.size());
                else if (field == "device_present") {
                    const auto identity = DeviceInstanceId(std::uint64_t(integer_arg(step, "instance_id")));
                    const auto present = std::any_of(state.generic_devices.instances.begin(), state.generic_devices.instances.end(),
                        [&](const auto &instance) { return instance.instance == identity; });
                    accepted = std::get<bool>(expected->second) == present;
                } else if (field == "device_asset") {
                    const auto identity = DeviceInstanceId(std::uint64_t(integer_arg(step, "instance_id")));
                    const auto slot = integer_arg(step, "slot_index", -1);
                    const auto instance = std::find_if(state.generic_devices.instances.begin(), state.generic_devices.instances.end(),
                        [&](const auto &candidate) { return candidate.instance == identity; });
                    accepted = slot >= 0 && instance != state.generic_devices.instances.end() &&
                        std::size_t(slot) < instance->assets.size() &&
                        std::get<std::int64_t>(expected->second) == std::int64_t(instance->assets[std::size_t(slot)].value);
                } else if (field == "capture_status") {
                    const auto region = integer_arg(step, "region", -1);
                    accepted = region >= 0 && region < 2 &&
                        std::get<std::string>(expected->second) ==
                            state.live_capture.operation_status[std::size_t(region)];
                } else if (field == "capture_retained") {
                    const auto region = integer_arg(step, "region", -1);
                    accepted = region >= 0 && region < 2 &&
                        std::get<std::int64_t>(expected->second) ==
                            std::int64_t(state.live_capture.retained_identity[std::size_t(region)]);
                } else if (field == "capture_valid_frames") {
                    accepted = std::get<std::int64_t>(expected->second) ==
                        std::int64_t(state.live_capture.valid_end - state.live_capture.valid_begin);
                } else if (field == "capture_source_available") {
                    accepted = std::get<bool>(expected->second) ==
                        state.live_capture.source_available;
                } else if (field == "capture_commit_status") {
                    accepted = std::get<std::string>(expected->second) ==
                        state.live_capture.commit_status;
                } else if (field == "selected_track_muted" || field == "selected_track_solo" || field == "selected_track_armed") {
                    const auto track = std::find_if(state.tracks.begin(), state.tracks.end(), [&](const auto &candidate) { return candidate.id == state.selected_track; });
                    if (track == state.tracks.end()) accepted = false;
                    else { const bool value = field == "selected_track_muted" ? track->muted : field == "selected_track_solo" ? track->solo : track->record_armed;
                        accepted = std::get<bool>(expected->second) == value; }
                }
                else throw std::runtime_error("unsupported state field: " + field);
                observed = accepted ? "matched" : "expected=" + value_text(expected->second);
            } else if (step.operation == "assert.audio") {
                ++result.assertions; const auto found = captures.find(string_arg(step, "capture")); if (found == captures.end()) throw std::runtime_error("unknown PCM capture");
                const auto predicate = string_arg(step, "predicate");
                const audio::Window window{std::size_t(integer_arg(step, "start_frame", 0)), std::size_t(integer_arg(step, "frame_count", 0))};
                const auto measured = audio::metrics(found->second, window, numeric_arg(step, "threshold", 1e-6));
                if (predicate == "finite") accepted = found->second.finite();
                else if (predicate == "silence") accepted = found->second.finite() && measured.peak <= numeric_arg(step, "threshold", 1e-7);
                else if (predicate == "non_silence") accepted = found->second.finite() && measured.rms >= numeric_arg(step, "minimum", 1e-6);
                else if (predicate == "frame_count") accepted = found->second.frames() == std::size_t(integer_arg(step, "equals"));
                else if (predicate == "rms_range") accepted = measured.rms >= numeric_arg(step, "minimum") && measured.rms <= numeric_arg(step, "maximum");
                else if (predicate == "peak_range") accepted = measured.peak >= numeric_arg(step, "minimum") && measured.peak <= numeric_arg(step, "maximum");
                else if (predicate == "mean_range") accepted = measured.mean >= numeric_arg(step, "minimum") && measured.mean <= numeric_arg(step, "maximum");
                else if (predicate == "energy_range") accepted = measured.energy >= numeric_arg(step, "minimum") && measured.energy <= numeric_arg(step, "maximum");
                else if (predicate == "maximum_discontinuity") accepted = measured.maximum_discontinuity >= numeric_arg(step, "minimum") && measured.maximum_discontinuity <= numeric_arg(step, "maximum");
                else if (predicate == "last_non_silent") accepted = measured.last_non_silent && *measured.last_non_silent == std::size_t(integer_arg(step, "equals"));
                else if (predicate == "clipped_count") accepted = measured.clipped == std::size_t(integer_arg(step, "equals"));
                else if (predicate == "onset_frame" || predicate == "onset_count") { const auto detected = audio::onsets(found->second, {.threshold=numeric_arg(step, "threshold", 1e-4), .release_threshold=numeric_arg(step, "release_threshold", 5e-5), .minimum_separation=std::size_t(integer_arg(step, "minimum_separation", 1))}, window);
                    if (predicate == "onset_count") accepted = detected.size() == std::size_t(integer_arg(step, "equals"));
                    else accepted = !detected.empty() && std::abs(std::int64_t(detected.front()) - integer_arg(step, "equals")) <= integer_arg(step, "tolerance", 0); }
                else if (predicate == "dominant_frequency" || predicate == "band_energy") { const auto spectral = audio::spectrum(found->second, std::size_t(integer_arg(step, "fft_size")), std::uint16_t(integer_arg(step, "channel", 0)), window);
                    const auto value = predicate == "dominant_frequency" ? spectral.dominant_frequency : spectral.band_energy(numeric_arg(step, "minimum_hz"), numeric_arg(step, "maximum_hz"));
                    accepted = value >= numeric_arg(step, "minimum") && value <= numeric_arg(step, "maximum"); }
                else if (predicate == "stereo_correlation") { const auto value = audio::stereo(found->second, window).correlation; accepted = value >= numeric_arg(step, "minimum") && value <= numeric_arg(step, "maximum"); }
                else throw std::runtime_error("unsupported audio predicate: " + predicate);
                observed = "peak=" + std::to_string(measured.peak) + " rms=" + std::to_string(measured.rms) + " mean=" + std::to_string(measured.mean);
                if (found->second.channels() == 2)
                    observed += " correlation=" + std::to_string(audio::stereo(found->second, window).correlation);
            } else if (step.operation == "assert.audio_equal") {
                ++result.assertions; const auto left = captures.find(string_arg(step, "left"));
                const auto right = captures.find(string_arg(step, "right"));
                if (left == captures.end() || right == captures.end()) throw std::runtime_error("unknown PCM comparison capture");
                const auto comparison = audio::compare(left->second, right->second, numeric_arg(step, "tolerance", 0), numeric_arg(step, "relative_tolerance", 0));
                accepted = comparison.equal; observed = comparison.diagnostic + " max_error=" + std::to_string(comparison.maximum_error) + " rms_error=" + std::to_string(comparison.rms_error);
            } else if (step.operation == "assert.audio_ratio") {
                ++result.assertions;
                const auto numerator = captures.find(string_arg(step, "numerator"));
                const auto denominator = captures.find(string_arg(step, "denominator"));
                if (numerator == captures.end() || denominator == captures.end())
                    throw std::runtime_error("unknown PCM ratio capture");
                const auto metric = string_arg(step, "metric");
                double first{}, second{};
                if (metric == "rms") {
                    first = audio::metrics(numerator->second).rms;
                    second = audio::metrics(denominator->second).rms;
                } else if (metric == "band_energy") {
                    const auto fft = std::size_t(integer_arg(step, "fft_size"));
                    const auto channel = std::uint16_t(integer_arg(step, "channel", 0));
                    const auto low = numeric_arg(step, "minimum_hz");
                    const auto high = numeric_arg(step, "maximum_hz");
                    first = audio::spectrum(numerator->second, fft, channel)
                        .band_energy(low, high);
                    second = audio::spectrum(denominator->second, fft, channel)
                        .band_energy(low, high);
                } else throw std::runtime_error("unsupported PCM ratio metric");
                const auto ratio = second > 0.0 ? first / second
                                                 : (first == 0.0 ? 1.0 : std::numeric_limits<double>::infinity());
                accepted = std::isfinite(ratio) && ratio >= numeric_arg(step, "minimum") &&
                           ratio <= numeric_arg(step, "maximum");
                observed = "ratio=" + std::to_string(ratio) + " numerator=" +
                           std::to_string(first) + " denominator=" + std::to_string(second);
            } else if (step.operation == "assert.midi_output") {
                ++result.assertions; const auto packets = endpoint(step).drain_output(); accepted = packets.size() >= std::size_t(integer_arg(step, "minimum", 1));
            } else if (step.operation == "unsupported") {
                const auto capability = string_arg(step, "capability");
                accepted = std::find(workflow.expected_unsupported.begin(), workflow.expected_unsupported.end(), capability) != workflow.expected_unsupported.end();
                observed = "expected unsupported capability: " + capability;
            }
            scenario.observe(*current, boundary(step.operation), step.id + ".result", step.operation,
                             std::move(trace_arguments), accepted ? "accepted" : observed);
            if (!accepted) throw std::runtime_error(step.id + " failed: " + observed);
        }
        result.passed = true;
    } catch (const std::exception &exception) {
        result.diagnostic = exception.what(); result.artifact = output / (workflow.identity + ".failure.json");
        std::ostringstream artifact_text;
        artifact_text << "{\"schema\":\"neurogenic.workflow-failure.v1\",\"workflow\":\""
                 << json_escape(workflow.identity) << "\",\"source\":\"" << json_escape(workflow.source.string())
                 << "\",\"build_revision\":\"" << NEUROGENIC_TEST_BUILD_REVISION
                 << "\",\"seed\":" << scenario.seed
                 << ",\"sample_rate\":" << configuration.sample_rate
                 << ",\"engine_block_size\":" << configuration.engine_block_size
                 << ",\"callback_partitions\":[";
        for (std::size_t index = 0; index < configuration.callback_partitions.size(); ++index)
            artifact_text << (index ? "," : "") << configuration.callback_partitions[index];
        artifact_text << "],\"failed_assertion\":\"" << json_escape(result.diagnostic)
                 << "\",\"steps\":[";
        for (std::size_t index = 0; index < scenario.steps.size(); ++index) {
            const auto &step = scenario.steps[index];
            artifact_text << (index ? ",{" : "{") << "\"id\":\"" << json_escape(step.id)
                     << "\",\"input_boundary\":\"" << boundary_text(step.boundary)
                     << "\",\"audio_frame\":" << step.audio_frame
                     << ",\"interaction_ms\":" << step.interaction_milliseconds
                     << ",\"result\":\"" << json_escape(step.result) << "\",\"arguments\":{";
            std::size_t argument_index{};
            for (const auto &[name, value] : step.arguments)
                artifact_text << (argument_index++ ? ",\"" : "\"") << json_escape(name)
                         << "\":\"" << json_escape(value) << '"';
            artifact_text << "}}";
        }
        artifact_text << "]}\n";
        auto serialized = artifact_text.str();
        if (serialized.size() > workflow.bounds.maximum_artifact_bytes)
            serialized = "{\"schema\":\"neurogenic.workflow-failure.v1\",\"workflow\":\"" +
                json_escape(workflow.identity) + "\",\"failed_assertion\":\"artifact byte budget exceeded; " +
                json_escape(result.diagnostic) + "\"}\n";
        std::ofstream artifact(result.artifact);
        artifact << serialized;
        if (workflow.failure_audio_artifact && !captures.empty() &&
            captures.rbegin()->second.frames() * captures.rbegin()->second.channels() * sizeof(float) + 44 <=
                workflow.bounds.maximum_artifact_bytes) {
            std::string wav_error;
            (void)captures.rbegin()->second.write_wav(
                output / (workflow.identity + ".failure.wav"),
                configuration.sample_rate, wav_error);
        }
    }
    return result;
}

} // namespace neurogenic::testing
