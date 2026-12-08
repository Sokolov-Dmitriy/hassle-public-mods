#pragma once
// Локальный хелпер создания in-memory ZIP для тестов sokolovds.old-cars.
#include <doctest/doctest.h>
#include <miniz.h>

#include <string>
#include <utility>
#include <vector>

namespace testutil {

inline std::string MakeMemoryZip(const std::vector<std::pair<std::string, std::string>>& files)
{
    mz_zip_archive za{};
    REQUIRE(mz_zip_writer_init_heap(&za, 0, 0) == MZ_TRUE);
    for (const auto& kv : files) {
        REQUIRE(mz_zip_writer_add_mem(&za, kv.first.c_str(), kv.second.data(), kv.second.size(),
                                      static_cast<mz_uint>(MZ_DEFAULT_COMPRESSION)) == MZ_TRUE);
    }
    void* buf = nullptr;
    size_t len = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&za, &buf, &len) == MZ_TRUE);
    std::string out(static_cast<const char*>(buf), len);
    mz_free(buf);
    mz_zip_writer_end(&za);
    return out;
}

inline std::string MinimalPngBytes()
{
    std::string png("\x89PNG\r\n\x1a\n", 8);
    png.append(16, '\x01');
    return png;
}

} // namespace testutil
