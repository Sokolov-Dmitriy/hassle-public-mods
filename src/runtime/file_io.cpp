#include "runtime/file_io.hpp"

#include "core/assets_manifest.hpp"

#include <nlohmann/json.hpp>

#include <cctype>
#include <fstream>

namespace fs = std::filesystem;

namespace oldcars {

bool ReadFileBytes(const fs::path& path, std::string& out)
{
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return false;
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto sz = f.tellg();
    if (sz < 0) return false;
    out.resize(static_cast<size_t>(sz));
    if (sz == 0) return true;
    f.seekg(0, std::ios::beg);
    return static_cast<bool>(f.read(out.data(), static_cast<std::streamsize>(out.size())));
}

bool WriteFileBytes(const fs::path& path, std::string_view data)
{
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
        if (ec) return false;
    }
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        if (!data.empty()) {
            f.write(data.data(), static_cast<std::streamsize>(data.size()));
        }
        f.flush();
        if (!f) return false;
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        fs::remove(path, ec);
        ec.clear();
        fs::rename(tmp, path, ec);
    }
    return !ec;
}

CarNames::Learned LoadLearnedFile(const fs::path& dataDir)
{
    CarNames::Learned out;
    if (dataDir.empty()) return out;
    std::string raw;
    if (!ReadFileBytes(dataDir / "car_names.json", raw)) return out;
    const nlohmann::json j = nlohmann::json::parse(raw, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return out;
    const auto it = j.find("learned");
    if (it == j.end() || !it->is_object()) return out;
    for (auto kv = it->begin(); kv != it->end(); ++kv) {
        if (kv.value().is_string()) {
            out[kv.key()] = kv.value().get<std::string>();
        }
    }
    return out;
}

void SaveLearnedFile(const fs::path& dataDir, const CarNames::Learned& learned)
{
    if (dataDir.empty()) return;
    nlohmann::json obj = nlohmann::json::object();
    for (const auto& kv : learned) {
        obj[kv.first] = kv.second;
    }
    nlohmann::json root = {{"learned", std::move(obj)}};
    WriteFileBytes(dataDir / "car_names.json", root.dump(1));
}

std::map<std::string, std::string> LoadCachedFiles(
    const fs::path& dir,
    std::string_view expectedExt,
    size_t maxEntryBytes,
    const std::shared_ptr<std::atomic<bool>>& alive)
{
    std::map<std::string, std::string> out;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return out;
    for (const auto& ent : fs::directory_iterator(dir, ec)) {
        if (ec || (alive && !alive->load(std::memory_order_acquire))) break;
        if (!ent.is_regular_file(ec)) continue;
        const std::string u8name = ent.path().filename().u8string();
        std::string name = u8name;
        for (char& c : name) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (!IsSafeAssetFilename(name, expectedExt)) continue;
        std::string data;
        if (!ReadFileBytes(ent.path(), data)) continue;
        if (data.size() > maxEntryBytes) continue;
        if (!ValidateExtractedPayload(expectedExt, data)) continue;
        out[std::move(name)] = std::move(data);
    }
    return out;
}

} // namespace oldcars
