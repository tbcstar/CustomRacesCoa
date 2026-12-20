#ifndef RETAIL_CAPE_PHYSICS_RIG_H
#define RETAIL_CAPE_PHYSICS_RIG_H

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Retail/CapePhysics.h"

class CGUnit_C;
class CM2Model;

namespace CapePhysics {

inline std::map<CM2Model*, State>& States() {
    static std::map<CM2Model*, State> states;
    return states;
}

inline void Forget(CM2Model* model) {
    States().erase(model);
}

inline void RegisterCVar() {
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;
    CVar::Register("coaCapePhysics", "Aetheria spring cape physics on custom-race models (0 off, 1 on)", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

inline bool MasterEnabled() {
    static CVar* master = nullptr;
    if (!master) {
        master = CVar::LookupRegistered("coaCapePhysics");
    }
    return master && master->m_intValue != 0;
}

inline double SecondsNow() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

// Test seam: a sink replaces ConsoleWrite so offline tests can assert the echoed lines.
inline void (*&CommandOutput())(const char*) {
    static void (*sink)(const char*) = nullptr;
    return sink;
}

inline void EmitCommand(const char* text) {
    if (CommandOutput()) {
        CommandOutput()(text);
        return;
    }
    ConsoleWrite(text, DEFAULT_COLOR);
}

struct SettingRow {
    const char* name;
    int kind; // 0 = enabled, 1 = hz[index], 2 = float field
    int index;
    float Settings::* field;
    double lo;
    double hi;
};

inline constexpr int SettingCount = 18;

inline const SettingRow* SettingTable() {
    static const SettingRow rows[SettingCount] = {
        {"enabled", 0, 0, nullptr, 0.0, 1.0},
        {"hz1", 1, 0, nullptr, 0.5, 10.0},
        {"hz2", 1, 1, nullptr, 0.5, 10.0},
        {"hz3", 1, 2, nullptr, 0.5, 10.0},
        {"hz4", 1, 3, nullptr, 0.5, 10.0},
        {"hz5", 1, 4, nullptr, 0.5, 10.0},
        {"zeta", 2, 0, &Settings::zeta, 0.05, 2.0},
        {"gain", 2, 0, &Settings::gain, 0.0, 8.0},
        {"heightPower", 2, 0, &Settings::heightPower, 0.1, 4.0},
        {"maxBack", 2, 0, &Settings::maxBack, 0.0, 1.5},
        {"maxForward", 2, 0, &Settings::maxForward, 0.0, 0.5},
        {"maxSide", 2, 0, &Settings::maxSide, 0.0, 0.5},
        {"windMix", 2, 0, &Settings::windMix, 0.0, 1.0},
        {"windMax", 2, 0, &Settings::windMax, 0.0, 2.0},
        {"worldMix", 2, 0, &Settings::worldMix, 0.0, 2.0},
        {"turnMix", 2, 0, &Settings::turnMix, 0.0, 4.0},
        {"flare", 2, 0, &Settings::flare, 0.0, 1.0},
        {"customFlare", 2, 0, &Settings::customFlare, 0.0, 1.0},
    };
    return rows;
}

inline double SettingValue(const SettingRow& row, const Settings& cfg) {
    if (row.kind == 0) {
        return cfg.enabled ? 1.0 : 0.0;
    }
    if (row.kind == 1) {
        return static_cast<double>(cfg.hz[row.index]);
    }
    return static_cast<double>(cfg.*(row.field));
}

inline void EchoSetting(const char* name, double value) {
    char line[96];
    std::snprintf(line, sizeof(line), "coaCapeSet: %s=%.6g", name, value);
    EmitCommand(line);
}

inline void EmitOutOfRange(const SettingRow& row, double value, double lo, double hi) {
    char line[160];
    std::snprintf(line, sizeof(line), "coaCapeSet: %s=%.6g out of range [%.6g, %.6g] (unchanged)", row.name, value, lo, hi);
    EmitCommand(line);
}

inline void EchoAllSettings() {
    const Settings& cfg = Config();
    const SettingRow* rows = SettingTable();
    std::string line;
    for (int i = 0; i < SettingCount; ++i) {
        if (i) {
            line += ' ';
        }
        line += rows[i].name;
        line += '=';
        char value[48];
        std::snprintf(value, sizeof(value), "%.6g", SettingValue(rows[i], cfg));
        line += value;
    }
    EmitCommand(line.c_str());
}

inline int32_t CommandCapeSet(const char* command, const char* arguments) {
    (void)command;
    std::string tokens[2];
    int count = 0;
    const char* p = arguments ? arguments : "";
    while (*p) {
        while (*p && std::isspace(static_cast<unsigned char>(*p))) {
            ++p;
        }
        if (!*p) {
            break;
        }
        const char* start = p;
        while (*p && !std::isspace(static_cast<unsigned char>(*p))) {
            ++p;
        }
        if (count < 2) {
            tokens[count].assign(start, static_cast<size_t>(p - start));
        }
        ++count;
        if (count > 2) {
            break;
        }
    }
    if (count > 2) {
        EmitCommand("coaCapeSet: too many arguments (unchanged)");
        return 1;
    }
    if (count == 0) {
        EchoAllSettings();
        return 1;
    }
    const SettingRow* rows = SettingTable();
    const SettingRow* row = nullptr;
    for (int i = 0; i < SettingCount; ++i) {
        if (tokens[0] == rows[i].name) {
            row = &rows[i];
            break;
        }
    }
    if (!row) {
        const std::string text = "coaCapeSet: unknown setting '" + tokens[0] +
            "'; known: enabled hz1..hz5 zeta gain heightPower maxBack maxForward maxSide windMix windMax worldMix turnMix flare customFlare";
        EmitCommand(text.c_str());
        return 1;
    }
    Settings& cfg = Config();
    if (count == 1) {
        EchoSetting(row->name, SettingValue(*row, cfg));
        return 1;
    }
    const std::string& token = tokens[1];
    char* end = nullptr;
    const double value = std::strtod(token.c_str(), &end);
    if (end == token.c_str() || *end != '\0' || !std::isfinite(value)) {
        const std::string text = "coaCapeSet: invalid number '" + token + "' (unchanged)";
        EmitCommand(text.c_str());
        return 1;
    }
    if (row->kind == 0) {
        if (!(value == 0.0 || value == 1.0)) {
            EmitOutOfRange(*row, value, row->lo, row->hi);
            return 1;
        }
        cfg.enabled = value != 0.0;
    } else {
        if (value < row->lo || value > row->hi) {
            EmitOutOfRange(*row, value, row->lo, row->hi);
            return 1;
        }
        if (row->kind == 1) {
            cfg.hz[row->index] = static_cast<float>(value);
        } else {
            cfg.*(row->field) = static_cast<float>(value);
        }
    }
    EchoSetting(row->name, SettingValue(*row, cfg));
    return 1;
}

inline void RegisterCommands() {
    ConsoleCommandRegister("coaCapeSet", &CommandCapeSet, CATEGORY_DEBUG,
        "Aetheria spring cape physics: coaCapeSet [name] [value]");
}

void OnUnitPreAnimate(CGUnit_C* unit, const C44Matrix* spineTwist);

} // namespace CapePhysics

#endif
