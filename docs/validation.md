# Validation report

This report compares libpops against independent references:

- **Sound**: the Forgotten Keys Univox SR-95 / Keio MP-7 sample collection,
  recorded in 24-bit 44.1 kHz WAV format. Each voice is measured against the
  mean of its valid round-robin takes. The first take (`rr0`) is not used on
  its own; the takes excluded as genuine outliers are listed under
  [Outlier takes](#outlier-takes).
- **Patterns (MIDI)**: the MIDI files shipped with the same collection, in
  `Univox SR-95/Patterns/`. Where the MP-7 and SR-95 files differ, the MP-7
  file is the reference, because the MP-7 is the model libpops reproduces.
- **Patterns (manual)**: the **AVAILABLE RHYTHMS** chart in the Korg / Keio
  Mini Pops-7 Owner's Manual, transcribed as column grids in
  [rhythms.md](rhythms.md). The chart lists only the twelve rhythm voices, not
  the three *(additional)* sounds.

libpops is the default extended build (`LIBPOPS_EXTRA`), rendering at 44100 Hz.

## Scenario

- sample rate: 44100 Hz (reference samples and libpops)
- reference samples: mono, 24-bit, full natural tail; the sample figures are
  means over the valid takes
- libpops render: one instrument, velocity 127, factory mix, mono left
  channel (the same tap `make_abc_comparison.py` uses)
- comparison window: each reference take's own length plus 50 ms, capped at
  8 s, so no source tail is cut at a fixed boundary
- each take and the libpops render are peak-normalised, so absolute level is
  not part of the comparison
- Guiro: the library is triggered with a 0.3 s gate; the other voices are
  one-shots
- MIDI: format 0, one track, division 960

### Reference MIDI note map

The Forgotten Keys default assignment is the reference for the pattern
comparison:

| Sound | MIDI note | Sound | MIDI note |
|---|---:|---|---:|
| Bass/Kick | 36 | Quijada | 58 |
| Rimshot | 37 | Bongo high (Small Bongo) | 60 |
| Snare 2 | 38 | Bongo low (Large Bongo) | 61 |
| Snare 1 | 40 | Conga | 64 |
| Hi-Hat | 42 | Guiro Short | 73 |
| Cymbal 1 | 49 | Guiro Long | 74 |
| Cymbal 2 | 51 | Claves | 75 |
| Tambourine | 54 | Switch-On | 82 |
| Cowbell | 56 | | |

## Method

### Sound

The takes are onset-aligned and compared on two normalised features:

- **Envelope**: RMS in 10 ms windows, each take normalised to its own peak and
  floored at -60 dB. The distance is the mean absolute difference in dB over
  the windows where both takes are above -55 dB. It is insensitive to output
  level, which differs between a recording and an integer render.
- **Spectrum**: the linear energy fraction in 1/3-octave bands from 40 Hz to
  16 kHz over the first 0.5 s from the onset. The distance is the L1 distance
  between the band vectors (0 = identical spectral shape, 2 = disjoint).

The table also reports the characteristics used to tune the factory voices:

- **Peak**: FFT peak over 30 Hz to 5 kHz for the tonal and ratchet voices and
  over 500 Hz to 16 kHz for the noise voices. For broad noise, where a single
  peak is accidental, the centroid is the meaningful figure.
- **Cents**: libpops peak frequency relative to the sample peak.
- **T20**: time from the envelope peak to -20 dB, in 5 ms RMS windows.
- **Centroid**: energy centroid over 40 Hz to 16 kHz.

Every round-robin take is measured separately over a window set by its own
length. The sample value in the table is the arithmetic mean of the per-take
measurements, and the Env dB and Spec L1 columns are the mean of the per-take
distances. The waveforms themselves are not averaged: the takes differ mainly
in start phase and level, so an averaged waveform would cancel the transients.

### Patterns

Each MIDI note-on is unfolded through the library's own grid:

- straight grid: a column is `division / 8` ticks (a 32nd note at 4/4)
- compound grid: a column is `division / 6` ticks (an 8th-note triplet)
- disabled columns take no time, exactly as in the library sequencer, so the
  playhead skips them
- the resulting ordinal wraps around the 64-column cycle

The resulting `(instrument, column)` set is compared with the composed libpops
pattern, including the shared Tambourine/Guiro/Quijada layer. A selection of
two rhythms is compared with the OR of the note grids and the AND of the
enable masks, which is what the library plays.

The Guiro is a gate, not a one-shot. Its MIDI note-ons (both Guiro Short and
Guiro Long) are therefore compared with the columns where the library gate
**opens** — a transition into a run of Guiro cells — rather than with every
Guiro cell.

Several MIDI files are only one bar or a fraction of a cycle. Only the columns
a file actually covers are scored; hits beyond the end of a short file are not
counted as missing. The `compared` column is therefore the number of events in
the part of the cycle the file spans, not the size of the whole pattern. The
`accuracy` column is `match / compared`, the share of scored events that agree
between the reference and libpops.

## Sound results

### Outlier takes

Each voice has eight takes (`rr0`–`rr7`). A take was excluded only when it
deviated from the other seven on a characteristic that should be stable for
that voice; the averaged table uses the remaining takes.

| Voice | Excluded | Reason |
|---|---|---|
| bass | `rr0` | FFT peak 59 Hz vs 60–61 Hz for every other take, making it about 30–50 cents flat by the table's estimator (autocorrelation puts it at 59.7 vs 60.1–60.7 Hz). This is the take that produced the old +3-cent figure. |
| cymbal2 | `rr0` | Centroid 5860 Hz vs 6039–6118 Hz for every other take; this take is darker than all the others. |
| guiro | `rr0` | Peak 4544 Hz vs 4097–4286 Hz for every other take. The centroid is unchanged (5202–5203 Hz), so this is a different strongest partial, not a broad colour change. |
| cymbal1 | `rr6` | T20 390 ms vs 420–475 ms and Env 3.56 dB vs 2.32–3.37 dB; clearly the fastest-decaying take. |

The following deviations were noted but retained, because they are
metric-specific or lie within the natural take-to-take spread:

- **Quijada `rr2`**: peak 2863 Hz vs 2931–2961 Hz, but the centroid and the
  whole spectrum are unchanged; the peak picker moved to an adjacent partial.
- **Rimshot `rr7`**: Spec L1 1.024 vs 0.713–0.929; the 20 ms click makes the
  spectral shape highly take-sensitive. Env is 0.00 dB for every take.
- **Hihat `rr0`**: peak 11647 Hz vs 7175–9975 Hz; a broad noise peak is
  accidental, while the centroid stays 9019–9531 Hz.
- **Tambourine `rr0`**: T20 90 ms vs 45–80 ms; the slowest take, but its
  modified z-score is only 1.8, so it is kept.
- **Cowbell `rr6`**: Env 4.94 vs 4.59–4.74 dB; a large z-score from a tiny
  spread, but only about 0.2–0.35 dB worse.
- **Snare 1 `rr4`** and **Cymbal 1 `rr1`**: centroid and spectral outliers that
  are within the noise spread; Cymbal 1 `rr1` is in fact the closer spectral
  match (L1 0.050 vs 0.079–0.094).

### Averaged results

The `Takes` column is the number of takes averaged. libpops remains a single
render, so its columns are unchanged.

| Voice | Kind | Takes | Peak sample / libpops | Centroid sample / libpops | Cents | T20 sample / libpops | Env dB | Spec L1 |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| bass | tonal | 7 | 60 / 59 | 59 / 59 | -40 | 122 / 122 | 3.56 | 0.259 |
| snare1 | noise | 8 | 4858 / 3988 | 5756 / 6287 | -342 | 157 / 140 | 3.31 | 0.338 |
| snare2 | noise | 8 | 4179 / 2045 | 5142 / 5250 | -1237 | 92 / 115 | 3.93 | 0.445 |
| small_bongo | tonal | 8 | 625 / 625 | 618 / 625 | -1 | 25 / 25 | 3.73 | 0.299 |
| large_bongo | tonal | 8 | 404 / 400 | 401 / 400 | -16 | 65 / 65 | 2.91 | 0.618 |
| conga | tonal | 8 | 195 / 195 | 197 / 195 | +3 | 170 / 160 | 2.23 | 0.021 |
| cowbell | tonal | 8 | 862 / 860 | 784 / 860 | -5 | 44 / 35 | 4.66 | 0.496 |
| claves | tonal | 8 | 2237 / 2237 | 2201 / 2237 | -0 | 15 / 10 | 5.63 | 0.233 |
| hihat | noise | 8 | 9231 / 7902 | 9306 / 9882 | -269 | 34 / 35 | 2.96 | 0.257 |
| rimshot | tonal | 8 | 1244 / 1247 | 1265 / 1244 | +4 | 5 / 5 | 0.00 | 0.824 |
| cymbal1 | noise | 7 | 6298 / 6447 | 7125 / 7014 | +40 | 456 / 535 | 2.64 | 0.079 |
| cymbal2 | noise | 7 | 6483 / 5529 | 6067 / 7134 | -276 | 145 / 155 | 1.71 | 0.222 |
| tambourine | noise | 8 | 4762 / 4636 | 4028 / 5511 | -47 | 69 / 80 | 3.61 | 0.540 |
| guiro | ratchet | 7 | 4191 / 4636 | 5202 / 5408 | +175 | 5 / 5 | 10.39 | 0.209 |
| quijada | ratchet | 8 | 2937 / 2952 | 2965 / 3034 | +9 | 8 / 10 | 10.86 | 0.328 |

### Summary

- **Tonal pitch**: apart from the bass, every tonal voice is within 16 cents
  of the averaged reference takes (small bongo -1, large bongo -16, conga +3,
  cowbell -5, claves 0, rimshot +4). Against the seven valid bass takes,
  libpops is about 40 cents flat; the old +3 cents came from the flat `rr0`
  take. The ratchet voices are +175 cents (guiro) and +9 cents (quijada), but
  the guiro's peak is a tooth resonance and is not a reliable pitch.
- **Noise colour**: the energy centroids agree within about 2-9% for Snare 1,
  Snare 2, Hihat and Cymbal 1. Cymbal 2 and the Tambourine are brighter in
  libpops by about 18% and 37%.
- **Envelope**: median distance 3.56 dB. The closest envelopes are Cymbal 2
  (1.71 dB), Conga (2.23 dB), Cymbal 1 (2.64 dB) and Large Bongo (2.91 dB).
- **Spectrum**: median L1 distance 0.299. The closest are Conga (0.021),
  Cymbal 1 (0.079), Cymbal 2 (0.222) and Claves (0.233).

### Current discrepancies

- **Snare 2 noise peak**: the reference takes' strongest partial scatters
  between 3.4 and 4.7 kHz (mean 4179 Hz) and is not present at the same level
  in libpops (peak 2045 Hz), although the overall centroid matches (5142 vs
  5250 Hz). The sample has more high-frequency noise energy; libpops is
  slightly darker.
- **Hihat**: the sample's noise peak is not stable across takes (7175–11647 Hz,
  mean 9231 Hz, and `rr0` is the highest); libpops peaks at 7902 Hz. The
  centroid is the meaningful figure and is slightly higher in libpops (9882 vs
  9306 Hz, +6%), so the difference is in the top octave rather than the body.
