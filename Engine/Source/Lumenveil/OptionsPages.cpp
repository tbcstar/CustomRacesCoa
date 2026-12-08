// Not in the original 3.3.5a binary. See OptionsPages.h.
// The page text is UTF-8: Chinese labels.
#pragma execution_character_set("utf-8")
#include "Engine/Source/Lumenveil/OptionsPages.h"

#include "Engine/Source/Lumenveil/Core/config.h"
#include "Engine/Source/Lumenveil/Core/log.h"

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"

#include <cmath>
#include <filesystem>
#include <system_error>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {
    struct Meta {
        const char* key;
        const char* section;
        const char* label;
        const char* format;
        const char* help;
        const char* names;   // a choice's names, separated by '|'
    };

    const Meta kMeta[] = {
#include "Engine/Source/Lumenveil/OptionsMeta.inc"
    };

    // The settings window's sections, gathered into the pages of the Video options.
    struct PageSpec {
        const char* title;
        const char* name;
        const char* subtitle;
        const char* sections[6];
    };

    const PageSpec kPages[] = {
        { "Lumenveil 雾效", "LumenveilFogPanel", "雾与薄雾：画质、浓度、飘移的雾团与晨雾、开阔地。",
          { "画质", "浓度", "飘移与薄雾", "开阔地", nullptr } },
        { "Lumenveil 光照", "LumenveilLightPanel", "日月光照、光束、夜晚与腰带提灯。",
          { "光照", "日月光束", "黄昏与夜晚", "腰带提灯", nullptr } },
        { "Lumenveil 色彩", "LumenveilColourPanel", "饱和度、白平衡、亮度与天空薄雾。", { "色彩", nullptr } },
        { "Lumenveil 天气", "LumenveilWeatherPanel", "天气、风、云以及世界自身的光照。", { "天气", "世界", nullptr } },
        { "Lumenveil 水体", "LumenveilWaterPanel", "水体、湿滑光泽的表面与地面浮雕。", { "水体", "湿滑光泽表面", "地面浮雕", nullptr } },
    };
    constexpr const char* kAdvancedSections[] = { "调试" };

    bool s_syncing = false;
    std::vector<CVar*> s_cvars;   // by live setting index

    std::string CVarName(const char* key) {
        return std::string("lv") + key;
    }

    // A cvar changed: the running config takes the value. Nothing is written to the ini until "lumenveilSave".
    bool SettingChanged(CVar*, const char*, const char* value, void* arg) {
        if (s_syncing || !value) {
            return true;
        }
        const int index = static_cast<int>(reinterpret_cast<intptr_t>(arg));
        Config edited = GlobalConfig().Global();
        SetLiveSettingValue(edited, index, std::strtof(value, nullptr));
        GlobalConfig().Apply(edited);
        return true;
    }

    void SyncFromConfig() {
        const Config& config = GlobalConfig().Global();
        s_syncing = true;
        for (size_t i = 0; i < s_cvars.size(); ++i) {
            if (s_cvars[i]) {
                const std::string text = LiveSettingText(static_cast<int>(i), LiveSettingValue(config, static_cast<int>(i)));
                s_cvars[i]->Set(text.c_str(), true, false, false, false);
            }
        }
        s_syncing = false;
    }

    // Both are triggers: Lua sets them to something new each time (the clock), and the callback does the work.
    bool SaveRequested(CVar*, const char*, const char* value, void*) {
        if (!s_syncing && value && value[0] != '\0' && value[0] != '0') {
            const bool saved = GlobalConfig().Save();
            VF_LOG_INFO("settings: saved to %s%s", GlobalConfig().Path().c_str(), saved ? "" : " (not everything could be written)");
        }
        return true;
    }

    bool SyncRequested(CVar*, const char*, const char* value, void*) {
        if (!s_syncing && value && value[0] != '\0' && value[0] != '0') {
            SyncFromConfig();
        }
        return true;
    }

    std::string PresetPath() {
        return std::filesystem::path(GlobalConfig().Path()).replace_filename("CoAVolFog.preset.ini").string();
    }

    // "Save my settings": the changed settings go to the ini, which is then kept as the player's preset.
    bool PresetSaveRequested(CVar*, const char*, const char* value, void*) {
        if (!s_syncing && value && value[0] != '\0' && value[0] != '0') {
            GlobalConfig().Save();
            std::error_code ec;
            std::filesystem::copy_file(GlobalConfig().Path(), PresetPath(), std::filesystem::copy_options::overwrite_existing, ec);
            VF_LOG_INFO("settings: preset saved to %s%s", PresetPath().c_str(), ec ? " (failed)" : "");
        }
        return true;
    }

    // "Load my settings": the preset replaces the ini, the config reads it again, the cvars follow.
    bool PresetLoadRequested(CVar*, const char*, const char* value, void*) {
        if (!s_syncing && value && value[0] != '\0' && value[0] != '0') {
            std::error_code ec;
            if (std::filesystem::exists(PresetPath(), ec)) {
                std::filesystem::copy_file(PresetPath(), GlobalConfig().Path(), std::filesystem::copy_options::overwrite_existing, ec);
                std::filesystem::last_write_time(GlobalConfig().Path(), std::filesystem::file_time_type::clock::now(), ec);
                GlobalConfig().ReloadIfChanged();
                SyncFromConfig();
                VF_LOG_INFO("settings: preset loaded from %s", PresetPath().c_str());
            } else {
                VF_LOG_INFO("settings: no preset saved yet (%s)", PresetPath().c_str());
            }
        }
        return true;
    }

    // "FarFogStretch" -> "Far fog stretch".
    std::string AutoLabel(const char* key) {
        std::string out;
        for (const char* c = key; *c; ++c) {
            if (c != key && *c >= 'A' && *c <= 'Z' && !(c[-1] >= 'A' && c[-1] <= 'Z')) {
                out += ' ';
                out += static_cast<char>(*c - 'A' + 'a');
            } else {
                out += (c == key || (c[-1] >= 'A' && c[-1] <= 'Z')) ? *c : *c;
            }
        }
        return out;
    }

    std::string LongString(const std::string& text) {
        return "[==[" + text + "]==]";
    }

    const Meta* FindMeta(const char* key) {
        for (const Meta& meta : kMeta) {
            if (std::strcmp(meta.key, key) == 0) {
                return &meta;
            }
        }
        return nullptr;
    }

    // A slider step that fits the range.
    double StepFor(double low, double high, bool integer) {
        if (integer) {
            return 1.0;
        }
        const double range = high - low;
        if (range <= 2.0) {
            return 0.01;
        }
        if (range <= 10.0) {
            return 0.05;
        }
        if (range <= 60.0) {
            return 0.1;
        }
        return 1.0;
    }

    std::string Number(double value) {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%.4g", value);
        return buffer;
    }

    // One control of a page.
    std::string s_pageDefaults;   // {cvar, default} pairs of the controls added to the page being built

    void AddControl(std::string& lua, const char* page, int index) {
        const LiveSettingInfo& info = LiveSettingAt(index);
        {
            const Config defaults{};
            s_pageDefaults += "{" + LongString(CVarName(info.key)) + "," + LongString(LiveSettingText(index, LiveSettingValue(defaults, index))) + "},";
        }
        const Meta* meta = FindMeta(info.key);
        const std::string label = meta ? meta->label : AutoLabel(info.key);
        const std::string help = meta && meta->help[0] ? meta->help : label;
        const std::string cvar = CVarName(info.key);
        lua += std::string("  ") + page + ":";
        if (info.kind == SettingKind::Bool) {
            lua += "Check(" + LongString(cvar) + ", " + LongString(label) + ", " + LongString(help) + ")\n";
            return;
        }
        const bool integer = info.kind == SettingKind::Int;
        const double low = info.lo;
        const double high = info.hi;
        const double step = StepFor(low, high, integer);
        std::string format;
        if (meta && meta->names[0]) {
            // A choice: the readout shows the name (the part before the first colon), the tooltip lists them all.
            std::string names = meta->names;
            std::string table = "{";
            std::string all;
            size_t start = 0;
            int number = static_cast<int>(low);
            while (start <= names.size()) {
                size_t bar = names.find('|', start);
                const std::string one = names.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
                const std::string shortName = one.substr(0, one.find(':'));
                table += "[" + std::to_string(number) + "]=" + LongString(shortName) + ",";
                all += (all.empty() ? "" : "; ") + std::to_string(number) + " " + one;
                ++number;
                if (bar == std::string::npos) {
                    break;
                }
                start = bar + 1;
            }
            table += "}";
            format = "function(v) local n = " + table + "; return n[math.floor(v + 0.5)] or string.format('%d', v + 0.5) end";
            lua += "Slider(" + LongString(cvar) + ", " + LongString(label) + ", " + LongString(help + " (" + all + ")") + ", " + Number(low) + ", " +
                Number(high) + ", 1, " + format + ", 1)\n";
            return;
        }
        if (integer) {
            format = "function(v) return string.format('%d', v + 0.5) end";
        } else {
            const std::string spec = meta && meta->format[0] ? meta->format : "%.2f";
            format = "function(v) return string.format(" + LongString(spec) + ", v) end";
        }
        lua += "Slider(" + LongString(cvar) + ", " + LongString(label) + ", " + LongString(help) + ", " + Number(low) + ", " + Number(high) + ", " +
            Number(step) + ", " + format + ", " + Number(step) + ")\n";
    }

    bool InAnyPage(const char* section) {
        for (const PageSpec& page : kPages) {
            for (const char* s : page.sections) {
                if (s && std::strcmp(s, section) == 0) {
                    return true;
                }
            }
        }
        for (const char* s : kAdvancedSections) {
            if (std::strcmp(s, section) == 0) {
                return true;
            }
        }
        return false;
    }
}

