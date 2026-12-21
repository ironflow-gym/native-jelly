/* Test package only. Look up even the original SDL2 audio APIs at runtime:
 * a vendor build without audio exports must still launch. */
#include <SDL2/SDL_audio.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct probe_cursor { unsigned frame; };
static void probe_fill(void *opaque, Uint8 *dst, int bytes) {
    struct probe_cursor *cursor = opaque;
    static const unsigned periods[] = { 120, 96, 80 };
    memset(dst, 0, bytes);
    Sint16 *out = (Sint16 *)dst;
    for (int i = 0; i + 3 < bytes && cursor->frame < 43200; i += 4) {
        unsigned frame = cursor->frame++;
        int t = frame % 14400;
        int period = periods[frame / 14400];
        int x = t % period;
        int triangle = 4 * (x < period / 2 ? x : period - x) - period;
        int gain = t < 480 ? t : t < 12000 ? 480 : t < 12480 ? 12480 - t : 0;
        Sint16 sample = (Sint16)(triangle * gain * 4 / period);
        *out++ = sample;
        *out++ = sample;
    }
}

static void *probe_run(void *unused) {
    (void)unused;
#define RESOLVE(name) __typeof__(&SDL_##name) fn_##name = dlsym(RTLD_DEFAULT, "SDL_" #name); \
    if (!fn_##name) { fprintf(stderr, "theme probe missing SDL_" #name "\n"); return NULL; }
    RESOLVE(AudioInit)
    RESOLVE(AudioQuit)
    RESOLVE(OpenAudioDevice)
    RESOLVE(CloseAudioDevice)
    RESOLVE(PauseAudioDevice)
    RESOLVE(GetCurrentAudioDriver)
    RESOLVE(GetError)
#undef RESOLVE
    if (fn_AudioInit(NULL) != 0) {
        fprintf(stderr, "theme probe init failed: %s\n", fn_GetError());
        return NULL;
    }
    struct probe_cursor cursor = {0};
    SDL_AudioSpec spec = { .freq = 48000, .format = AUDIO_S16SYS, .channels = 2,
        .samples = 1024, .callback = probe_fill, .userdata = &cursor };
    SDL_AudioDeviceID device = fn_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (device) {
        fn_PauseAudioDevice(device, 0);
        usleep(1200000);
        fn_CloseAudioDevice(device);
        const char *driver = fn_GetCurrentAudioDriver();
        fprintf(stderr, "theme probe driver=%s frames=%u\n", driver ? driver : "unknown", cursor.frame);
    } else {
        fprintf(stderr, "theme probe open failed: %s\n", fn_GetError());
    }
    fn_AudioQuit();
    return NULL;
}

/* Both entry points run on the UI thread. Only join during final SDL teardown. */
static pthread_t probe_thread;
static int probe_started;
void nj_probe_start(void) {
    if (!probe_started && !pthread_create(&probe_thread, NULL, probe_run, NULL))
        probe_started = 1;
}
void nj_probe_finish(void) {
    if (probe_started) {
        pthread_join(probe_thread, NULL);
        probe_started = 0;
    }
}
