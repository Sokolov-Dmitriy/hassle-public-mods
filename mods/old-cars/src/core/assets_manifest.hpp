#pragma once
// Pure C++17 asset manifest, zip extraction, SHA-256 verification, and chunked logo scripts.
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace oldcars {

struct PackEntry {
    std::string file;
    uint64_t bytes = 0;
    std::string sha256;
    uint32_t count = 0;
};

struct AssetManifest {
    int schema = 0;
    PackEntry uiLogos;
    std::vector<PackEntry> badgePacks;
};

inline constexpr size_t kMaxSvgBytes = 512u * 1024u;
inline constexpr size_t kMaxBadgePngBytes = 2u * 1024u * 1024u;
inline constexpr size_t kMaxLogoChunkB64 = 28000u;

bool IsSafeAssetFilename(std::string_view name, std::string_view expectedExt);

std::string BadgeStemFromFilename(std::string_view filename);

bool ParseAssetManifest(std::string_view jsonStr, AssetManifest& out);

std::string Sha256Hex(std::string_view data);

bool VerifySha256Hex(std::string_view data, std::string_view expectedHex);

bool ValidateExtractedPayload(std::string_view expectedExt, std::string_view data);

bool ExtractZipEntries(std::string_view zipBytes,
                       std::string_view expectedExt,
                       size_t maxEntryBytes,
                       std::map<std::string, std::string>& outEntries);

std::string Base64Encode(std::string_view data);

// Splits all SVGs into window.__wsOldCars.logoChunk(...) scripts, each <= 42000 bytes.
std::vector<std::string> BuildLogoChunkScripts(const std::map<std::string, std::string>& svgs,
                                               size_t maxChunkB64 = kMaxLogoChunkB64);

} // namespace oldcars
