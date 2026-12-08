#pragma once
// Файловый кэш ассетов (catalog.json, атласы и PNG) для sokolovds.gun-pack.
#include <filesystem>
#include <string>
#include <string_view>

namespace wsguns {

bool ReadFileBytes(const std::filesystem::path& path, std::string& out);
bool WriteFileBytes(const std::filesystem::path& path, std::string_view data);
std::filesystem::path CachePathForRel(const std::filesystem::path& dataDir, std::string_view rel);

} // namespace wsguns
