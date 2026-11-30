# Library API

Public API of libpops, as declared in [`include/pops.h`](../include/pops.h).
The API is C99, integer-only and 32-bit fixed-point: gains and multipliers
are Q16 values, where 1.0 is exactly 65536, and frequencies are plain Hz.

This page reorganizes the API material that used to live in the README. The
sections below follow the header order: context lifetime, rendering, transport
and tempo, panel state, note triggering, mix controls, pattern views,
user-defined patterns, synthesis tweaks and effects.

## Quick start

```c
#include <pops.h>

void quick_start(void)
{
    pops_context ctx = pops_create_context(44100);
    if (ctx == NULL) {
        return; /* out of memory */
    }

    int16_t buffer[128 * 2];
    pops_process(ctx, buffer, 128);      /* from the audio ISR */

    pops_destroy_context(ctx);
}
```

`pops_context` is an opaque handle. The library renders a single stereo mix
into a caller-supplied buffer; it does no I/O and no floating point. Memory is
allocated only when a context is created (the context itself plus the shared
sine table, built once per process).

## Build variants

| Macro | Effect |
|---|---|
| `LIBPOPS_EXTRA` | Adds the 20 user-pattern slots, the pattern-source switch and the synthesis tweaks. This is the default build. |
| `LIBPOPS_FX_REVERB` | Compiles the optional stereo send reverb. Without it the reverb API stays available but the effect is bypassed. |

A build without `LIBPOPS_EXTRA` is the preset-only library: the 20 factory
rhythms and nothing else.

## Constants and types

### Library version

```c
#define POPS_VERSION_MAJOR 0
#define POPS_VERSION_MINOR 7
#define POPS_VERSION_PATCH 1
#define POPS_VERSION_NUMBER \
    ((POPS_VERSION_MAJOR << 16) | (POPS_VERSION_MINOR << 8) | POPS_VERSION_PATCH)
uint32_t pops_version_number(void);
```

`pops_version_number()` reports the version of the compiled library, so a host
can compare it with the header's `POPS_VERSION_NUMBER` to detect a mismatched
build.

### Sample rate

```c
#define POPS_DEFAULT_SAMPLE_RATE 44100u
```

Used when the caller passes 0 to `pops_create_context()` or
`pops_set_sample_rate()`.

### Instruments

The 15 voices, in voice-slot order:

```c
typedef enum {
    POPS_INSTR_BASS = 0,
    POPS_INSTR_SNARE_1,
    POPS_INSTR_SNARE_2,
    POPS_INSTR_SMALL_BONGO,
    POPS_INSTR_LARGE_BONGO,
    POPS_INSTR_CONGA,
    POPS_INSTR_COWBELL,
    POPS_INSTR_CLAVES,
    POPS_INSTR_HIHAT,
    POPS_INSTR_RIMSHOT,
    POPS_INSTR_CYMBAL_1,
    POPS_INSTR_CYMBAL_2,
    POPS_INSTR_TAMBOURINE,
    POPS_INSTR_GUIRO,
    POPS_INSTR_QUIJADA,
    POPS_INSTR_COUNT = 15
} pops_instr;
```

### Factory rhythms

The 20 factory rhythms: 10 panel buttons x 2 banks.

```c
typedef enum {
    POPS_RHYTHM_WALTZ = 0,
    POPS_RHYTHM_SAMBA,
    POPS_RHYTHM_MAMBO,
    POPS_RHYTHM_RUMBA,
    POPS_RHYTHM_TANGO,
    POPS_RHYTHM_BOSSANOVA,
    POPS_RHYTHM_ROCK_1,
    POPS_RHYTHM_ROCK_3,
    POPS_RHYTHM_MARCH_2_4,
    POPS_RHYTHM_SWING,
    POPS_RHYTHM_JAZZ_WALTZ,
    POPS_RHYTHM_MERINGUE,
    POPS_RHYTHM_CHA_CHA,
    POPS_RHYTHM_BEGUINE,
    POPS_RHYTHM_HABANERA,
    POPS_RHYTHM_SLOW_ROCK,
    POPS_RHYTHM_ROCK_2,
    POPS_RHYTHM_ROCK_4,
    POPS_RHYTHM_MARCH_6_8,
    POPS_RHYTHM_LATIN_SWING,
    POPS_RHYTHM_COUNT = 20
} pops_rhythm;
```

The two banks are:

