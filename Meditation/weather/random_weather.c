#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "schedule.h"

enum {
    PATH_LENGTH = 1024,
    PLANS_CACHED = 8,
    WEATHER_STRIDE = 0x38,
    TYPE_LIMIT = 256,
    EVAL_AT_DATE = 0x015812e0,
    LIVE_EVAL_RETURN = 0x015812c8,
    CLOCK = 0x0ab5cdc0,
    LIVE_WEATHER = 0x0ab46190,
    TYPE_COUNT = 0x0ab45e80,
    TYPE_TABLE = 0x0ab45eb8,
    ON_MISSION = 0x09e40e38,
    ATMOS_PRESETS = 0x0856e340,
    OVERTIME_TYPE = 0x0ab461b0,
    RELEASE_PENDING = 0x0ab461c6,
    FORCED_TYPE = 0x0ab461cc,
    FREEZE_WEATHER = 0x0ab461d0,
    SCRIPT_PREVIOUS = 0x0ab461e8,
    SCRIPT_NEXT = 0x0ab461ec,
    OVERRIDE_TYPE = 0x0ab46418,
    HANDOFF_MINUTES = 35,
    MILLIS_PER_MINUTE = 60000,
    MILLIS_PER_DAY = MINUTES_PER_DAY * MILLIS_PER_MINUTE,
    MAX_CLOCK_STEP = 2 * MILLIS_PER_MINUTE,
};

typedef struct {
    int32_t weekday, day, month, year, hour, minute, second, ms;
} GameDate;

typedef struct {
    uint32_t cycle, season, day;
} SeasonDay;

typedef struct {
    uint32_t previous, next;
    float fraction;
} WeatherBlend;

typedef struct {
    uint32_t previous, next;
    float from, to, length;
} BlendSegment;

typedef struct {
    BlendSegment segments[3];
    unsigned count;
    float length;
    int64_t start;
} WeatherHandoff;

typedef uint64_t (*EvaluateWeather)(GameDate *, SeasonDay *, WeatherBlend *);

static const wchar_t game_image[] = L"larp-image-b99f876b74d4a77f.dll";
static const unsigned char entry_bytes[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20};
static unsigned char *title;
static EvaluateWeather original;
static WeatherRules rules;
static WeatherCalendar calendar;
static wchar_t log_path[PATH_LENGTH];

static SRWLOCK cache_lock = SRWLOCK_INIT;
static const unsigned char *mapped_table;
static uint32_t mapped_count;
static bool mapped_ok;
static uint32_t indices[WEATHER_PRESET_COUNT];
static struct { int key; WeatherState state; } minute_cache[PLANS_CACHED];
static volatile LONG last_log_key = -1;
static bool owns_weather;
static WeatherBlend last_weather;
static int64_t last_game_ms;
static WeatherHandoff handoff;
static bool handoff_active;

static void log_line(const char *message) {
    HANDLE log = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(log, message, (DWORD)strlen(message), &written, NULL);
    CloseHandle(log);
}

static bool supplied_game_directory(wchar_t *directory) {
    int length;
    wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &length);
    if (!args)
        return false;
    bool found = false;
    if (length >= 3 && wcscmp(args[1], L"run") == 0) {
        wchar_t *file = NULL;
        DWORD size = GetFullPathNameW(args[2], PATH_LENGTH, directory, &file);
        if (size && size < PATH_LENGTH && file && _wcsicmp(file, L"game_scarlett_master.exe") == 0) {
            *file = L'\0';
            found = true;
        }
    }
    LocalFree(args);
    return found;
}

static void profile_file(wchar_t *path, const wchar_t *directory, const wchar_t *file) {
    swprintf(path, PATH_LENGTH, L"%ls%ls", directory, file);
}

static bool read_seed(const wchar_t *path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = 0;
    const bool ok = GetFileSize(file, NULL) == sizeof(rules.seed)
                    && ReadFile(file, &rules.seed, sizeof(rules.seed), &size, NULL)
                    && size == sizeof(rules.seed);
    CloseHandle(file);
    return ok;
}