- **Cymbal 2 / Tambourine brightness**: the library centroid is higher than
  the averaged takes by about 1.07 kHz (Cymbal 2, +18%) and 1.48 kHz
  (Tambourine, +37%), hence their larger spectral L1 distances.
- **Rimshot**: the reference sample is a very short broadband click; the
  library voice is a tuned 1247 Hz stroke. Pitch matches within 4 cents, but
  the spectral shape differs (mean L1 0.824, range 0.713–1.024 over the
  takes), because the sample is only 20 ms long and its energy is spread.
- **Cowbell and Claves decay**: T20 is shorter in libpops (35 vs 44 ms averaged
  for the Cowbell, 10 vs 15 ms for the Claves), which shows up as the largest
  envelope distances among the short tonal voices.
- **Guiro and Quijada envelope**: the 10.4 and 10.9 dB figures are not a
  like-for-like decay comparison. The reference takes carry their own long
  tails and the single-trigger libpops render uses a fixed 0.3 s Guiro gate;
  the take-to-take spread is 7.8–13.3 dB for the Guiro and 5.7–14.3 dB for the
  Quijada. Both voices are better checked by the pitch and by the pattern gate
  behaviour below.

## Spectral analysis

This section compares each voice's most typical take with the libpops render.
The typical take is the valid take closest to the median of the take-to-take
measurements. Both panels are normalised to their own peak, so only spectral
shape and time evolution are comparable, not absolute level. The log-frequency
axis runs from 40 Hz to 16 kHz; the FFT window is chosen per voice (shorter
for clicks and ratchets, longer for the bass, conga and cymbals). The
spectrogram colours are gamma-corrected, so weak partials can look prominent;
the percentages below are shares of the voice's actual energy. `Active length`
is the time from the onset to −60 dB relative to the peak.

