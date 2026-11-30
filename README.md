# libpops - a vintage drum machine engine library

*This library is under development and the API may be slightly unstable.*

A small (just a few dozen kilobytes), lightweight, target-agnostic **C,
integer-only, 32-bit fixed-point** audio library that implements the 15 voices
of a vintage Japanese drum machine and its 20 preset rhythm patterns. Check
the [demo](https://cmatsuoka.github.io/poppy-web) to hear what it sounds
like.

The library renders a single stereo mix into a caller-supplied buffer. It does
no I/O and no floating point. Memory allocation happens only when a context is
created: the context itself, plus the shared sine table (built once per
process).

## Available rhythm patterns

There are two banks of preset rhythms; the full column grid of each one is in
[docs/rhythms.md](docs/rhythms.md). Bank A contains Waltz, Samba, Mambo, Rumba,
Tango, Bossa Nova, Rock 1, Rock 3, March 2/4, and Swing. Bank B has Jazz Waltz,
Meringue, Cha-Cha, Beguine, Habanera, Slow Rock, Rock 2, Rock 4, March 6/8 and
Latin Swing. Patterns in the same bank can be combined by selecting multiple
rhythms at the same time.

## Build

```sh
make            # builds libpops.a
make check      # builds and runs the test harness
make play       # builds the OpenAL rhythm player example
```

`make play` additionally needs OpenAL (`pkg-config openal`, or `-lopenal`).
The player is written to `build/examples/play_rhythm`:

```sh
./build/examples/play_rhythm --tempo 140 --bank B --buttons=1,3
```

The library is built with the `LIBPOPS_EXTRA` macro defined, so it carries
the user pattern slots. To build a minimal, preset-only library instead — the
20 factory rhythms and nothing else — empty the `EXTRA_DEF` line in the
`Makefile`.

Define `LIBPOPS_FX_REVERB` when building to add the optional send reverb.
Without it there is no delay memory and the render loop has no reverb code,
but the reverb control API stays available and the effect is bypassed.

Requirements: a C99 compiler and `make`. The library is built with
`-std=c99 -Wall -Wextra -Werror`. The build also enables
`-Wfloat-conversion -Wdouble-promotion` when the compiler supports them, so a
floating-point operation in the library is a build error. Unwind tables are
disabled where the compiler supports the flags.

## Using it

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

The full API reference -- selection, tempo and external clock, panel state,
mix controls, user-defined patterns, synthesis tweaks and effects -- is in
[docs/api.md](docs/api.md).

## Accuracy and validation

The voices and the factory patterns are checked against independent reference
recordings and the printed rhythm chart. The comparison method, measurements
and the known differences are in [docs/validation.md](docs/validation.md).

## Thread safety

The library is not thread-safe: `pops_process()` and the setters must not run at
the same time, and `pops_create_context()` / `pops_destroy_context()` must not run
at the same time as either.