static bool persistent_seed(const wchar_t *directory, const wchar_t *config) {
    wchar_t seed[64];
    GetPrivateProfileStringW(L"Weather", L"Seed", L"auto", seed, _countof(seed), config);
    if (_wcsicmp(seed, L"auto") != 0) {
        wchar_t *end;
        rules.seed = wcstoull(seed, &end, 10);
        return end != seed && *end == L'\0' && *seed != L'-';
    }
    wchar_t path[PATH_LENGTH];
    profile_file(path, directory, L"random-weather.seed");
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
        return read_seed(path);
    if (BCryptGenRandom(NULL, (PUCHAR)&rules.seed, sizeof(rules.seed),
                       BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return false;

    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_EXISTS && read_seed(path);
    DWORD size = 0;
    const bool ok = WriteFile(file, &rules.seed, sizeof(rules.seed), &size, NULL)
                    && size == sizeof(rules.seed) && FlushFileBuffers(file);
    CloseHandle(file);
    return ok;
}

static bool load_weights(const wchar_t *config, const wchar_t *section,
                         const unsigned defaults[WEATHER_CLASS_COUNT], unsigned weights[WEATHER_CLASS_COUNT]) {
    static const wchar_t *const classes[] = {L"Clear", L"Cloud", L"Fog", L"Rain", L"Thunder", L"Storm"};
    unsigned total = 0;
    for (unsigned i = 0; i < WEATHER_CLASS_COUNT; ++i) {
        weights[i] = GetPrivateProfileIntW(section, classes[i], defaults[i], config);
        if (weights[i] > 100)
            return false;
        total += weights[i];
    }
    return total == 100;
}

static bool load_settings(const wchar_t *directory, const wchar_t *config) {
    static const unsigned defaults[] = {30, 25, 15, 15, 5, 10};
    rules.change_percent = GetPrivateProfileIntW(L"Weather", L"ChangePercent", 50, config);
    rules.max_hours = GetPrivateProfileIntW(L"Weather", L"MaxWeatherHours", 24, config);
    rules.force_window_start_hours = GetPrivateProfileIntW(L"Weather", L"ForceWindowStartHours",
                                                          (int)rules.max_hours, config);
    rules.limit_by_category = GetPrivateProfileIntW(L"Weather", L"LimitByCategory", 1, config);
    rules.hurricane_days = GetPrivateProfileIntW(L"Weather", L"HurricaneCooldownDays", 0, config);
    rules.tropical_days = GetPrivateProfileIntW(L"Weather", L"TropicalStormCooldownDays", 0, config);
    rules.cooldown_from_day = GetPrivateProfileIntW(L"Weather", L"CooldownFromGameDay", 1, config);
    return rules.change_percent <= 100
           && load_weights(config, L"Weights", defaults, rules.initial_weights)
           && load_weights(config, L"WeightsA", rules.initial_weights, rules.weights_after[WEATHER_A])
           && load_weights(config, L"WeightsB", rules.initial_weights, rules.weights_after[WEATHER_B])
           && persistent_seed(directory, config);
}

static uint32_t name_hash(const char *text) {
    uint32_t hash = 0;
    for (const char *s = text; *s; ++s) {
        const char lower = *s >= 'A' && *s <= 'Z' ? *s + ('a' - 'A') : *s;
        hash += (uint32_t)lower;
        hash *= 1025;
        hash ^= hash >> 6;
    }
    hash *= 9;
    return (hash ^ (hash >> 11)) * 32769;
}

static bool rebuild_indices(const unsigned char *records, uint32_t count) {
    for (int preset = 0; preset < WEATHER_PRESET_COUNT; ++preset) {
        const uint32_t wanted = name_hash(weather_presets[preset]);
        uint32_t i;
        for (i = 0; i < count; ++i) {
            uint32_t hash;
            memcpy(&hash, records + i * WEATHER_STRIDE, sizeof(hash));
            if (hash == wanted)
                break;
        }
        if (i == count) {
            char line[128];
            snprintf(line, sizeof(line), "Native weather preset not found: %s\r\n", weather_presets[preset]);
            log_line(line);
            return false;
        }
        indices[preset] = i;
    }
    log_line("Resolved all 26 native weather presets.\r\n");
    return true;
}

static WeatherBlend single_weather(uint32_t preset) {
    return (WeatherBlend){preset, preset, 0.0f};
}

static bool valid_blend(WeatherBlend weather, uint32_t count) {
    return weather.previous < count && weather.next < count
           && weather.fraction >= 0.0f && weather.fraction <= 1.0f;
}

static WeatherBlend normalize(WeatherBlend weather) {
    if (weather.previous == weather.next || weather.fraction <= 0.0f)
        return single_weather(weather.previous);
    if (weather.fraction >= 1.0f)
        return single_weather(weather.next);
    return weather;
}

static float weight(WeatherBlend weather, uint32_t preset) {
    if (preset == weather.previous)
        return 1.0f - weather.fraction;
    return preset == weather.next ? weather.fraction : 0.0f;
}

static bool same_weather(WeatherBlend from, WeatherBlend to) {
    return fabsf(weight(from, to.previous) - weight(to, to.previous)) < 0.001f
           && fabsf(weight(from, to.next) - weight(to, to.next)) < 0.001f;
}

static void add_segment(WeatherHandoff *path, uint32_t previous, uint32_t next, float from, float to) {
    const float length = fabsf(to - from);
    if (previous != next && length > 0.0f) {
        path->segments[path->count++] = (BlendSegment){previous, next, from, to, length};
        path->length += length;
    }
}

static WeatherHandoff make_handoff(WeatherBlend from, WeatherBlend to, int64_t now) {
    WeatherHandoff path = {.start = now};
    if (from.previous != from.next
        && (to.previous == from.previous || to.previous == from.next)
        && (to.next == from.previous || to.next == from.next)) {
        add_segment(&path, from.previous, from.next, from.fraction, weight(to, from.next));
        return path;
    }

    uint32_t source_preset = from.fraction <= 0.5f ? from.previous : from.next;
    uint32_t target_preset = to.fraction <= 0.5f ? to.previous : to.next;
    // The engine can mix two presets. Use a shared endpoint if possible,
    // otherwise fade through the dominant endpoint of each blend.
    const float shared_previous = weight(to, from.previous);
    const float shared_next = weight(to, from.next);
    if (shared_previous > 0.0f || shared_next > 0.0f) {
        source_preset = shared_previous * (1.0f - from.fraction) >= shared_next * from.fraction
                        ? from.previous : from.next;
        target_preset = source_preset;
    }
    add_segment(&path, from.previous, from.next, from.fraction, source_preset == from.next ? 1.0f : 0.0f);
    add_segment(&path, source_preset, target_preset, 0.0f, 1.0f);
    add_segment(&path, to.previous, to.next, target_preset == to.next ? 1.0f : 0.0f, to.fraction);
    return path;
}

static WeatherBlend handoff_weather(const WeatherHandoff *path, WeatherBlend current, int64_t now) {
    if (!path->count)
        return current;
    float distance = path->length * (float)(now - path->start) / (HANDOFF_MINUTES * MILLIS_PER_MINUTE);
    for (unsigned i = 0; i < path->count; ++i) {
        const BlendSegment *segment = &path->segments[i];
        if (distance <= segment->length || i + 1 == path->count) {
            const float t = fminf(1.0f, distance / segment->length);
            const float smooth = t * t * (3.0f - 2.0f * t);
            return (WeatherBlend){segment->previous, segment->next, segment->from + (segment->to - segment->from) * smooth};
        }
        distance -= segment->length;
    }
    return current;
}

// Shared by live weather, future probes, and handoff endpoints under cache_lock.
static WeatherState state_for_minute(int minute) {
    const unsigned slot = (unsigned)minute % PLANS_CACHED;
    if (minute_cache[slot].key != minute + 1) {
        minute_cache[slot].state = weather_at(&calendar, minute);
        minute_cache[slot].key = minute + 1;
    }
    return minute_cache[slot].state;
}

static WeatherBlend scheduled_weather(WeatherState state, float blend) {
    return normalize((WeatherBlend){indices[state.from], indices[state.to], blend});
}

static void describe_weather(char *text, size_t size, WeatherBlend w);

// Meditation test companion. Allow contiguous accelerated frames only.
// An external jump, scripted weather or a change of ownership still wins.
static int (*clock_recent)(void);
static bool clock_jump(int64_t step) {
    if(step<0 || step>14*MILLIS_PER_MINUTE)return true;
    return step>MAX_CLOCK_STEP && (!clock_recent || !clock_recent());
}
static void apply_handoff(WeatherBlend observed, uint32_t count, int64_t now, WeatherBlend *out, const GameDate *date) {
    if (!valid_blend(observed, count))
        observed = *out;
    const WeatherBlend from = normalize(observed);
    const int64_t step = now - last_game_ms;
    if (!owns_weather || clock_jump(step) || !same_weather(from, normalize(last_weather))) {
        handoff_active = !same_weather(from, *out);
        if (handoff_active) {
            const int64_t end = now + HANDOFF_MINUTES * MILLIS_PER_MINUTE;
            const int minute = (int)(end / MILLIS_PER_MINUTE);
            const WeatherState finish = state_for_minute(minute);
            const float progress = weather_progress(&finish, minute, (int)(end % MILLIS_PER_MINUTE));
            const WeatherBlend target = scheduled_weather(finish, progress);
            handoff = make_handoff(from, target, now);
            char line[384], before[112], after[112];
            describe_weather(before, sizeof(before), from);
            describe_weather(after, sizeof(after), target);
            snprintf(line, sizeof(line), "Weather handoff at %04d-%02d-%02d %02d:%02d: %s -> %s, fade %d game min.\r\n",
                     date->year, date->month + 1, date->day, date->hour, date->minute, before, after, HANDOFF_MINUTES);
            log_line(line);
        }
    }
    if (handoff_active) {
        handoff_active = now - handoff.start < HANDOFF_MINUTES * MILLIS_PER_MINUTE;
        if (handoff_active)
            *out = handoff_weather(&handoff, from, now);
    }
    owns_weather = true;
    last_weather = *out;
    last_game_ms = now;
}

// Mission state supplies context only. Respect explicit native weather
// controls even outside missions and during probes for release transitions.
enum {
    IN_MISSION = 1u, TIMED = 2u, RELEASING = 4u, FORCED = 8u,
    FROZEN = 16u, OVERRIDE = 32u, ATMOSPHERE = 64u, SCRIPT_BLEND = 128u,
    NO_TABLE = 256u, BAD_CLOCK = 512u
};
static unsigned last_control;
static bool control_known, remap_pending;

static unsigned weather_control(void) {
    unsigned flags = 0;
    if (*(const volatile uint8_t *)(title + ON_MISSION)) flags |= IN_MISSION;
    if (*(const volatile int32_t *)(title + OVERTIME_TYPE) >= 0) flags |= TIMED;
    if (*(const volatile uint8_t *)(title + RELEASE_PENDING)) flags |= RELEASING;
    if (*(const volatile int32_t *)(title + FORCED_TYPE) >= 0) flags |= FORCED;
    if (*(const volatile uint8_t *)(title + FREEZE_WEATHER)) flags |= FROZEN;
    if (*(const volatile int32_t *)(title + OVERRIDE_TYPE) >= 0) flags |= OVERRIDE;
    const unsigned char *atmos = *(const unsigned char *const volatile *)(title + ATMOS_PRESETS);
    if (atmos && *(const volatile uint32_t *)(atmos + 4)) flags |= ATMOSPHERE;
    if (*(const volatile int32_t *)(title + SCRIPT_PREVIOUS) >= 0 &&
        *(const volatile int32_t *)(title + SCRIPT_NEXT) >= 0) flags |= SCRIPT_BLEND;
    return flags;
}

static bool native_control(unsigned flags) {
    return (flags & ~(unsigned)IN_MISSION) != 0;
}

static void reason_text(unsigned flags, char *buf, size_t size) {
    static const struct { unsigned bit; const char *name; } reasons[] = {
        {TIMED,"timed"}, {RELEASING,"release"}, {FORCED,"forced"}, {FROZEN,"freeze"},
        {OVERRIDE,"override"}, {ATMOSPHERE,"atmos-preset"}, {SCRIPT_BLEND,"script-blend"},
        {NO_TABLE,"table-unavailable"}, {BAD_CLOCK,"invalid-clock"}
    };
    buf[0] = 0;
    for (unsigned i = 0; i < _countof(reasons); ++i) {
        if (!(flags & reasons[i].bit)) continue;
        const size_t pos = strlen(buf);
        snprintf(buf + pos, size - pos, "%s%s", pos ? "+" : "", reasons[i].name);
    }
    if (!buf[0]) snprintf(buf, size, "%s", flags & IN_MISSION ? "ordinary-mission" : "free-roam");
}

static const char *preset_label(uint32_t index) {
    if (mapped_ok)
        for (int i = 0; i < WEATHER_PRESET_COUNT; ++i)
            if (indices[i] == index) return weather_presets[i];
    return "native";
}

static void describe_weather(char *text, size_t size, WeatherBlend w) {
    w = normalize(w);
    if (w.previous == w.next)
        snprintf(text, size, "%s#%u", preset_label(w.previous), w.previous);
    else
        snprintf(text, size, "%s#%u/%s#%u@%.3f", preset_label(w.previous), w.previous,
                 preset_label(w.next), w.next, w.fraction);
}

// Only live evaluations may change ownership or emit control records.
// Native output here is the evaluator's return, not necessarily the later
// visual result of an atmospheric preset or cutscene.
static void record_control(unsigned flags, WeatherBlend observed, WeatherBlend result,
                           const GameDate *date, bool finished) {
    if (control_known && flags == last_control && !finished) return;
    char before[112], after[112], old[144], reason[144], line[800];
    describe_weather(before, sizeof(before), observed);
    describe_weather(after, sizeof(after), result);
    reason_text(last_control, old, sizeof(old));
    reason_text(flags, reason, sizeof(reason));
    const char *event = !control_known ? "init" : ((flags ^ last_control) & IN_MISSION)
        ? (flags & IN_MISSION ? "enter" : "exit") : finished ? "settled" : "switch";
    snprintf(line, sizeof(line),
             "%04d-%02d-%02d %02d:%02d [control] %s mission=%u owner=%s reason=%s->%s before=%s output=%s fade=%s\r\n",
             date->year, date->month + 1, date->day, date->hour, date->minute, event,
             flags & IN_MISSION, native_control(flags) ? "game" : "mod", control_known ? old : "unknown",
             reason, before, after, native_control(flags) ? "native" : handoff_active ? "35min" : "none");
    log_line(line);
    last_control = flags;
    control_known = true;
}

static void yield_weather(unsigned flags, WeatherBlend observed, WeatherBlend result, const GameDate *date) {
    owns_weather = false;
    handoff_active = false;
    record_control(flags, observed, result, date, false);
}

static void route_weather(int day, WeatherBlend *out, bool current, WeatherBlend observed, const GameDate *date,
                          unsigned flags) {
    if (native_control(flags)) {
        if (current) {
            AcquireSRWLockExclusive(&cache_lock);
            yield_weather(flags, observed, *out, date);
            ReleaseSRWLockExclusive(&cache_lock);
        }
        return;
    }

    const uint32_t count = *(const volatile uint32_t *)(title + TYPE_COUNT);
    const unsigned char *records = *(const unsigned char *const volatile *)(title + TYPE_TABLE);
    AcquireSRWLockExclusive(&cache_lock);
    if (!records || count < WEATHER_PRESET_COUNT || count > TYPE_LIMIT) {
        if (current) yield_weather(flags | NO_TABLE, observed, *out, date);
        ReleaseSRWLockExclusive(&cache_lock);
        return;
    }
    if (records != mapped_table || count != mapped_count) {
        mapped_table = records;
        mapped_count = count;
        mapped_ok = rebuild_indices(records, count);
        if (current) owns_weather = false;
        else if (control_known) {
            // A probe may discover a rebuilt table first. Invalidate the old
            // index interpretation on the next live call, never on the probe.
            remap_pending = true;
        }
    }
    if (!mapped_ok) {
        if (current) yield_weather(flags | NO_TABLE, observed, *out, date);
        ReleaseSRWLockExclusive(&cache_lock);
        return;
    }
    const int minute = day * MINUTES_PER_DAY + date->hour * 60 + date->minute;
    const int ms = date->second * 1000 + date->ms;
    const WeatherState state = state_for_minute(minute);
    const float blend = weather_progress(&state, minute, ms);
    *out = scheduled_weather(state, blend);
    if (current) {
        if (remap_pending) {
            owns_weather = false;
            remap_pending = false;
        }
        const int64_t now = (int64_t)minute * MILLIS_PER_MINUTE + ms;
        const bool mission_edge = control_known && ((flags ^ last_control) & IN_MISSION);
        const bool was_blending = handoff_active;
        // A plain mission boundary can rewrite the live buffer before the
        // evaluator runs. Keep the last displayed blend on that boundary.
        // After explicit control use the game's actual blend, never stale state.
        WeatherBlend source = observed;
        if (mission_edge && owns_weather && now >= last_game_ms && valid_blend(last_weather, count))
            source = last_weather;
        apply_handoff(source, count, now, out, date);
        record_control(flags, observed, *out, date, was_blending && !handoff_active);
    }
    ReleaseSRWLockExclusive(&cache_lock);

    const LONG log_key = state.start * 2 + (blend >= 1.0f);
    if (current && last_log_key != log_key && InterlockedExchange(&last_log_key, log_key) != log_key) {
        char line[320];
        const int remaining = state.deadline - minute;
        snprintf(line, sizeof(line),
                 "%04d-%02d-%02d %02d:%02d [%s] %s -> %s, fade %u min (%.3f), age %d min, cap in %d min.\r\n",
                 date->year, date->month + 1, date->day, date->hour, date->minute,
                 state.reason == LIMIT_CHANGE ? "limit" : state.reason == RANDOM_CHANGE ? "random" : "initial",
                 weather_presets[state.from], weather_presets[state.to], (unsigned)state.duration, blend,
                 minute - state.since, remaining);
        log_line(line);
    }
}

static uint64_t evaluate(GameDate *probe, SeasonDay *season, WeatherBlend *out) {
    // The live caller supplies a clock adjusted by weather offsets. Sample the
    // physical game calendar there and use the passed date for other probes.
    const bool current = (const unsigned char *)__builtin_return_address(0) == title + LIVE_EVAL_RETURN
                         && (unsigned char *)out == title + LIVE_WEATHER;
    // The live caller passes its current weather as the output buffer. Retain
    // it before the original evaluator writes the unmodified forecast there.
    const WeatherBlend observed = current ? *out : (WeatherBlend){0};
    GameDate date = {0};
    if (probe)
        memcpy(&date, current ? (const void *)(title + CLOCK) : (const void *)probe, sizeof(date));
    const uint64_t value = original(probe, season, out);
    const int day = calendar_day(date.year, date.month, date.day);
    if (!out || (!probe && !current)) return value;
    const bool valid_clock = day >= 0 && (unsigned)date.hour < 24 && (unsigned)date.minute < 60
                             && (unsigned)date.second < 60 && (unsigned)date.ms < 1000;
    unsigned flags = weather_control();
    if (!valid_clock) flags |= BAD_CLOCK;
    route_weather(day, out, current, observed, &date, flags);
    return value;
}

static bool expected_title(void) {
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)title;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 4096)
        return false;
    const IMAGE_NT_HEADERS64 *pe = (const IMAGE_NT_HEADERS64 *)(title + dos->e_lfanew);
    return pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.TimeDateStamp == 0x6af783d4
           && pe->OptionalHeader.SizeOfImage == 0x0b06d000
           && !memcmp(title + EVAL_AT_DATE, entry_bytes, sizeof(entry_bytes));
}

