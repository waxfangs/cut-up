# Notes for whoever works on CUT-UP next

The owner can't read code. They guide with words and feelings: keep replies short, make the small calls, one question at a time.
The look is theirs and settled: kit/look.png and kit/README.md. It is its own app, not part of HAUNT. Flat paper and ink, dry humor, not for kids.

## Done: the engine (plain C, no libraries)
| File | What it does |
|---|---|
| cut.h | everything the parts share. Start here |
| photo.c | chance, and a photo made ready: 960 wide, evened-out greys, four sizes |
| find.c | good pieces in any photo: colour patches, things against their surroundings, round things, "the thing". Best first |
| face.c, facetab.h | a small face finder (three head tilts), then an eye, a mouth, a nose and the face as pieces |
| figure.c | builds somebody: 20 ways to stand, boxes of heads, faces, hats, arms, legs, props, accidents. Every Part has a group (head, arm...) and every group a turning point: use these for stop-motion |
| words.c | names, moods, remarks, four numbers. `rude` keeps invented surnames clean |
| judge.c | the auditions (`cast_one`, 40 a photo): held together? a face? any photo? met before? Then chance picks among the good ones. Also `small_figure`, the 64 x 64, 16-grey norns picture with a limb number for every dot |
| press.c, fonts.h | the cheap press: halftone, scissor rims, slipped colour, worn ink, words as outlines at any size |
| show.c | the pictures of thinking: printing, looking, auditions, meeting. 1024 x 768. Everything shown is real |

A figure is fixed by photo + seed + list of people already known (Sig). To keep somebody, save the Figure and the photo, not only the seed: the code will change.
Pass the Sigs of the wall to `cast_one` so that nobody comes twice, and skip names already on the wall.

## Done: the app (0.3)
| File | What it does |
|---|---|
| main.c | window, buttons, speaker, finder and wall. Never does anything slow itself, except reading one wall square at a time |
| stage.c, stage.h | the worker: thinking, cutting, saving, opening. Hands whole pictures over with `put(page, poses)`; sounds that go with the next picture: `ev()` |
| scenes.c | the finder's frame, the cutting (`scene_cut`), the KEPT stamp, letting go, wall squares |
| keep.c, keep.h | people/0001.who, one file each, in checksummed boxes. Written as .new, then renamed |
| sound.c | every snip, slap and note of kit/flat/snd.py, made at the start, mixed live |
| cam.c, video.c, input.c, log.c | from Specimen, unchanged but for the name |
| trimui/launch.sh | also opens the Brick's own speaker volume and puts it back (learned from FERRIC) |

show.c got a few doors at its end (`show_table`, `show_scissors` ...) so the cutting uses the same table. The thinking's pictures are
byte for byte what they were: check with tools/film before and after touching show.c or press.c.

## Done: off the poster and onto the stage (0.4)
The owner dropped the norns idea for this app ("cool for SPECIMEN, doesn't work for this"): the people live here instead, like a tamagotchi
without the guilt. Nobody gets sick or dies, nothing nags.
| File | What it does |
|---|---|
| puppet.c, puppet.h | a Figure as loose scraps with joints. Printed once (on black and on white, which gives the see-through), then only moved. Eyelids. What's carried goes with the hand |
| alive.c, alive.h | everything they do. One loop, 12 poses a second, on the stage's worker (JOB_ALIVE): `act` (things with a beginning and an end), `step` (dance steps), `scene` (two people), `serve`/`taste` (dinner), `greet` |
| song.c, song.h | the music. One tape loop each, composed on a thread of its own from name, mood and numbers; half speed idle, full speed dancing, quarter speed asleep. `song_beat` tells the dance where the tape is. Everybody shares one A |
| life.c, life.h | what they remember: people/life/0001.life. Never touches the .who files |

Buttons go through `alive_press`; main.c never draws the stage. For dinner the worker waits (`alive_parked`) while main.c shows the camera.
To add a trick: a new A_ name, a case in `act`, and put it in IDLE, BY or a scene. Stay under `p->lim[...]` for heads and legs, or they come loose.
`keep_norns` and the NORN box are still in every file, unused.

