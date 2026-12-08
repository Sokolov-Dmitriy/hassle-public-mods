#pragma once
// Real car brand names rules, C++ reference Convert, CarsShop learner, and UI payload builders.
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace CarNames {

struct BrandRow { const char* alias; const char* real; };
struct ModelRow { const char* alias; const char* real; const char* model; };
struct IdRow    { int id; const char* real; };

struct Rules {
    std::vector<std::pair<std::string, std::string>> phrases;
    std::vector<std::pair<std::string, std::string>> whole;
    std::vector<std::pair<std::string, std::string>> aliases;
    std::vector<std::pair<std::string, std::vector<std::string>>> ambig;
    std::map<int, std::string> ids;
};

using Learned = std::map<std::string, std::string>;

Rules BuildRules(const BrandRow* brands, size_t nb, const ModelRow* models, size_t nm,
                 const IdRow* ids = nullptr, size_t ni = 0);

const Rules& DefaultRules();

std::string Convert(const Rules& r, const std::string& utf8, Learned* learned = nullptr);

bool LearnCarsShop(const std::string& utf8script, Learned& out);

// Pushes rule tables + initial toggles to window.__wsOldCars (ASCII-safe JS <= 65 KB).
std::string BuildInitDataScript(const Rules& r, bool namesOn, bool logosOn);

// Splits learned pairs into scripts each bounded by maxScriptBytes (< 65 KB host limit).
std::vector<std::string> BuildAddLearnedScripts(const Learned& learned, size_t maxScriptBytes = 40000);

std::string SetNamesScript(bool on);
std::string SetLogosScript(bool on);
std::string DestroyScript();

} // namespace CarNames
