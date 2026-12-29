/* editor.c - minimal nano-style text editor for miniOS.
 *
 * Usage: editor <file>     (file is created if missing)
 * Keys:  typing inserts, Enter adds a line, Backspace deletes,
 *        arrow keys / Home / End move, Delete removes a char,
 *        Ctrl-K deletes the line, Ctrl-S saves, Ctrl-Q quits
 *        without saving.  Screen is redrawn after every key. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_BUF (64 * 1024)

static char buf[MAX_BUF];
static int len;      /* bytes in buf */
static int cur;      /* cursor offset */

static int key_read(void)
{
    unsigned char c;
    if (read(0, &c, 1) <= 0) return -1;
    return c;
}

static void move_left(void) { if (cur > 0) cur--; }
static void move_right(void) { if (cur < len) cur++; }
static void move_home(void) { while (cur > 0 && buf[cur - 1] != '\n') cur--; }
static void move_end(void) { while (cur < len && buf[cur] != '\n') cur++; }
static void move_up(void)
{
    if (cur == 0) return;
    int col = cur;
    while (col > 0 && buf[col - 1] != '\n') col--;
    int colpos = cur - col;
    int prev = col;
    while (prev > 0 && buf[prev - 1] != '\n') prev--;
    int start = prev;
    while (start > 0 && buf[start - 1] != '\n') start--;
    cur = start;
    int k = 0;
    while (k < colpos && cur < len && buf[cur] != '\n') { cur++; k++; }
}
static void move_down(void)
{
    int next = cur;
    while (next < len && buf[next] != '\n') next++;
    if (next >= len) return;
    int col = cur;
    while (col > 0 && buf[col - 1] != '\n') col--;
    int colpos = cur - col;
    int start = next + 1;
    cur = start;
    int k = 0;
    while (k < colpos && cur < len && buf[cur] != '\n') { cur++; k++; }
}

static void draw(void)
{
    puts("\033[2J\033[H");
    int row = 1, col = 1;
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n') { putchar('\n'); row++; col = 1; }
        else { putchar(buf[i]); col++; }
    }
    printf("\n--- %s  Ctrl-S save  Ctrl-Q quit  Ctrl-K del line ---\n", "editor");
    /* position cursor */
    row = 1; col = 1;
    for (int i = 0; i < cur; i++) {
        if (buf[i] == '\n') { row++; col = 1; }
        else col++;
    }
    printf("\033[%d;%dH", row, col);
}

static int save(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    if (len > 0) fwrite(buf, 1, len, f);
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        puts("usage: editor <file>");
        return 1;
    }
    const char *path = argv[1];
    FILE *f = fopen(path, "r");
    if (f) {
        len = fread(buf, 1, MAX_BUF - 1, f);
        fclose(f);
    } else {
        len = 0;
    }
    buf[len] = '\0';
    cur = 0;
    draw();
    for (;;) {
        int c = key_read();
        if (c < 0) break;
        if (c == 27) {              /* ESC: arrow / delete sequences */
            int c1 = key_read();
            if (c1 != '[') continue;
            int c2 = key_read();
            if (c2 == 'A') move_up();
            else if (c2 == 'B') move_down();
            else if (c2 == 'C') move_right();
            else if (c2 == 'D') move_left();
            else if (c2 == 'H') move_home();
            else if (c2 == 'F') move_end();
            else if (c2 == '3') { int t = key_read(); if (t == '~' && cur < len) { memmove(buf + cur, buf + cur + 1, len - cur - 1); len--; } }
            draw();
            continue;
        }
        if (c == 19) {             /* Ctrl-S: save and quit */
            if (save(path) == 0) puts("saved\n");
            return 0;
        }
        if (c == 17) {             /* Ctrl-Q: quit, discard */
            puts("discarded\n");
            return 0;
        }
        if (c == 11) {             /* Ctrl-K: delete line */
            int s = cur; while (s > 0 && buf[s - 1] != '\n') s--;
            int e = cur; while (e < len && buf[e] != '\n') e++;
            if (e < len) e++;
            memmove(buf + s, buf + e, len - e);
            len -= (e - s);
            if (cur > len) cur = len;
            draw();
            continue;
        }
        if (c == '\r' || c == '\n') {
            if (len < MAX_BUF - 1) {
                memmove(buf + cur + 1, buf + cur, len - cur);
                buf[cur] = '\n';
                len++; cur++;
            }
        } else if (c == 127 || c == 8) {
            if (cur > 0) {
                memmove(buf + cur - 1, buf + cur, len - cur);
                len--; cur--;
            }
        } else if (c >= 32 && c < 127) {
            if (len < MAX_BUF - 1) {
                memmove(buf + cur + 1, buf + cur, len - cur);
                buf[cur] = (char)c;
                len++; cur++;
            }
        }
        draw();
    }
    return 0;
}
