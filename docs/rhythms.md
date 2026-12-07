# Rhythm patterns

Rhythm and intro/fill-in patterns decoded from the KR-55 mask-ROM. The ROM is
the authoritative source: every step below is the exact trigger data stored in
the machine. There is no accent or volume field in the ROM, so all hits in a
column play at the same level; loudness is set only by the panel's six volume
groups and the master volume.

`O` is a hit and `-` is a rest. 4/4 rhythms are two measures on a
sixteenth-note grid (32 steps), 3/4 and 6/8 rhythms use the 24-step window, and
the 5/4 rhythms are a single 20-step measure. Intro and fill-in patterns are
one measure of the playing meter: 16 steps in 4/4, 12 steps in the 6/8 Ballad,
and 20 steps in 5/4. Under a 3/4 or 6/8 meter a stored 16-step figure plays
its first 12 steps, so the intro/fill-in stays one measure.

Sections are in **front-panel order** (buttons 1–16). Each group's three
patterns are the A/B/C variations selected by the panel variation buttons.

## Intro / Fill-in playback

The two lamps above the Intro/Fill-in button report which curve a press will
trigger. Stopped, the left (intro) lamp is lit and a press plays the group's
intro, then continues into the main pattern. Running, the right (fill-in) lamp
is lit and a press requests the fill-in, which replaces the next measure. A
full fill-in is the closing bar of the phrase, so the basic rhythm restarts at
its first step afterwards; a fill requested during the second measure starts
on the next cycle's first measure and still returns to step one. During the
final quarter of the cycle (the last two beats of the second measure in 4/4,
and the last six steps in 3/4 or 6/8) the left lamp lights again and a press
plays the tail of the intro up to the bar line instead — the short fill —
after which the main pattern resumes on the next bar line.

When no A/B/C bank is latched, Start/Stop begins the bank 0 loop and alternates
the intro and fill-in. Intro/Fill-in from the stopped state instead arms the
counter reset so the intro repeats alone, and in 5/4 the two buttons give the
same one-bar loop because the intro and fill-in share one curve.

## Changing rhythm while running

The step counter is separate from the rhythm address lines, so a running
selection does not reset the beat. Pressing a different group moves A8-A5
immediately while the counter keeps its current step. If an intro or fill-in
is latched, A10-A9 stay at `00` and the new group's corresponding bank-0 figure
takes over at that same step; the fill does not wait for the next cycle.

The shorter meters reset the counter through a diode matrix that decodes the
exact terminal state (24 steps for 3/4 and 6/8, 20 for 5/4). It is not a
greater-or-equal test, so switching to a shorter meter after that step has
already passed misses the reset. The five-bit counter then runs on to its
natural 32-step overflow, reading the rest of the new pattern's 32-step slot,
and locks into the new meter from step zero on the next wrap. A switch made
before the new reset step behaves normally. The library stores only the played
tail of a native 24- or 20-step pattern, so the unwritten remainder is modelled
as silence rather than as unknown ROM bytes.

With `KRYPTON_APPLY_NEXT_CYCLE`, a selection made during a fill takes effect on
the bar line where that fill ends, so the first main pattern heard afterwards
is the new rhythm. Changes made in the main pattern keep the older rule: finish
the current cycle, then start the new selection at step zero.

## Panel selection and beat

The sixteen group buttons are arranged in two rows of eight. The upper row
holds groups 9-16 and the lower row groups 1-8. Electrically they are one
series break-before-make +5V chain, so the highest group number wins the ROM
address; that also covers the manual's "rightmost wins, upper wins" cases
[Electric Druid]. The library exposes that as a bit mask: bit `n` is the button
of group `n + 1`.

The special beat buttons modify the group that wins the selection:

