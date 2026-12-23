// Generated from the selected race sources by tools/creature_race_pack.py.
#ifndef ACORE_CREATURE_APPEARANCE_H
#define ACORE_CREATURE_APPEARANCE_H

#include <vector>
#include <array>
#include <cstdint>

namespace CreatureAppearance
{
    struct Option
    {
        unsigned field;
        unsigned count;
        unsigned factor;
    };

    inline constexpr std::array<Option, 5> NagaMale = {{
        {0, 25, 1},
        {1, 1, 1},
        {2, 5, 1},
        {3, 15, 1},
        {4, 96, 1},
    }};

    inline constexpr std::array<Option, 5> NagaFemale = {{
        {0, 255, 1},
        {1, 1, 1},
        {2, 5, 1},
        {3, 80, 1},
        {4, 240, 1},
    }};

    inline constexpr std::array<Option, 5> TuskarrMale = {{
        {0, 7, 1},
        {1, 1, 1},
        {2, 7, 1},
        {3, 7, 1},
        {4, 7, 1},
    }};

    inline constexpr std::array<Option, 5> VrykulMale = {{
        {0, 6, 1},
        {1, 1, 1},
        {2, 6, 1},
        {3, 5, 1},
        {4, 6, 1},
    }};

    inline constexpr std::array<Option, 5> VrykulFemale = {{
        {0, 6, 1},
        {1, 1, 1},
        {2, 5, 1},
        {3, 5, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> ThinhumanMale = {{
        {0, 5, 1},
        {1, 1, 1},
        {2, 4, 1},
        {3, 4, 1},
        {4, 7, 1},
    }};

    inline constexpr std::array<Option, 5> SethrakMale = {{
        {0, 5, 1},
        {1, 1, 1},
        {2, 4, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> SethrakFemale = {{
        {0, 1, 1},
        {1, 1, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> GnollMale = {{
        {0, 120, 1},
        {1, 54, 1},
        {2, 60, 1},
        {3, 48, 1},
        {4, 3, 1},
    }};

    // CoA: no armor customisation for the Saberon (one choice each); the fifth option is the eye colour, 0 = painted.
    inline constexpr std::array<Option, 5> SaberonMale = {{
        {0, 4, 1},
        {1, 1, 1},
        {2, 1, 1},
        {3, 3, 1},
        {4, 11, 1},
    }};

    inline constexpr std::array<Option, 5> DrakkinMale = {{
        {0, 7, 1},
        {1, 1, 1},
        {2, 5, 1},
        {3, 7, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> DrakkinFemale = {{
        {0, 16, 1},
        {1, 1, 1},
        {2, 1, 1},
        {3, 25, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> DrakonidMale = {{
        {0, 17, 1},
        {1, 2, 1},
        {2, 6, 1},
        {1, 2, 2},
        {3, 76, 1},
    }};

    inline constexpr std::array<Option, 15> GnollControls = {{
        {0, 10, 1},
        {1, 6, 1},
        {1, 3, 6},
        {1, 3, 18},
        {0, 3, 10},
        {2, 3, 1},
        {2, 4, 3},
        {2, 5, 12},
        {3, 2, 1},
        {3, 2, 2},
        {0, 4, 30},
        {3, 2, 4},
        {3, 3, 8},
        {3, 2, 24},
        {4, 3, 1},
    }};

    inline constexpr std::array<char const*, 15> GnollLabels = {
        "Fur Color",
        "Mane",
        "Beard",
        "Ears",
        "Eyes",
        "Outfit Color",
        "Chest Sling",
        "Cuffs",
        "Waist",
        "Loincloth",
        "Tail",
        "Leg Wraps",
        "Pauldrons",
        "Belt Strap",
        "Trousers",
    };

    inline constexpr std::array<Option, 5> KyrianMale = {{
        {0, 19, 1},
        {1, 15, 1},
        {2, 160, 1},
        {3, 110, 1},
        {4, 96, 1}, // Values 80..95 mark independently packed new palettes.
    }};

    inline constexpr std::array<Option, 5> KyrianFemale = {{
        {0, 23, 1},
        {1, 20, 1},
        {2, 95, 1},
        {3, 55, 1},
        {4, 96, 1},
    }};

    inline constexpr std::array<Option, 5> VenthyrMale = {{
        {0, 7, 1},
        {1, 108, 1},
        {2, 8, 1},
        {3, 7, 1},
        {4, 32, 1},
    }};

    inline constexpr std::array<Option, 5> VenthyrFemale = {{
        {0, 6, 1},
        {1, 216, 1},
        {2, 6, 1},
        {3, 6, 1},
        {4, 40, 1},
    }};

    inline constexpr std::array<Option, 8> KyrianMaleControls = {{
        {0, 19, 1}, {2, 10, 1}, {3, 17, 1}, {2, 16, 10},
        {1, 3, 1}, {1, 5, 3}, {4, 4, 1}, {4, 4, 4},
    }};
    inline constexpr std::array<char const*, 8> KyrianMaleLabels = {{"Body Palette","Armor Palette","Wing Palette","Hair Palette","Hair Style","Headwear","Outfit","Shoulders"}};

    inline constexpr std::array<Option, 8> KyrianFemaleControls = {{
        {0, 23, 1}, {2, 5, 1}, {3, 25, 1}, {2, 19, 5},
        {1, 4, 1}, {1, 5, 4}, {4, 4, 1}, {4, 4, 4},
    }};
    inline constexpr std::array<char const*, 8> KyrianFemaleLabels = {{"Body Palette","Armor Palette","Wing Palette","Hair Palette","Hair Style","Headwear","Outfit","Shoulders"}};

    // Legacy wire values retain their meaning; logical controls split hair from wings.
    template <std::size_t N>
    constexpr std::array<std::uint8_t, N> DecodeKyrian(unsigned sex, std::array<std::uint8_t, N> fields)
    {
        unsigned const armorCount = sex ? 5 : 10;
        if (fields[4] >= 80)
        {
            // New wire layout: armor/hair in byte 2, wings in byte 3.
            fields[4] -= 80;
            return fields;
        }
        unsigned const packed = fields[3];
        unsigned const oldCount = sex ? 8 : 12;
        unsigned const legacyHairCount = sex ? 2 : 7;
        unsigned const legacyPackedCount = sex ? 16 : 56;
        unsigned wing, hair;
        if (packed >= legacyPackedCount)
        {
            unsigned const extra = packed - legacyPackedCount;
            if (extra < 3 * legacyHairCount)
            {
                wing = 8 + extra % 3;
                hair = extra / 3;
            }
            else
            {
                wing = (extra - 3 * legacyHairCount) % 11;
                hair = legacyHairCount + (extra - 3 * legacyHairCount) / 11;
            }
        }
        else if (packed < oldCount)
        {
            wing = packed % 4;
            hair = packed / 4;
        }
        else if (sex || packed < 24)
        {
            wing = 4 + (packed - oldCount) % 4;
            hair = (packed - oldCount) / 4;
        }
        else
        {
            wing = (packed - 24) % 8;
            hair = 3 + (packed - 24) / 8;
        }
        unsigned const theme = fields[4] / 16;
        if (theme > 0 && theme < 5)
        {
            wing = 3 + theme;
            if (!sex)
            {
                fields[0] = fields[2] = 2 + theme;
                hair = 2 + theme;
            }
        }
        fields[2] += armorCount * hair;
        fields[3] = wing;
        fields[4] %= 16;
        return fields;
    }

    template <std::size_t N>
    constexpr std::array<std::uint8_t, N> EncodeKyrian(unsigned sex, std::array<std::uint8_t, N> fields)
    {
        unsigned const armorCount = sex ? 5 : 10;
        unsigned const wing = fields[3];
        unsigned const hair = fields[2] / armorCount;
        if (wing >= 11 || hair >= (sex ? 5u : 10u))
        {
            fields[4] = 80 + fields[4] % 16;
            return fields;
        }
        fields[2] %= armorCount;
        unsigned const legacyHairCount = sex ? 2 : 7;
        if (wing >= 8 || hair >= legacyHairCount)
        {
            unsigned const extra = hair < legacyHairCount ? hair * 3 + wing - 8
                : 3 * legacyHairCount + (hair - legacyHairCount) * 11 + wing;
            fields[3] = (sex ? 16 : 56) + extra;
        }
        else if (wing < 4 && hair < (sex ? 2u : 3u))
            fields[3] = wing + 4 * hair;
        else if (sex || hair < 3)
            fields[3] = (sex ? 8 : 12) + 4 * hair + wing - 4;
        else
            fields[3] = 24 + 8 * (hair - 3) + wing;
        fields[4] %= 16;
        return fields;
    }

    inline constexpr std::array<Option, 8> VenthyrMaleControls = {{
        {0, 7, 1},
        {2, 8, 1},
        {3, 7, 1},
        {1, 6, 1},
        {4, 8, 1},
        {4, 4, 8},
        {1, 6, 6},
        {1, 3, 36},
    }};
    inline constexpr std::array<char const*, 8> VenthyrMaleLabels = {{"Skin / Body Palette","Accessory Palette","Hair Color","Body / Outfit Style","Hair Style","Facial Hair","Collar / Robe","Headwear"}};

    inline constexpr std::array<Option, 8> VenthyrFemaleControls = {{
        {0, 6, 1},
        {2, 6, 1},
        {3, 6, 1},
        {1, 4, 1},
        {4, 8, 1},
        {4, 5, 8},
        {1, 6, 4},
        {1, 9, 24},
    }};
    inline constexpr std::array<char const*, 8> VenthyrFemaleLabels = {{"Skin / Body Palette","Accessory Palette","Hair Color","Body / Outfit Style","Hair Style","Earrings","Collar / Cape","Headwear"}};

    inline constexpr std::array<Option, 5> SlimeMale = {{
        {0, 35, 1},
        {1, 1, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 1> SlimeControls = {{
        {0, 35, 1},
    }};
    inline constexpr std::array<char const*, 1> SlimeLabels = {{"Slime Color"}};

    inline constexpr std::array<Option, 5> HozenMale = {{
        {0, 18, 1},
        {1, 11, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 2> HozenControls = {{
        {0, 18, 1},
        {1, 11, 1},
    }};
    inline constexpr std::array<char const*, 2> HozenLabels = {{"Fur Color", "Face Marking"}};

    // Vorkai (retail fauns): fur colour, horn style (the face field), hair style; both sexes share the option layout
    inline constexpr std::array<Option, 5> VorkaiMale = {{
        {0, 8, 1},
        {1, 3, 1},
        {2, 4, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 3> VorkaiControls = {{
        {0, 8, 1},
        {1, 3, 1},
        {2, 4, 1},
    }};
    inline constexpr std::array<char const*, 3> VorkaiLabels = {{"Fur Color", "Horn Style", "Hair Style"}};

    // Mantid (retail mantid): carapace colour and antennae (the face field); one body for both sexes
    inline constexpr std::array<Option, 5> MantidMale = {{
        {0, 8, 1},
        {1, 6, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 2> MantidControls = {{
        {0, 8, 1},
        {1, 6, 1},
    }};
    inline constexpr std::array<char const*, 2> MantidLabels = {{"Carapace Color", "Antennae"}};

    // Ethereal (retail etherial model): one body, eight skins
    inline constexpr std::array<Option, 5> EtherealMale = {{
        {0, 8, 1},
        {1, 1, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 1> EtherealControls = {{
        {0, 8, 1},
    }};
    inline constexpr std::array<char const*, 1> EtherealLabels = {{"Skin Color"}};

    // Banshee / Faceless One / Qiraji (pack races, creature bodies): skin colour (+ hair colour for the Banshee)
    inline constexpr std::array<Option, 5> BansheeMale = {{ {0, 6, 1}, {1, 8, 1}, {2, 1, 1}, {3, 1, 1}, {4, 1, 1} }};
    inline constexpr std::array<Option, 2> BansheeControls = {{ {0, 6, 1}, {1, 8, 1} }};
    inline constexpr std::array<char const*, 2> BansheeLabels = {{"Skin Color", "Hair Color"}};
    inline constexpr std::array<Option, 5> FacelessMale = {{ {0, 9, 1}, {1, 1, 1}, {2, 1, 1}, {3, 1, 1}, {4, 1, 1} }};
    inline constexpr std::array<Option, 1> FacelessControls = {{ {0, 9, 1} }};
    inline constexpr std::array<char const*, 1> FacelessLabels = {{"Skin Color"}};
    inline constexpr std::array<Option, 5> QirajiMale = {{ {0, 7, 1}, {1, 1, 1}, {2, 1, 1}, {3, 1, 1}, {4, 1, 1} }};
    inline constexpr std::array<Option, 1> QirajiControls = {{ {0, 7, 1} }};
    inline constexpr std::array<char const*, 1> QirajiLabels = {{"Skin Color"}};
    inline constexpr std::array<Option, 5> QirajiFemale = {{ {0, 8, 1}, {1, 1, 1}, {2, 1, 1}, {3, 1, 1}, {4, 1, 1} }};
    inline constexpr std::array<Option, 1> QirajiFemaleControls = {{ {0, 8, 1} }};

    inline constexpr std::array<Option, 5> CentaurMale = {{
        {0, 16, 1},
        {1, 4, 1},
        {2, 8, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 5> CentaurFemale = {{
        {0, 16, 1},
        {1, 8, 1},
        {2, 1, 1},
        {3, 1, 1},
        {4, 1, 1},
    }};

    inline constexpr std::array<Option, 3> CentaurMaleControls = {{
        {0, 16, 1},
        {1, 4, 1},
        {2, 8, 1},
    }};
    inline constexpr std::array<char const*, 3> CentaurMaleLabels = {{"Skin Color", "Head Style", "Facial Hair"}};

    inline constexpr std::array<Option, 2> CentaurFemaleControls = {{
        {0, 16, 1},
        {1, 8, 1},
    }};
    inline constexpr std::array<char const*, 2> CentaurFemaleLabels = {{"Skin Color", "Head Style"}};

    // AllRaces v12 pack races (ids 80-91): plain CharSections colour skins bound from EsteriaXxx.bin, skin colour only
    constexpr bool IsPack(unsigned race) { return race >= 80 && race <= 96; }    // 92: Snagtooth, 93-95: Tortollan, Satyr, Quillboar, 96: Murloc
    inline constexpr unsigned PackSkins[17] = {18, 10, 9, 64, 11, 11, 13, 8, 8, 7, 12, 9, 14, 8, 7, 7, 18};
#include "PackCounts.inl"
    // fields: 0 skin colour, 1 hair colour, 2 facial hair; a control only exists when it has more than one choice, in this order
    inline std::vector<Option> PackControl(unsigned race, unsigned gender)
    {
        auto const& c = PackCounts[race - 80][gender & 1];
        std::vector<Option> controls{{0, c[0], 1}};
        if (race == 84)      // Fungarian: eye colour (texture), beard / cap / shoulder mushrooms (geoset groups 44-46 by selection records)
            return {{0, c[0], 1}, {1, c[1], 1}, {2, 3, 1}, {3, 5, 1}, {4, 4, 1}};
        if (PackExtra[race - 80][gender & 1][0] > 1)
            controls.push_back({2, PackExtra[race - 80][gender & 1][0], 1});      // hair style (Murloc male: the whim_armor head pieces)
        if (c[1] > 1)
            controls.push_back({1, c[1], 1});
        if (c[2] > 1)
            controls.push_back({4, c[2], 1});      // the engine itself shows the facial-hair row's geosets for the 5th appearance byte
        return controls;
    }
    inline std::vector<char const*> PackLabels(unsigned race, unsigned gender)
    {
        auto const& c = PackCounts[race - 80][gender & 1];
        std::vector<char const*> labels{"Skin Color"};
        if (race == 84)
            return {"Skin Color", "Eye Color", "Beard", "Cap", "Extra (Shoulder Mushroom)"};
        bool fungarian = race == 84;
        if (PackExtra[race - 80][gender & 1][0] > 1)
            labels.push_back("Hair Style");
        if (c[1] > 1)
            labels.push_back(fungarian || race == 92 ? "Eye Color" : "Hair Color");     // 92 Snagtooth: eye texture (snagtooth/eyes.py)
        if (c[2] > 1)
            labels.push_back(fungarian ? "Cap / Extra / Beard" : race == 94 ? "Glow Color" : "Features");
        return labels;
    }
    constexpr std::array<std::array<std::array<Option, 5>, 2>, 17> MakePackOptions()
    {
        std::array<std::array<std::array<Option, 5>, 2>, 17> a{};
        for (unsigned i = 0; i < 17; ++i)
            for (unsigned g = 0; g < 2; ++g)
                for (unsigned k = 0; k < 5; ++k)
                    a[i][g][k] = i == 4 ? Option{k, k == 0 ? PackCounts[i][g][0] : k == 1 ? PackCounts[i][g][1] : k == 2 ? 3u : k == 3 ? 5u : 4u, 1}
                        : Option{k, k < 2 ? PackCounts[i][g][k] : k == 4 ? PackCounts[i][g][2] : k == 2 ? PackExtra[i][g][0] : 1u, 1};
        return a;
    }
    inline constexpr auto PackOptions = MakePackOptions();

    constexpr bool Uses(unsigned race)
    {
        return IsPack(race) || (race >= 54 && race <= 61) || race == 65 || race == 68 || race == 62 || race == 63 || race == 64
            || race == 66 || race == 69 || race == 70 || race == 73 || race == 74 || race == 75 || race == 76 || race == 77 || race == 78 || race == 79;
    }

    constexpr bool GenderAllowed(unsigned race, unsigned gender)
    {
        return Uses(race) && (IsPack(race) || gender == 0
            || ((race == 68 || race == 60 || race == 61 || race == 54 || race == 56 || race == 57 || race == 62 || race == 66 || race == 65 || race == 73 || race == 74 || race == 75 || race == 76 || race == 77 || race == 78 || race == 79) && gender == 1));
    }

    constexpr bool UsesPlayerVrykul(unsigned race, unsigned gender)
    {
        // These authored female models use ordinary DBC body/face materials rather than the native compositor.
        return (race == 56 || race == 57 || race == 66) && gender == 1;
    }

    constexpr std::array<Option, 5> const& Options(unsigned race, unsigned gender)
    {
        switch (race)
        {
            case 54:
                return gender ? NagaFemale : NagaMale;
            case 55:
                return TuskarrMale;
            case 56:
            case 57:
                return gender ? VrykulFemale : VrykulMale;
            case 58:
            case 59:
                return ThinhumanMale;
            case 60:
                return gender ? KyrianFemale : KyrianMale;
            case 61:
                return gender ? VenthyrFemale : VenthyrMale;
            case 62:
                return gender ? SethrakFemale : SethrakMale;
            case 65:
                return SlimeMale;
            case 73:
                return HozenMale;
            case 74:
                return VorkaiMale;
            case 75:
                return MantidMale;
            case 76:
                return EtherealMale;
            case 77:
                return BansheeMale;
            case 78:
                return FacelessMale;
            case 79:
                return gender ? QirajiFemale : QirajiMale;
            case 68:
                return gender ? CentaurFemale : CentaurMale;
            case 63:
                return GnollMale;
            case 64:
                return SaberonMale;
            case 66:
                return gender ? DrakkinFemale : DrakkinMale;
            case 69:
            case 70:
                return DrakonidMale;
            default:
                return IsPack(race) ? PackOptions[race - 80][gender & 1] : NagaMale;
        }
    }

    constexpr bool Validate(unsigned race, unsigned gender, std::array<std::uint8_t, 5> const& fields)
    {
        if (!GenderAllowed(race, gender))
            return false;
        if (race == 69 || race == 70)
            return fields[0] < 17 && fields[1] < 4 && fields[2] < 6
                && fields[3] < 76 && fields[4] == 0;
        auto const& options = Options(race, gender);
        if (IsPack(race))
            return fields[0] < options[0].count && fields[1] < options[1].count && fields[2] < options[2].count
                && fields[3] < options[3].count && fields[4] < options[4].count;
        if (race >= 77 && race <= 79)
        {
            // pack races: the stock face / hair / facial-hair values are unused, only the skin (and Banshee hair) colour count
            for (unsigned i = 0; i < (race == 77 ? 2u : 1u); ++i)
                if (fields[i] >= options[i].count)
                    return false;
            return true;
        }
        for (unsigned i = 0; i < fields.size(); ++i)
            if (fields[i] >= options[i].count)
                return false;
        return true;
    }
}

#endif