| Voice (take) | Stronger in sample | Stronger in libpops | Time evolution |
|---|---|---|---|
| bass (`rr7`) | weak 100–250 Hz harmonics (0.06% vs a trace) | — | active length 0.26 s vs 0.16 s; upper harmonics ring longer |
| snare1 (`rr5`) | <250 Hz thump (0.36% vs ~0) | 1–2 kHz (6.6% vs 2.7%) and 8–16 kHz (30% vs 22%) | sample 0.75 s vs libpops 0.26 s; long broadband tail in the sample |
| snare2 (`rr2`) | <250 Hz thump; 4–8 kHz (50% vs 36%) | 1–2 kHz (14% vs 3.8%) and 8–16 kHz (20% vs 15%) | both about 0.6 s; sample's high band decays faster, but its low band persists |
| small_bongo (`rr4`) | 4–16 kHz attack, 30–38 dB above libpops | — | sample 0.06 s vs libpops 0.03 s; high-frequency attack gone in about 10 ms |
| large_bongo (`rr3`) | 1–16 kHz harmonics and <100 Hz body | — | sample 0.16 s vs libpops 0.09 s; upper harmonics decay first |
| conga (`rr5`) | 0.5–16 kHz harmonic series, 28–36 dB above libpops | — | sample 0.60 s vs libpops 0.23 s; harmonic series persists much longer |
| cowbell (`rr0`) | <250 Hz body; 4–16 kHz partials, 17–38 dB above libpops | — | sample 0.25 s vs libpops 0.05 s; sample rings, libpops is a short 860 Hz blip |
| claves (`rr4`) | <250 Hz body and weak high partials | — | sample 0.05 s vs libpops 0.012 s; both short, libpops shorter |
| hihat (`rr1`) | 4–8 kHz (35% vs 24%) | 8–16 kHz (73% vs 62%) | sample 0.08 s vs libpops 0.05 s; libpops is shorter and brighter |
| rimshot (`rr5`) | 8–16 kHz (+16 dB) and <100 Hz | 0.25–1 kHz (−7 to −12 dB) | sample 20 ms vs libpops 2 ms; libpops is a near-instantaneous 1–2 kHz click |
| cymbal1 (`rr3`) | <250 Hz metallic body (0.3% vs 0) | slightly more 2–4 kHz | both about 2 s; sample keeps distinct low-frequency lines, libpops is more diffuse |
| cymbal2 (`rr5`) | <250 Hz body (0.6% vs 0) | slightly more 8–16 kHz | both about 0.6 s; libpops is high-frequency dominated |
| tambourine (`rr7`) | 4–8 kHz (95% vs 90%) and a long body tail | 8–16 kHz (8% vs 3%) | sample 1.17 s vs libpops 0.14 s; libpops is a short bright burst |
| guiro (`rr2`) | <500 Hz body and 2–4 kHz | slightly more 4–8 kHz | sample ratchet runs 1.07 s; the library gate stops at 0.29 s |
| quijada (`rr2`) | 1–2 kHz and 4–8 kHz | 100–250 Hz and 8–16 kHz | sample 2.07 s vs libpops 1.10 s; the library tail stops about halfway |

