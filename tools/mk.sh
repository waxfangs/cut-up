W="-Wall -Wextra -Wno-misleading-indentation -Wno-unused-parameter"; S="photo.c find.c figure.c words.c press.c"
gcc -O2 $W -fsanitize=address,undefined -fno-sanitize-recover=undefined -g -o /tmp/sheet_a tools/sheet.c $S -lm 2>&1 | grep -E 'error|warning'
gcc -O2 $W -o /tmp/sheet tools/sheet.c $S -lm
