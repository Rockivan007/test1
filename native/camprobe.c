#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

/* Sunbird native ABI v1. Keep this layout in sync with
 * sunbird-tools/sunbird crates/runtime/src/native.rs. */
typedef void (*Reply)(void *slot, const uint8_t *bytes, size_t len);
typedef void (*LogFn)(uintptr_t, uint32_t, const uint8_t *, size_t);
typedef int  (*HookFn)(uintptr_t, void *, void *, void **);
typedef int  (*UnhookFn)(uintptr_t, void *);
typedef int  (*QueryFn)(uintptr_t, const uint8_t *, size_t, Reply, void *);
typedef int  (*ObserveDrawFn)(uintptr_t, void (*)(uintptr_t, int));
typedef void (*RedrawFn)(uintptr_t);
typedef const void *(*IndexFn)(uintptr_t);
typedef int  (*CachedFn)(uintptr_t, const uint8_t *, size_t, Reply, void *);
typedef int  (*CacheFn)(uintptr_t, const uint8_t *, size_t, const uint8_t *, size_t);
typedef int  (*KeepFramesFn)(uintptr_t, int);
typedef void (*PresentAgainFn)(uintptr_t, int);
typedef int  (*BackdropFn)(uintptr_t, int, const uint8_t *, size_t);

typedef struct {
    uint32_t version;
    uintptr_t context;
    LogFn log;
    HookFn hook;
    UnhookFn unhook;
    QueryFn query;
    ObserveDrawFn observe_draw;
    RedrawFn redraw;
    IndexFn index;
    CachedFn cached;
    CacheFn cache;
    KeepFramesFn keep_frames;
    PresentAgainFn present_again;
    BackdropFn backdrop;
} SunbirdApi;

typedef struct {
    uintptr_t slot;
    uintptr_t ptr;
    size_t len;
} StrSlot;

typedef struct {
    uint32_t version;
    uintptr_t base;
    const uintptr_t (*functions)[2];
    size_t functions_len;
    const uint64_t *calls;
    size_t calls_len;
    const uint64_t *addrs;
    size_t addrs_len;
    const StrSlot *strs;
    size_t strs_len;
} SharedParts;

static SunbirdApi g_api;
static pthread_t g_worker;
static int g_worker_started = 0;
static atomic_int g_stopping = 0;
static atomic_int g_scan_done = 0;
static atomic_int g_scan_ok = 0;

static void log_text(uint32_t level, const char *text) {
    if (g_api.log && text) g_api.log(g_api.context, level, (const uint8_t *)text, strlen(text));
}

static int contains_ci(const char *haystack, size_t hay_len, const char *needle) {
    size_t n = strlen(needle);
    if (n == 0 || hay_len < n) return 0;
    for (size_t i = 0; i + n <= hay_len; ++i)
        if (strncasecmp(haystack + i, needle, n) == 0) return 1;
    return 0;
}

static size_t lower_bound_target(const SharedParts *p, uint32_t target) {
    size_t lo = 0, hi = p->addrs_len;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t got = (uint32_t)(p->addrs[mid] >> 32);
        if (got < target) lo = mid + 1; else hi = mid;
    }
    return lo;
}

static size_t function_for_site(const SharedParts *p, uintptr_t site) {
    size_t lo = 0, hi = p->functions_len;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (p->functions[mid][0] <= site) lo = mid + 1; else hi = mid;
    }
    if (lo == 0) return SIZE_MAX;
    size_t idx = lo - 1;
    return site < p->functions[idx][1] ? idx : SIZE_MAX;
}

static void print_candidate(const SharedParts *p, const StrSlot *s, const char *label) {
    if (s->ptr < p->base || s->len == 0 || s->len > 4096) return;
    uint64_t off64 = (uint64_t)(s->ptr - p->base);
    if (off64 > UINT32_MAX) return;
    uint32_t off = (uint32_t)off64;
    uint32_t first = off > 512 ? off - 512 : 0;
    size_t at = lower_bound_target(p, first);
    char line[1024];
    snprintf(line, sizeof(line), "CamQuality Probe: string [%s] '%.*s' @ +0x%zx", label,
             (int)(s->len > 120 ? 120 : s->len), (const char *)s->ptr, (size_t)off);
    log_text(2, line);

    size_t emitted = 0;
    for (; at < p->addrs_len; ++at) {
        uint64_t packed = p->addrs[at];
        uint32_t target = (uint32_t)(packed >> 32);
        if (target > off) break;
        if (target < first) continue;
        uint32_t site_off = (uint32_t)packed;
        uintptr_t site = p->base + (uintptr_t)site_off;
        size_t fi = function_for_site(p, site);
        if (fi == SIZE_MAX) continue;
        uintptr_t fn = p->functions[fi][0];
        int duplicate = 0;
        for (size_t j = at; j > 0 && j + 24 > at; --j) {
            uint64_t prev = p->addrs[j - 1];
            if ((uint32_t)(prev >> 32) < first) break;
            uintptr_t prev_site = p->base + (uintptr_t)(uint32_t)prev;
            size_t prev_fi = function_for_site(p, prev_site);
            if (prev_fi == fi) { duplicate = 1; break; }
        }
        if (duplicate) continue;
        snprintf(line, sizeof(line), "CamQuality Probe:   ref site +0x%zx -> function +0x%zx (size 0x%zx)",
                 (size_t)site_off, (size_t)(fn - p->base),
                 (size_t)(p->functions[fi][1] - fn));
        log_text(2, line);
        if (++emitted >= 6) break;
    }
    if (!emitted) log_text(2, "CamQuality Probe:   no direct code references in the indexed Phoenix executable");
}