```c
typedef enum {
    POPS_BANK_A = 0,
    POPS_BANK_B = 1
} pops_bank;
```

The factory patterns themselves are documented in [rhythms](rhythms.md).

### Time signatures

```c
typedef enum {
    POPS_TIMESIG_NONE = -1,
    POPS_TIMESIG_4_4 = 0,
    POPS_TIMESIG_2_4 = 1,
    POPS_TIMESIG_3_4 = 2,
    POPS_TIMESIG_5_4T = 3,
    POPS_TIMESIG_6_8T = 4,
    POPS_TIMESIG_7_4 = 5,
    POPS_TIMESIG_COUNT = 6
} pops_timesig;
```

A signature names the hole pattern of the grid - which columns are skipped -
and with it the grid the pattern plays on. A pattern never carries a
step-enable mask of its own; the library derives it from the signature.

- `POPS_TIMESIG_4_4` is zero, so a pattern that is only zeroed is a straight
  64-column loop.
- `POPS_TIMESIG_2_4` and `POPS_TIMESIG_6_8T` share the compound mask; the name
  only records the rhythm's panel label.
- The `T` of `POPS_TIMESIG_5_4T` and `POPS_TIMESIG_6_8T` says the signature
  plays on the compound grid.
- `POPS_TIMESIG_NONE` is the absence of a signature, not a valid input.

```c
uint64_t pops_timesig_enable_mask(pops_timesig timesig);
pops_timesig pops_timesig_of_mask(uint64_t mask);
```

`pops_timesig_enable_mask()` returns the 64-bit step-enable mask of a
signature; a disabled column takes no time. `pops_timesig_of_mask()` returns
the signature a mask belongs to, or `POPS_TIMESIG_NONE`. The compound mask
names the 2/4.

### Pattern view

```c
#define POPS_PATTERN_COLUMNS 64u

struct pops_pattern_view {
    uint16_t notes[POPS_PATTERN_COLUMNS];
    uint64_t enable;
    uint8_t compound;
    pops_timesig timesig;
};
```

The view is the complete grid of the cycle, ready to print and to play:

- `notes` is 64 columns of 16-bit instrument masks: bit n is set when
  instrument n (in `pops_instr` order) plays in that column, so bit 0 is the
  Bass Drum. It holds every voice of the pattern, the rhythm's own
  instruments and the shared Tambourine/Guiro/Quijada layer (bits 12..14)
  already merged in. Bit 15 is the accent flag of a user-pattern column; it is
  clear for the factory rhythms.
- `enable` is a 64-bit mask, one bit per column. Disabled columns take no
  time. For a selection of rhythms it is the AND of the masks.
- `compound` says the pattern plays on the compound grid, where a beat holds
  six columns instead of eight. It follows the masks of the patterns that are
  combined, not the combined mask.
- `timesig` is the signature of the pattern, or `POPS_TIMESIG_NONE` when the
  combined patterns carry different signatures.

`POPS_PATTERN_COLUMNS` is 64: every grid is this long.

### Panel state snapshot

```c
struct pops_panel_state {
    pops_bank bank;
    uint16_t buttons;
    pops_bank pending_bank;
    uint16_t pending_buttons;
    bool pending;
    bool running;
    uint8_t column;
    uint32_t flash_count;
};
```

- `bank` and `buttons` are the selection last applied. `buttons` is the
  ten-button mask (bits 10..15 are always clear), retained across
  `pops_stop_rhythms()`.
- `pending_*` describe a selection made with `POPS_APPLY_NEXT_CYCLE` and not
  yet applied; meaningful only when `pending` is true.
- `running` is true while the transport runs, the same value
  `pops_rhythm_running()` reports.
- `column` is the current grid column, 0..63.
- `flash_count` is a monotonic lamp-flash counter. It advances on three grid
  points: the first beat after the transport starts, the first enabled column
  at or after column 31, and the cycle wrap. It is not reset by
  `pops_stop_rhythms()`; only `pops_reset()` zeroes it again.

The host drives the two pilot/tempo lamps from this snapshot: light the lamp
for `bank` while stopped; while running, pulse that lamp whenever
`flash_count` changes. The host owns the visible pulse length.

### Schedule flags

```c
#define POPS_APPLY_NOW 0x0000u
#define POPS_APPLY_NEXT_CYCLE 0x8000u
```

OR-ed into the button mask of `pops_select_rhythm()`. `POPS_APPLY_NOW` is
zero, so the plain button mask means "apply now".