void LumenveilOptions::RegisterCVars() {
    const int count = LiveSettingCount();
    s_cvars.assign(static_cast<size_t>(count), nullptr);
    const Config defaults{};
    // Registering may run the callbacks with the defaults: the config must not take them.
    s_syncing = true;
    for (int i = 0; i < count; ++i) {
        const LiveSettingInfo& info = LiveSettingAt(i);
        const Meta* meta = FindMeta(info.key);
        const std::string name = CVarName(info.key);
        const std::string help = std::string("Lumenveil：") + (meta ? meta->label : info.key);
        const std::string value = LiveSettingText(i, LiveSettingValue(defaults, i));
        s_cvars[static_cast<size_t>(i)] = CVar::Register(name.c_str(), help.c_str(), 0, value.c_str(), SettingChanged, CATEGORY_GRAPHICS, false,
                                                         reinterpret_cast<void*>(static_cast<intptr_t>(i)), false);
    }
    s_syncing = false;
    // Triggers: not saved, and Lua gives them a new value each time.
    CVar::Register("lumenveilSave", "Lumenveil：把改动写入 CoAVolFog.ini", 0, "0", SaveRequested, CATEGORY_GRAPHICS, false, nullptr, false);
    CVar::Register("lumenveilPresetSave", "Lumenveil：把当前设置保存为你的预设", 0, "0", PresetSaveRequested, CATEGORY_GRAPHICS, false, nullptr, false);
    CVar::Register("lumenveilPresetLoad", "Lumenveil：载入已保存的预设", 0, "0", PresetLoadRequested, CATEGORY_GRAPHICS, false, nullptr, false);
    CVar::Register("lumenveilSync", "Lumenveil：从运行中的配置读取设置", 0, "0", SyncRequested, CATEGORY_GRAPHICS, false, nullptr, false);
    SyncFromConfig();
    VF_LOG_INFO("settings: %d Lumenveil settings as cvars (lv<Key>), %d with labels from the settings window", count,
                static_cast<int>(sizeof(kMeta) / sizeof(kMeta[0])));
}