### Overall observations

- **Tonal and body resonances**: the samples carry a dense family of upper
  harmonics that libpops largely lacks. This is most visible on the Cowbell,
  Claves, Conga and both Bongos: the sample shows a comb of lines up to 16 kHz
  while libpops is mostly the fundamental plus the first few harmonics. The
  integrated spectral distance can still look small for the Conga (L1 0.021)
  because the fundamental dominates the energy, even though the weak upper
  series is very different.
- **Noise voices**: Snare 1 and Snare 2 have a low-frequency thump below
  250 Hz that libpops does not reproduce, and their mid/high balance is
  different: the sample has more 4–8 kHz on Snare 2, while libpops has more
  1–2 kHz. Hihat and Tambourine differ mainly above 8 kHz; libpops is the
  brighter of the two.
- **Decay and tails**: at the −60 dB point, many libpops voices stop much
  earlier than the sample: Snare 1 (0.26 vs 0.75 s), Conga (0.23 vs 0.60 s),
  Cowbell (0.05 vs 0.25 s), Claves (0.012 vs 0.05 s), Tambourine (0.14 vs
  1.17 s), Quijada (1.10 vs 2.07 s). Cymbal 1 and Cymbal 2 are the exception,
  with similar active lengths. Some of the sample tail may be recording noise
  rather than the instrument, but it is part of what the reference sounds like.
