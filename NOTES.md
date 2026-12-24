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

## Next: the norns
Everything is already in each file: `keep_norns(id, &who, &small)` reads name, line, mood, the four numbers, and the 64 x 64 picture with
a limb number for every dot, without opening the photo. Take net.c from Specimen. The owner says Wi-Fi works fine in their other apps.

## Testing without the hardware
`sh tools/mk.sh` builds the tools into /tmp. `tools/raws.py` makes test photos (fixed paths, change them). `sheet.py` prints a wall, `norns.py` the same people on the norns,
`many_a` builds thousands with memory checks, `film` draws the thinking. WORST=1 shows the rejects, RAWDICE=1 skips the auditions.

The app: `make pretend` (camera made of files, buttons from a list: test/pretend.h; MASH=1 presses anything), `make keeptest` (damaged files, a full
card), test/cutfilm.c (the cutting alone). Without SDL's headers: SDLINC=-Itest/sdl SDLLIB="-L... -lSDL2". GitHub runs a walk through the app with
memory checks on every push. On other branches than main the zip appears on the Releases page as a test build.

## Where it stands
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
