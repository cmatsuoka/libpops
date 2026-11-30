# Instrument synthesis

libpops renders the fifteen voices of the Mini Pops-7 with five small
fixed-point engines. Every parameter is a compile-time constant: the panel
exposes no synthesis controls, so the values in `src/mp7_voice.c` are the
instrument. The audio path itself is integer-only.

| # | Instrument | Engine | Mixer notes |
|---:|---|---|---|
| 0  | Bass         | sine + AD     | balance group A |
| 1  | Snare 1      | filtered noise | trim |
| 2  | Snare 2      | filtered noise | trim |
| 3  | Small Bongo  | sine + AD     | half-level shift |
| 4  | Large Bongo  | sine + AD     | half-level shift |
| 5  | Conga        | sine + AD     | |
| 6  | Cowbell      | dual tone     | half-level shift |
| 7  | Claves       | sine + AD     | |
| 8  | Hihat        | filtered noise | balance group B |
| 9  | Rimshot      | sine + AD     | |
| 10 | Cymbal 1     | filtered noise | trim, balance group B |
| 11 | Cymbal 2     | filtered noise | trim, balance group B |
| 12 | Tambourine   | filtered noise | trim, default gain 0.5 |
| 13 | Guiro        | gated ratchet | default gain 0.5 |
| 14 | Quijada      | comparator rattle | default gain 0.5 |

The tables below list the factory values. Frequencies are Hz, times are
microseconds, envelope targets are Q30, gains are Q16 (65536 = 1.0) and the
noise resonance is Q8.8, so the filter Q is `res_q88 / 256`.

---

## Shared building blocks

### Oscillator

A 28-bit phase accumulator. `inc = round(freq * 2^28 / sample_rate)`, and a
sample is a linearly interpolated lookup in the shared 1024-entry sine table.
Every pitched voice uses the same oscillator; a "frequency" always means the
fundamental of that voice.

### Envelope

One exponential segment machine (`struct pops_env`). Each segment has

```
coef = 1 / ((t_us + 100) * 0.4 * sample_rate)   (Q30)
```

The +100 µs and 0.4 factors mean `t_us` is the approximate time constant, not
a hard end point. On a trigger the envelope rises from 0 toward an overshoot
that guarantees it crosses 1.0; when it reaches 1.0 the stage flips to decay
toward a negative value, and the output is clamped to [0, 1]. The envelope
goes idle the first time the decayed value reaches 0. The Guiro amplitude
envelope uses a variant that stops at the top and holds until released.

```text
value
  1.0 |      ,-.
      |    ,'   `-.
      |  ,'       `-.
  0.0 |/'           `-.._        (attack -> decay -> idle)
      +---------------------> time
```

### Biquad

A direct-form I biquad in Q30 coefficients with Q31 state. Two shapes are
built from the same α = sin(ω0) / (2Q) design:

- **high-pass**, fixed `Q = 1/sqrt(2)`, used as the noise voice's low-end
  corner;
- **band-pass**, with the per-instrument resonance, used as the noise voice's
  colour.

Both `set_*_coeffs()` variants write coefficients without clearing the state,
so a run-time cutoff/tune change does not click; the `set_*()` variants clear
the state and are used at trigger time.

### Noise, soft clip, PRNG

`pops_prng_next()` is a 32-bit xorshift seeded per voice from the instrument
number, so each voice has its own reproducible noise stream. The noise engine
feeds it at 1/100 scale and passes the result through a table-driven soft clip
that can return up to ±10× full scale before the mixer. Soft clipping is a
property of the noise engine only; the master stage does not clip.

---

## Sine + AD engine

The simplest engine: one sine oscillator multiplied by one attack/decay
envelope.

```text
                ┌───────────┐
 trigger ──────>│  AD env   │──── amp ───┐
                └───────────┘            │
                ┌───────────┐            ▼
    freq ──────>│   sine    │──────────>(×)──> voice
                └───────────┘
