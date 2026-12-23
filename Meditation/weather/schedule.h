#ifndef VODKA_RANDOM_WEATHER_SCHEDULE_H
#define VODKA_RANDOM_WEATHER_SCHEDULE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    WEATHER_CLASS_COUNT = 6,
    WEATHER_PRESET_COUNT = 26,
    MINUTES_PER_DAY = 1440,
    WEATHER_FIRST_YEAR = 1970,
    WEATHER_END_YEAR = 2400,
    WEATHER_DAY_CAPACITY = (WEATHER_END_YEAR - WEATHER_FIRST_YEAR) * 366,
    WEATHER_MIN_HOURS = 2, // longest fade (90 min) + 30 min of settled weather
    WEATHER_MAX_HOURS = 168,
    WEATHER_REST_MINUTES = 30,
    STORM_CLASS = 5,
    TROPICAL_STORM = 24,
    HURRICANE = 25,
};

typedef enum { WEATHER_A, WEATHER_B, WEATHER_GROUP_COUNT } WeatherGroup;
typedef enum { INITIAL, RANDOM_CHANGE, LIMIT_CHANGE } WeatherReason;

typedef struct {
    uint64_t seed;
    unsigned change_percent;
    unsigned initial_weights[WEATHER_CLASS_COUNT];
    unsigned weights_after[WEATHER_GROUP_COUNT][WEATHER_CLASS_COUNT];
    unsigned force_window_start_hours, max_hours;
    unsigned limit_by_category;
    unsigned hurricane_days, tropical_days, cooldown_from_day; // 1 = 1970-01-01
} WeatherRules;

// All times are absolute game minutes from 1970-01-01, never host time.
// 'since' may predate 'start' after a change within the same category.
typedef struct {
    int since, start, deadline;
    int extreme_until; // Exclusive absolute minute, persisted in the midnight snapshot.
    uint8_t from, to, duration, reason;
} WeatherState;

typedef struct {
    WeatherRules rules;
    WeatherState before_day[WEATHER_DAY_CAPACITY];
} WeatherCalendar;

extern const char *const weather_presets[WEATHER_PRESET_COUNT];

int calendar_day(int year, int month, int day);
int weather_class(int preset);
bool weather_build_calendar(WeatherCalendar *calendar, const WeatherRules *rules);
WeatherState weather_at(const WeatherCalendar *calendar, int absolute_minute);
float weather_progress(const WeatherState *state, int absolute_minute, int ms_in_minute);

#endif
