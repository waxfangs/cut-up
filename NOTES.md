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

## Next: the app (first version)
Finder, photo, thinking, cutting (as in the preview: the chosen one's pieces, `Figure.cut`, are snipped out one by one and slap into place), meeting, keep or let go, the wall.
- Camera, input, log, build and launcher: take them from waxfangs/specimen (cam.c, video.c, input.c, log.c, trimui/, .github/). SDL2 only for window and sound.
- The thinking runs on its own thread and hands results to show.c. Slow is fine, the owner likes to watch. Never freeze the screen.
- 12 poses a second, redraw only what changes. Sounds: kit/flat/snd.py and tools/filmsnd.py are the recipe (snips, slaps, bent tape notes).
- Sturdy: write to a new file, then rename. Check every malloc. Some of the owner's Brick apps have crashed on the real thing.
- Leave room for sending to the norns: `small_figure`, name, line, mood, four numbers. The norns part comes later.

## Testing without the hardware
`sh tools/mk.sh` builds the tools into /tmp. `tools/raws.py` makes test photos (fixed paths, change them). `sheet.py` prints a wall, `norns.py` the same people on the norns,
`many_a` builds thousands with memory checks, `film` draws the thinking. WORST=1 shows the rejects, RAWDICE=1 skips the auditions.

## Where it stands
316 photos, 4424 people with memory checks on: nothing crashed, no two built the same. Faces: found in 3 of 6 stock photos of people (the ones
facing the camera), no false ones in 310 others. On a desktop: about 0.25 s to look at a photo and 0.03 s for forty auditions without pictures.
Never run on a real Brick Pro, never with the real camera.