```

Used by Bass, both Bongos, Conga, Claves and Rimshot.

| Instrument | freq | attack | decay | shape note |
|---|---:|---:|---:|---|
| Bass        | 60 Hz   | 1 ms  | 170 ms | deep sine kick |
| Small Bongo | 625 Hz  | 1 ms  | 35 ms  | halved output |
| Large Bongo | 404 Hz  | 1 ms  | 92 ms  | halved output |
| Conga       | 195 Hz  | 1 ms  | 250 ms | longest tonal body |
| Claves      | 2237 Hz | 1 ms  | 12 ms  | very short, high |
| Rimshot     | 1247 Hz | 1 ms  | 1 ms   | near-instant click |

The two Bongos carry their level trim as an arithmetic right shift by one;
the mixer's trim table leaves them at unity.

---

## Dual-tone engine

Two sine oscillators, each with its own attack/decay envelope. The second tone
is scaled by `level2` before it is summed.

```text
          ┌───────────┐
 freq  ──>│  tone 1   │──> env1 ──────────────┐
          └───────────┘                       │
          ┌───────────┐                       ▼
 freq2 ──>│  tone 2   │──> env2 ──(× lvl2)──>(+)──> voice
          └───────────┘
```

Only the **Cowbell** uses it:

| freq | freq2 | attack | decay (tone 1) | decay2 (tone 2) | level2 |
|---:|---:|---:|---:|---:|---:|
| 862 Hz | 4868 Hz | 1 ms | 90 ms | 7 ms | 4.0 (262144) |

The 862 Hz ring is the body and the 4868 Hz tone is the short strike mode. The
reference recording has a real strike burst that this engine cannot make, so
the high tone is deliberately raised to about 4× the ring instead of its
quieter true level. The output is halved by a shift.

---

## Filtered-noise engine

The general percussion engine. White noise is shaped by a high-pass followed
by a band-pass, gated by an amplitude envelope, and optionally coloured by a
short "tone" tick and extended by a slow tail.

```text

┌─────────────┐
│ white noise │──(× 1/100)──> (+) ──> high-pass ──> band-pass ──> (×) ──> softclip ──> voice
└─────────────┘                ▲                                   ▲
                               │                                   │
 tone tick: aux_env (× tick)───┘                                   │
                                                                   │
 slow tail: tail_env (× tail gain) ───────(added to amp env)───────┘
```

- **amp env** — the main body. `decay` is the factory decay above.
- **tone tick** — `aux_env` has the same decay as the amp env and is multiplied
  by `tick`. It is the short noise click that gives the snares their snap; a
  zero tick removes it.
- **slow tail** — a second, much longer envelope (`decay2`) added into the
  amplitude at a fixed `tail` gain. The reference voices fade like two
  envelopes in sum, which a single decay cannot express.

| Instrument | band-pass | Q (res/256) | high-pass | attack | decay | tail decay | tick | tail gain | trim |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Snare 1    | 4000 Hz | 0.703 | 800 Hz  | 1 ms  | 280 ms  | 950 ms  | 0.500 | 0.046 (-26.8 dB) | -2.8 dB |
| Snare 2    | 3000 Hz | 0.625 | 900 Hz  | 2 ms  | 136 ms  | 722.5 ms| 0.125 | 0.031 (-30.3 dB) | -5.8 dB |
| Hihat      | 9000 Hz | 1.000 | 500 Hz  | 10 ms | 40 ms   | —       | —     | —                 | unity  |
| Cymbal 1   | 6200 Hz | 1.602 | 2500 Hz | 1 ms  | 720 ms  | 1700 ms | —     | 0.107 (-19.4 dB)  | -14.5 dB |
| Cymbal 2   | 6400 Hz | 1.598 | 1400 Hz | 1 ms  | 200 ms  | 725 ms  | —     | 0.119 (-18.5 dB)  | -13.3 dB |
| Tambourine | 4600 Hz | 24.00 | 6600 Hz | 20 ms | 130 ms  | —       | —     | —                 | -3.2 dB |

Notes:

- The Hihat is a high, tightly band-passed hiss with a 10 ms attack, which is
  what makes it read as "closed" rather than a click.
- The Cymbals trade a longer body for a very long, quiet tail; the tail is
  what carries them into the next bar.
- The Tambourine is the extreme of the family: a very high Q (24) makes a
  narrow ringing burst, and its high-pass corner sits *above* its band-pass.
  That unusual ordering is part of the fitted sound, not a mistake.
- The output trim column is the per-voice unity correction in
  `voice_trim_q16`; it restores the pre-recalibration loudness after the
  filter and tail shapes moved.

---

## Gated ratchet engine — Guiro

The Guiro is a scrape, not a one-shot. A low-rate oscillator (76 Hz) is an
edge clock; each rising zero-crossing fires one tooth. Every tooth re-excites
a resonator with an impulse plus a whisper of noise and a 4544 Hz tone burst,
then rings down.

```text
                                  ┌───────────┐
 rate osc (76 Hz) ──rising edge──>│ per-tooth │
     impulse (tick) ─────────────>│  body env │
     noise bed (LP) ─────────────>│  350 µs   │
      tone 4544 Hz ──────────────>└───────────┘
                                        │
                                        ▼
                                    high-pass ──> band-pass ──> (×) ──> (×4) ──> voice
                                                                 ▲
                                                                 │
     amp gate: attack 1 ms, HOLD while open, release 600 µs ─────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| rate | 76 Hz | teeth per second |