static unsigned char *allocate_thunk(const unsigned char *site) {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const uintptr_t base = (uintptr_t)site;
    const uintptr_t gran = info.dwAllocationGranularity;
    const uintptr_t reach = 0x70000000;
    uintptr_t cursor = (base - reach + gran - 1) & ~(gran - 1);
    while (cursor < base + reach) {
        MEMORY_BASIC_INFORMATION region;
        if (!VirtualQuery((const void *)cursor, &region, sizeof(region)))
            return NULL;
        const uintptr_t end = (uintptr_t)region.BaseAddress + region.RegionSize;
        if (region.State == MEM_FREE && end - cursor >= info.dwPageSize) {
            unsigned char *stub = VirtualAlloc((void *)cursor, info.dwPageSize,
                                              MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (stub)
                return stub;
        }
        cursor = (end + gran - 1) & ~(gran - 1);
    }
    return NULL;
}

static void absolute_jump(unsigned char *code, uintptr_t target) {
    const unsigned char op[] = {0xff, 0x25, 0, 0, 0, 0};
    memcpy(code, op, sizeof(op));
    memcpy(code + sizeof(op), &target, sizeof(target));
}

static bool install_evaluator(void) {
    unsigned char *site = title + EVAL_AT_DATE;
    unsigned char *stub = allocate_thunk(site);
    if (!stub)
        return false;
    absolute_jump(stub, (uintptr_t)&evaluate);
    unsigned char *trampoline = stub + 32;
    memcpy(trampoline, entry_bytes, sizeof(entry_bytes));
    absolute_jump(trampoline + sizeof(entry_bytes), (uintptr_t)(site + sizeof(entry_bytes)));
    DWORD protection;
    if (!VirtualProtect(stub, 64, PAGE_EXECUTE_READ, &protection)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    unsigned char patch[sizeof(entry_bytes)] = {0xe9, 0, 0, 0, 0, 0x90, 0x90};
    const int32_t distance = (int32_t)((intptr_t)stub - (intptr_t)(site + 5));
    memcpy(patch + 1, &distance, sizeof(distance));
    original = (EvaluateWeather)trampoline;
    if (!VirtualProtect(site, sizeof(patch), PAGE_EXECUTE_READWRITE, &protection)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    memcpy(site, patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(patch));
    DWORD restored;
    VirtualProtect(site, sizeof(patch), protection, &restored);
    return true;
}

static DWORD WINAPI initialize(void *unused) {
    (void)unused;
    wchar_t directory[PATH_LENGTH], config[PATH_LENGTH];
    if (!supplied_game_directory(directory) || wcslen(directory) > PATH_LENGTH - 32)
        return 0;
    HMODULE meditation=GetModuleHandleW(L"Meditation.dll");
    if(meditation)clock_recent=(int (*)(void))(void*)GetProcAddress(meditation,"MeditationClockRecent");
    profile_file(config, directory, L"random-weather.ini");
    if (GetFileAttributesW(config) == INVALID_FILE_ATTRIBUTES
        || GetPrivateProfileIntW(L"Weather", L"Enabled", 0, config) != 1)
        return 0;
    profile_file(log_path, directory, L"random-weather.log");
    if (!load_settings(directory, config)) {
        log_line("Invalid random-weather.ini settings or unavailable seed file. Native scheduler kept.\r\n");
        return 0;
    }
    if (!weather_build_calendar(&calendar, &rules)) {
        log_line("Invalid weather limit or no eligible category after exclusion. Native scheduler kept.\r\n");
        return 0;
    }
    for (int attempt = 0; attempt < 2400; ++attempt) {
        title = (unsigned char *)GetModuleHandleW(game_image);
        if (title)
            break;
        Sleep(25);
    }
    if (!title || !expected_title() || *(const volatile uint32_t *)(title + TYPE_COUNT) != 0) {
        log_line("The expected game image was late, incompatible, or already hooked. Native scheduler kept.\r\n");
        return 0;
    }

    if (install_evaluator()) {
        char line[192];
        snprintf(line, sizeof(line),
                 "Random Weather: GTA VI 1.0.2.1 native forecast hooked (A/B, daily=%u%%, window=%u-%uh, by=%s, mission-aware, smooth handoff).\r\n",
                 rules.change_percent, rules.force_window_start_hours, rules.max_hours,
                 rules.limit_by_category ? "category" : "preset");
        log_line(line);
        snprintf(line, sizeof(line), "Extreme weather cooldown active from game day %u (hurricane %ud, tropical storm %ud, shared).\r\n",
                 rules.cooldown_from_day, rules.hurricane_days, rules.tropical_days);
        log_line(line);
    } else
        log_line("Could not install weather evaluator. Native scheduler kept.\r\n");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(NULL, 0, initialize, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
    }
    return TRUE;
}
