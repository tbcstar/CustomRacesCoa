#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

// Seats wardrobe pieces that are modelled in place on one stock body (Item\ObjectComponents\*\collections_*_<code>_<sex>.m2) on any skeleton.
namespace CollectionFit {
struct Joint { float x, y, z; };
// Joints of the stock HD bodies for links 55-63: right foot, shin, thigh, forearm; left foot, shin, thigh, forearm; chest.
struct Donor { const char* code; int sex; Joint joints[9]; };
inline constexpr Donor kDonors[] = {
    {"Hu", 0, {{-0.093f, -0.215f, 0.112f}, {0.003f, -0.165f, 0.602f}, {0.031f, -0.121f, 1.040f}, {-0.128f, -0.374f, 1.291f}, {-0.093f, 0.216f, 0.112f}, {0.003f, 0.166f, 0.602f}, {0.031f, 0.122f, 1.040f}, {-0.128f, 0.374f, 1.291f}, {0.016f, -0.000f, 1.429f}}},
    {"Hu", 1, {{-0.057f, -0.087f, 0.089f}, {-0.002f, -0.087f, 0.589f}, {0.030f, -0.087f, 1.091f}, {-0.059f, -0.372f, 1.365f}, {-0.057f, 0.087f, 0.089f}, {-0.002f, 0.087f, 0.589f}, {0.030f, 0.087f, 1.091f}, {-0.059f, 0.372f, 1.365f}, {-0.029f, -0.001f, 1.388f}}},
    {"Or", 0, {{-0.031f, -0.334f, 0.221f}, {0.044f, -0.267f, 0.716f}, {0.018f, -0.051f, 1.386f}, {-0.118f, -0.481f, 1.491f}, {-0.031f, 0.334f, 0.221f}, {0.044f, 0.267f, 0.716f}, {0.018f, 0.051f, 1.386f}, {-0.118f, 0.481f, 1.491f}, {-0.023f, 0.000f, 1.631f}}},
    {"Or", 1, {{-0.044f, -0.237f, 0.130f}, {0.034f, -0.178f, 0.663f}, {0.037f, -0.051f, 1.208f}, {0.002f, -0.294f, 1.379f}, {-0.044f, 0.237f, 0.130f}, {0.034f, 0.178f, 0.663f}, {0.037f, 0.051f, 1.208f}, {0.002f, 0.294f, 1.379f}, {0.064f, 0.000f, 1.421f}}},
    {"Dw", 0, {{-0.087f, -0.209f, 0.109f}, {-0.063f, -0.175f, 0.413f}, {-0.053f, -0.139f, 0.724f}, {-0.123f, -0.337f, 0.951f}, {-0.087f, 0.209f, 0.109f}, {-0.063f, 0.175f, 0.413f}, {-0.053f, 0.139f, 0.724f}, {-0.123f, 0.337f, 0.951f}, {-0.057f, 0.000f, 1.080f}}},
    {"Dw", 1, {{-0.130f, -0.179f, 0.113f}, {-0.078f, -0.157f, 0.396f}, {-0.083f, -0.029f, 0.769f}, {-0.142f, -0.386f, 0.972f}, {-0.130f, 0.179f, 0.113f}, {-0.078f, 0.157f, 0.396f}, {-0.083f, 0.029f, 0.769f}, {-0.142f, 0.386f, 0.972f}, {-0.147f, 0.000f, 0.977f}}},
    {"Ni", 0, {{-0.120f, -0.238f, 0.191f}, {0.009f, -0.184f, 0.778f}, {0.031f, -0.132f, 1.359f}, {-0.114f, -0.382f, 1.636f}, {-0.120f, 0.238f, 0.191f}, {0.009f, 0.184f, 0.778f}, {0.031f, 0.132f, 1.359f}, {-0.114f, 0.382f, 1.636f}, {-0.085f, 0.000f, 1.834f}}},
    {"Ni", 1, {{-0.129f, -0.197f, 0.108f}, {-0.035f, -0.149f, 0.703f}, {-0.018f, -0.023f, 1.432f}, {-0.105f, -0.461f, 1.713f}, {-0.129f, 0.199f, 0.108f}, {-0.035f, 0.150f, 0.703f}, {-0.018f, 0.025f, 1.432f}, {-0.105f, 0.461f, 1.713f}, {-0.021f, 0.000f, 1.611f}}},
    {"Sc", 0, {{-0.170f, -0.109f, 0.106f}, {-0.083f, -0.121f, 0.625f}, {-0.125f, -0.029f, 1.194f}, {-0.017f, -0.537f, 1.470f}, {-0.170f, 0.109f, 0.106f}, {-0.083f, 0.121f, 0.625f}, {-0.125f, 0.029f, 1.194f}, {-0.017f, 0.537f, 1.470f}, {-0.154f, 0.000f, 1.538f}}},
    {"Sc", 1, {{-0.023f, -0.057f, 0.106f}, {0.005f, -0.068f, 0.596f}, {0.009f, -0.081f, 1.108f}, {-0.034f, -0.385f, 1.376f}, {-0.023f, 0.057f, 0.106f}, {0.005f, 0.068f, 0.596f}, {0.009f, 0.081f, 1.108f}, {-0.034f, 0.385f, 1.376f}, {0.019f, -0.000f, 1.410f}}},
    {"Ta", 0, {{-0.039f, -0.248f, 0.300f}, {-0.067f, -0.236f, 0.479f}, {0.003f, -0.201f, 1.002f}, {-0.040f, -0.689f, 1.428f}, {-0.039f, 0.248f, 0.300f}, {-0.067f, 0.236f, 0.479f}, {0.003f, 0.201f, 1.002f}, {-0.040f, 0.689f, 1.428f}, {-0.084f, 0.000f, 1.467f}}},
    {"Ta", 1, {{-0.054f, -0.250f, 0.306f}, {-0.132f, -0.236f, 0.514f}, {0.000f, -0.194f, 1.161f}, {-0.110f, -0.531f, 1.522f}, {-0.054f, 0.250f, 0.306f}, {-0.132f, 0.236f, 0.514f}, {0.000f, 0.194f, 1.161f}, {-0.110f, 0.531f, 1.522f}, {-0.084f, 0.000f, 1.471f}}},
    {"Gn", 0, {{-0.063f, -0.139f, 0.082f}, {-0.025f, -0.126f, 0.201f}, {-0.029f, -0.042f, 0.409f}, {-0.104f, -0.254f, 0.505f}, {-0.063f, 0.140f, 0.082f}, {-0.025f, 0.126f, 0.201f}, {-0.029f, 0.044f, 0.409f}, {-0.104f, 0.254f, 0.505f}, {-0.051f, 0.000f, 0.516f}}},
    {"Gn", 1, {{-0.113f, -0.138f, 0.066f}, {-0.080f, -0.121f, 0.183f}, {-0.096f, -0.029f, 0.351f}, {-0.143f, -0.192f, 0.469f}, {-0.113f, 0.138f, 0.066f}, {-0.080f, 0.121f, 0.183f}, {-0.096f, 0.029f, 0.351f}, {-0.143f, 0.192f, 0.469f}, {-0.114f, -0.001f, 0.465f}}},
    {"Tr", 0, {{-0.117f, -0.213f, 0.166f}, {-0.032f, -0.180f, 0.792f}, {-0.019f, -0.132f, 1.600f}, {-0.097f, -0.708f, 1.994f}, {-0.117f, 0.217f, 0.166f}, {-0.032f, 0.180f, 0.792f}, {-0.019f, 0.132f, 1.600f}, {-0.097f, 0.708f, 1.994f}, {-0.110f, 0.000f, 2.105f}}},
    {"Tr", 1, {{-0.123f, -0.174f, 0.100f}, {-0.025f, -0.140f, 0.727f}, {-0.071f, -0.106f, 1.360f}, {-0.106f, -0.445f, 1.695f}, {-0.123f, 0.174f, 0.100f}, {-0.025f, 0.140f, 0.727f}, {-0.071f, 0.106f, 1.360f}, {-0.106f, 0.445f, 1.695f}, {-0.027f, 0.000f, 1.740f}}},
    {"Be", 0, {{-0.109f, -0.208f, 0.136f}, {-0.033f, -0.159f, 0.660f}, {0.026f, -0.112f, 1.155f}, {-0.098f, -0.405f, 1.473f}, {-0.109f, 0.208f, 0.136f}, {-0.033f, 0.159f, 0.660f}, {0.026f, 0.112f, 1.155f}, {-0.098f, 0.405f, 1.473f}, {-0.072f, 0.000f, 1.559f}}},
    {"Be", 1, {{-0.101f, -0.082f, 0.081f}, {-0.041f, -0.082f, 0.601f}, {-0.041f, -0.082f, 1.117f}, {-0.098f, -0.303f, 1.352f}, {-0.101f, 0.082f, 0.081f}, {-0.041f, 0.082f, 0.601f}, {-0.041f, 0.082f, 1.117f}, {-0.098f, 0.303f, 1.352f}, {-0.025f, 0.000f, 1.396f}}},
    {"Dr", 0, {{0.023f, -0.311f, 0.230f}, {-0.115f, -0.260f, 0.599f}, {0.021f, -0.167f, 1.287f}, {-0.001f, -0.625f, 1.731f}, {0.023f, 0.311f, 0.230f}, {-0.115f, 0.260f, 0.599f}, {0.021f, 0.167f, 1.287f}, {-0.001f, 0.625f, 1.731f}, {0.017f, 0.000f, 1.741f}}},
    {"Dr", 1, {{0.057f, -0.218f, 0.063f}, {-0.065f, -0.182f, 0.482f}, {0.050f, -0.100f, 1.336f}, {-0.019f, -0.455f, 1.759f}, {0.057f, 0.219f, 0.063f}, {-0.065f, 0.182f, 0.482f}, {0.050f, 0.100f, 1.336f}, {-0.019f, 0.455f, 1.759f}, {0.069f, -0.001f, 1.733f}}},
};

enum class Seat { Own, Frame, Drop };   // the model's own socket holds it / use the frame below / this body has no place for it
struct Frame { uint32_t bone = 0; float x = 0.f, y = 0.f, z = 0.f, scale = 1.f; float qx = 0.f, qy = 0.f, qz = 0.f, qw = 1.f; };
constexpr int kNone = -1;

struct Limb { uint32_t bone; float x, y, z, dx, dy, dz, r; };   // r 0: the body has no such limb
struct LimbSet { const char* name; uint32_t key; Limb limbs[9]; };   // key: sex of a donor, bone count of a body
#include "Engine/Source/Model2/CollectionLimbs.inc"

// Belts (link 53) on bodies without a buckle socket: each one placed and looked at in 3D (scratch_bugs/beltview.py, beltfixes.py).
struct Belt { const char* body; uint32_t bones, bone; float x, z, scale; };
inline constexpr Belt kBelts[] = {
    {"character\\tuskarr\\male\\tuskarrmale.m2", 112, 3, 0.64f, 1.00f, 1.00f},
    {"character\\taunka\\male\\taunkamale.m2", 137, 3, 0.28f, 1.11f, 1.00f},
    {"character\\vrykul\\male\\vrykulmale.m2", 134, 3, 0.31f, 2.72f, 1.90f},
    {"character\\felorc\\male\\felorcmaleplayer.m2", 119, 3, 0.25f, 1.30f, 1.00f},
    {"character\\felorc\\female\\felorcfemale.m2", 129, 3, 0.25f, 1.30f, 1.00f},
    {"character\\foresttroll\\male\\foresttrollmale.m2", 118, 2, 0.17f, 1.82f, 1.29f},
    {"character\\icetroll\\male\\icetrollmale.m2", 116, 2, 0.19f, 1.82f, 1.29f},
    {"character\\skeleton\\male\\skeletonmaleplayer.m2", 128, 3, 0.09f, 1.14f, 1.00f},
    {"character\\worgena\\male\\worgenmale.m2", 262, 5, 0.29f, 1.44f, 1.09f},
    {"character\\worgena\\female\\worgenfemale.m2", 142, 2, 0.15f, 1.38f, 1.00f},
    {"character\\furbolg\\furbolgrace.m2", 79, 6, 0.40f, 1.10f, 1.00f},
    {"character\\ogre\\male\\ogrepc.m2", 109, 3, 0.54f, 1.25f, 1.13f},
    {"character\\ogre\\female\\ogremagepc.m2", 115, 3, 0.54f, 1.25f, 1.13f},
    {"character\\harpy\\female\\harpyfemale.m2", 122, 31, -0.05f, 0.97f, 0.75f},
    {"character\\goblina\\male\\goblinmale.m2", 147, 3, 0.12f, 0.58f, 0.72f},
    {"character\\goblina\\female\\goblinfemale.m2", 156, 3, 0.12f, 0.58f, 0.72f},
    {"custom\\centaur\\unknown\\4036647.m2", 208, 35, 1.16f, 1.80f, 1.26f},
    {"custom\\centaur\\unknown\\4081379.m2", 208, 35, 1.16f, 1.80f, 1.26f},
    {"character\\arakkoa\\male\\arakkoamale.m2", 135, 4, 0.32f, 1.30f, 1.09f},
    {"character\\arakkoa\\female\\arakkoafemale.m2", 147, 3, -0.05f, 0.97f, 0.72f},
    {"custom\\sethrak\\native\\male\\sethrakmale.m2", 162, 3, 0.27f, 1.14f, 1.01f},
    {"custom\\sethrak\\native\\female\\sethrakfemale.m2", 159, 3, 0.20f, 1.14f, 1.08f},
    {"custom\\gnoll\\native\\gnoll.m2", 199, 2, 0.26f, 0.89f, 1.00f},
    {"creature\\twoheadedogre\\twoheadedogremale.m2", 156, 3, 0.81f, 1.51f, 1.18f},
    {"character\\ogre\\female\\twoheadedogre.m2", 123, 3, 0.54f, 1.25f, 1.13f},
    {"creature\\nerubianevolvedboss\\surekiplayermale.m2", 228, 3, 0.24f, 1.28f, 0.85f},
    {"creature\\nerubianevolved\\surekiplayerfemale.m2", 258, 3, 0.17f, 1.36f, 0.85f},
    {"creature\\facelessone\\facelessplayer.m2", 123, 3, 0.50f, 2.24f, 1.71f},
    {"creature\\quirajbattleguard\\qirajimale.m2", 67, 3, 0.11f, 1.28f, 0.85f},
    {"creature\\quirajbattleguard\\qirajifemale.m2", 67, 3, 0.11f, 1.21f, 0.85f},
    {"creature\\dreadlord\\dreadlordplayerfemale.m2", 85, 3, 0.20f, 1.15f, 1.00f},
    {"creature\\banshee\\bansheeplayer.m2", 159, 20, 0.18f, 1.64f, 1.16f},
    {"creature\\titanfemale\\titanplayerfemale.m2", 104, 3, 0.15f, 1.63f, 1.00f},
    {"creature\\fungarian\\fungarianplayer.m2", 134, 3, 0.09f, 0.32f, 0.50f},
    {"custom\\saberon\\native\\saberon.m2", 119, 3, 0.44f, 1.42f, 1.04f},
    {"custom\\tarasek\\creature\\tarasek\\tarasek.m2", 142, 3, 0.28f, 1.44f, 1.11f},
    {"custom\\grummle\\native\\grummle.m2", 148, 3, 0.20f, 0.42f, 0.75f},
    {"custom\\mantid\\mt00\\mantid.m2", 128, 7, 0.36f, 1.45f, 1.00f},
    {"custom\\kyrian\\native\\kyrianmale.m2", 253, 3, 0.30f, 2.26f, 1.62f},
    {"custom\\kyrian\\native\\kyrianfemale.m2", 253, 3, 0.31f, 2.26f, 1.62f},
    {"character\\quillhorde\\male\\quillboarplayer.m2", 167, 3, 0.34f, 0.76f, 1.00f},
    {"custom\\ethereal\\e\\etherial.m2", 138, 4, 0.17f, 1.57f, 1.01f},
    {"custom\\hozen\\unknown\\536927.m2", 141, 2, 0.14f, 0.84f, 0.90f},
    {"character\\satyrhorde\\female\\satyrnightmareplayer.m2", 126, 1, 0.20f, 1.21f, 1.00f},
    {"character\\satyrhorde\\male\\satyrplayer.m2", 117, 1, 0.12f, 1.16f, 1.00f},
    {"creature\\moargengineer\\moargplayermale.m2", 92, 2, 0.46f, 1.04f, 1.00f},
    {"creature\\moargminion2\\moargplayerfemale.m2", 80, 2, 0.20f, 0.60f, 0.75f},
    {"creature\\nerubianpriest2\\nerubianplayerfemale.m2", 120, 3, 0.21f, 1.12f, 1.00f},
    {"creature\\lich2\\lichplayermale.m2", 124, 6, 0.12f, 1.18f, 0.90f},
    {"creature\\trolllich\\lichplayerfemale.m2", 69, 7, 0.13f, 1.33f, 1.00f},
    {"creature\\mogu\\moguplayermale.m2", 138, 2, 0.39f, 1.23f, 1.00f},
    {"creature\\lostone\\lostoneplayer.m2", 115, 1, 0.09f, 1.05f, 1.00f},
    {"character\\dreamtalon\\male\\dreamtalonmale.m2", 92, 15, -1.67f, 1.37f, 0.75f},
    {"character\\tortollanall\\male\\tortollanplayer.m2", 156, 3, 0.56f, 0.85f, 1.00f},
};

inline const Belt* BeltOf(uint32_t link, const char* file, const char* body, uint32_t bones) {
    if (link != 53 || !file || !body || !std::strstr(file, "\\waist\\")) return nullptr;
    for (const Belt& b : kBelts) if (b.bones == bones && std::strcmp(b.body, body) == 0) return &b;
    return nullptr;
}

// Heads whose helmet socket is missing, misplaced or animated small: where the Human helmet of the same sex sits, on `bone`.
struct HeadSeat { const char* body; uint32_t bones, bone; float x, y, z, scale, qy, qw; };
struct OwnHelm { const char* code; const char* name; int sexes; };
#include "Engine/Source/Model2/CollectionHeads.inc"

inline const HeadSeat* HeadOf(const char* body, uint32_t bones = 0) {
    if (body) for (const HeadSeat& h : kHeads) if ((!bones || h.bones == bones) && std::strcmp(h.body, body) == 0) return &h;
    return nullptr;
}

inline bool SameName(const char* a, const char* b) {
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    for (; *a && low(*a) == low(*b); a++, b++) {}
    return low(*a) == low(*b);
}

// `code` + helmet file name without its _xxm ending: a helmet made for that head, which fits the race's own socket.
inline bool HasOwnHelm(const char* code, const char* name, int sex) {
    for (const OwnHelm& h : kOwnHelms) if ((h.sexes >> sex & 1) && SameName(h.code, code) && SameName(h.name, name)) return true;
    return false;
}

#include "Engine/Source/Model2/CollectionBigHelms.inc"

// Whose helmet file a Dreamtalon wears: the open Tauren cut leaves his muzzle free, except where that art is oversized.
inline int DreamtalonHelmRace(const char* name) {
    for (const char* big : kBigTaurenHelms) if (SameName(big, name)) return 1;
    return 6;
}

inline const HeadSeat* HelmSeat(uint32_t link, const char* file, const char* body, uint32_t bones) {
    if (link != 11 || !file || !std::strstr(file, "\\head\\")) return nullptr;
    const char* dot = std::strrchr(file, '.');
    if (!dot || dot - file < 5 || std::strncmp(dot - 4, "_vu", 3) == 0 || std::strncmp(dot - 4, "_jn", 3) == 0) return nullptr;
    if (body && std::strstr(body, "\\dreamtalon\\") && std::strncmp(dot - 4, "_ta", 3) != 0) {   // its own row is for Tauren helmets; the others are smaller
        static constexpr HeadSeat kOther = {"dreamtalon", 0, 40, 0.680f, 0.000f, 2.000f, 2.30f, -0.21644f, 0.97630f};
        return &kOther;
    }
    return HeadOf(body, bones);
}

// Sockets that are missing room, flipped or oversized in the model: Qiraji hips, some shoulders, shields and sheathed weapons.
struct SocketSeat { const char* body; uint32_t link, bone; float x, y, z, qx, qy, qz, qw, scale; };
#include "Engine/Source/Model2/CollectionSeats.inc"

inline const SocketSeat* SocketSeatOf(uint32_t link, const char* body) {
    if (body && link <= 33) for (const SocketSeat& s : kSocketSeats) if (s.link == link && std::strcmp(s.body, body) == 0) return &s;
    return nullptr;
}

// How a Dreamtalon carries what he holds (scratch_bugs/dream): the number is also the tens of his clip variations.
enum class Hold : uint32_t { Plain = 0, Dual = 1, Staff = 2, Shield = 3, Item = 4 };

inline const char* BaseName(const char* file) {
    const char* name = file ? std::strrchr(file, '\\') : nullptr;
    return name ? name + 1 : file ? file : "";
}

inline bool AnyOf(const char* name, std::initializer_list<const char*> words) {
    for (const char* word : words) if (std::strstr(name, word)) return true;
    return false;
}

inline bool TwoHandedMelee(const char* file) {
    const char* name = BaseName(file);
    if (std::strncmp(name, "bow", 3) == 0 || AnyOf(name, {"firearm", "crossbow", "fish"})) return false;
    return AnyOf(name, {"2h", "greatsword", "scythe", "staff", "stave", "polearm"});
}

// Blades, axes, maces and daggers fit between the teeth; fist weapons, lanterns, books and anything that shoots do not.
inline bool MouthWeapon(const char* file) {
    const char* name = BaseName(file);
    if (!file || !std::strstr(file, "\\weapon\\") || std::strncmp(name, "bow", 3) == 0) return false;
    return !AnyOf(name, {"firearm", "crossbow", "fish", "hand_1h", "hand_lh", "hand_rh", "knuckle", "claw", "fist", "misc_", "offhand", "wand", "book", "orb_", "lantern", "torch", "thrown"});
}

inline Hold HoldOf(const char* right, const char* left, bool shield) {
    if (MouthWeapon(right) && MouthWeapon(left)) return Hold::Dual;
    if (TwoHandedMelee(right)) return AnyOf(BaseName(right), {"staff", "stave", "polearm"}) ? Hold::Staff : Hold::Plain;
    if (shield) return Hold::Shield;
    return left && right && !AnyOf(BaseName(left), {"hand_1h", "hand_lh", "hand_rh", "knuckle", "claw", "fist"}) ? Hold::Item : Hold::Plain;
}

inline bool Dreamtalon(const char* body) { return body && std::strstr(body, "\\dreamtalon\\"); }

inline const SocketSeat* DreamtalonSeat(uint32_t link, const char* file, Hold hold) {
    static constexpr SocketSeat kJaws = {"dreamtalon", 1, 40, 0.775f, -0.020f, 1.652f, 0.5f, -0.5f, -0.5f, 0.5f, 1.12f};
    static constexpr SocketSeat kJawRight = {"dreamtalon", 1, 40, 0.775f, -0.150f, 1.652f, 0.5f, -0.5f, -0.5f, 0.5f, 1.0f};
    static constexpr SocketSeat kJawLeft = {"dreamtalon", 2, 40, 0.775f, 0.150f, 1.652f, -0.5f, -0.5f, 0.5f, 0.5f, 1.0f};
    static constexpr SocketSeat kRight = {"dreamtalon", 1, 41, 0.345f, -0.400f, 0.600f, 0.0f, 0.0f, 0.7071f, 0.7071f, 1.0f};
    static constexpr SocketSeat kLeft = {"dreamtalon", 2, 39, 0.345f, 0.410f, 0.600f, 0.0f, 0.0f, -0.7071f, 0.7071f, 1.0f};
    static constexpr SocketSeat kGun = {"dreamtalon", 1, 41, 0.345f, -0.400f, 0.600f, 0.5f, -0.5f, -0.5f, -0.5f, 1.0f};
    static constexpr SocketSeat kArrow = {"dreamtalon", 35, 41, 0.345f, -0.400f, 0.600f, 0.5f, -0.5f, -0.5f, -0.5f, 0.8f};
    static constexpr SocketSeat kShield = {"dreamtalon", 0, 39, 0.600f, 0.420f, 0.660f, 0.5f, 0.5f, 0.5f, -0.5f, 1.0f};
    switch (link) {
        case 0: return &kShield;
        case 1: return hold == Hold::Dual ? &kJawRight : TwoHandedMelee(file) ? &kJaws : AnyOf(BaseName(file), {"firearm", "crossbow"}) ? &kGun : &kRight;
        case 2: return hold == Hold::Dual ? &kJawLeft : &kLeft;
        case 35: return &kArrow;
        default: return nullptr;
    }
}

// Two blades: right cut (first clip), left cut (last clip), a pair of special moves, and over again. Everything else takes turns.
inline uint32_t PickHeld(const uint32_t* places, uint32_t count, bool dual, uint32_t step) {
    if (!count) return 0xFFFFFFFF;
    if (!dual || count < 3) return places[step % count];
    const uint32_t beat = step % 4;
    return places[beat == 0 ? 0 : beat == 1 ? count - 1 : 1 + (step / 4 * 2 + beat) % (count - 2)];
}

inline bool Piece(uint32_t link, const char* file) { return link >= 55 && link <= 63 && file && std::strstr(file, "collections"); }

// The ten classic bodies hold every piece on their own sockets; without the HD patch their link numbers even mean other limbs.
inline bool StockBody(const char* file) {
    static const char* const names[] = {"human", "orc", "dwarf", "nightelf", "scourge", "tauren", "gnome", "troll", "bloodelf", "draenei"};
    if (!file || std::strncmp(file, "character\\", 10) != 0) return false;
    for (const char* name : names) {
        const size_t n = std::strlen(name);
        const char* base = std::strrchr(file, '\\') + 1;
        if (std::strncmp(file + 10, name, n) == 0 && file[10 + n] == '\\' && std::strncmp(base, name, n) == 0) return true;
    }
    return false;
}

inline const Donor* DonorOf(const char* file) {
    const char* dot = file ? std::strrchr(file, '.') : nullptr;
    if (!dot || dot - file < 6 || dot[-2] != '_' || dot[-5] != '_') return nullptr;
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    for (const Donor& d : kDonors)
        if (low(dot[-4]) == low(d.code[0]) && low(dot[-3]) == low(d.code[1]) && low(dot[-1]) == (d.sex ? 'f' : 'm')) return &d;
    return nullptr;
}

// The bone an attachment id hangs on. Eredar and Lightforged list ids 58-63 but point them at socket 0, so the id is checked too.
template <class Data> int Bone(const Data& d, uint32_t link) {
    const uint32_t at = link < d.m_attachmentIndicesById.m_count ? d.m_attachmentIndicesById[link] : 0xffff;
    return at < d.m_attachments.m_count && d.m_attachments[at].m_id == link && d.m_attachments[at].m_bone < d.m_bones.m_count ? int(d.m_attachments[at].m_bone) : kNone;
}

template <class Data> int Up(const Data& d, int bone) {
    const uint32_t up = d.m_bones[bone].m_parentIndex;
    return up < d.m_bones.m_count ? int(up) : kNone;
}

template <class Data> int KeyBone(const Data& d, uint32_t key) {
    const uint32_t bone = key < d.m_boneIndicesById.m_count ? d.m_boneIndicesById[key] : 0xffff;
    return bone < d.m_bones.m_count ? int(bone) : kNone;
}

template <class Data> float Apart(const Data& d, int a, int b) {
    const auto& p = d.m_bones[a].m_pivot;
    const auto& q = d.m_bones[b].m_pivot;
    return std::max({std::fabs(p.x - q.x), std::fabs(p.y - q.y), std::fabs(p.z - q.z)});
}

// The skinned joint a link (55-63) belongs to, found from the feet, hands and collar bones; matches the authored sockets of all 20 stock bodies.
template <class Data> int JointBone(const Data& d, uint32_t link) {
    if (link == 63) {
        const int collar = KeyBone(d, 3) != kNone ? KeyBone(d, 3) : KeyBone(d, 2);
        return collar == kNone ? kNone : Up(d, collar);
    }
    if (link == 58 || link == 62) {
        const int arm = KeyBone(d, link == 58 ? 1 : 0);
        int bone = Bone(d, link == 58 ? 1 : 2);
        if (arm == kNone) return kNone;
        while (bone != kNone && Up(d, bone) != arm) bone = Up(d, bone);
        return bone;
    }
    int feet[2] = {Bone(d, 48), Bone(d, 47)};
    if (feet[0] == kNone || feet[1] == kNone) return kNone;
    for (int& foot : feet) {
        const int up = Up(d, foot);
        if (up != kNone && std::fabs(d.m_bones[foot].m_pivot.z - d.m_bones[up].m_pivot.z) < .03f && Apart(d, foot, up) < .12f) foot = up;
    }
    if (d.m_bones[feet[0]].m_pivot.y > d.m_bones[feet[1]].m_pivot.y) std::swap(feet[0], feet[1]);
    const int foot = feet[link > 58], other = feet[link < 58];
    const auto above = [&](int bone) { for (int b = other; b != kNone; b = Up(d, b)) if (b == bone) return true; return false; };
    int shin = kNone, thigh = kNone;
    for (int b = foot; b != kNone && !above(b); b = Up(d, b)) {
        if (shin == kNone && Apart(d, b, foot) >= .05f) shin = b;
        thigh = b;
    }
    if (thigh == kNone) return kNone;
    const uint32_t part = (link - 55) % 4;
    return part == 0 ? foot : shin == kNone ? kNone : part == 1 ? shin : thigh;
}

template <class Data> Seat Fit(const Data& d, uint32_t link, const char* file, Frame& out) {
    int own = Bone(d, link);
    if (own != kNone) {   // a socket with an offset only counts below the hip (Gnome feet); the Void Elf's sits at the head
        const auto& p = d.m_attachments[d.m_attachmentIndicesById[link]].m_position;
        const uint32_t helm = 11 < d.m_attachmentIndicesById.m_count ? d.m_attachmentIndicesById[11] : 0xffff;
        const float height = helm < d.m_attachments.m_count ? std::clamp(d.m_attachments[helm].m_position.z, 1.52f, 3.04f) : 1.9f;
        const bool limb = link != 58 && link != 62 && link != 63;
        if (std::fabs(p.x) + std::fabs(p.y) + std::fabs(p.z) >= .01f && !(limb && p.z < .6f * height)) own = kNone;
    }
    const int joint = JointBone(d, link);
    const Donor* donor = DonorOf(file);
    if (joint == kNone) return own != kNone ? Seat::Own : Seat::Drop;
    out = Frame{uint32_t(own != kNone ? own : joint)};
    if (!donor) return own != kNone ? Seat::Own : Seat::Frame;   // made for the race itself
    float sum = 0.f;
    int count = 0;
    for (const uint32_t at : {57u, 63u}) {
        const int bone = JointBone(d, at);
        if (bone == kNone || d.m_bones[bone].m_pivot.z <= 0.f) continue;
        sum += d.m_bones[bone].m_pivot.z / donor->joints[at - 55].z;
        count++;
    }
    if (!count) return own != kNone ? Seat::Own : Seat::Drop;
    out.scale = sum / float(count);
    const auto& to = d.m_bones[joint].m_pivot;
    const Joint& from = donor->joints[link - 55];
    out.x = to.x - out.scale * from.x;
    out.y = to.y - out.scale * from.y;
    out.z = to.z - out.scale * from.z;
    const float off = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z) / out.scale;
    if (std::fabs(out.scale - 1.f) < .02f && off < .03f) {   // the same body: keep the authored placement
        out.x = out.y = out.z = 0.f;
        out.scale = 1.f;
        return own != kNone ? Seat::Own : Seat::Frame;
    }
    return off > .5f ? Seat::Drop : Seat::Frame;   // a limb in another place altogether (Mantid feet, Centaur legs)
}

