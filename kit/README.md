# CUT-UP reference kit (for Claude)
These Python files drew the preview pictures and film. They are a reference for the look, not the Brick app.
- flat/cut.py: paper engine (halftone, scissor-cut edges, misregistered ink, worn print), The Understudy, five other characters, all screens
- flat/film.py: the paper-puppet rig and every move and timing in the preview (12 poses a second)
- flat/snd.py: the snips, slaps and bent tape notes
- haunt/norns.py: tiny 3x5 pixel font and the norns-style screen drawing
Build once: cd flat && gcc -O3 -march=native -ffast-math -fopenmp -shared -fPIC e.c -o e.so -lm
Run from flat/: python3 cut.py s1 s2 s3 s5   |   python3 film.py test
Needs numpy, scipy, opencv, pillow, scikit-image and scikit-learn (their bundled sample photos are the test pictures).
Colors: paper ece8de, black 1c1a20, red e2452a, ochre e9a62f, pale blue a9c4c6, blue 2f4f8f. Type: Anton, TeX Gyre Heros Cn Bold.
Honest gap: the cut outlines and character layouts were placed by hand. Finding the pieces in any photo and arranging them is NOT solved yet.
