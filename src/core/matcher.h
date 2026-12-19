#pragma once

#include "core/types.h"
#include <string>

namespace galpad {

std::string NormalizePathLower(const std::string& path);
std::string ExtractExeNameLower(const std::string& path);
bool IsPathUnderDirectory(const std::string& exe_path, const std::string& dir_path);

MatchResult MatchTargetWindow(const AppConfig& config,
                              RunMode run_mode,
                              const std::string& exe_path_utf8);

} // namespace galpad