- `WALTZ` combined with another group forces triple time. It has a direct
  counter-reset contact, so it acts even when a higher button wins the ROM
  address. A 3/4 bar uses 12 of the 16 steps in each physical ROM bar, so the
  hardware reads the main pattern in the order 31-24, 19-16, 15-12, 11-8, 3-0
  (skipping addresses 23-20 and 7-4), which is its early reset of the step
  counter.
- `5/4` combined with another group forces five-four. Its reset contact also
  acts regardless of the ROM winner. The main pattern is cut to its first 20
  steps, and the intro and fill-in become one curve so the left lamp stays on.
- `BALLAD` has no separate reset contact. It forces the 24-step cycle only
  when it is the winning ROM address; `BALLAD` held with a higher button
  leaves that 4/4 pattern in 4/4. When several reset sources are active, the
  shorter cycle wins: `5/4`, then 24-step triple time, then 4/4.

The `a`/`b`/`c` and `SWING` diodes connect to shared wired-OR buses, so every
held button contributes its voice routing and swing even after it loses the
ROM address. This is why Swing held with a higher button still applies swing,
and why a lower button's `c` line can swap toms for congas while the winner's
`a` line keeps the cowbell. The pattern view resolves its voices through the
same OR buses, so it shows the routing the hardware would actually fire, not
just the winning group's stored route. Ballad alone is 6/8 and uses the same
24-step early-reset window as the 3/4 groups. It also runs on the same step
clock as every other group; the chart's triplet feel is not a tempo change.

The three A/B/C bank buttons are a separate selector from the sixteen rhythm
buttons. Like the group buttons they are a mechanical break-before-make +5V
priority chain, wired right-to-left C → B → A, so a simultaneous press gives
the furthest-right button the bank and cuts power to the others [Electric
Druid]. Thus A+C, B+C or A+B+C plays C, A+B plays B, and A alone plays A.
While an intro or fill-in is playing the control logic temporarily forces
A10-A9 to `00` (bank 0) regardless of the held bank, until the bar line resets
[Electric Druid]. The library exports the bank as a bitmask (A = 1, B = 2,
C = 4) and resolves a multi-button mask with the same C > B > A priority.

The 100 kΩ pull-downs define the unlatched states. With no rhythm button held,
A8-A5 stay at 0000, so the machine falls back to group 1 (Waltz) in 3/4 with
all a/b/c lines low and no auto-swing. With no A/B/C button latched, A10-A9
stay at 00, which is bank 0: the group's intro and fill-in figures become the
running pattern and alternate measure by measure (16+16 steps in 4/4, 12+12
in 3/4 or 6/8, and the shared 20-step curve in 5/4). With neither bank
latched, the Waltz intro/fill-in pair loops over the 24-step 3/4 cycle with
toms and rimshot routing.

## Swing

The Swing Beat control, the `SWING ONLY` / `ALL RHYTHMS` switch, the Group 10
auto-swing line, the timing model, and the remaining hardware uncertainties are
covered in [swing.md](swing.md).

## Voice codes

| Code | Voice | Code | Voice |
|---|---|---|---|
| BD | Bass Drum | SD | Snare Drum |
| HH1 | Hi-Hat 1 | HH2 | Hi-Hat 2 |
| CY | Cymbal | RS | Rim-Shot |
| LC | Low Conga | HC | High Conga |
| CL | Claves | CB | Cow Bell |
| BT | Bass Tom | TT | Tom-Tom |

## ROM layout

The ROM stores one byte per step, addressed by `step + 32·group + 512·bank`,
with active-low data (`0` fires a voice). The step counter counts down, so
musical step `p` is address `31 − p`. Variation banks map to the three panel
variations; bank 0 holds the intro and fill-in. In 3/4 each physical 16-step
bar plays 12 steps, skipping addresses 23-20 and 7-4, so a 3/4 pattern reads
addresses 31-24, 19-16, 15-12, 11-8, 3-0. Bits 0–5 are Bass Drum, Snare,
Cymbal, Hi-Hat 1, Hi-Hat 2 and Low Conga/Bass Tom. Bits 6–7 are multiplexed to
High Conga/Tom, Rim-Shot, Cow Bell and Claves according to each group's
instrument-select lines. All columns play at the same level; there is no
accent track.