## Context lifecycle

```c
pops_context pops_create_context(uint32_t sample_rate);
void pops_destroy_context(pops_context ctx);
void pops_set_sample_rate(pops_context ctx, uint32_t sample_rate);
void pops_reset(pops_context ctx);
```

`pops_create_context()` allocates and initializes a context; a sample rate of
0 selects `POPS_DEFAULT_SAMPLE_RATE`. Returns NULL when allocation fails. The
caller owns the context and releases it with `pops_destroy_context()` exactly
once.

`pops_set_sample_rate()` re-initializes every voice, because the biquad
coefficients depend on the rate. The envelopes and filter state of any
sounding voice are lost.

`pops_reset()` resets the voices, the sequencer and the mix controls to their
defaults, keeping the sample rate. In an extended build the user-pattern slots
are preserved, but the pattern source is reset to the factory rhythms.

## Rendering

```c
void pops_process(pops_context ctx, int16_t *stereo_out, size_t frames);
```

Renders `frames` stereo interleaved frames into `stereo_out`, which must have
room for `2 * frames` `int16_t` values. The buffer is cleared in bounded
chunks, so any `frames` value is safe on a 32-bit target as long as the buffer
is really that large.

Call it from the audio ISR or audio callback. See [Thread safety](#thread-safety).

## Transport and rhythm selection

```c
void pops_select_rhythm(pops_context ctx, pops_bank bank, uint16_t buttons);
void pops_stop_rhythms(pops_context ctx);
bool pops_rhythm_running(const void *ctx);
```

Rhythm selection mirrors the panel: a bank A/B switch and a 10-bit mask of the
pressed rhythm buttons. A selection applies immediately by default; OR
`POPS_APPLY_NEXT_CYCLE` into the mask to defer it to the next pattern cycle.

`buttons` is a mask of the ten physical rhythm buttons: bit k is button k
(0..9); bits 10..14 are ignored. Several buttons in the same bank are OR-ed
together, so a selection can never mix bank A and bank B.

- With `POPS_APPLY_NOW` the selection takes effect at the current playhead
  position, without restarting the pattern, and cancels any pending change.
- With `POPS_APPLY_NEXT_CYCLE` the current cycle finishes with the old
  selection; the new selection is applied when the last enabled column wraps
  to the first, and starts from its first enabled column. A later
  `POPS_APPLY_NEXT_CYCLE` call replaces an earlier pending selection.

A button mask of 0 means no button is pressed: the main rhythm instruments
fall silent and the fixed Tambourine/Guiro/Quijada layer continues. With
either flag, a call starts the sequencer if it was stopped, and a selection
made while it is stopped takes effect immediately.

`pops_stop_rhythms()` stops the sequencer immediately (the panel's Stop
switch): silence, reset the playhead and cancel any pending change. It is
distinct from selecting no rhythm buttons, which keeps the percussion layer
running. The last bank/button selection is retained for
`pops_get_panel_state()`.

`pops_rhythm_running()` returns true while the transport is running, including
the no-button case where only the fixed percussion layer plays. It returns
false after `pops_stop_rhythms()` and before the first `pops_select_rhythm()`.
A null context returns false.

```c
/* Bank A, Waltz + Samba buttons latched, applied now. */
pops_select_rhythm(ctx, POPS_BANK_A,
    pops_rhythm_button_bit(POPS_RHYTHM_WALTZ) |
    pops_rhythm_button_bit(POPS_RHYTHM_SAMBA));

/* Switch to bank B button 0 (Jazz Waltz) at the next cycle. */
pops_select_rhythm(ctx, pops_rhythm_bank(POPS_RHYTHM_JAZZ_WALTZ),
    pops_rhythm_button_bit(POPS_RHYTHM_JAZZ_WALTZ) | POPS_APPLY_NEXT_CYCLE);

/* no buttons: percussion only, applied now */
pops_select_rhythm(ctx, POPS_BANK_A, 0);
```

These helpers map a factory rhythm to the bank and button bit that select it.
An out-of-range rhythm returns `POPS_BANK_A` and a zero button bit.

```c
pops_bank pops_rhythm_bank(pops_rhythm rhythm);
uint16_t pops_rhythm_button_bit(pops_rhythm rhythm);
```

## Tempo and external clock

```c
void pops_set_tempo(pops_context ctx, uint16_t bpm, uint16_t frac_q16);
void pops_set_tempo_us(pops_context ctx, uint32_t us_per_quarter);
bool pops_next_step(pops_context ctx);
```

`pops_set_tempo()` sets the internal tempo in quarter notes per minute as
`bpm` whole beats plus `frac_q16` 1/65536ths of a beat. (120, 0) is 120 BPM,
(120, 32768) is 120.5 BPM. Any non-zero combined value is clamped to
1.0..240.0; default 120.0.

(0, 0) is the sentinel of the external step clock: the sequencer stops
advancing against the sample clock and `pops_next_step()` advances the pattern
one step per call, so a host that receives sync events can drive the steps.
Any other value (including (0, n) with n > 0) resumes the internal clock.

`pops_set_tempo_us()` sets the tempo in microseconds per quarter note, the
tempo format of MIDI files: 500000 is 120 BPM. Clamped to 250000 (240 BPM) and
60000000 (1 BPM); 0 clamps to 250000. It has no sentinel.

Both conversions into the beat period are exact, so a host feeding MIDI-file
or MIDI-clock tempos does not accumulate drift.

Under the external step clock, each `pops_next_step()` call is one step of the
grid: the first call fires the column the playhead rests on (the first step
after a start), and every further call moves the playhead to the next enabled
column and fires it. Disabled columns are skipped, a queued rhythm selection is
applied when a call wraps the cycle, and the lamp follows the playhead as
usual. The call returns false, and does nothing, when the mode is not entered,
when the transport is stopped or when the pattern has nothing to play.

The host owns the step length entirely, so it has to pace the calls from its
own sync source (e.g. every third or fourth MIDI clock tick, or one call per
step event). A Guiro gate the pattern holds open stays open while the calls
pause.

```c
pops_set_tempo(ctx, 120, 0);                 /* 120 BPM; frac_q16 = 1/65536 beats */
pops_set_tempo_us(ctx, 500000);              /* MIDI tempo format: 500000 us is 120 BPM */

/* External step clock: pops_process() no longer advances the pattern, one
 * pops_next_step() call per sync event plays one step of the grid. */
pops_set_tempo(ctx, 0, 0);
pops_select_rhythm(ctx, POPS_BANK_A, 1);
/* ... on each sync event from the host: */
pops_next_step(ctx);
/* ... any real tempo (e.g. pops_set_tempo(ctx, 120, 0)) resumes the clock. */
```

## Panel state

```c
void pops_get_panel_state(const void *ctx, struct pops_panel_state *out);
```

Copies the current panel state into `out`. A null `out` is ignored and nothing
is written; a null or invalid context yields a zeroed snapshot (bank A, not
running). See [Panel state snapshot](#panel-state-snapshot) for the fields.

```c
struct pops_panel_state state;
pops_get_panel_state(ctx, &state);

/* stopped: light the lens for state.bank; running: pulse it when
 * state.flash_count advances. */
```

## Triggering notes

```c
void pops_trigger(pops_context ctx, pops_instr instr, uint8_t velocity);
```

Triggers one instrument. `velocity` is 0..127; 0 means note-off. The velocity
is accepted but instruments don't respond to it. Note-off is meaningful only
for the gated Guiro; every other instrument is a one-shot and ignores it.

The Guiro gate has two holders: the sequencer's own pattern gate and the note
the caller triggers. The voice sounds while either one holds it, so a triggered
note is not cut off by the pattern and the pattern is not cut off by a
note-off. A note that arrives while the gate is already open does not restart
the ratchet.

## Mix controls

```c
void pops_set_volume(pops_context ctx, int32_t volume_q16);
void pops_set_balance(pops_context ctx, int32_t balance_q16);
void pops_set_instr_gain(pops_context ctx, pops_instr instr, int32_t gain_q16);
void pops_set_instr_pan(pops_context ctx, pops_instr instr, int32_t pan_q16);
```

Gains are Q16 units (1.0 is 65536) and are linear multipliers; the knob taper
is a host-side concern.

- **Volume** is the panel value 0..4 (0..262144). It is not the master gain:
  the mixer applies a fixed 0.5 factor, so panel 1.0 is a master gain of 0.5
  and panel 2.0 is unity.
- **Balance** is 0..1 (0..65536), default 0.5. It crossfades the Bass Drum
  against Hihat/Cymbal 1/Cymbal 2 only.
- **Instrument gain** is 0..2 (0..131072). 0 is silence, 1.0 is the level the
  original unit plays the instrument at and 2.0 is twice that level. For the
  Tambourine, Guiro and Quijada, whose Additional Volume faders top out at
  1.0x, that 1.0 is the top of their fader; for every other instrument it is
  the fixed panel level.
- **Instrument pan** is 0..1 (0..65536), where 0 is hard left, 65536 is hard
  right and 32768 is centre. The pan law is linear and applies at once, also
  to a note that is already sounding.

Tambourine, Guiro and Quijada default to 0.5 (the position of their panel
Additional Volume faders); every other instrument defaults to 1.0. A host that
never touches the gains gets the library's default mix unchanged. The gain is
applied per block, so a change takes effect at the next block boundary.

```c
pops_set_volume(ctx, 65536);                 /* panel 1.0 -> 0.5x master gain */
pops_set_balance(ctx, 32768);                /* center */
pops_set_instr_gain(ctx, POPS_INSTR_QUIJADA, 65536);
pops_set_instr_pan(ctx, POPS_INSTR_QUIJADA, 32768);   /* center, 0 = left, 65536 = right */
```

## Pattern views

```c
void pops_get_selection_pattern(pops_context ctx, pops_bank bank, uint16_t buttons,
                                struct pops_pattern_view *out);
```

Copies a view of a selection of patterns into `out`. `buttons` is the
ten-button mask of `bank`, the same mask `pops_select_rhythm()` takes;
`POPS_APPLY_NEXT_CYCLE` in it is ignored, so the running selection and the
queued one can be asked for the same way. The patterns that are combined are
the factory rhythms, or the user slots when the context points at the user
source.

The view is the composition the sequencer plays: the notes of the patterns are
OR-ed together, their masks are AND-ed, and the shared percussion layer is
merged into the factory rhythms. It does not touch the sequencer, so it can be
asked for a selection that is not playing. A null `out` is ignored; a null
context yields a zeroed view.

A selection of one pattern is the view of that pattern: ask for the one button
of that rhythm. With no button pressed the view is the fixed percussion layer
of the preset source, and an empty grid in the user source.

## User-defined patterns

Available with `LIBPOPS_EXTRA` (the default build). The library ships with the
20 factory rhythms and a second set of 20 pattern slots that the host fills
itself, plus a switch that points the sequencer at those slots instead of at
the factory rhythms. The factory rhythms stay read-only in either mode.

A user pattern is a complete pattern and not a rhythm plus the shared
percussion layer: its grid may use every instrument, the Tambourine, Guiro and
Quijada included, and the shared layer is never added to it.

```c
struct pops_user_pattern {
    uint16_t notes[POPS_USER_PATTERN_COLUMNS];
    pops_timesig timesig;
};
```

`notes` is 64 columns of 16-bit instrument masks: bit n is set when instrument
n plays in that column, and `POPS_PATTERN_ACCENT` (bit 15) marks an accented
column. `timesig` is the time signature of the pattern, the only way to shape
the grid; an unknown signature is rejected. The grid is always the whole
64-column cycle: what is shorter than a bar is masked out by the signature's
mask, and a groove that repeats every sixteen columns is written sixteen
times.

The constants:

```c
#define POPS_USER_PATTERN_COUNT 20u
#define POPS_USER_PATTERN_COLUMNS POPS_PATTERN_COLUMNS
#define POPS_PATTERN_ACCENT ((uint16_t)(1u << POPS_INSTR_COUNT))
```

Slots are addressed the way the factory rhythms are: slots 0..9 are the bank A
buttons, slots 10..19 are the bank B buttons.

```c
typedef enum {
    POPS_PATTERN_SOURCE_PRESET = 0, /* the 20 factory rhythms */
    POPS_PATTERN_SOURCE_USER = 1    /* the 20 user-defined slots */
} pops_pattern_source;

bool pops_set_user_pattern(pops_context ctx,
                           unsigned int index,
                           const struct pops_user_pattern *pattern);
bool pops_get_user_pattern(const void *ctx,
                           unsigned int index,
                           struct pops_user_pattern *out);
void pops_set_pattern_source(pops_context ctx, pops_pattern_source source);
pops_pattern_source pops_get_pattern_source(const void *ctx);
```

`pops_set_user_pattern()` copies a pattern into a slot. The pattern is copied,
so the caller may release it right away. A null `pattern` clears the slot; an
empty slot plays nothing and disables no column. A slot that is currently in
the playing selection takes the new pattern at once, like an immediate rhythm
change. Returns false when `ctx` is null, `index` is out of range or the
signature is unknown; the slots are left alone in that case.

`pops_get_user_pattern()` copies a slot into `out`. Returns false when `ctx`
is null, `index` is out of range, `out` is null or the slot is empty; an empty
or invalid slot yields a zeroed pattern.

`pops_set_pattern_source()` points the sequencer at the factory rhythms or at
the user slots. The switch is immediate: the current bank/button selection
keeps its meaning and is re-read against the other set, the playhead keeps its
position and a pending change is cancelled. A value other than
`POPS_PATTERN_SOURCE_USER` selects the preset source.
`pops_get_pattern_source()` returns the current source, and the preset source
when the context is null.

`pops_reset()` keeps the slots but returns to the preset source.

```c
#include <pops.h>

struct pops_user_pattern pattern;

/* 64 columns of 16-bit instrument masks, bit n = instrument n plays. */
for (unsigned int column = 0; column < 64; column++) {
    pattern.notes[column] = ((column % 8) == 0)
        ? (uint16_t)((1u << POPS_INSTR_BASS) | (1u << POPS_INSTR_COWBELL))
        : 0;
}
pattern.timesig = POPS_TIMESIG_4_4;  /* the metric of the grid */

pops_set_user_pattern(ctx, 0, &pattern);  /* slot 0 = bank A, button 0 */
pops_set_pattern_source(ctx, POPS_PATTERN_SOURCE_USER);
pops_select_rhythm(ctx, POPS_BANK_A, pops_rhythm_button_bit(POPS_RHYTHM_WALTZ));
```

The time signature is the only way to shape the grid: the library derives the
step-enable mask from it, so a pattern cannot carry a custom mask (sorry, no
3/5 patterns for now). Valid signatures are `POPS_TIMESIG_2_4`,
`POPS_TIMESIG_3_4`, `POPS_TIMESIG_4_4`, `POPS_TIMESIG_5_4T`,
`POPS_TIMESIG_6_8T` and `POPS_TIMESIG_7_4`; `POPS_TIMESIG_NONE` is rejected.
`pops_timesig_enable_mask()` returns the mask of each of them, and 0 for an
invalid signature. The 2/4, 5/4T and 6/8T signatures play on the compound grid;
the 3/4, 4/4 and 7/4 play straight.

## Synthesis tweaks

Available with `LIBPOPS_EXTRA` (the default build). These parameters are not
panel controls; they start from the factory values, so a context that never
touches them sounds exactly like the preset build.

```c
void pops_set_accent_gain(pops_context ctx, int32_t gain_q16);
int32_t pops_get_accent_gain(const void *ctx);

void pops_set_instr_decay(pops_context ctx, pops_instr instr, int32_t decay_q16);
int32_t pops_get_instr_decay(const void *ctx, pops_instr instr);

void pops_set_instr_cutoff(pops_context ctx, pops_instr instr, uint32_t freq_hz);
uint32_t pops_get_instr_cutoff(const void *ctx, pops_instr instr);

void pops_set_instr_highpass(pops_context ctx, pops_instr instr, uint32_t freq_hz);
uint32_t pops_get_instr_highpass(const void *ctx, pops_instr instr);

void pops_set_instr_tune(pops_context ctx, pops_instr instr, int32_t tune_q16);
int32_t pops_get_instr_tune(const void *ctx, pops_instr instr);
```

```c
pops_set_accent_gain(ctx, 78643);                        /* accented columns, 1.2x (Q16 units) */
pops_set_instr_decay(ctx, POPS_INSTR_SNARE_1, 65536);    /* Snare 1 decay, 1.0x (Q16 units) */
pops_set_instr_decay(ctx, POPS_INSTR_BASS, 65536);       /* Bass decay, 1.0x (Q16 units) */
pops_set_instr_cutoff(ctx, POPS_INSTR_SNARE_1, 3626);    /* Snare 1 band-pass, Hz */
pops_set_instr_cutoff(ctx, POPS_INSTR_SNARE_2, 2400);    /* Snare 2 band-pass, Hz */
pops_set_instr_cutoff(ctx, POPS_INSTR_HIHAT, 10000);     /* Hihat band-pass, Hz */
pops_set_instr_highpass(ctx, POPS_INSTR_CYMBAL_1, 1800); /* Cymbal 1 high-pass, Hz */
pops_set_instr_tune(ctx, POPS_INSTR_BASS, 131072);       /* Bass pitch, 2.0x (Q16 units) */
pops_set_instr_tune(ctx, POPS_INSTR_COWBELL, 98304);     /* Cowbell pitch, 1.5x (Q16 units) */
```

Every getter returns the value the library holds after clamping. It returns 0
when the context is null or the instrument is out of range; the per-instrument
getters also return 0 for an instrument that has no such control (for example,
the decay getter returns 0 for the Guiro).

**Accent gain** applies to user-pattern columns that set the
`POPS_PATTERN_ACCENT` bit: every instrument in such a column is played louder,
except the gated Guiro. It is read when the column fires, so a change takes
effect on the notes triggered after it. Default 1.2. Clamped to 0.5..2.0.

**Decay** scales the factory decay time of every instrument that has one: all
of them but the Guiro, whose length is the gate the rhythm holds open rather
than a decay. On the Cowbell the multiplier scales both tones' decays
together, so the instrument keeps its shape. A note that is already sounding
keeps playing and decays at the new rate. Default 1.0; clamped to 0.2..5.0.
The getter returns 0 for an instrument with no decay multiplier.

**Cut-off** moves the band-pass centre of the instrument. Supported on the
Snare 1, Snare 2 and Hihat. The Snare 1 and Snare 2 range over 1000..15000 Hz,
the Hihat over 2000..15000 Hz; factory defaults are 3626 Hz, 2400 Hz and
10000 Hz. The Hihat also has a high-pass, which the cut-off does not move: its
factory value of 500 Hz removes the low end of the noise, and opening a
high-pass past the band-pass would only dull the sound instead of opening it
up.

**High-pass** sets the low-end noise filter ahead of the band-pass, supported
on Cymbal 1 and Cymbal 2. Range 1400..5500 Hz, factory defaults 1800 Hz and
1400 Hz. The band-pass of the two Cymbals is fixed at its factory centre
(6200 Hz and 6400 Hz). The getter returns 0 for an instrument that has no
*settable* high-pass.

**Tune** transposes an instrument: 65536 is the factory pitch, 131072 is an
octave up, 32768 is an octave down; clamped to 0.5..2.0. It scales the pitched
parts of the voice, including the noise engines' band-pass and high-pass, so
the voice transposes whole. The Guiro's ratchet and the Quijada's click clock
are timing, not pitch, and stay at the factory rate.

Both filters are stable only below the sample rate's Nyquist frequency, so
their frequency is also limited to two fifths of the sample rate (at 44100 Hz
this is above the whole documented range).

`pops_reset()` restores the factory defaults for all of them.

## Effects

Build with `-DLIBPOPS_FX_REVERB` to compile the optional stereo reverb. It is
a send effect: every instrument has its own send level, and the wet return is
added to the dry mix.

```c
void pops_set_instr_fx_send(pops_context ctx, pops_instr instr, int32_t send_q16);
int32_t pops_get_instr_fx_send(const void *ctx, pops_instr instr);
```

`send_q16` is 0..65536: 0 sends nothing, 1.0 sends the instrument's post-gain,
post-pan signal to the bus at full level. Each instrument may use a different
send level. A null context or an out-of-range instrument is ignored; the getter
returns 0 in those cases.

```c
pops_set_instr_fx_send(ctx, POPS_INSTR_SNARE_1, 65536);  /* full send */
pops_set_instr_fx_send(ctx, POPS_INSTR_BASS, 0);         /* no send */
```

The reverb's room size, level, damping and width are fixed at build time, so
the send level is the only per-instrument reverb control. The defaults are a
mid-size room, a 70% wet return, 10% damping and 70% width. Override them with
the build macros `MP7_FX_ROOM_SIZE_Q16`, `MP7_FX_LEVEL_Q16`,
`MP7_FX_DAMPING_Q16` and `MP7_FX_WIDTH_Q16` (Q16 values, 65536 = 1.0).

The send levels default to 0, so enabling the reverb does not change the
factory mix until a send is raised. The bus is bypassed completely when no
instrument sends to it; the delay memory is allocated once with the context.
Without the build macro the reverb never renders, but the send values are
stored.

## Thread safety

The library is not thread-safe: `pops_process()` and the setters must not run
at the same time, and `pops_create_context()` / `pops_destroy_context()` must
not run at the same time as either. A panel control changed from another
thread has to be applied while the audio thread is blocked, or from the audio
thread itself.
