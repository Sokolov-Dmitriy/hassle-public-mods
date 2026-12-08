#include "runtime/file_cache.hpp"

#include "core/catalog.hpp"

#include <fstream>

namespace fs = std::filesystem;

namespace wsguns {

bool ReadFileBytes(const fs::path& path, std::string& out)
{
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return false;
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto sz = f.tellg();
    if (sz <= 0) return false;
    out.resize(static_cast<size_t>(sz));
    f.seekg(0, std::ios::beg);
    return static_cast<bool>(f.read(out.data(), static_cast<std::streamsize>(out.size())));
}

bool WriteFileBytes(const fs::path& path, std::string_view data)
{
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
    }
    const fs::path tmp = path.string() + ".tmp";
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

fs::path CachePathForRel(const fs::path& dataDir, std::string_view rel)
{
    if (dataDir.empty() || !IsSafeAssetRelPath(rel)) return {};
    return dataDir / "cache" / fs::path(std::string(rel));
}

} // namespace wsguns
