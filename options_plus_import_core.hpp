#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

namespace options_plus_import {

struct CoreSnapshot {
    bool found{};
    std::size_t db_bytes{};
    unsigned profile_count{};
    std::optional<bool> use_system_theme;
    std::optional<bool> battery_notify;
    std::optional<bool> high_res_dpi;
    std::optional<double> pointer_value;
    std::optional<bool> scroll_inverted;
    std::optional<bool> scroll_smooth;
    std::optional<bool> smartshift_enabled;
    std::optional<bool> smartshift_ratchet;
    std::optional<unsigned> smartshift_sensitivity;
    std::optional<bool> thumb_inverted;
    std::optional<bool> thumb_smooth;
    std::string error_utf8;
};

namespace detail {

inline std::optional<std::size_t> find_key_value_start(std::string_view text, std::string_view key,
                                                       std::size_t from = 0) {
    const std::string needle = "\"" + std::string(key) + "\"";
    auto pos = text.find(needle, from);
    if (pos == std::string_view::npos) return std::nullopt;
    pos += needle.size();
    while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\r' || text[pos] == '\n'))
        ++pos;
    if (pos >= text.size() || text[pos] != ':') return std::nullopt;
    ++pos;
    while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\r' || text[pos] == '\n'))
        ++pos;
    return pos;
}

inline std::string_view extract_brace_block(std::string_view text, std::string_view key) {
    const auto start_opt = find_key_value_start(text, key);
    if (!start_opt || *start_opt >= text.size() || text[*start_opt] != '{') return {};
    int depth = 0;
    bool in_str = false;
    bool esc = false;
    for (std::size_t i = *start_opt; i < text.size(); ++i) {
        const char ch = text[i];
        if (in_str) {
            if (esc) esc = false;
            else if (ch == '\\') esc = true;
            else if (ch == '"') in_str = false;
            continue;
        }
        if (ch == '"') {
            in_str = true;
            continue;
        }
        if (ch == '{') ++depth;
        else if (ch == '}') {
            if (--depth == 0) return text.substr(*start_opt, i - *start_opt + 1);
        }
    }
    return {};
}

inline std::optional<bool> read_bool(std::string_view text, std::string_view key) {
    const auto pos = find_key_value_start(text, key);
    if (!pos) return std::nullopt;
    const auto rest = text.substr(*pos);
    if (rest.starts_with("true")) return true;
    if (rest.starts_with("false")) return false;
    return std::nullopt;
}

inline std::optional<double> read_number(std::string_view text, std::string_view key) {
    const auto pos = find_key_value_start(text, key);
    if (!pos) return std::nullopt;
    std::size_t end = *pos;
    while (end < text.size() && (std::isdigit(static_cast<unsigned char>(text[end])) ||
                                 text[end] == '.' || text[end] == '-' || text[end] == '+'))
        ++end;
    if (end == *pos) return std::nullopt;
    const std::string num(text.substr(*pos, end - *pos));
    char* ptr = nullptr;
    const double val = std::strtod(num.c_str(), &ptr);
    if (!ptr || ptr == num.c_str()) return std::nullopt;
    return val;
}

inline std::optional<std::string> read_string(std::string_view text, std::string_view key) {
    const auto pos = find_key_value_start(text, key);
    if (!pos || *pos >= text.size() || text[*pos] != '"') return std::nullopt;
    std::string out;
    bool esc = false;
    for (std::size_t i = *pos + 1; i < text.size(); ++i) {
        const char ch = text[i];
        if (esc) {
            out.push_back(ch);
            esc = false;
        } else if (ch == '\\') {
            esc = true;
        } else if (ch == '"') {
            return out;
        } else {
            out.push_back(ch);
        }
    }
    return std::nullopt;
}

} // namespace detail

inline CoreSnapshot parse_settings_json_core(std::string_view json) {
    CoreSnapshot snap;
    if (json.empty()) return snap;
    snap.found = true;
    snap.db_bytes = json.size();

    std::size_t pos = 0;
    while ((pos = json.find("\"profile-", pos)) != std::string_view::npos) {
        ++snap.profile_count;
        pos += 9;
    }

    snap.use_system_theme = detail::read_bool(json, "use_system_theme");
    if (const auto bat = detail::extract_brace_block(json, "battery_notify"); !bat.empty()) {
        snap.battery_notify = true;
    }

    if (const auto ptr = detail::extract_brace_block(json, "pointerSpeed"); !ptr.empty()) {
        snap.high_res_dpi = detail::read_bool(ptr, "highResolutionSensorActive");
        snap.pointer_value = detail::read_number(ptr, "value");
    }

    if (const auto scroll = detail::extract_brace_block(json, "mouseScrollWheelSettings"); !scroll.empty()) {
        if (const auto dir = detail::read_string(scroll, "dir"))
            snap.scroll_inverted = (*dir != "STANDARD");
        snap.scroll_smooth = detail::read_bool(scroll, "isSmooth");
        if (const auto ss = detail::extract_brace_block(scroll, "smartshift"); !ss.empty()) {
            snap.smartshift_enabled = detail::read_bool(ss, "isEnabled");
            if (const auto mode = detail::read_string(ss, "mode"))
                snap.smartshift_ratchet = (*mode == "RATCHET");
            if (const auto sens = detail::read_number(ss, "sensitivity"))
                snap.smartshift_sensitivity = static_cast<unsigned>(std::clamp(std::lround(*sens), 0l, 100l));
        }
    }

    if (const auto thumb = detail::extract_brace_block(json, "mouseThumbWheelSettings"); !thumb.empty()) {
        if (const auto dir = detail::read_string(thumb, "dir"))
            snap.thumb_inverted = (*dir != "STANDARD");
        snap.thumb_smooth = detail::read_bool(thumb, "isSmooth");
    }

    return snap;
}

inline unsigned dpi_from_options_plus(double ratio, bool high_res) {
    const double clamped = std::clamp(ratio, 0.0, 1.0);
    const double max_dpi = high_res ? 8000.0 : 4000.0;
    const double raw = 200.0 + clamped * (max_dpi - 200.0);
    const unsigned stepped = static_cast<unsigned>(std::lround(raw / 50.0) * 50.0);
    return std::clamp(stepped, 200u, high_res ? 8000u : 4000u);
}

inline unsigned smartshift_threshold_from_percent(unsigned percent) {
    return static_cast<unsigned>(50 + std::lround(-46.0 * std::min(percent, 100u) / 100.0));
}

} // namespace options_plus_import
