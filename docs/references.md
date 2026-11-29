# References

## Owner's manuals and official documentation

- **Korg / Keio Mini Pops-7 Owner's Manual** - 
  <https://cdn.korg.com/us/support/download/files/79a55f273067083b4566e177c9e75c7b.pdf>
  (download page: <https://www.korg.com/us/support/download/manual/1/402/4020/>).
  Primary source for the panel operation and rhythm patterns (transcribed in
  [rhythms.md](rhythms.md)).

## Service manuals and schematics

- **Korg Mini Pops-7 / Keio MP-7 service schematics** (Univertron scan) —
  <https://www.univertron.com/SAS/manuals/Korg/Minipops%207/> (archived copy:
  <http://web.archive.org/web/20221117104815/http://www.univertron.com/SAS/manuals/Korg/Minipops%207/>).
  Two 300 dpi sheets: `Minipops7-1.jpg` covers the rhythm-selector OR/AND
  matrix, the tempo control, the A/B bank switch and the power supply;
  `Minipops7-2.jpg` is the "MP-7 OVER-ALL CIRCUIT DIAGRAM" with the voice
  filters and levels, the PRE OUT/balance/mixer network, the rhythm-selector
  matrix and the Start/Stop wiring. These corroborate the panel topology and
  the per-voice band-pass centers (for example 5.6 kHz Cymbal 1, 5.5 kHz
  Hihat, 4.6 kHz Tambourine) used by the synthesis model.
- **electro-music.org DIY forum, "Korg Mini Pops 7 percussion module"** —
  <https://electro-music.org/forum/topic-35600.html> (page 2:
  <https://electro-music.org/forum/topic-35600-25.html>). A two-page field
  thread on the Keio MP-7 / Univox SR-95 hardware. The relevant drawings
  include a clearer drawings of the **Guiro** and **Quijada** voices.

## Sample collections and recordings

- **Forgotten Keys, Univox SR-95 / Keio MP-7 sample collection**. The source
  of the recorded samples and pattern MIDI files used in [validation](validation.md).

## Emulators and models (cross-checks)

- **BucketPops 1.1.3** - Used
  as a behavioral comparison: rhythm patterns, combination rules, tempo and
  lamp behavior.
- **fm1-dock Minipops** — <https://github.com/joakimeriksson/fm1-dock>. An
  independent open-source C implementation of the same voices.

## Notes and field reports

- **JonDent, "Korg Mini Pops 7"** —
  <https://djjondent.blogspot.com/2015/03/korg-mini-pops-7.html>. Historical
  and circuit-level notes on the unit.
- **Tubbutec, "Individual Outputs for Korg Mini Pops 7"** —
  <https://tubbutec.de/blog/individual_outputs_mp7/>. Voice routing and
  output-topology notes that corroborate the mixer structure.
- **The electro-music thread above also reports the SR-95/MP-7 differences**
  (both use the same Keio board with parts left off for the cheaper model):
  the SR-95 replaces the rimshot with the cowbell and plays the Beguine with
  the Rumba clave where the MP-7 plays Cymbal 1 on the second eighth of each
  two-bar sequence. The rhythm matrix is diode-programmed with spare pads for
  either variant, which matches the Beguine entry in [rhythms.md](rhythms.md).
  The transistor and diode cross-references (`2SA564`→`BC258`, `2SC644`→`BC182`,
  `2SC828`→`BC167`, `WG713`→`1N4148`) are hardware-only and do not affect the
  model.
