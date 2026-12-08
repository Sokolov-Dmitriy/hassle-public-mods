#include "core/assets_manifest.hpp"

#include <miniz.h>
#include <nlohmann/json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace oldcars {
namespace {

bool EqualsIgnoreCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool EndsWithIgnoreCase(std::string_view s, std::string_view suffix)
{
    if (s.size() < suffix.size()) return false;
    return EqualsIgnoreCase(s.substr(s.size() - suffix.size()), suffix);
}

std::string ToLowerAscii(std::string_view s)
{
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string EscapeJsString(std::string_view s)
{
    std::string out = "\"";
    out.reserve(s.size() + 4);
    for (unsigned char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c >= 0x20 && c < 0x80) out += static_cast<char>(c);
    }
    out += '"';
    return out;
}

bool ParsePackEntry(const nlohmann::json& j, std::string_view expectedExt, PackEntry& out)
{
    if (!j.is_object()) return false;
    const auto fIt = j.find("file");
    const auto sIt = j.find("sha256");
    if (fIt == j.end() || !fIt->is_string() || sIt == j.end() || !sIt->is_string()) return false;

    const std::string file = fIt->get<std::string>();
    const std::string sha = ToLowerAscii(sIt->get<std::string>());
    if (!IsSafeAssetFilename(file, expectedExt)) return false;
    if (sha.size() != 64) return false;
    for (char c : sha) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }

    out.file = file;
    out.sha256 = sha;
    if (auto bIt = j.find("bytes"); bIt != j.end() && bIt->is_number_unsigned()) {
        out.bytes = bIt->get<uint64_t>();
    } else {
        out.bytes = 0;
    }
    if (auto cIt = j.find("count"); cIt != j.end() && cIt->is_number_unsigned()) {
        out.count = cIt->get<uint32_t>();
    } else {
        out.count = 0;
    }
    return true;
}

} // namespace

bool IsSafeAssetFilename(std::string_view name, std::string_view expectedExt)
{
    if (name.empty() || name.size() > 96) return false;
    if (name.front() == '.' || name.front() == ' ' || name.back() == ' ') return false;
    if (name.find("..") != std::string_view::npos) return false;
    if (!expectedExt.empty() && !EndsWithIgnoreCase(name, expectedExt)) return false;

    const bool allowSpace = EqualsIgnoreCase(expectedExt, ".svg");
    for (unsigned char c : name) {
        if (c < 0x20 || c >= 0x80) return false;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        c == '_' || c == '-' || c == '.' || (allowSpace && c == ' ');
        if (!ok) return false;
    }
    return true;
}

std::string BadgeStemFromFilename(std::string_view filename)
{
    if (!EndsWithIgnoreCase(filename, ".png")) return {};
    std::string stem(filename.substr(0, filename.size() - 4));
    if (stem.empty() || stem.size() > 64) return {};
    for (unsigned char c : stem) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return {};
    }
    return ToLowerAscii(stem);
}

bool ParseAssetManifest(std::string_view jsonStr, AssetManifest& out)
{
    out = AssetManifest{};
    const nlohmann::json j = nlohmann::json::parse(jsonStr.begin(), jsonStr.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) return false;
    const auto scIt = j.find("schema");
    if (scIt == j.end() || !scIt->is_number_integer()) return false;
    out.schema = scIt->get<int>();
    if (out.schema != 1) return false;

    const auto logosIt = j.find("ui_logos");
    if (logosIt == j.end() || !ParsePackEntry(*logosIt, ".zip", out.uiLogos)) return false;

    const auto packsIt = j.find("badge_packs");
    if (packsIt == j.end() || !packsIt->is_array() || packsIt->empty()) return false;
    for (const auto& item : *packsIt) {
        PackEntry entry;
        if (!ParsePackEntry(item, ".zip", entry)) return false;
        out.badgePacks.push_back(std::move(entry));
    }
    return true;
}

std::string Sha256Hex(std::string_view data)
{
    return picosha2::hash256_hex_string(data.begin(), data.end());
}

bool VerifySha256Hex(std::string_view data, std::string_view expectedHex)
{
    if (expectedHex.size() != 64) return false;
    return EqualsIgnoreCase(Sha256Hex(data), expectedHex);
}