- **Guiro and Quijada**: their time evolution is not a like-for-like
  comparison. The sample is a full one-shot (about 1.1 s for the Guiro and
  2.1 s for the Quijada), while the library render uses the sequencer's 0.3 s
  Guiro gate and a shorter Quijada tail, so the libpops sheet stops about
  halfway through the sample in both cases.
- **Level caveat**: the panels are peak-normalised independently, so a voice
  that is much quieter in the sample but otherwise identical would still look
  similar. The differences above are in spectral shape and timing, not in
  absolute output level.

## Pattern results

### Forgotten Keys MIDI pattern comparison

| MIDI file | libpops rhythm | compared | match | extra | missing | accuracy |
|---|---|---:|---:|---:|---:|---:|
| `Waltz.MID` | Waltz | 16 | 14 | 1 | 1 | 87.5% |
| `Samba.MID` | Samba | 61 | 61 | 0 | 0 | 100.0% |
| `Mambo.MID` | Mambo | 33 | 32 | 1 | 0 | 97.0% |
| `Rumba.MID` | Rumba | 73 | 73 | 0 | 0 | 100.0% |
| `Tango.MID` | Tango | 25 | 25 | 0 | 0 | 100.0% |
| `BossaNova (MP-7).MID` | Bossanova | 59 | 59 | 0 | 0 | 100.0% |
| `Rock 1.MID` | Rock 1 | 29 | 28 | 0 | 1 | 96.6% |
| `Rock 3.MID` | Rock 3 | 33 | 32 | 0 | 1 | 97.0% |
| `March 2-4.MID` | March 2/4 | 19 | 17 | 0 | 2 | 89.5% |
| `Swing.MID` | Swing | 27 | 27 | 0 | 0 | 100.0% |
| `Jazz Waltz.MID` | Jazz Waltz | 17 | 15 | 1 | 1 | 88.2% |
| `Meringue.MID` | Meringue | 61 | 61 | 0 | 0 | 100.0% |
| `Cha Cha.MID` | Cha-Cha | 67 | 67 | 0 | 0 | 100.0% |
| `Beguine (MP-7).MID` | Beguine | 35 | 35 | 0 | 0 | 100.0% |
| `Habenera.MID` | Habanera | 24 | 24 | 0 | 0 | 100.0% |
| `Slow Rock (MP-7).MID` | Slow Rock | 33 | 31 | 0 | 2 | 93.9% |
| `Rock 2.MID` | Rock 2 | 29 | 29 | 0 | 0 | 100.0% |
| `Rock 4.MID` | Rock 4 | 33 | 30 | 1 | 2 | 90.9% |
| `March 6-8.MID` | March 6/8 | 27 | 25 | 0 | 2 | 92.6% |
| `Latin Swing.MID` | Latin Swing | 27 | 27 | 0 | 0 | 100.0% |
| `Beguine & Slow Rock (MP-7).MID` | Beguine + Slow Rock | 44 | 42 | 0 | 2 | 95.5% |
| `Rumba & BossaNova (MP-7).MID` | Rumba + Bossanova | 82 | 82 | 0 | 0 | 100.0% |