## Waltz (panel 1)

*3/4*

### Waltz

```
BD  O-----------O-----------
SD  ----O---O-------O---O---
CY  O---O---O---O---O---O---
```

### Jazz Waltz

```
BD  O-----------O-------O---
SD  ----O---O-----O-----O---
CY  O---O--OO---O---O--OO---
```

### Rock Waltz

```
BD  O-----------O---------O-
SD  ----O---O-------O---O---
CY  O-----------------------
HH1 O-O-O-O-O-O-O-O-O-O-O-O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O-------O-O- O---O-------O---
SD  O-O-O-O-----O-O- --O-----------O-
BT  ------O--------- ------------OOOO
TT  --O------------- ----OOOO--------
```


## Ballad (panel 2)

*6/8*

### Ballad 1

```
BD  O---------O-O---------O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-
RS  ------O-----------O-----
```

### Ballad 2

```
BD  O---------O-O---------O-
SD  ------O-----------O-----
HH1 O-O-O-O-O-O-O-OOO-O-O-O-
```

### Ballad 3

```
BD  O---------O-O---------O-
SD  ------O-----------O-----
CY  O-O-O-O-O-O-O-OOO-O-O-O-
```

### Intro / Fill-in

```
    INTRO        FILL-IN
BD  O---------O- O---------O-
SD  --OOO-O-O-O- O-O-O-O-O-O-
HH1 O-O-O-O-O-O- O-O-O-O-O-O-
BT  ------O-O-O- ------O-O-O-
TT  --OOO------- O-O-O-------
```


## 5/4 Beat (panel 3)

*5/4*

### 5/4 Beat 1

```
BD  O-----------O-------
SD  ----O---O-------O---
CY  O---O--OO---O---O---
```

### 5/4 Beat 2

```
BD  O-----O-----O---O---
CY  O-----O-----O---O---
HH1 O-O-O-O-O-O-O-O-O-O-
LC  --O-----O-----------
HC  ----O-O-------O-OOOO
RS  O-----O-----O---O---
```

### 5/4 Beat 3

```
BD  O-----O-----O---O---
SD  ------O-----O---O---
HH1 O-O-O-O-O-O-OOOOOOOO
HH2 --------------O---O-
```

### Intro / Fill-in

The 5/4 intro and fill-in are the same 20-step pattern.

```
BD  O---O---O---O---O---
SD  ------------OOOO----
HH1 O-O-O-O-O-O-O-O-O-O-
HH2 --O---O---O---O---O-
LC  ----------------OOOO
HC  --------------OOOO--
```


## Mambo/Rumba/Beguine (panel 4)

*4/4*

### Mambo

```
BD  O-----O-O---O---O-----O-O---O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
LC  ------------O-O-------O-----O-O-
HC  ----O-----O---------O-----O-----
CL  O---O---O---O---O---O-O-O---O-O-
```

### Rumba

```
BD  O-------O---O---O-------O---O---
HH1 O-OOO-O-O-O-O-O-O-OOO-O-O-O-O-O-
LC  ------------O-O-------------O-O-
HC  O-----O-O-------O-----O-O-----O-
CL  O-----O-----O-------O---O-------
```

### Beguine

```
BD  O-------O---O---O-------O---O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
LC  O-------O---O---O-------O---O---
HC  --O---O---O---O---O---O---O---O-
CL  O-----O-----O-------O---O-------
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O-------OO-OO-O- O--O--O-O--O--O-
SD  --------O---O-O- O--O--O-O--O--O-
CY  --------OO-OO-O- --------O--O--O-
HH1 O-O-O-O-OO-OO-O- ----------------
LC  ------O-O---O-O- -----------O--O-
HC  --------OO-OO--- --------O--O----
CL  --------O---O--- ----------------
```


