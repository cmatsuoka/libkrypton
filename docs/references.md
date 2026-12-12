# References

## Owner's manuals and official documentation

- **Korg KR-55 Owner's Manual** - download page:
  <https://www.korg.com/us/support/download/product/1/397/>. Primary
  source for panel layout and operation: rhythm and variation selection,
  Start/Stop, tempo, volume and the fill-in/break controls.

## Analysis articles

- **Tom Wiltshire, "Analogue Drums: Korg KR-55"** (Electric Druid, 2024) -
  <https://electricdruid.net/analogue-drums-korg-kr-55/>. Detailed
  reverse-engineering analysis: ROM pattern storage and address generation, the
  diode matrices and 4052 instrument multiplexing, the true 80-pattern count,
  and the noise/ring generators and per-voice circuits (bass drum, snare,
  cymbal, hi-hats, congas/toms, rimshot, claves, cowbell). Its address/bit model
  is used to decode the ROM image below and to cross-check this project's
  rhythm chart. It is also the source for the button priority rules: the
  sixteen rhythm selectors and the three A/B/C variation switches are
  break-before-make +5V chains, so the furthest-right/upper button wins, with
  the variation chain running right-to-left C → B → A. The article further
  notes that an active intro or fill-in forces A10-A9 to `00` until the bar
  line resets.

- **Peter Barata, "Korg KR-55 Cymbal, Hi-Hat, & Cowbell Synthesis"**
  (Baratatronix) -
  <https://www.baratatronix.com/blog/korg-kr-55-cymbal-hi-hat-and-cowbell-synthesis>.
  Synthesis-level notes for the three Ring-driven voices, drawn mainly from
  Electric Druid's analysis and re-drawn as block diagrams. The cymbal section
i describes strike and sustain paths and the hi-hat section frames the
  open/closed interaction as a comparator-latch choke group. Used as a
  secondary corroboration of the ring-generator tunings and of the
  hi-hat latch reading that the library's closed-hat reset implements.

## Emulation and third-party documentation

- **Cherry Audio, KR-55C User Guide** -
  <https://docs.cherryaudio.com/pdf/KR-55C%20User%20Guide.pdf>. A software
  emulation of the KR-55 family. Used as a secondary reference for the
  documented 50–71% swing range and for operational details not covered by the
  owner's manual: the next-eighth-note fill start with a truncated fill, and
  the alternate-fill thresholds. Treat these operational details as
  emulation-specific unless confirmed by the owner's manual or schematic. It is
  not treated as authoritative for the original hardware's swing circuit: its
  "every other 16th note" description conflicts with the decoded ROM and is
  recorded as an alternative model on [swing.md](swing.md).

## ROM images

- **Korg KR-55 mask-ROM image** (2 KB, `uPD2316EC-608`). Used as an
  independent check on the owner's-manual rhythm chart: the decoded steps
  reproduce the group ordering implied by the `a`/`b`/`c` diode matrix and
  confirm the 48 main rhythm patterns. The decoding scheme and group mapping are
  summarized in `docs/rhythms.md`.

## Service manuals and schematics

- **Korg KR-55 Service Schematics** -
  <https://www.electricdruid.net/documents/KR55ServiceSchematic.pdf>.
  System block diagram (tempo oscillator, memory, tone i generator,
  amplifier, intro/fill-in and 9-key control); `KLM-198` logic circuit
  diagrams (instrument select, trigger matrix); Voice circuits -
  Metallic/Noise, Bass Drum, Snare Drum, Rimshot/Claves/Cowbell,
  Conga/Tom and Cymbal/Hi-Hat; Signal mixer. Provides information for
  voice topologies, component values and the summing network used by
  the synthesis model.

## Sample sets

- **Ed Vargo samples** - the Korg Rhythm 55 preset beatbox set: mono,
  normalized, 44.1 kHz WAV one-shots of the ten voices
  (kick, snare, open and closed hi-hat, cowbell, tom, cymbal, claves,
  rimshot and conga), used for the voice measurements and the A/B
  validation. Collected by **Ed Vargo, October 1995**.

- **Electric Druid per-voice recordings** - the "Analogue Drums: Korg
  KR-55" article (<https://electricdruid.net/analogue-drums-korg-kr-55/>)
  also hosts single-voice recordings made from the analysed unit. Its
  high-conga and tom-tom one-shots are the calibration references for those
  two voices (see `docs/instruments.md` and `docs/validation.md`).

- **Concrete Collage, "Concrete 55 - Compilation & Sample Pack"** (2019) -
  <https://concretecollage.bandcamp.com/album/concrete-55-compilation-sample-pack>.
  Multi-hit one-shots of Ohmwerk's KR-55 covering all twelve voices, recorded
  through an Elysia Karakter 500 for extra edge. Distributed as 24-bit/48 kHz
  WAVs (plus an Ableton Live kit), with raw and "EQ 2022" variants of the kick
  and cymbal. Used as an independent second reference for the toms and congas
  and as a cross-check for the remaining voices. The outboard processing is
  treated as capture coloration, not instrument content.
