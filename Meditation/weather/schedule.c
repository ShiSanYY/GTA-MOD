#include "schedule.h"

// The common profiles cover all the types in the weather app.
const char *const weather_presets[WEATHER_PRESET_COUNT] = {
    "AM_HighPressure", "AM_Clear", "AM_Sunny",
    "AM_Scattered_Clouds", "AM_Clouds", "AM_Convection", "AM_Mixed",
    "AM_Mixed_Heavy", "AM_Overcast", "AM_Overcast_Bright",
    "AM_Misty", "AM_PatchyMist", "AM_Fog", "AM_VeryFoggy",
    "AM_Seafog", "AM_Haze", "AM_VeryHaze",
    "AM_Drizzle", "AM_Shower", "AM_Rain", "AM_HeavyRain",
    "AM_Thunder", "AM_Thunder_Lightning", "AM_Thunder_Storm",
    "AM_Tropical_Storm", "AM_Hurricane",
};

static const int group_start[WEATHER_CLASS_COUNT + 1] = {0, 3, 10, 17, 21, 24, 26};
static const int month_start[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};

static bool leap(int year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

int calendar_day(int year, int month, int day) {
    if (year < WEATHER_FIRST_YEAR || year >= WEATHER_END_YEAR || month < 0 || month > 11 || day < 1)
        return -1;
    const int days_in_month = month_start[month + 1] - month_start[month] + (month == 1 && leap(year));
    if (day > days_in_month)
        return -1;
    const int y = year - 1;
    const int first = WEATHER_FIRST_YEAR - 1;
    const int leap_days = y / 4 - y / 100 + y / 400 - (first / 4 - first / 100 + first / 400);
    return (year - WEATHER_FIRST_YEAR) * 365 + leap_days + month_start[month] + day - 1 + (month > 1 && leap(year));
}

int weather_class(int preset) {
    for (int group = 0; group < WEATHER_CLASS_COUNT; ++group) {
        if (preset < group_start[group + 1])
            return group;
    }
    return WEATHER_CLASS_COUNT - 1;
}

static uint64_t mix(uint64_t x) {
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}


enum { CHANGE, GROUP, PRESET, START_TIME, DURATION };

// Keep original daily streams. Deadlines have independent keys, so a forced
// change and a regular change on the same day do not share random numbers.
static unsigned pick(const WeatherRules *rules, uint64_t key, unsigned stream, unsigned range) {
    const uint64_t x = rules->seed + UINT64_C(0x9e3779b97f4a7c15) * (key * 5 + stream);
    return (unsigned)(mix(x) % range);
}

// One slot per uninterrupted run. Keep this stream separate from both the
// day and forced destination streams, independent of queries and reloads.
static int deadline_for(const WeatherRules *r, int since) {
    const unsigned first = r->force_window_start_hours * 60;
    const unsigned slots = r->max_hours * 60 - first + 1;
    const uint64_t key = (UINT64_C(2) << 32) + since;
    return since + (int)first + (int)pick(r, key, START_TIME, slots);
}

static int draw_preset(const WeatherRules *r, uint64_t key, int previous, bool forced, bool block_storm) {
    const int old_class = previous < 0 ? -1 : weather_class(previous);
    const int exclude = forced && r->limit_by_category ? old_class : -1;
    const unsigned *weights = previous < 0 ? r->initial_weights :
        r->weights_after[old_class < 2 ? WEATHER_A : WEATHER_B];
    unsigned total = exclude < 0 ? 100 : 100 - weights[exclude];
    if (block_storm && exclude != STORM_CLASS) total -= weights[STORM_CLASS];
    unsigned draw = pick(r, key, GROUP, total);
    for (int g = 0; g < WEATHER_CLASS_COUNT; ++g) {
        if (g == exclude || (block_storm && g == STORM_CLASS))
            continue;
        if (draw < weights[g]) {
            const int first = group_start[g];
            const int count = group_start[g + 1] - first;
            const int option = first + pick(r, key, PRESET, count - (g == old_class));
            return option + (g == old_class && option >= previous);
        }
        draw -= weights[g];
    }
    return previous; // Unreachable for validated weights.
}

static int extreme_deadline(const WeatherRules *r, int at, int preset, int previous) {
    // Retain historical events so the last storm before an upgrade still counts.
    unsigned days = preset == HURRICANE ? r->hurricane_days :
                    preset == TROPICAL_STORM ? r->tropical_days : 0;
    if (!days) return previous;
    const int until = at + (int)days * MINUTES_PER_DAY;
    return until > previous ? until : previous;
}

static WeatherState transition(const WeatherRules *r, WeatherState state, int at, bool forced) {
    const uint64_t key = forced ? (UINT64_C(1) << 32) + at : (uint64_t)(at / MINUTES_PER_DAY + 1);
    int next = draw_preset(r, key, state.to, forced, false);
    if (at < state.extreme_until && (unsigned)(at / MINUTES_PER_DAY + 1) >= r->cooldown_from_day
        && weather_class(next) == STORM_CLASS) {
        // Re-sample only a disallowed storm. Preserve the change minute, the other
        // draws and their relative weights. Use a stream separate from the first draw.
        next = draw_preset(r, key + (UINT64_C(4) << 32), state.to, forced, true);
    }
    const int before = weather_class(state.to), after = weather_class(next);
    const int stronger = before > after ? before : after;
    const int duration = (stronger == 5 ? 75 : stronger == 4 ? 55 : 35) + pick(r, key, DURATION, 16);
    const bool carry = r->limit_by_category && before == after;
    return (WeatherState){
        .since = carry ? state.since : at,
        .extreme_until = extreme_deadline(r, at, next, state.extreme_until),
        .deadline = carry ? state.deadline : deadline_for(r, at),
        .start = at, .from = state.to, .to = (uint8_t)next, .duration = (uint8_t)duration,
        .reason = forced ? LIMIT_CHANGE : RANDOM_CHANGE
    };
}

// Start from the snapshot immediately BEFORE midnight. Replay the daily
// candidate and all deadlines in timestamp order, including midnight itself.
static WeatherState advance_day(const WeatherRules *r, WeatherState state, int day, int until) {
    const int window_start = (int)r->force_window_start_hours * 60;
    const uint64_t key = (uint64_t)day + 1;
    int random_at = until + 1;
    if (pick(r, key, CHANGE, 100) < r->change_percent)
        random_at = day * MINUTES_PER_DAY + (int)pick(r, key, START_TIME, MINUTES_PER_DAY);

    for (;;) {
        const int deadline = state.deadline;
        if (deadline <= until && deadline <= random_at) {
            state = transition(r, state, deadline, true);
            continue;
        }
        if (random_at > until)
            return state;
        const int at = random_at;
        random_at = until + 1;
        // Once the force window opens, wait for the chosen minute.
        if (at >= state.since + window_start)
            continue;
        // A deadline wins ties. Never interrupt a fade or chain two fades
        // back-to-back. A real class change before expiry cancels the old cap.
        if (state.reason != INITIAL && at < state.start + state.duration + WEATHER_REST_MINUTES)
            continue;
        const WeatherState candidate = transition(r, state, at, false);
        if (candidate.since == state.since && at + candidate.duration + WEATHER_REST_MINUTES > deadline)
            continue;
        state = candidate;
    }
}

static bool valid_weights(const unsigned *weights) {
    unsigned total = 0;
    for (int i = 0; i < WEATHER_CLASS_COUNT; ++i) {
        if (weights[i] > 100)
            return false;
        total += weights[i];
    }
    return total == 100;
}

bool weather_build_calendar(WeatherCalendar *calendar, const WeatherRules *r) {
    if (r->max_hours < WEATHER_MIN_HOURS || r->max_hours > WEATHER_MAX_HOURS ||
        r->force_window_start_hours < WEATHER_MIN_HOURS || r->force_window_start_hours > r->max_hours ||
        r->limit_by_category > 1 || r->change_percent > 100 || !valid_weights(r->initial_weights) ||
        !valid_weights(r->weights_after[WEATHER_A]) || !valid_weights(r->weights_after[WEATHER_B]))
        return false;
    if (r->hurricane_days > 365 || r->tropical_days > 365 || r->cooldown_from_day > WEATHER_DAY_CAPACITY)
        return false;
    // Validate both exclusions together so a cooldown can never leave an empty draw.
    for (int g = 0; g < WEATHER_CLASS_COUNT; ++g) {
        const unsigned *w = r->weights_after[g < 2 ? WEATHER_A : WEATHER_B];
        unsigned excluded = r->limit_by_category ? w[g] : 0;
        if ((r->hurricane_days || r->tropical_days) && (!r->limit_by_category || g != STORM_CLASS))
            excluded += w[STORM_CLASS];
        if (excluded >= 100) return false;
    }

    calendar->rules = *r;
    const uint8_t first = (uint8_t)draw_preset(r, 0, -1, false, false);
    WeatherState state = {.from = first, .to = first, .reason = INITIAL, .deadline = deadline_for(r, 0),
                          .extreme_until = extreme_deadline(r, 0, first, 0)};
    for (int day = 0; day < WEATHER_DAY_CAPACITY; ++day) {
        calendar->before_day[day] = state;
        state = advance_day(r, state, day, (day + 1) * MINUTES_PER_DAY - 1);
    }
    return true;
}

WeatherState weather_at(const WeatherCalendar *calendar, int minute) {
    const int end = WEATHER_DAY_CAPACITY * MINUTES_PER_DAY;
    if (minute < 0) minute = 0;
    if (minute >= end) minute = end - 1;
    const int day = minute / MINUTES_PER_DAY;
    return advance_day(&calendar->rules, calendar->before_day[day], day, minute);
}

float weather_progress(const WeatherState *state, int minute, int ms_in_minute) {
    // Subtract integers before conversion, preserving precision at late dates.
    const int elapsed = minute - state->start;
    if (elapsed < 0) return 0.0f;
    if (elapsed >= state->duration) return 1.0f;
    const float t = (elapsed + ms_in_minute / 60000.0f) / state->duration;
    return t * t * (3.0f - 2.0f * t);
}