## Pops group (panel 5)

*4/4*

### Pops 1

```
BD  O-----O-O-------O-O---O-O-----O-
CY  O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
RS  ----O-------O-------O-------O---
```

### Pops 2

```
BD  O-----O-O-----O-O-----O-O-----O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
RS  ----O-------O-------O-------O---
```

### Pops 3

```
BD  O-----O-O-----O-O-----O-O-----O-
SD  ----O-------O-------O-------O---
HH1 O-OOO-OOO-OOO-OOO-OOO-OOO-OOOOO-
HH2 ------------------------------O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  --------O---O--- O-----O-O-----O-
SD  ------------OOOO ----O-------O---
HH1 --------OOO-O--- O-O-O-O-O-O-O-O-
HH2 ----------O----- ----------------
BT  ---------------- ----------O-O---
RS  O---O---O------- ----------------
```


## Rock 4/5/6 (panel 6)

*4/4*

### Rock 4

```
BD  O--O------O-----O-OO------O---O-
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
HH2 ------------------------------O-
```

### Rock 5

```
BD  O------OO-O-----O-O---O---O---O-
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
```

### Rock 6

```
BD  O-----O-O--O--O-O-----O-O-O---O-
SD  ----O-------O-------O-------O---
HH1 O-O---O---O---O---O---O---O-O-O-
HH2 --------------------------O---O-
CB  O---O---O---O---O---O---O---O---
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---OOOO O---O---O---OOOO
SD  OO-O----OO-O--O- OOOO----------O-
HH1 ---------------- O-O-O-O-O-O-O-O-
HH2 ---------------- --O---O---O---O-
BT  --------OO--O--O --------OOOO----
TT  ----OO-O-------- ----OOOO--------
```


## Rock 10/11/12 (panel 7)

*4/4*

### Rock 10

```
BD  O---------O---O---O---O---O---O-
SD  ----O-------O-------O-------O---
CY  O---O---O---O---O---O---O---O---
HH1 O-----------------------------O-
HH2 ------------------------------O-
```

### Rock 11

```
BD  O-------O-O-------O---O---O---O-
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
HH2 --O---O---O---O---O---O---O---O-
```

### Rock 12

```
BD  O-------O-O-----O-------O-O---O-
SD  ----O-------O-------O-------O---
HH1 O-OOO-OOO-OOO-OOO-OOO-OOOO-OOO-O
HH2 -------------------------O---O--
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O--- O---O---O---O---
SD  ------------OO-- ----OO-O-O--OO--
HH1 ----------O-O--- O-O-O-O-O-O-O-O-
HH2 ----------O----- --O---O---O---O-
BT  --------------OO ----------OO--OO
```


## Disco 4/5/6 (panel 8)

*4/4*

### Disco 4

```
BD  O--O--O---O---O-O--O--O-OO--OO--
SD  ----O-------O-------O-------O---
HH1 OOOOOOOOOOOOOOOOOOOOOOOOOO-OOO-O
HH2 -------------------------O---O--
```

### Disco 5

```
BD  O--O----O-OO---OO--O----O-OO-O-O
SD  ----O-------O-------O-------O---
HH1 O-OOO-OOO-OOO-OOO-OOO-OOOO-OOO-O
HH2 -------------------------O---O--
```

### Disco 6

```
BD  O---O---O---O---O---O---O----O-O
SD  ----O-------O-------O-------O---
HH1 OOO-OOO-OOO-OOO-OOO-OOO-OOO-OOO-
HH2 --O---O---O---O---O---O---O---O-
BT  -------------O---------------O--
CB  O---O---O---O---O---O---O---O--O
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O--OO--O O---O---O---O--O
SD  --------O---O-OO OO--OO--OO--O-OO
CY  ---------------- --O---O---O-----
BT  ---------------- ------------O-OO
TT  ---------------- --------OO------
```


