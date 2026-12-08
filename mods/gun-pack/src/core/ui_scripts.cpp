#include "core/ui_scripts.hpp"

#include "rh_workshop_sdk.hpp"
#include "ws_embedded_assets.hpp"

#include <algorithm>

namespace wsguns {
namespace {

std::string_view TrimTrailingWs(std::string_view sv)
{
    while (!sv.empty() &&
           (sv.back() == '\n' || sv.back() == '\r' || sv.back() == ' ' || sv.back() == '\t')) {
        sv.remove_suffix(1);
    }
    return sv;
}

void AppendJsonStrArray(std::string& out, const std::vector<std::string>& items)
{
    out.push_back('[');
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out.push_back(',');
        out.push_back('"');
        out += ws::JsEscape(items[i]);
        out.push_back('"');
    }
    out.push_back(']');
}

std::string AtlasMetaToJs(const AtlasMeta& am)
{
    return "{cols:" + std::to_string(am.cols) +
           ",rows:" + std::to_string(am.rows) +
           ",cw:" + std::to_string(am.cellW) +
           ",ch:" + std::to_string(am.cellH) +
           ",w:" + std::to_string(am.width) +
           ",h:" + std::to_string(am.height) + "}";
}

} // namespace

std::string SettingsPageHtml()
{
    std::string out = "<style id=\"wsguns-css\" data-ws-mod=\"sokolovds.gun-pack\">\n";
    out.append(TrimTrailingWs(ws_assets::ui_guns_settings_css));
    out += "\n</style>\n";
    out.append(TrimTrailingWs(ws_assets::ui_guns_settings_html));
    return out;
}

std::string SettingsBootScript()
{
    std::string js(TrimTrailingWs(ws_assets::ui_guns_settings_js));
    js += "(root);";
    return js;
}

std::string SettingsCleanupScript()
{
    return "try{if(window.__wsgunsCleanup)window.__wsgunsCleanup();}catch(e){}";
}

std::vector<std::string> BuildAtlasChunkScripts(std::string_view kind, std::string_view b64)
{
    std::vector<std::string> scripts;
    if ((kind != "ch" && kind != "sn" && kind != "sk") || b64.empty()) return scripts;
    const size_t total = (b64.size() + kAtlasChunkBytes - 1u) / kAtlasChunkBytes;
    scripts.reserve(total);
    for (size_t i = 0; i < total; ++i) {
        const size_t off = i * kAtlasChunkBytes;
        const size_t n = std::min(kAtlasChunkBytes, b64.size() - off);
        std::string js = "try{if(window.__wsguns&&window.__wsguns.atlasChunk)window.__wsguns.atlasChunk(\"";
        js.append(kind);
        js += "\",";
        js += std::to_string(i);
        js.push_back(',');
        js += std::to_string(total);
        js += ",\"";
        js.append(b64.substr(off, n));
        js += "\")}catch(e){}";
        scripts.push_back(std::move(js));
    }
    return scripts;
}

std::string BuildCatalogScript(const GunsCatalog& cat)
{
    std::string js = "try{if(window.__wsguns&&window.__wsguns.setCatalog)window.__wsguns.setCatalog({";
    js += "ac:" + AtlasMetaToJs(cat.atlasCrosshairs) + ",";
    js += "as:" + AtlasMetaToJs(cat.atlasSniper) + ",";
    if (cat.hasSkins) {
        js += "ak:" + AtlasMetaToJs(cat.atlasSkins) + ",";
    }

    js += "ch:[";
    for (size_t i = 0; i < cat.crosshairs.size(); ++i) {
        if (i > 0) js.push_back(',');
        js.push_back('"');
        js += ws::JsEscape(cat.crosshairs[i].id);
        js.push_back('"');
    }
    js += "],sn:[";
    for (size_t i = 0; i < cat.sniper.size(); ++i) {
        if (i > 0) js.push_back(',');
        js += "{\"id\":\"" + ws::JsEscape(cat.sniper[i].id) +
              "\",\"name\":\"" + ws::JsEscape(cat.sniper[i].name) + "\"}";
    }
    js += "],sk:[";
    for (size_t i = 0; i < cat.skins.size(); ++i) {
        if (i > 0) js.push_back(',');
        js += "{\"id\":\"" + ws::JsEscape(cat.skins[i].id) +
              "\",\"name\":\"" + ws::JsEscape(cat.skins[i].name) + "\"}";
    }
    js += "]})}catch(e){}";
    return js;
}

std::string BuildStateScript(const UiStateSnapshot& st)
{
    const std::string pk = SanitizePickerKind(st.pickerKind);
    const std::string pid = (!pk.empty() && IsValidCrosshairId(st.pickerId)) ? st.pickerId : std::string();

    std::string js = "try{if(window.__wsguns&&window.__wsguns.setState)window.__wsguns.setState({";
    js += "mode:\"" + ws::JsEscape(SanitizeMode(st.mode)) + "\"";
    js += ",cht:\"" + ws::JsEscape(SanitizeChType(st.chType)) + "\"";
    js += ",en:" + std::string(st.enabled ? "1" : "0");
    js += ",sen:" + std::string(st.skinsEnabled ? "1" : "0");
    js += ",sz:" + std::to_string(SanitizeSizePx(st.sizePx));
    js += ",bg:\"" + ws::JsEscape(SanitizeBg(st.bg)) + "\"";
    js += ",flt:\"" + ws::JsEscape(SanitizeFilter(st.filter)) + "\"";
    js += ",sflt:\"" + ws::JsEscape(SanitizeFilter(st.skinFilter)) + "\"";
    js += ",pg:" + std::to_string(std::max(0, st.page));
    js += ",pk:\"" + ws::JsEscape(pk) + "\"";
    js += ",pid:\"" + ws::JsEscape(pid) + "\"";
    js += ",st:\"" + ws::JsEscape(st.statusText) + "\"";
    js += ",cat:" + std::string(st.catalogLoaded ? "1" : "0");
    js += ",ach:" + std::string(st.atlasCrosshairsReady ? "1" : "0");
    js += ",asn:" + std::string(st.atlasSniperReady ? "1" : "0");
    js += ",ask:" + std::string(st.atlasSkinsReady ? "1" : "0");
    js += ",busy:" + std::string(st.busy ? "1" : "0");
    js += ",snip:\"" + ws::JsEscape(st.slotSniper) + "\"";

    js += ",w:{";
    bool firstW = true;
    for (const auto& kv : st.slotWeapons) {
        if (!IsWeaponSlotId(kv.first) || !IsValidCrosshairId(kv.second)) continue;
        if (!firstW) js.push_back(',');
        firstW = false;
        js += "\"" + ws::JsEscape(kv.first) + "\":\"" + ws::JsEscape(kv.second) + "\"";
    }
    js += "}";

    js += ",skm:{";
    bool firstSk = true;
    for (const auto& kv : st.skinMap) {
        if (!IsSkinWeaponName(kv.first) || !IsValidCrosshairId(kv.second)) continue;
        if (!firstSk) js.push_back(',');
        firstSk = false;
        js += "\"" + ws::JsEscape(kv.first) + "\":\"" + ws::JsEscape(kv.second) + "\"";
    }
    js += "}";

    js += ",fav:";
    AppendJsonStrArray(js, st.favorites);
    js += ",favs:";
    AppendJsonStrArray(js, st.favSniper);
    js += ",favk:";
    AppendJsonStrArray(js, st.favSkins);

    js += "})}catch(e){}";
    return js;
}

} // namespace wsguns