// Corrections set by eye in 3D (scratch_bugs/nudge.py): shift of the joint, outward for y, and a size factor; 0 leaves the piece out.
struct Nudge { const char* body; uint32_t link; float x, y, z, scale; };
inline constexpr Nudge kNudges[] = {
    {"536927", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"536927", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"536927", 63, 0.160f, 0.000f, 0.020f, 1.000f},
    {"bansheeplayer", 58, 0.000f, -0.180f, 0.000f, 1.000f},
    {"bansheeplayer", 62, 0.000f, -0.180f, 0.000f, 1.000f},
    {"bansheeplayer", 63, 0.030f, 0.000f, -0.330f, 0.750f},
    {"facelessplayer", 58, 0.000f, 0.000f, 0.000f, 0.000f},
    {"facelessplayer", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"facelessplayer", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"foresttrollmale", 63, 0.020f, 0.000f, -0.140f, 1.000f},
    {"goblina\\female", 55, -0.030f, 0.000f, 0.035f, 1.000f},
    {"goblina\\female", 59, -0.030f, 0.000f, 0.035f, 1.000f},
    {"goblina\\male", 55, -0.030f, 0.000f, 0.035f, 1.000f},
    {"goblina\\male", 59, -0.030f, 0.000f, 0.035f, 1.000f},
    {"icetrollmale", 63, 0.020f, 0.000f, -0.140f, 1.000f},
    {"kyrianfemale", 58, 0.000f, -0.150f, 0.000f, 1.000f},
    {"kyrianfemale", 62, 0.000f, -0.150f, 0.000f, 1.000f},
    {"kyrianfemale", 63, 0.040f, 0.000f, -0.180f, 1.000f},
    {"kyrianmale", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"kyrianmale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"lichplayermale", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"lichplayermale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"qirajifemale", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"qirajifemale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"qirajimale", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"qirajimale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"kyrianmale", 58, 0.000f, -0.270f, 0.000f, 1.000f},
    {"kyrianmale", 62, 0.000f, -0.270f, 0.000f, 1.000f},
    {"kyrianmale", 63, 0.040f, 0.000f, -0.180f, 1.000f},
    {"lichplayerfemale", 58, 0.000f, -0.090f, 0.000f, 1.000f},
    {"lichplayerfemale", 62, 0.000f, -0.090f, 0.000f, 1.000f},
    {"lichplayerfemale", 63, 0.040f, 0.000f, -0.250f, 0.750f},
    {"lichplayermale", 58, 0.000f, -0.110f, 0.000f, 1.000f},
    {"lichplayermale", 62, 0.000f, -0.110f, 0.000f, 1.000f},
    {"lichplayermale", 63, 0.040f, 0.000f, -0.360f, 0.750f},
    {"moguplayermale", 63, 0.000f, 0.000f, 0.000f, 0.000f},
    {"murlocplayer", 63, 0.000f, 0.000f, 0.000f, 0.000f},
    {"skeletonmaleplayer", 58, 0.000f, -0.120f, 0.000f, 1.000f},
    {"skeletonmaleplayer", 62, 0.000f, -0.120f, 0.000f, 1.000f},
    {"skeletonmaleplayer", 63, 0.120f, 0.000f, 0.000f, 1.000f},
    {"snagtooth", 63, 0.000f, 0.000f, 0.000f, 0.000f},
    {"sporelingplayer", 63, 0.000f, 0.000f, 0.000f, 0.000f},
    {"dreamtalonmale", 55, 0.000f, 0.000f, 0.000f, 0.000f},   // clawed feet stay bare
    {"dreamtalonmale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"surekiplayermale", 55, 0.000f, 0.000f, 0.000f, 0.000f},
    {"surekiplayermale", 59, 0.000f, 0.000f, 0.000f, 0.000f},
    {"tarasek", 58, 0.000f, -0.150f, 0.000f, 1.000f},
    {"tarasek", 62, 0.000f, -0.150f, 0.000f, 1.000f},
    {"tarasek", 63, 0.160f, 0.000f, 0.000f, 1.000f},
    {"twoheadedogremale", 57, 0.000f, 0.000f, 0.000f, 0.000f},
    {"twoheadedogremale", 61, 0.000f, 0.000f, 0.000f, 0.000f},
    {"whimplayer", 63, 0.000f, 0.000f, 0.000f, 0.000f},
};

inline bool Measured(const char* body, uint32_t bones) {
    if (body) for (const LimbSet& s : kBodyLimbs) if (s.key == bones && std::strcmp(s.name, body) == 0) return true;
    return false;
}

// Turns, sizes and moves a piece from the limb it was modelled on to the same limb of this body. False: body or limb not measured.
inline bool FitLimb(const char* body, uint32_t bones, uint32_t link, const char* file, Frame& out) {
    const Donor* donor = DonorOf(file);
    const LimbSet *to = nullptr, *from = nullptr;
    if (!donor || !body) return false;
    for (const LimbSet& s : kBodyLimbs) if (s.key == bones && std::strcmp(s.name, body) == 0) { to = &s; break; }
    for (const LimbSet& s : kDonorLimbs) if (int(s.key) == donor->sex && std::strcmp(s.name, donor->code) == 0) { from = &s; break; }
    if (!to || !from) return false;
    const Limb &a = from->limbs[link - 55], &b = to->limbs[link - 55];
    if (a.r <= 0.f || b.r <= 0.f || b.bone >= bones) return false;
    out = Frame{b.bone};
    out.scale = b.r / a.r;
    const float tall = from->limbs[8].r > 0.f && to->limbs[8].r > 0.f && to->limbs[8].z > 0.f ? to->limbs[8].z / from->limbs[8].z : 0.f;
    if (tall > 0.f) out.scale = std::clamp(out.scale, .7f * tall, 1.5f * tall);   // a slim donor's spikes on a bulky arm
    const float w = 1.f + a.dx * b.dx + a.dy * b.dy + a.dz * b.dz;   // shortest turn from a to b
    if (w > .05f) {
        const float x = a.dy * b.dz - a.dz * b.dy, y = a.dz * b.dx - a.dx * b.dz, z = a.dx * b.dy - a.dy * b.dx;
        const float n = 1.f / std::sqrt(x * x + y * y + z * z + w * w);
        out.qx = x * n;
        out.qy = y * n;
        out.qz = z * n;
        out.qw = w * n;
    }
    const float tx = 2.f * (out.qy * a.z - out.qz * a.y), ty = 2.f * (out.qz * a.x - out.qx * a.z), tz = 2.f * (out.qx * a.y - out.qy * a.x);
    out.x = b.x - out.scale * (a.x + out.qw * tx + out.qy * tz - out.qz * ty);
    out.y = b.y - out.scale * (a.y + out.qw * ty + out.qz * tx - out.qx * tz);
    out.z = b.z - out.scale * (a.z + out.qw * tz + out.qx * ty - out.qy * tx);
    return true;
}

inline bool LeftOut(const char* body, uint32_t link) {
    for (const Nudge& n : kNudges) if (n.link == link && n.scale == 0.f && std::strstr(body, n.body)) return true;
    return false;
}

inline Seat Adjust(const char* body, uint32_t link, const char* file, Seat seat, Frame& f) {
    const Donor* donor = DonorOf(file);
    if (!donor || !body || seat == Seat::Drop) return seat;
    for (const Nudge& n : kNudges) {
        if (n.link != link || !std::strstr(body, n.body)) continue;
        if (n.scale == 0.f) return Seat::Drop;
        const Joint& from = donor->joints[link - 55];
        const float shrink = f.scale * (1.f - n.scale);
        f.x += n.x + shrink * from.x;
        f.y += (link < 59 ? -n.y : n.y) + shrink * from.y;
        f.z += n.z + shrink * from.z;
        f.scale *= n.scale;
        return Seat::Frame;
    }
    return seat;
}

template <class Data> Seat Place(const Data& d, const char* body, uint32_t link, const char* file, Frame& out) {
    if (body && LeftOut(body, link)) return Seat::Drop;
    if (FitLimb(body, d.m_bones.m_count, link, file, out)) return Seat::Frame;
    if (DonorOf(file) && Measured(body, d.m_bones.m_count)) return Seat::Drop;   // this body has no such limb
    const Seat seat = Fit(d, link, file, out);
    return Adjust(body, link, file, seat, out);
}
}