static void run_scan(void) {
    static const char *terms[] = {
        "getUserMedia", "mediaDevices", "VideoStreamEncoder", "VideoEncoder",
        "VideoTrack", "VideoSource", "VideoCapturer", "maxFrameRate",
        "maxFramerate", "frameRate", "frame_rate", "framerate", "bitrate",
        "adaptFrame", "resolution", "camera", "webcam", "capture", "webrtc",
        "RTCVideo", "VideoAdapter", "videoConstraints", "video constraints"
    };
    if (!g_api.index) {
        log_text(0, "CamQuality Probe: Sunbird API has no index() function");
        return;
    }
    const SharedParts *p = (const SharedParts *)g_api.index(g_api.context);
    if (!p) {
        log_text(0, "CamQuality Probe: Phoenix code index is unavailable");
        return;
    }
    if (p->version != 1 || !p->strs || !p->addrs || !p->functions) {
        log_text(0, "CamQuality Probe: unsupported or incomplete Phoenix code index");
        return;
    }
    char line[512];
    snprintf(line, sizeof(line), "CamQuality Probe: indexed Phoenix executable at 0x%zx; %zu functions, %zu strings, %zu address refs",
             (size_t)p->base, p->functions_len, p->strs_len, p->addrs_len);
    log_text(2, line);

    size_t printed = 0;
    for (size_t i = 0; i < p->strs_len && !atomic_load(&g_stopping); ++i) {
        const StrSlot *s = &p->strs[i];
        if (!s->ptr || s->len == 0 || s->len > 4096) continue;
        const char *str = (const char *)s->ptr;
        for (size_t t = 0; t < sizeof(terms) / sizeof(terms[0]); ++t) {
            if (contains_ci(str, s->len, terms[t])) {
                print_candidate(p, s, terms[t]);
                ++printed;
                break;
            }
        }
        if (printed >= 140) break;
    }
    snprintf(line, sizeof(line), "CamQuality Probe: scan finished; %zu candidate strings printed. No hook was installed.", printed);
    log_text(2, line);
    atomic_store(&g_scan_ok, 1);
}

static void *worker_main(void *unused) {
    (void)unused;
    run_scan();
    atomic_store(&g_scan_done, 1);
    return NULL;
}

__attribute__((visibility("default"))) int sunbird_native_init(const SunbirdApi *api) {
    if (!api || api->version != 1 || !api->log || !api->index) return 10;
    g_api = *api;
    atomic_store(&g_stopping, 0);
    atomic_store(&g_scan_done, 0);
    atomic_store(&g_scan_ok, 0);
    if (pthread_create(&g_worker, NULL, worker_main, NULL) != 0) {
        log_text(0, "CamQuality Probe: failed to create scanner thread");
        return 11;
    }
    g_worker_started = 1;
    log_text(2, "CamQuality Probe: native scanner started. It only inspects Phoenix code; it does not modify camera quality.");
    return 0;
}

__attribute__((visibility("default"))) void sunbird_native_unload(void) {
    atomic_store(&g_stopping, 1);
    if (g_worker_started) {
        pthread_join(g_worker, NULL);
        g_worker_started = 0;
    }
}

__attribute__((visibility("default"))) void status(const uint8_t *arg, size_t len, Reply reply, void *slot) {
    (void)arg; (void)len;
    const char *msg = atomic_load(&g_scan_done)
        ? (atomic_load(&g_scan_ok) ? "Phoenix scan complete; inspect Sunbird logs." : "Phoenix scan failed; inspect Sunbird logs.")
        : "Phoenix scan is running; inspect Sunbird logs shortly.";
    if (reply) reply(slot, (const uint8_t *)msg, strlen(msg));
}
