#pragma once
#include <cstdint>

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