std::string LumenveilOptions::BuildScript() {
    const int count = LiveSettingCount();
    std::string lua = "if not VideoOptionsFrame or not WowDecompBuildPage or WowDecompLumenveilPanel then return end\n";
    lua += "local function Page(name, title, subtitle) return WowDecompBuildPage(name, title, subtitle) end\n";
    bool first = true;
    for (const PageSpec& spec : kPages) {
        s_pageDefaults.clear();
        lua += std::string("do local p = Page(") + LongString(spec.name) + ", " + LongString(spec.title) + ", " + LongString(spec.subtitle) + ")\n";
        if (first) {
            lua += "  WowDecompLumenveilPanel = p\n";
            lua += "  p:Header('Lumenveil')\n";
            lua += "  p:Check('lumenveil', '启用 Lumenveil', '雾、光束、夜间灯光、水体与湿滑表面。点“确定”把改动留在 CoAVolFog.ini；点“取消”则放弃。')\n";
            first = false;
        }
        for (const char* section : spec.sections) {
            if (!section) {
                break;
            }
            bool header = false;
            for (const Meta& meta : kMeta) {
                if (std::strcmp(meta.section, section) != 0) {
                    continue;
                }
                const int index = FindLiveSetting(meta.key);
                if (index < 0) {
                    continue;
                }
                if (!header) {
                    header = true;
                    lua += std::string("  p:Header(") + LongString(section) + ")\n";
                }
                AddControl(lua, "p", index);
            }
        }
        lua += "  p:ResetButton({" + s_pageDefaults + "})\n  p:Done()\nend\n";
    }
    // The rest: the diagnostics and whatever the settings window does not show.
    s_pageDefaults.clear();
    lua += "do local p = Page('LumenveilAdvancedPanel', 'Lumenveil 高级', '诊断，以及 Lumenveil 设置窗口未显示的设置。')\n";
    for (const char* section : kAdvancedSections) {
        bool header = false;
        for (const Meta& meta : kMeta) {
            if (std::strcmp(meta.section, section) != 0) {
                continue;
            }
            const int index = FindLiveSetting(meta.key);
            if (index < 0) {
                continue;
            }
            if (!header) {
                header = true;
                lua += std::string("  p:Header(") + LongString(section) + ")\n";
            }
            AddControl(lua, "p", index);
        }
    }
    bool other = false;
    for (int i = 0; i < count; ++i) {
        const Meta* meta = FindMeta(LiveSettingAt(i).key);
        if (meta && InAnyPage(meta->section)) {
            continue;
        }
        if (!other) {
            other = true;
            lua += "  p:Header('其他')\n";
        }
        AddControl(lua, "p", i);
    }
    lua += "  p:ResetButton({" + s_pageDefaults + "})\n  p:Done()\nend\n";
    // Okay and Apply keep the changes; the pages read the config again whenever the window opens.
    lua += "VideoOptionsFrame:HookScript('OnShow', function() SetCVar('lumenveilSync', tostring(GetTime())) end)\n";
    lua += "for _, name in ipairs({ 'VideoOptionsFrameOkay', 'VideoOptionsFrameApply' }) do\n";
    lua += "  local button = _G[name]\n";
    lua += "  if button then button:HookScript('OnClick', function() SetCVar('lumenveilSave', tostring(GetTime())) end) end\n";
    lua += "end\n";
    // Kept beside the log so a bad page can be read.
    if (FILE* dump = std::fopen("Logs\\LumenveilOptions.lua", "wb")) {
        std::fwrite(lua.data(), 1, lua.size(), dump);
        std::fclose(dump);
    }
    return lua;
}