## Fox Trot/Shuffle/March (panel 9)

*4/4*

### Fox Trot 1

```
BD  O---O---O---O---O---O---O-----O-
SD  --O---O---O---O---O---O---OOO-O-
```

### Shuffle 2

```
BD  O---O---O---O---O---O---O---O---
SD  ----O-------O-------O-------O---
HH1 O--OO--OO--OO--OO--OO--OO--OO--O
```

### March 3

```
BD  O---O---O---O---O---O---O---O---
SD  --O---O---O---O---O---O---O---O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O--- O---O-----O-O---
SD  O---O--OO-O-O-O- O-O-OOOO--O-O---
```


## Swing (panel 10)

*4/4*

### Swing 1

```
BD  O-------O-------O-------O-------
SD  ----O-------O-------O-------O---
CY  O---O-O-O---O-O-O---O-O-O---O-O-
```

### Swing 2

```
BD  O---O---O---O---O---O---O---O---
CY  O---O-O-O---O-O-O---O-O-O---O-O-
LC  ------------O-O-------------O-O-
RS  ----O---------------O-----------
```

### Swing 3

```
BD  O---O---O---O---O---O---O---O---
CY  O-------O-------O-------O-------
HH1 O---O-O-O---O-O-O---O-O-O---O-O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  ---------------- O---O---O---O---
SD  ------------O--- -O--O-O--OO--OO-
CY  --------------O- O---O-O-O---O-O-
LC  ---------------- -------------OO-
RS  O---O---O---O--- ----------------
```


## Bossanova (panel 11)

*4/4*

### Bossanova 1

```
BD  O-----O-O-----O-O-----O-O-----O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
RS  O-----O-----O-------O-----O-----
```

### Bossanova 2

```
BD  O-----O-O-----O-O-----O-O-----O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
RS  O---O---O-O---O---O---O---O-O---
```

### Bossanova 3

```
BD  O-----O-O-----O-O-----O-O-----O-
HH1 O-O-O-O-O-O-O-O-O-O-O-O-OOO-OOO-
HH2 -------------------------O---O--
LC  ------------O-O-------------O-O-
RS  O--O--O---O--O--O--O--O---O--O--
CB  O---O---O---O---O---O---O---O---
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O-------------O- O-----O-O-O-O-O-
SD  ---------------- ----O-----O-O---
HH1 ---------------- O-O-O-O-O-O-O-O-
HH2 ---------------- --------------O-
LC  --------------O- ----------O-O---
RS  O---O---O-O---O- ----O-----O-O---
```


## Cha-Cha/Samba/Afro (panel 12)

*4/4*

### Cha-Cha

```
BD  O-----O-O-----O-O-----O-O-----O-
CY  O---O---O---O---O---O---O---O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
LC  ------------O-O-------------O-O-
CB  O---O-O-O---O-O-O---O-O-O---O-O-
```

### Samba

```
BD  O-----O-O-----O-O-----O-O---O-O-
CY  ----O-------------O-------------
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
LC  ------O-----O-O-------O-----O-O-
RS  ----O-------O-----O---------O---
CB  O---O---O-O---O---O---O-O-O-O---
```

### Afro

```
BD  O-----O-O-----O-O-----O-O-----O-
SD  O-----O-O-----O---O---O-O-------
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
LC  --------O-O-------------O-O-----
RS  O---O-------O-----O---O-----O-O-
CB  O---O---O---------O---O-O-O-O---
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O-O- O-----O-O---O-O-
SD  ---------------- --O-O-O-O-------
HH1 ---------------- O-O-O-O-O-O-O-O-
LC  O---O---O---O--- ----------O-O-O-
RS  O---O---O---O--- ----------------
CB  O---O---O---O--- O---O---O-O-O---
```


## Enka/Tango/Habanera (panel 13)

*4/4*

### Enka

