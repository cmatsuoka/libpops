# Validation report

This report compares libpops against independent references:

- **Sound**: the Forgotten Keys Univox SR-95 / Keio MP-7 sample collection,
  recorded in 24-bit 44.1 kHz WAV format. All comparisons use the first
  round-robin take (`rr0`) of each instrument.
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
- reference samples: mono, 24-bit, full natural tail
- libpops render: one instrument, velocity 127, factory mix, mono left
  channel (the same tap `make_abc_comparison.py` uses)
- comparison window: the reference sample's own length plus 50 ms, capped at
  8 s, so no source tail is cut at a fixed boundary
- both takes are peak-normalised, so absolute level is not part of the
  comparison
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

| Voice | Kind | Peak sample / libpops | Centroid sample / libpops | Cents | T20 sample / libpops | Env dB | Spec L1 |
|---|---|---:|---:|---:|---:|---:|---:|
| bass | tonal | 59 / 59 | 58 / 59 | +3 | 122 / 122 | 3.24 | 0.161 |
| snare1 | noise | 4394 / 3988 | 5785 / 6287 | -168 | 150 / 140 | 3.40 | 0.309 |
| snare2 | noise | 4450 / 2045 | 5151 / 5250 | -1346 | 90 / 115 | 3.49 | 0.447 |
| small_bongo | tonal | 625 / 625 | 620 / 625 | -1 | 25 / 25 | 3.74 | 0.268 |
| large_bongo | tonal | 404 / 400 | 401 / 400 | -16 | 65 / 65 | 2.89 | 0.623 |
| conga | tonal | 195 / 195 | 198 / 195 | +3 | 166 / 160 | 2.23 | 0.022 |
| cowbell | tonal | 862 / 860 | 783 / 860 | -5 | 40 / 35 | 4.62 | 0.503 |
| claves | tonal | 2237 / 2237 | 2198 / 2237 | -0 | 15 / 10 | 5.62 | 0.236 |
| hihat | noise | 11647 / 7902 | 9515 / 9882 | -672 | 40 / 35 | 2.60 | 0.212 |
| rimshot | tonal | 1246 / 1247 | 1248 / 1244 | +2 | 5 / 5 | 0.00 | 0.912 |
| cymbal1 | noise | 6585 / 6447 | 7093 / 7014 | -37 | 470 / 535 | 2.27 | 0.079 |
| cymbal2 | noise | 6452 / 5529 | 5860 / 7134 | -267 | 140 / 155 | 1.68 | 0.238 |
| tambourine | noise | 4761 / 4636 | 4089 / 5511 | -46 | 90 / 80 | 3.82 | 0.603 |
| guiro | ratchet | 4544 / 4636 | 5203 / 5408 | +35 | 5 / 5 | 13.61 | 0.207 |
| quijada | ratchet | 2961 / 2952 | 2962 / 3034 | -5 | 10 / 10 | 12.89 | 0.332 |

### Summary

- **Tonal pitch**: every tonal voice is within 16 cents of the reference
  sample (bass +3, small bongo -1, large bongo -16, conga +3, cowbell -5,
  claves 0, rimshot +2). The ratchet voices are likewise close (guiro +35,
  quijada -5 cents).
- **Noise colour**: the energy centroids agree within about 1-9% for Snare 1,
  Snare 2, Hihat and Cymbal 1. Cymbal 2 and the Tambourine are brighter in
  libpops (about 20% and 35% higher centroid).
- **Envelope**: median distance 3.40 dB. The closest envelopes are Cymbal 2
  (1.68 dB), Conga (2.23 dB), Cymbal 1 (2.27 dB) and Hihat (2.60 dB).
- **Spectrum**: median L1 distance 0.268. The closest are Conga (0.022),
  Cymbal 1 (0.079), Bass (0.161) and Hihat (0.212).

### Current discrepancies

- **Snare 2 noise peak**: the reference sample's strongest partial near
  4.4 kHz is not present at the same level in libpops (peak 2045 Hz), although
  the overall centroid matches (5151 vs 5250 Hz). The sample has more
  high-frequency noise energy; libpops is slightly darker.
- **Hihat**: the sample has substantial energy above 10 kHz (peak 11647 Hz);
  libpops peaks lower (7902 Hz), while the centroid stays within 4%. The
  difference is in the extreme top octave.
- **Cymbal 2 / Tambourine brightness**: the library centroid is higher than
  the sample by about 1.2 kHz (Cymbal 2) and 1.4 kHz (Tambourine), hence their
  larger spectral L1 distances.
- **Rimshot**: the reference sample is a very short broadband click; the
  library voice is a tuned 1247 Hz stroke. Pitch matches within 2 cents, but
  the spectral shape differs (L1 0.912), because the sample is only 20 ms long
  and its energy is spread.
- **Cowbell and Claves decay**: T20 is shorter in libpops (35 vs 40 ms for the
  Cowbell, 10 vs 15 ms for the Claves), which shows up as the largest
  envelope distances among the short tonal voices.
- **Guiro and Quijada envelope**: the 13 dB figures are not a like-for-like
  decay comparison. The reference samples carry their own long tails and the
  single-trigger libpops render uses a fixed 0.3 s Guiro gate; both voices are
  better checked by the pitch and by the pattern gate behaviour below.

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
- Only round-robin take `rr0` is used. The other seven takes vary the sample
  start and level; they are not part of this report.