Across the 20 single rhythms and the two combined files, **836 of 854
compared events match** (precision 0.995, recall 0.984). Four events are
extra and fourteen are missing.

Perfect matches include Samba, Rumba, Tango, Bossanova (MP-7), Meringue,
Cha-Cha, Beguine (MP-7), Habanera, Rock 2, Latin Swing and the Rumba +
Bossanova combination. The shared Tambourine layer matches in every file, and
the Quijada matches everywhere it appears.

The compound grid is validated by March 2/4, March 6/8 and Slow Rock: their
ticks land on the same 6-columns-per-beat grid, and the disabled columns are
skipped just as the library does. The combined files confirm the OR/AND
composition rule.

### Minipops Owner's Manual comparison

The manual's **AVAILABLE RHYTHMS** chart was compared with the MIDI files and
the library grid. Where the manual and the MIDI agree and libpops differed,
libpops was changed to match them.

The direct manual-versus-library check is in the table below. Each transcribed
figure in [rhythms.md](rhythms.md) is one repeating unit; it is repeated to the
library's full 64-column cycle and compared column for column with the composed
pattern, restricted to the twelve voices the chart lists. `figure` is the
printed length in columns; its repeat sign fills the rest of the cycle.
`tools/validate_manual.py` produces the table.

| Rhythm (manual) | libpops rhythm | figure | compared | match | extra | missing | accuracy |
|---|---|---:|---:|---:|---:|---:|---:|
| Waltz | Waltz | 32 | 8 | 8 | 0 | 0 | 100.0% |
| Samba | Samba | 64 | 31 | 31 | 0 | 0 | 100.0% |
| Mambo | Mambo | 32 | 34 | 34 | 0 | 0 | 100.0% |
| Rumba | Rumba | 64 | 43 | 43 | 0 | 0 | 100.0% |
| Tango | Tango | 32 | 20 | 20 | 0 | 0 | 100.0% |
| Bossanova | Bossanova | 64 | 29 | 29 | 0 | 0 | 100.0% |
| Rock 1 | Rock 1 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| Rock 3 | Rock 3 | 32 | 36 | 36 | 0 | 0 | 100.0% |
| March 2/4 | March 2/4 | 16 | 8 | 8 | 0 | 0 | 100.0% |
| Swing | Swing | 32 | 24 | 24 | 0 | 0 | 100.0% |
| Jazz Waltz | Jazz Waltz | 32 | 10 | 10 | 0 | 0 | 100.0% |
| Meringue | Meringue | 64 | 31 | 31 | 0 | 0 | 100.0% |
| Cha-Cha | Cha-Cha | 64 | 37 | 37 | 0 | 0 | 100.0% |
| Beguine | Beguine | 32 | 40 | 40 | 0 | 0 | 100.0% |
| Habanera | Habanera | 32 | 18 | 18 | 0 | 0 | 100.0% |
| Slow Rock | Slow Rock | 16 | 36 | 36 | 0 | 0 | 100.0% |
| Rock 2 | Rock 2 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| Rock 4 | Rock 4 | 32 | 34 | 34 | 0 | 0 | 100.0% |
| March 6/8 | March 6/8 | 16 | 24 | 24 | 0 | 0 | 100.0% |
| Latin Swing | Latin Swing | 32 | 24 | 24 | 0 | 0 | 100.0% |