```
BD  O-----O-O---O---O-----O-O---O---
HH1 O-OOO-O-O-O-O-O-O-OOO-O-O-O-O-O-
```

### Tango

```
BD  O---O---O---O-O-O---O---O---O-O-
SD  --------------O---------------O-
HH1 O---O---O---O-O-O---O---O---O-O-
```

### Habanera

```
BD  O-----O-O---O---O-O---O-O---O---
SD  ------------O---------------O---
HH1 O-----O-O---O---O-O---O-O---O---
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O--OO-O-O-O- O---O---O---O---
SD  O---O--OO-O-O-O- --OO--OO--O-O-O-
CY  O---O--OO-O-O-O- ----------------
HH1 O---O--OO-O-O-O- --OO--OO--O-O-O-
```


## Rock 1/2/3 (panel 14)

*4/4*

### Rock 1

```
BD  O-----O-O-----O-O-----O-O-----O-
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
```

### Rock 2

```
BD  O-----O-O-----O-O-----O-O-----O-
SD  ----O-O-----O-------O-O-----O---
CY  O-OOO-O-O-O-O-O-O-OOO-O-O-O-O-O-
```

### Rock 3

```
BD  O---O---O-O---O-O---O---O-O---O-
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
HH2 --O---O---O---O---O---O---O---O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O--- O-----O-O-----O-
SD  ------------O-OO ----O---O-O-OO-O
HH1 ---------------- O-O-O-O-O-O-O-O-
HH2 ---------------- --O---O---O---O-
BT  ----------O----- ----------------
TT  --------OO------ ----------------
```


## Rock 7/8/9 (panel 15)

*4/4*

### Rock 7

```
BD  O------OO-O----OO------OO-OO-O-O
SD  ----O-------O-------O-------O---
HH1 OOOOOOOOOOOOOOOOOOOOOOOOOO-OOO-O
HH2 -------------------------O---O--
```

### Rock 8

```
BD  O--OO---O--O-O--O--OO---O--O-O-O
SD  ----O-------O-------O-------O---
CY  --O---O---O---O---O---O---O---O-
HH1 O---O---O---O---O---O---O---O---
```

### Rock 9

```
BD  O--OO---O--OO--OO--OO---O--OO--O
SD  ----O-------O-------O-------O---
HH1 OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO
HH2 --O---O---O---O---O---O---O---O-
BT  ------------OO--------------OO--
CB  O---O---O---O---O---O---O--O-OO-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O--- O---O---O---O---
SD  OO----------O-OO OO--OO--OO--OOOO
HH1 OOO-OOO-OOO-OOO- O-O-O-O-O-O-O-O-
HH2 --O---O---O---O- --O---O---O---O-
BT  --------OO------ --O---O---O-----
TT  ----OO---------- ----------------
```


## Disco 1/2/3 (panel 16)

*4/4*

### Disco 1

```
BD  O---O---O---O---O---O---O---O---
SD  ----O-------O-------O-------O---
HH1 OOOOOOOOOOOOOOO-OOOOOOOOOOOOOOO-
HH2 --------------O---------------O-
```

### Disco 2

```
BD  O---O---O---O---O---O---O---O---
SD  ----O-------O-------O-------O---
HH1 OOO-OOO-OOO-OOO-OOO-OOO-OOO-OOO-
HH2 --O---O---O---O---O---O---O---O-
```

### Disco 3

```
BD  O---O---O---O---O---O---O---O---
SD  ----O-------O-------O-------O---
HH1 O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-O-
```

### Intro / Fill-in

```
    INTRO            FILL-IN
BD  O---O---O---O--- O---O---O---O---
SD  --------OOO-O-OO ----O--OO--O--O-
HH1 ---------------- O-O-O-O-O-O-O-O-
HH2 ---------------- --O---O---O---O-
BT  ------O--------- ---------O--OO-O
TT  --O---O--------- -----O----------
```
