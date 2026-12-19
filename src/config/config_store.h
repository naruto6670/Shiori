#pragma once

#include "core/types.h"
#include <string>

namespace galpad {

ActionBinding ParseActionBinding(const std::string& token);
std::string ActionBindingToString(const ActionBinding& binding);

AppConfig MakeDefaultConfig();
std::string SerializeConfig(const AppConfig& config);
bool DeserializeConfig(const std::string& json_text, AppConfig& out, std::string& error);

bool LoadConfigFile(const std::wstring& path, AppConfig& out, std::string& error);
bool SaveConfigFileAtomic(const std::wstring& path, const AppConfig& config, std::string& error);

std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);

} // namespace galpad