Across the twenty single rhythms, **543 of 543 compared events match** (no
extra or missing hit) on the twelve chart voices, and every `Enable` row in the
transcription agrees with the library's step-enable mask. The chart is notation,
not a column dump, so this check rests on the transcription; the manual's three
*(additional)* sounds have no row and are not part of it.

The remaining row differences are cases where the manual agrees with the
library and the MIDI file differs:

- **Mambo**: the MIDI has an extra Bass hit at column 24 that the manual does
  not show.
- **Rock 1**: the MIDI omits the Bass hit at column 28 that the manual shows.
- **Rock 3**: the MIDI omits the Snare 2 hit at column 24 that the manual
  shows.
- **Rock 4 Snare 1 / Snare 2**: the MIDI has Snare 1 at column 20 instead of
  the manual's column 24, and omits the manual's Snare 2 at column 24.
  The Bass row now matches after the fix above.

The manual chart has no Tambourine, Guiro or Quijada row, so it cannot settle
the remaining Guiro differences.

### Current discrepancies

- **Mambo**: one extra Bass hit in the MIDI at column 24; the manual and
  library agree without it.
- **Rock 1**: one Bass hit at column 28 is present in the manual and library
  but absent from the MIDI.
- **Rock 3**: one Snare 2 hit at column 24 is present in the manual and
  library but absent from the MIDI.
- **Rock 4**: Snare 1 is at column 20 in the MIDI and at column 24 in the
  manual and library; Snare 2 at column 24 is in the manual and library but
  not the MIDI. The Bass row now matches.
- **Waltz / Jazz Waltz Guiro**: the library gate opens at column 16 and stays
  open across the disabled columns into column 24; the MIDI has a fresh Guiro
  onset at column 24 instead. This is tied to the library's deliberately
  rotated 3/4 mask — the reference hole pattern is rotated by four columns so
  that all four Waltz snares keep sounding — and to the gate interpretation of
  the Guiro.
- **Compound Guiro**: the three compound MIDI files omit the short Guiro
  strokes at columns 12 and 28, which the library gate produces. This is the
  only systematic difference in the March 2/4, March 6/8 and Slow Rock files;
  their Bass, Rimshot/Snare and Cymbal rows match exactly.

## MP-7 versus SR-95

The SR-95 and MP-7 files are identical for most rhythms. They differ where
the hardware differs:

- the SR-95 has no Rimshot, so its Bossanova and Slow Rock files use the
  Cowbell (note 56) where the MP-7 files use the Rimshot (note 37)
- the Beguine differs between the two models

The report deliberately uses the MP-7 variants, so libpops' Rimshot voice and
its Beguine grid are the ones being checked.

## Open questions

- The MIDI files are short demonstration sequences, not full pattern dumps:
  most cover only one bar and the longest cover about one cycle. The row-level
  differences listed above are measured over the covered columns only; a
  full-cycle export would settle whether the remaining Mambo and Rock rows are
  reference differences or edits in the demo sequences.
- The reference Guiro Short/Long split has no direct libpops equivalent; the
  library models one gated Guiro voice. The pattern check therefore compares
  gate openings, which is the behaviour the sequencer actually implements.
- The sound distances are measured against a recording with its own noise
  floor, room and any processing in the sample pack. They are useful for
  relative comparisons between voices, not as an absolute fidelity figure.
- The outlier choice is a robust statistical judgement (median/MAD deviation),
  not a listening test. The remaining take-to-take spread is still wider than
  the averaging suggests for envelope-sensitive voices (for example Guiro
  7.8–13.3 dB and Quijada 5.7–14.3 dB). A host that wants a confidence
  interval should keep the per-take measurements rather than the mean alone.
- The takes vary by more than sample start and level for a few voices: the
  bass `rr0`, guiro `rr0` and cymbal 2 `rr0` differ in pitch or short
  spectrum, and cymbal 1 `rr6` decays faster than the rest.
