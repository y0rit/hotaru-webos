/* media/pulse.c - PCM playback through PulseAudio for the webOS 4 chips whose NDL audio crashes (see pulse.h). */
#include "pulse.h"

#include <string.h>

/* the chips whose NDL audio open crashes the app: ss4s checks /dev/rtkmem on these two (issue #29) */
bool pulse_chip_wants(const char *chip) { return chip && (!strcmp(chip, "k3lp") || !strcmp(chip, "k5lp")); }

#ifdef HOTARU_HAVE_PULSE

#include <dlfcn.h>
#include <pulse/simple.h>
#include <stdint.h>
#include <stdio.h>

#include "../log.h"

/* the SONAME: a TV has no unversioned dev symlink to open */
#define PULSE_LIBRARY   "libpulse-simple.so.0"
#define PULSE_TARGET_MS 60

static struct {
    void *lib;
    pa_simple *(*new_)(const char *, const char *, pa_stream_direction_t, const char *, const char *,
                       const pa_sample_spec *, const pa_channel_map *, const pa_buffer_attr *, int *);
    void (*free_)(pa_simple *);
    int (*write)(pa_simple *, const void *, size_t, int *);
    pa_usec_t (*latency)(pa_simple *, int *);
    const char *(*strerror)(int); /* in libpulse.so.0, found through libpulse-simple's dependencies */
} g_pa;

static pa_simple *g_dev;
static char g_error[160];

static bool pulse_load(void) {
    if (g_pa.lib) return true;
    void *lib = dlopen(PULSE_LIBRARY, RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        snprintf(g_error, sizeof(g_error), "%s did not open: %s", PULSE_LIBRARY, dlerror());
        return false;
    }
    *(void **)(&g_pa.new_) = dlsym(lib, "pa_simple_new");
    *(void **)(&g_pa.free_) = dlsym(lib, "pa_simple_free");
    *(void **)(&g_pa.write) = dlsym(lib, "pa_simple_write");
    *(void **)(&g_pa.latency) = dlsym(lib, "pa_simple_get_latency");
    *(void **)(&g_pa.strerror) = dlsym(lib, "pa_strerror");
    if (!g_pa.new_ || !g_pa.free_ || !g_pa.write) {
        snprintf(g_error, sizeof(g_error), "%s has no pa_simple_new/free/write", PULSE_LIBRARY);
        dlclose(lib);
        memset(&g_pa, 0, sizeof(g_pa));
        return false;
    }
    g_pa.lib = lib;
    return true;
}

static void set_error(const char *what, int err) {
    snprintf(g_error, sizeof(g_error), "%s: %s (%d)", what, g_pa.strerror ? g_pa.strerror(err) : "error", err);
}

bool pulse_open(int channels, int hz) {
    if (g_dev) return true;
    if (!pulse_load()) return false;
    pa_sample_spec spec = { .format = PA_SAMPLE_S16LE, .rate = (uint32_t)hz, .channels = (uint8_t)channels };
    uint32_t target = (uint32_t)(hz / 1000 * PULSE_TARGET_MS * channels * (int)sizeof(int16_t));
    pa_buffer_attr attr = { .maxlength = (uint32_t)-1,
                            .tlength = target,
                            .prebuf = (uint32_t)-1,
                            .minreq = (uint32_t)-1,
                            .fragsize = (uint32_t)-1 };
    int err = 0;
    /* a NULL channel map is the server's default for the channel count: left/right for stereo */
    g_dev = g_pa.new_(NULL, "Hotaru", PA_STREAM_PLAYBACK, NULL, "Remote Play", &spec, NULL, &attr, &err);
    if (!g_dev) {
        set_error("pa_simple_new", err);
        return false;
    }
    log_msg("pulse: playback open, S16LE %d Hz, %d channel(s), target %d ms", hz, channels, PULSE_TARGET_MS);
    return true;
}

void pulse_close(void) {
    if (!g_dev) return;
    g_pa.free_(g_dev);
    g_dev = NULL;
    log_msg("pulse: playback closed");
}

bool pulse_write(const void *buf, size_t size) {
    int err = 0;
    if (!g_dev) return false;
    if (g_pa.write(g_dev, buf, size, &err) < 0) {
        set_error("pa_simple_write", err);
        return false;
    }
    return true;
}

int pulse_latency_ms(void) {
    int err = 0;
    if (!g_dev || !g_pa.latency) return -1;
    pa_usec_t us = g_pa.latency(g_dev, &err);
    return us == (pa_usec_t)-1 ? -1 : (int)(us / 1000);
}

const char *pulse_error(void) { return g_error[0] ? g_error : "no error"; }

#else /* !HOTARU_HAVE_PULSE: host tests and the simulator have no PulseAudio */

bool pulse_open(int channels, int hz) {
    (void)channels;
    (void)hz;
    return false;
}
void pulse_close(void) {}
bool pulse_write(const void *buf, size_t size) {
    (void)buf;
    (void)size;
    return false;
}
int pulse_latency_ms(void) { return -1; }
const char *pulse_error(void) { return "no PulseAudio in this build"; }

#endif /* HOTARU_HAVE_PULSE */
