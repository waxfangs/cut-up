W="-Wall -Wextra -Wno-misleading-indentation -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers"; S="photo.c find.c face.c figure.c words.c press.c judge.c show.c"
gcc -O2 $W -fsanitize=address,undefined -fno-sanitize-recover=undefined -g -o /tmp/sheet_a tools/sheet.c $S -lm 2>&1 | grep -E 'error|warning'
gcc -O2 $W -o /tmp/sheet tools/sheet.c $S -lm
gcc -O2 $W -o /tmp/many tools/many.c $S -lm
gcc -O1 -g $W -fsanitize=address,undefined -o /tmp/many_a tools/many.c $S -lm
gcc -O2 $W -o /tmp/film tools/film.c $S -lm; gcc -O1 -g $W -fsanitize=address,undefined -o /tmp/film_a tools/film.c $S -lm