| tooth tone | 4544 Hz | resonator excitation |
| tooth envelope | 50 µs attack, 350 µs decay | each stroke's ring-down |
| high-pass | 1600 Hz | low-end corner of the scrape chain |
| band-pass | 4544 Hz, Q 0.781 | tooth resonance |
| amplitude gate | 1 ms attack, 600 µs release | gate held open by the sequencer/trigger, then released |
| output trim | ×4 | compensates the resonator's low peak, since the rhythm gate and the panel start it at 0.5 |

The tone phase restarts with every tooth, so all strokes are coherent. The
Guiro is the only gated voice: it sounds while either the pattern player or a
manual trigger holds the gate open.

In the original circuit the tooth clock is a free-running LC oscillator (4 H
with 1.5 µF, about 65 Hz) whose frequency is trimmed by the GUI Pitch Control;
a following pulse shaper turns each cycle into one narrow stroke, and every
stroke shocks a 4100 Hz tank (100 mH and the small 0.0047–0.01 µF capacitors)
that rings down before the next. A gate stage passes this free-running train
only while the sequencer or a manual trigger holds the GUI line, so the output
is a burst train of 4100 Hz rings rather than a continuously sounding tone. The
model keeps that path: the 76 Hz edge clock is the oscillator, each edge
injects one impulse into a 4544 Hz band-pass biquad that stands in for the LC
tank, and the sequencer gate is the same on/off gate. The rate and the
resonance are fitted to the recorded instrument rather than copied from the
printed 65/4100 Hz nominals (the trim moves the clock, and the loaded tank sits
a little high), but the periodicity of the strokes, the single high resonance
with its ring-down and the gating are unchanged, so the audible scrape is
equivalent.

---

## Comparator rattle engine — Quijada

The Quijada is a struck jawbone whose teeth chatter. A slow triangle-like
clock is compared against two randomly jittered thresholds; crossing them fires
a small pre-click and then the main strike, which gate a body tone plus a
broadband knock.

```text
                       ┌──────────┐
 clock osc (24 Hz) ───>│comparator│──low crossing──> short env (0.15) ──┐
                       │  lo / hi │──high crossing─> long env ──────────┤
                       └──────────┘                                     │
                                                                        ▼
                                                                 secondary gate
                                                                        │
 body sine (2961 Hz) ──┐                                                ▼ 
                       ├──> (× amp env) ────────────────────────> (× secondary) ──> voice
   noise knock ────────┘         ▲
                                 │
             slow tail env ──────┘ (added to amp env)
```

