/* media/pulse.h - the sound of a webOS 4 TV whose NDL audio crashes, played through PulseAudio.
 *
 * On a k3lp or k5lp chip, NDL_DirectAudioOpen() kills the app inside LG's libkadaptor (issue #29): new_flow cannot
 * get its buffer and delete_flow then cleans up a half-built flow. The NDL video plane works on those TVs, so
 * media/ndl.c keeps it and sends the PCM here instead. ss4s does the same thing for its webos4 module: it turns NDL
 * audio off on some chips and plays the sound through another backend.
 *
 * The library is opened at run time (libpulse-simple.so.0), as media/ndl.c opens NDL: the app does not link against
 * it, and a TV without it gets a clear "no sound" instead of a loader error. The stream is S16LE, 48 kHz, stereo,
 * with a 60 ms target buffer.
 */
#ifndef HOTARU_PULSE_H
#define HOTARU_PULSE_H

#include <stdbool.h>
#include <stddef.h>

/* true when a TV with this chip (tv_chip(): "k5lp", "?") must not open NDL audio and plays through PulseAudio */
bool pulse_chip_wants(const char *chip);

/* open the playback stream; false (with the reason in pulse_error()) when the library or the server is missing */
bool pulse_open(int channels, int hz);
void pulse_close(void);

/* write PCM; blocks while the server's buffer is full. false on an error */
bool pulse_write(const void *buf, size_t size);

/* how much sound is queued ahead of the speaker, in ms; -1 when unknown */
int pulse_latency_ms(void);

/* the last error, for the log */
const char *pulse_error(void);

#endif
