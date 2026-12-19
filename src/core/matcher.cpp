#include "core/matcher.h"

#include <algorithm>

namespace galpad {

std::string NormalizePathLower(const std::string& path) {
    std::string out;
    out.reserve(path.size());
    bool prev_slash = false;
    for (unsigned char ch : path) {
        char c = static_cast<char>(ch);
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (c == '\\') {
            // Preserve leading UNC double backslash
            if (out.size() == 1 && out[0] == '\\') {
                out.push_back(c);
            } else if (!prev_slash) {
                out.push_back(c);
            }
            prev_slash = true;
        } else {
            out.push_back(c);
            prev_slash = false;
        }
    }
    return out;
}

std::string ExtractExeNameLower(const std::string& path) {
    std::string norm = NormalizePathLower(path);
    size_t pos = norm.find_last_of('\\');
    if (pos == std::string::npos) return norm;
    return norm.substr(pos + 1);
}

bool IsPathUnderDirectory(const std::string& exe_path, const std::string& dir_path) {
    std::string norm_exe = NormalizePathLower(exe_path);
    std::string norm_dir = NormalizePathLower(dir_path);
    if (norm_exe.empty() || norm_dir.empty()) return false;

    while (norm_dir.size() > 1 && norm_dir.back() == '\\') {
        if (norm_dir.size() == 3 && norm_dir[1] == ':') break; // keep "d:\"
        norm_dir.pop_back();
    }

    if (norm_exe.size() <= norm_dir.size()) return false;
    if (norm_exe.compare(0, norm_dir.size(), norm_dir) != 0) return false;
    if (norm_dir.back() == '\\') return true;
    return norm_exe[norm_dir.size()] == '\\';
}

static const GameOverride* FindOverride(const AppConfig& config,
                                        const std::string& norm_exe,
                                        const std::string& exe_name) {
    auto it = config.game_overrides.find(norm_exe);
    if (it != config.game_overrides.end()) return &it->second;
    it = config.game_overrides.find(exe_name);
    if (it != config.game_overrides.end()) return &it->second;
    return nullptr;
}

MatchResult MatchTargetWindow(const AppConfig& config,
                              RunMode run_mode,
                              const std::string& exe_path_utf8) {
    MatchResult res;
    res.preset_name = config.default_preset;
    res.mouse_sensitivity = config.mouse_sensitivity;
    res.turbo_interval_ms = config.turbo_interval_ms;

    std::string norm_exe = NormalizePathLower(exe_path_utf8);
    std::string exe_name = ExtractExeNameLower(exe_path_utf8);

    if (!norm_exe.empty()) {
        for (const auto& item : config.whitelist_exes) {
            std::string norm_item = NormalizePathLower(item);
            if (norm_item.empty()) continue;
            bool has_slash = (norm_item.find('\\') != std::string::npos);
            if ((has_slash && norm_exe == norm_item) || (!has_slash && exe_name == norm_item)) {
                res.matched = true;
                res.matched_by = "exe";
                break;
            }
        }
        if (!res.matched) {
            for (const auto& dir : config.whitelist_dirs) {
                if (IsPathUnderDirectory(norm_exe, dir)) {
                    res.matched = true;
                    res.matched_by = "dir";
                    break;
                }
            }
        }
    }

    if (const auto* ov = FindOverride(config, norm_exe, exe_name)) {
        if (!ov->preset.empty() && config.presets.find(ov->preset) != config.presets.end()) {
            res.preset_name = ov->preset;
        }
        if (ov->mouse_sensitivity > 0) res.mouse_sensitivity = ov->mouse_sensitivity;
        if (ov->turbo_interval_ms > 0) res.turbo_interval_ms = ov->turbo_interval_ms;
    }

    if (auto it = config.game_presets.find(norm_exe);
        it != config.game_presets.end() && config.presets.contains(it->second))
        res.preset_name = it->second;

    if (config.presets.find(res.preset_name) == config.presets.end()) {
        res.preset_name = "mouse_default";
    }

    switch (run_mode) {
    case RunMode::ForceOff:
        res.active = false;
        break;
    case RunMode::ForceOn:
        res.active = true;
        if (!res.matched) res.matched_by = "force_on";
        break;
    case RunMode::Auto:
        res.active = res.matched;
        break;
    }
    return res;
}

} // namespace galpad