| Parameter | Value | Meaning |
|---|---:|---|
| clock rate | 24 Hz | chatter cycles per second |
| body tone | 2961 Hz | jawbone body |
| amp attack / decay | 30 ms / 420 ms | body envelope |
| tail decay | 2400 ms | slow rattle tail |
| tail gain | 0.094 (-20.5 dB) | tail mix into the click gate |
| short / long env decay | 3600 µs | click decay for both thresholds |
| knock | LP at ~1.9 kHz, differentiated, level 0.75 | broadband struck-contact body |
| pre-click level | 0.15 of the strike | the paired small click |

At every trigger and every low-threshold crossing the two thresholds are
re-drawn: the lower near `-0.95` of the clock and the upper near `+0.42`, with
a small jitter so the spacing does not lock flat. The clock phase starts at
the trough so the first pre-click lands about 2 ms in and the strike about
13 ms after it.

In the original circuit the chatter clock is a free-running astable
multivibrator (Q22/Q23 with cross-coupled 0.047 µF capacitors and 68 kΩ/500 kΩ
collector loads, about 25 Hz, trimmed by the QUI pitch/tone controls), whose
capacitor waveform is a slow triangle. A threshold stage with hysteresis
compares that triangle with its two trip levels (the 100 kΩ/2.2 MΩ divider and
the 2.2 MΩ/0.015 µF feedback); the low crossing fires a short pulse and the high
crossing a longer one, and the pair gates a 300 mH LC resonator (about 2700 Hz)
together with a differentiated noise knock. The model mirrors each block: a
24 Hz triangle clock, the two thresholds re-spaced with a small jitter that
stands in for the analog free-run noise and component spread, the 0.15
pre-click and the longer strike, a 2961 Hz body sine in place of the LC tank, a
low-passed noise knock, and the 2400 ms tail that carries the slow analog
release. The fitted body frequency and levels differ from the printed 2700 Hz
and resistor ratios because they are calibrated against the recorded jawbone,
but the topology—free-running clock, dual-threshold trigger, paired clicks,
resonant body plus knock and slow tail—is the same, so the rattle is
equivalent.

---

## Runtime parameters (extended build)

The default extended build (`LIBPOPS_EXTRA`) exposes four host controls. They
are multipliers or filter targets on top of the factory values and do not
change the engines.

| Control | Instruments | Range | Effect |
|---|---|---|---|
| decay multiplier | all except Guiro | 0.2–5.0 | scales every decay-bearing envelope of the voice, keeping its shape |
| cutoff | Snare 1, Snare 2, Hihat | 1000–15000 Hz (Hihat from 2000) | moves the band-pass centre only |
| high-pass | Cymbal 1, Cymbal 2 | 1400–5500 Hz | moves the low-end corner only |
| tune | all | 0.5–2.0 | transposes the pitched elements; Guiro tooth rate and Quijada clock stay fixed |

The Guiro deliberately has no decay multiplier: its length is the gate the
sequence holds open, not a decay. Both filter controls compose with the tune
multiplier and are limited to 2/5 of the sample rate so the biquads stay
stable.

---

## Mixing and level

The engines return a raw voice. Level, pan and balance are applied later by the
shared mixer:

```text
 voice ──> (× trim) ──> (× balance) ──> (× instr gain) ──> (× accent) ──> pan ──> vol ──> Q15
```

- **Balance groups** — Bass is group A, the Hihat and both Cymbals are group B,
  everything else is fixed. The panel Balance fades the bass against the
  cymbal/hihat group.
- **Default gains** — everything is unity except Tambourine, Guiro and Quijada,
  which start at 0.5 (the panel's Additional Volume faders).
- **Pan** — centre by default; 0 is hard left and 65536 hard right, with a
  linear pan law.
- **Half-level shifts** — the two Bongos and the Cowbell are halved inside the
  engine so the mixer can leave them at unity.