## Done: CUT OUT (0.5)
Y on a poster. A sheet for Cricut's Print Then Cut: CUT/0003-name.png (puppet) and CUT/0003-name-stickers.png. 300 dpi, see-through, trimmed.
| File | What it does |
|---|---|
| cutout.c, cutout.h | `sheet_plan` (shapes with a 2.4 mm white border, tabs and 4.2 mm holes, then packing into 6.75 x 9.25 in), `sheet_print`, `cutout_run` (the screen; runs on the stage's worker, JOB_CUT) |
| png.c, png.h | a small PNG writer. Written as .new, then renamed. The note for the page is a tEXt |
| send.c, qr.c | the page with the sheets, from FOSSIL. Only on while the screen is open, behind five letters |

`press_grain` in press.c makes the dots coarser or finer; 1 is what the app always had, and anything but the sheets must leave it at 1.
Words (0.5): words.c `FIT` keeps the poster line's parts in one drawer; `they_say` gives stage remarks from name, mood and numbers; alive.c `words` never repeats the last 24.
`make cutsheet`, then `cutsheet photo.raw outdir 0 30 [stickers]` prints sheets. What to check: pieces = islands, holes = 2 x (pieces - 1), nothing thinner than 2.7 mm.

## Testing without the hardware
`sh tools/mk.sh` builds the tools into /tmp. `tools/raws.py` makes test photos (fixed paths, change them). `sheet.py` prints a wall, `norns.py` the same people on the norns,
`many_a` builds thousands with memory checks, `film` draws the thinking. WORST=1 shows the rejects, RAWDICE=1 skips the auditions.

The app: `make pretend` (camera made of files, buttons from a list: test/pretend.h; MASH=1 presses anything), `make keeptest` (damaged files, a full
card), test/cutfilm.c (the cutting alone). Without SDL's headers: SDLINC=-Itest/sdl SDLLIB="-L... -lSDL2". GitHub runs a walk through the app with
memory checks on every push. On other branches than main the zip appears on the Releases page as a test build.

`make alivefilm people-maker`: the stage alone as film and sound, with buttons from a list (test/alivefilm.c). FAST=1 with memory checks and a long random list is the best way to shake it.

## Where it stands
0.5.1: a tidy up. X on the wall undoes a let go (`keep_bring_back`), Y on the wall goes straight to the stage, held D-pad runs along, CUT OUT remembers puppet or stickers.
0.5: CUT OUT and better words. 160 puppet sheets and 64 sticker sheets checked, buttons mashed on the CUT screen with memory and thread checks. Never yet cut on a real Cricut.
0.4: the stage. See above. A pose costs about 2 to 3 ms on a desktop, music under 1 % of one core.
0.3, after the owner's first go on the real Brick: showing all 40 auditions was too much and lagged. Still 40 are tried, unseen; three step forward
(the winner and the two best who look different, `finalists` in stage.c). The printed photo is now drawn once and copied (`backdrop` in show.c).
Don't go back to showing them all.
0.2 was a tidy up: a camera's microphone no longer restarts the speaker, HOLD STILL on the press, late presses can't send anybody away,
neighbours and STAY open without reading the card twice. Memory stays near 74 MB over 39 photos; a wall of 500 works.
Tested (0.1 and again for 0.2): 7 minutes of random presses with the camera pulled in and out, once with memory checks and once with thread checks: clean. 80 people cut
under memory checks: clean. Not yet on a real Brick Pro: speed, speaker, real camera, buttons.
316 photos, 4424 people with memory checks on: nothing crashed, no two built the same. Faces: found in 3 of 6 stock photos of people (the ones
facing the camera), no false ones in 310 others. On a desktop: about 0.25 s to look at a photo and 0.03 s for forty auditions without pictures.
Never run on a real Brick Pro, never with the real camera.
