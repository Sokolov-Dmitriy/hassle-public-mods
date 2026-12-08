#include <doctest/doctest.h>

#include "core/assets_manifest.hpp"
#include "zip_test_util.hpp"

TEST_CASE("oldcars manifest, zip validation, base64 and SVG chunking")
{
    const std::string fakeSha(64, 'a');
    const std::string goodManifest = R"({
        "schema": 1,
        "ui_logos": { "file": "ui_logos.zip", "bytes": 123, "sha256": ")" + fakeSha + R"(", "count": 2 },
        "badge_packs": [
            { "file": "badges_p1.zip", "bytes": 456, "sha256": ")" + fakeSha + R"(", "count": 1 }
        ]
    })";
    oldcars::AssetManifest m;
    CHECK(oldcars::ParseAssetManifest(goodManifest, m));
    CHECK(m.uiLogos.file == "ui_logos.zip");
    REQUIRE(m.badgePacks.size() == 1u);
    CHECK(m.badgePacks[0].file == "badges_p1.zip");

    CHECK(!oldcars::IsSafeAssetFilename("../evil.svg", ".svg"));
    CHECK(oldcars::IsSafeAssetFilename("Alfa Romeo.svg", ".svg"));
    CHECK(!oldcars::IsSafeAssetFilename("Alfa Romeo.png", ".png"));
    CHECK(oldcars::BadgeStemFromFilename("badge_bmw_1.png") == "badge_bmw_1");

    CHECK(oldcars::Base64Encode("") == "");
    CHECK(oldcars::Base64Encode("f") == "Zg==");
    CHECK(oldcars::Base64Encode("fo") == "Zm8=");
    CHECK(oldcars::Base64Encode("foo") == "Zm9v");
    CHECK(oldcars::Base64Encode("foobar") == "Zm9vYmFy");

    const std::string svgZip = testutil::MakeMemoryZip({
        {"BMW.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\"></svg>"},
        {"Vector-1.svg", "<svg viewBox=\"0 0 10 10\"></svg>"}
    });
    CHECK(oldcars::VerifySha256Hex(svgZip, oldcars::Sha256Hex(svgZip)));
    std::map<std::string, std::string> extractedSvgs;
    CHECK(oldcars::ExtractZipEntries(svgZip, ".svg", oldcars::kMaxSvgBytes, extractedSvgs));
    CHECK(extractedSvgs.count("bmw.svg") == 1u);
    CHECK(extractedSvgs.count("vector-1.svg") == 1u);

    const std::string badPathZip = testutil::MakeMemoryZip({{"../evil.svg", "<svg></svg>"}});
    std::map<std::string, std::string> badOut;
    CHECK(!oldcars::ExtractZipEntries(badPathZip, ".svg", oldcars::kMaxSvgBytes, badOut));

    const std::string pngZip = testutil::MakeMemoryZip({{"badge_bmw_1.png", testutil::MinimalPngBytes()}});
    std::map<std::string, std::string> extractedPngs;
    CHECK(oldcars::ExtractZipEntries(pngZip, ".png", oldcars::kMaxBadgePngBytes, extractedPngs));
    CHECK(extractedPngs.count("badge_bmw_1.png") == 1u);

    std::map<std::string, std::string> bigSvg;
    bigSvg["zaz.svg"] = "<svg>" + std::string(120000u, 'A') + "</svg>";
    const auto chunks = oldcars::BuildLogoChunkScripts(bigSvg);
    CHECK(chunks.size() > 4u);
    for (const auto& s : chunks) {
        CHECK(s.size() <= 42000u);
    }
}
