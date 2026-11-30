#include "themes.hpp"
#include <iterator>

namespace {
using T = ThemeId;
struct CalendarYear {
    int termDays[24];   // two civil days per month, from Minor Cold through Winter Solstice
    int lunarDates[10]; // month * 100 + day, in the order below. Laba may occur twice.
};
#include "calendar_data.inc"
constexpr T lunarFestivals[]{
    T::NewYearsEve, T::SpringFestival, T::LanternFestival, T::DragonHead, T::DragonBoat,
    T::Qixi,        T::MidAutumn,      T::DoubleNinth,     T::Laba,       T::Laba};
} // namespace

ThemeId calendarTheme(int year, int month, int day) {
    if (month < 1 || month > 12 || day < 1 || day > 31)
        return T::Christmas;
    int md = month * 100 + day;
    const CalendarYear* dates = nullptr;
    if (year >= firstCalendarYear && year < firstCalendarYear + int(std::size(calendarYears))) {
        dates = &calendarYears[year - firstCalendarYear];
        for (size_t i = 0; i < std::size(lunarFestivals); ++i)
            if (dates->lunarDates[i] == md)
                return lunarFestivals[i];
    }
    switch (md) {
    case 101:
        return T::NewYear;
    case 312:
        return T::ArborDay;
    case 501:
        return T::LabourDay;
    case 601:
        return T::ChildrensDay;
    case 1001:
        return T::NationalDay;
    case 1225:
        return T::Christmas;
    }
    if (!dates)
        return T::Christmas;
    int first = 2 * (month - 1);
    int term = first + (day >= dates->termDays[first + 1] ? 1 : day < dates->termDays[first] ? -1 : 0);
    // The theme list starts at 立春, two terms after the start of the civil year.
    return static_cast<T>(int(T::SpringBegins) + (term + 22) % 24);
}
