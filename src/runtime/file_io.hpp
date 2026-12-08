#pragma once
// Файловый ввод/вывод и загрузка кэша/словаря для sokolovds.old-cars.
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "core/car_names_util.hpp"

namespace oldcars {

bool ReadFileBytes(const std::filesystem::path& path, std::string& out);
bool WriteFileBytes(const std::filesystem::path& path, std::string_view data);

CarNames::Learned LoadLearnedFile(const std::filesystem::path& dataDir);
void SaveLearnedFile(const std::filesystem::path& dataDir, const CarNames::Learned& learned);

std::map<std::string, std::string> LoadCachedFiles(
    const std::filesystem::path& dir,
    std::string_view expectedExt,
    size_t maxEntryBytes,
    const std::shared_ptr<std::atomic<bool>>& alive = {});

} // namespace oldcars
