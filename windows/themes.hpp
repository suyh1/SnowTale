#pragma once
#include <cstdint>
#include <iterator>

// Values are persisted in HKCU. Keep existing IDs stable when adding themes.
enum class ThemeId {
    Christmas,
    NewYear,
    NewYearsEve,
    SpringFestival,
    LanternFestival,
    DragonHead,
    ArborDay,
    LabourDay,
    ChildrensDay,
    DragonBoat,
    Qixi,
    MidAutumn,
    NationalDay,
    DoubleNinth,
    Laba,
    SpringBegins,
    RainWater,
    InsectsAwaken,
    SpringEquinox,
    Qingming,
    GrainRain,
    SummerBegins,
    GrainBuds,
    GrainInEar,
    SummerSolstice,
    MinorHeat,
    MajorHeat,
    AutumnBegins,
    EndOfHeat,
    WhiteDew,
    AutumnEquinox,
    ColdDew,
    FrostDescent,
    WinterBegins,
    MinorSnow,
    MajorSnow,
    WinterSolstice,
    MinorCold,
    MajorCold,
    Count
};
constexpr int automaticTheme = -1;

constexpr const wchar_t* buddyName(ThemeId theme, int kind) {
    // Each row uses its original BuddyN key in settings.ini across both casts.
    constexpr const wchar_t* names[][2] = {
        {L"小狗", L"白兔"}, {L"企鹅", L"春燕"}, {L"麋鹿", L"熊猫"},
        {L"姜饼人", nullptr}, {L"北极熊", L"狸花猫"}, {L"小精灵", L"喜鹊"}
    };
    if (kind < 0 || kind >= int(std::size(names)))
        return nullptr;
    return names[kind][theme == ThemeId::Christmas ? 0 : 1];
}

enum class Season { Winter, Spring, Summer, Autumn };
enum class Motif {
    Lantern,
    Firework,
    Blossom,
    Bowl,
    Dragon,
    Sapling,
    Grain,
    Pinwheel,
    Boat,
    Magpie,
    MoonRabbit,
    Summit,
    Kite,
    Swallow,
    Frog,
    Willow,
    Lotus,
    Cicada,
    Reed,
    Leaf,
    Dew,
    Snowflake,
    Dumpling,
    Plum,
    Knot,
    RabbitLantern,
    Paddy,
    LotusLeaf,
    Fan,
    Icicle
};
enum class Drift { Petal, Rain, Leaf, Grain, Spark, Star, Snow, Ribbon };
enum class Landing { pile, water, fade };
constexpr Landing landingOf(Drift drift) {
    if (drift == Drift::Rain)
        return Landing::water;
    if (drift == Drift::Spark || drift == Drift::Star)
        return Landing::fade;
    return Landing::pile;
}
enum class Flight { Lanterns, Kite, Birds, DragonBoat, DancingDragon, Moon, Skiff };
struct Theme {
    const wchar_t* name;
    const wchar_t* ornament;
    const wchar_t* procession;
    Season season;
    Motif motif;
    Drift drift;
    Flight flight;
    uint32_t ink, color, highlight; // opaque ARGB
};
const Theme& themeInfo(ThemeId id);
ThemeId calendarTheme(int year, int month, int day);