bool ValidateExtractedPayload(std::string_view expectedExt, std::string_view data)
{
    if (data.empty()) return false;
    if (EqualsIgnoreCase(expectedExt, ".png")) {
        static constexpr unsigned char kPngSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        return data.size() >= 24 && std::memcmp(data.data(), kPngSig, 8) == 0;
    }
    if (EqualsIgnoreCase(expectedExt, ".svg")) {
        const std::string head = ToLowerAscii(data.substr(0, std::min<size_t>(data.size(), 1024u)));
        return head.find("<svg") != std::string::npos;
    }
    return true;
}

bool ExtractZipEntries(std::string_view zipBytes,
                       std::string_view expectedExt,
                       size_t maxEntryBytes,
                       std::map<std::string, std::string>& outEntries)
{
    outEntries.clear();
    if (zipBytes.empty() || maxEntryBytes == 0) return false;

    mz_zip_archive za{};
    if (!mz_zip_reader_init_mem(&za, zipBytes.data(), zipBytes.size(), 0)) {
        return false;
    }

    bool ok = true;
    const mz_uint count = mz_zip_reader_get_num_files(&za);
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat st{};
        if (!mz_zip_reader_file_stat(&za, i, &st)) {
            ok = false;
            break;
        }
        if (st.m_is_directory) continue;
        if (st.m_uncomp_size == 0 || st.m_uncomp_size > maxEntryBytes) {
            ok = false;
            break;
        }
        const std::string name = ToLowerAscii(st.m_filename);
        if (!IsSafeAssetFilename(name, expectedExt)) {
            ok = false;
            break;
        }

        size_t uncompLen = 0;
        void* buf = mz_zip_reader_extract_to_heap(&za, i, &uncompLen, 0);
        if (!buf) {
            ok = false;
            break;
        }
        std::string payload(static_cast<const char*>(buf), uncompLen);
        mz_free(buf);

        if (!ValidateExtractedPayload(expectedExt, payload)) {
            ok = false;
            break;
        }
        outEntries[name] = std::move(payload);
    }

    mz_zip_reader_end(&za);
    if (!ok) outEntries.clear();
    return ok && !outEntries.empty();
}

std::string Base64Encode(std::string_view data)
{
    static constexpr char kTbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2u) / 3u) * 4u);

    size_t i = 0;
    while (i + 3u <= data.size()) {
        const uint32_t v = (static_cast<uint32_t>(static_cast<unsigned char>(data[i])) << 16) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(data[i + 1])) << 8) |
                           static_cast<uint32_t>(static_cast<unsigned char>(data[i + 2]));
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back(kTbl[(v >> 6) & 0x3Fu]);
        out.push_back(kTbl[v & 0x3Fu]);
        i += 3u;
    }

    const size_t rem = data.size() - i;
    if (rem == 1u) {
        const uint32_t v = static_cast<uint32_t>(static_cast<unsigned char>(data[i])) << 16;
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2u) {
        const uint32_t v = (static_cast<uint32_t>(static_cast<unsigned char>(data[i])) << 16) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(data[i + 1])) << 8);
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back(kTbl[(v >> 6) & 0x3Fu]);
        out.push_back('=');
    }
    return out;
}

std::vector<std::string> BuildLogoChunkScripts(const std::map<std::string, std::string>& svgs,
                                               size_t maxChunkB64)
{
    std::vector<std::string> scripts;
    const size_t chunkCap = std::clamp<size_t>(maxChunkB64, 1024u, 36000u);

    for (const auto& kv : svgs) {
        const std::string key = ToLowerAscii(kv.first);
        if (!IsSafeAssetFilename(key, ".svg")) continue;
        const std::string b64 = Base64Encode(kv.second);
        const size_t totalChunks = std::max<size_t>(1u, (b64.size() + chunkCap - 1u) / chunkCap);
        const std::string escapedName = EscapeJsString(key);

        for (size_t idx = 0; idx < totalChunks; ++idx) {
            const size_t off = idx * chunkCap;
            const size_t len = std::min(chunkCap, b64.size() - off);
            std::string js = "window.__wsOldCars&&window.__wsOldCars.logoChunk(";
            js += escapedName;
            js += ",";
            js += std::to_string(idx);
            js += ",";
            js += std::to_string(totalChunks);
            js += ",\"";
            js.append(b64, off, len);
            js += "\");";
            scripts.push_back(std::move(js));
        }
    }
    return scripts;
}

} // namespace oldcars
