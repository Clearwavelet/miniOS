/*
 * basic.c - a small integer BASIC interpreter.
 *
 * Supported statements:
 *   <lineno> LET var = expr        (LET optional:  A = 5)
 *   <lineno> PRINT expr [,;]      strings in "double quotes"
 *   <lineno> IF cond THEN n | statement
 *   <lineno> GOTO n
 *   <lineno> GOSUB n / RETURN
 *   <lineno> FOR V = a TO b [STEP s] ... NEXT [V]
 *   <lineno> INPUT "prompt"; var
 *   <lineno> REM comment / END / STOP
 *
 * Expression grammar:
 *   expr := term { (+|-) term }
 *   term := factor { (*|/) factor }
 *   factor := number | variable | ( expr ) | "string"
 *   cond := expr (=|<>|<|<=|>|>=) expr
 *
 * All arithmetic is 64-bit integer. Variables are named A..ZZ.
 */
#include "miniOS.h"
#include <string.h>

static long my_atoi(const char *s)
{
    long v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return v;
}

#define MAX_LINES   256
#define MAX_LINTXT  160
#define MAX_VARS    128
#define MAX_GOSUB   64
#define MAX_FOR     32
#define LINE_MAX    256

typedef struct {
    int  lineno;
    char text[MAX_LINTXT];
} program_line_t;

typedef struct {
    char name[8];
    long value;
    char strval[64];   /* string value if it holds a string */
    int  is_string;
} variable_t;

typedef struct {
    char var[8];
    long limit, step;
    int  line_idx;     /* index of the FOR line */
} for_frame_t;

static program_line_t prog[MAX_LINES];
static int prog_len = 0;
static variable_t vars[MAX_VARS];
static int var_count = 0;
static for_frame_t for_stack[MAX_FOR];
static int for_top = 0;
static int gosub_stack[MAX_GOSUB];
static int gosub_top = 0;
static int g_cur_idx = 0;   /* index of the line currently executing */
static int g_jump = -1;     /* line index to jump to (set by jump statements) */
static int g_halt = 0;      /* set by END / STOP */

/* ---------------- tokenizing / parsing helpers ---------------- */

static char src[MAX_LINTXT];   /* current line being executed */
static int  pos;              /* cursor in src */

static void skip_spaces(void)
{
    while (src[pos] == ' ' || src[pos] == '\t') pos++;
}

static int peek(void) { return src[pos]; }

static int eat_word(const char *w)
{
    skip_spaces();
    int n = strlen(w);
    if (strncmp(src + pos, w, n) == 0) {
        /* must be followed by end or non-letter */
        char c = src[pos + n];
        if (c == '\0' || (!(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z'))) {
            pos += n;
            return 1;
        }
    }
    return 0;
}

static int eat_char(char c)
{
    skip_spaces();
    if (src[pos] == c) { pos++; return 1; }
    return 0;
}

static int at_end(void)
{
    skip_spaces();
    return src[pos] == '\0';
}

static long parse_number(void)
{
    skip_spaces();
    long v = 0;
    int neg = 0;
    if (src[pos] == '-') { neg = 1; pos++; }
    while (src[pos] >= '0' && src[pos] <= '9')
        v = v * 10 + (src[pos++] - '0');
    return neg ? -v : v;
}

static variable_t *get_var(const char *name, int create)
{
    for (int i = 0; i < var_count; i++)
        if (strcmp(vars[i].name, name) == 0)
            return &vars[i];
    if (!create) return NULL;
    if (var_count >= MAX_VARS) return NULL;
    variable_t *v = &vars[var_count++];
    memset(v, 0, sizeof(*v));
    strncpy(v->name, name, 7);
    return v;
}

/* evaluate a factor; returns 1 on success. Strings go into out_str. */
static int eval_expr(long *out, char *out_str, int out_str_sz);

static int eval_factor(long *out, char *out_str, int out_str_sz)
{
    skip_spaces();
    char c = src[pos];
    if (c == '"') {
        pos++;
        int i = 0;
        while (src[pos] && src[pos] != '"' && i < out_str_sz - 1)
            out_str[i++] = src[pos++];
        out_str[i] = '\0';
        if (src[pos] == '"') pos++;
        *out = 0;
        return 1;
    }
    if (c == '(') {
        pos++;
        long v;
        int ok = eval_expr(&v, NULL, 0);
        if (!ok || !eat_char(')')) return 0;
        *out = v;
        return 1;
    }
    if (c == '-') {
        pos++;
        long r;
        char t[64];
        if (!eval_factor(&r, t, sizeof(t))) return 0;
        *out = -r;
        return 1;
    }
    if ((c >= '0' && c <= '9')) {
        *out = parse_number();
        return 1;
    }
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        char name[8];
        int n = 0;
        while (((src[pos] >= 'A' && src[pos] <= 'Z') ||
                (src[pos] >= 'a' && src[pos] <= 'z')) && n < 7) {
            char lc = src[pos];
            if (lc >= 'a' && lc <= 'z') lc = lc - 'a' + 'A';
            name[n++] = lc;
            pos++;
        }
        name[n] = '\0';
        variable_t *v = get_var(name, 1);
        if (!v) return 0;
        *out = v->value;
        if (out_str && out_str_sz > 0) {
            strcpy(out_str, v->strval);
        }
        return 1;
    }
    return 0;
}

static int eval_expr(long *out, char *out_str, int out_str_sz)
{
    long lhs;
    char tmp[64];
    tmp[0] = '\0';
    if (!eval_factor(&lhs, tmp, sizeof(tmp))) return 0;
    /* remember string-ness of first factor */
    int is_str = (tmp[0] != '\0');
    while (skip_spaces(), peek() == '*' || peek() == '/' || peek() == '+' || peek() == '-') {
        char op = src[pos++];
        long rhs;
        char rhs_str[64]; rhs_str[0] = '\0';
        if (!eval_factor(&rhs, rhs_str, sizeof(rhs_str))) return 0;
        if (rhs_str[0] != '\0') {
            /* string concatenation with + */
            if (out_str && out_str_sz > 0) {
                strncat(out_str, rhs_str, out_str_sz - strlen(out_str) - 1);
                is_str = 1;
            }
        } else if (op == '+') lhs += rhs;
        else if (op == '-') lhs -= rhs;
        else if (op == '*') lhs *= rhs;
        else {
            if (rhs == 0) { puts("BASIC error: division by zero\n"); lhs = 0; }
            else lhs /= rhs;
        }
    }
    *out = lhs;
    if (out_str && out_str_sz > 0 && !is_str)
        out_str[0] = '\0';
    return 1;
}

/* ---------------- printing ---------------- */

static void print_value(void)
{
    skip_spaces();
    /* trailing ';' or ',' leaves nothing to print: stay quiet instead of
       reporting a syntax error */
    if (src[pos] == '\0') return;
    if (src[pos] == '"') {
        char s[256];
        long dummy;
        eval_factor(&dummy, s, sizeof(s));
        puts(s);
        return;
    }
    long v;
    char s[64];
    if (eval_expr(&v, s, sizeof(s))) {
        if (s[0] != '\0') puts(s);
        else putdec(v);
    } else {
        puts("BASIC syntax error\n");
    }
}

/* ---------------- statement execution ---------------- */

static int find_line(int lineno)
{
    for (int i = 0; i < prog_len; i++)
        if (prog[i].lineno == lineno)
            return i;
    return -1;
}

static void exec_line(int idx);

/* exec_statement return codes:
     1  - statement done, keep parsing this line
    -1  - syntax error: abort this line (runner moves to next line)
     2  - control transfer: runner must use g_jump as the next line index
   (END/STOP additionally set g_halt) */
static int exec_statement(void)
{
    skip_spaces();

    if (eat_word("REM")) { pos = (int)strlen(src); return 1; }  /* comment: rest of line ignored */
    if (eat_word("END") || eat_word("STOP")) { g_halt = 1; return -1; }

    if (eat_word("PRINT")) {
        for (;;) {
            print_value();
            if (eat_char(',')) { puts("\t"); continue; }
            if (eat_char(';')) continue;
            break;
        }
        putc('\n');
        return 1;
    }

    if (eat_word("GOTO")) {
        int n = (int)parse_number();
        int idx = find_line(n);
        if (idx < 0) { puts("BASIC error: no line "); putdec(n); puts("\n"); return -1; }
        g_jump = idx;
        return 2;
    }

    if (eat_word("GOSUB")) {
        int n = (int)parse_number();
        int idx = find_line(n);
        if (idx < 0) { puts("BASIC error: no line "); putdec(n); puts("\n"); return -1; }
        if (gosub_top >= MAX_GOSUB) { puts("BASIC error: GOSUB overflow\n"); return -1; }
        /* resume at the statement AFTER the GOSUB when the subroutine RETURNs */
        gosub_stack[gosub_top++] = g_cur_idx + 1;
        g_jump = idx;
        return 2;
    }

    if (eat_word("RETURN")) {
        if (gosub_top == 0) { puts("BASIC error: RETURN without GOSUB\n"); return -1; }
        int r = gosub_stack[--gosub_top];
        g_jump = (r < prog_len) ? r : prog_len; /* >= prog_len ends the program */
        return 2;
    }

    if (eat_word("FOR")) {
        char name[8];
        int n = 0;
        skip_spaces();
        while (((src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= 'a' && src[pos] <= 'z')) && n < 7) {
            char lc = src[pos]; if (lc >= 'a' && lc <= 'z') lc -= 'a' - 'A';
            name[n++] = lc; pos++;
        }
        name[n] = '\0';
        variable_t *v = get_var(name, 1);
        if (!v || !eat_char('=')) { puts("BASIC syntax error in FOR\n"); return -1; }
        long start = parse_number();
        v->value = start;
        if (!eat_word("TO")) { puts("BASIC syntax error: FOR needs TO\n"); return -1; }
        long limit = parse_number();
        long step = 1;
        if (eat_word("STEP")) step = parse_number();
        if (for_top >= MAX_FOR) { puts("BASIC error: FOR stack overflow\n"); return -1; }
        for_stack[for_top].limit = limit;
        for_stack[for_top].step = step;
        strcpy(for_stack[for_top].var, name);
        for_stack[for_top].line_idx = g_cur_idx;
        for_top++;
        return 1;
    }

    if (eat_word("NEXT")) {
        skip_spaces();
        char name[8];
        int n = 0;
        while (((src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= 'a' && src[pos] <= 'z')) && n < 7) {
            char lc = src[pos]; if (lc >= 'a' && lc <= 'z') lc -= 'a' - 'A';
            name[n++] = lc; pos++;
        }
        name[n] = '\0';
        if (for_top == 0) { puts("BASIC error: NEXT without FOR\n"); return -1; }
        for_frame_t *f = &for_stack[for_top - 1];
        if (n > 0 && strcmp(f->var, name) != 0) {
            puts("BASIC error: NEXT variable mismatch\n");
            return -1;
        }
        variable_t *v = get_var(f->var, 1);
        v->value += f->step;
        int cont = (f->step > 0) ? (v->value <= f->limit)
                                 : (v->value >= f->limit);
        if (cont) {
            /* resume just after the FOR line */
            if (f->line_idx + 1 < prog_len) {
                g_jump = f->line_idx + 1;
                return 2;
            }
            return 1;
        } else {
            for_top--;   /* loop finished */
            return 1;
        }
    }

    if (eat_word("INPUT")) {
        char prompt[64];
        prompt[0] = '\0';
        if (eat_char('"')) {
            int i = 0;
            while (src[pos] && src[pos] != '"' && i < 63) prompt[i++] = src[pos++];
            prompt[i] = '\0';
            eat_char('"');
        }
        if (prompt[0]) {
            puts(prompt);
            if (prompt[strlen(prompt) - 1] != ' ') putc(' ');
        }
        char name[8];
        int n = 0;
        eat_char(';');
        skip_spaces();
        while (((src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= 'a' && src[pos] <= 'z')) && n < 7) {
            char lc = src[pos]; if (lc >= 'a' && lc <= 'z') lc -= 'a' - 'A';
            name[n++] = lc; pos++;
        }
        name[n] = '\0';
        variable_t *v = get_var(name, 1);
        if (!v) { puts("BASIC error: INPUT var\n"); return -1; }
        char buf[32];
        int bi = 0;
        for (;;) {
            int c = getc_blocking();
            if (c == '\r' || c == '\n') { putc('\n'); break; }
            if (c == 127 || c == 8) { if (bi > 0) { bi--; puts("\b \b"); } continue; }
            if (c >= '0' && c <= '9' && bi < 30) { buf[bi++] = c; putc(c); }
        }
        buf[bi] = '\0';
        v->value = bi ? my_atoi(buf) : 0;
        return 1;
    }

    if (eat_word("IF")) {
        long a, b;
        char sa[64] = "", sb[64] = "";
        if (!eval_expr(&a, sa, sizeof(sa))) { puts("BASIC syntax error in IF\n"); return -1; }
        skip_spaces();
        int op = 0; /* 0: =, 1: <>, 2: <, 3: <=, 4: >, 5: >= */
        if (eat_char('<')) {
            if (eat_char('>')) op = 1;
            else if (eat_char('=')) op = 3;
            else op = 2;
        } else if (eat_char('>')) {
            if (eat_char('=')) op = 5;
            else op = 4;
        } else if (eat_char('=')) op = 0;
        else { puts("BASIC syntax error: IF needs comparison\n"); return -1; }
        if (!eval_expr(&b, sb, sizeof(sb))) { puts("BASIC syntax error in IF\n"); return -1; }
        int cond;
        if (sa[0] != '\0' || sb[0] != '\0')
            cond = strcmp(sa, sb) == 0; /* string equality only */
        else switch (op) {
            case 0: cond = (a == b); break;
            case 1: cond = (a != b); break;
            case 2: cond = (a < b); break;
            case 3: cond = (a <= b); break;
            case 4: cond = (a > b); break;
            default: cond = (a >= b); break;
        }
        if (!cond) { pos = (int)strlen(src); return 1; }  /* false IF: skip rest of line */
        skip_spaces();
        if (!eat_word("THEN")) { puts("BASIC syntax error: IF needs THEN\n"); return -1; }
        skip_spaces();
        if (src[pos] >= '0' && src[pos] <= '9') {
            int n = (int)parse_number();
            int idx = find_line(n);
            if (idx < 0) { puts("BASIC error: no line "); putdec(n); puts("\n"); return -1; }
            g_jump = idx;
            return 2;
        }
        return exec_statement();  /* THEN <statement> */
    }

    /* assignment: [LET] VAR = expr */
    int is_let = eat_word("LET");
    skip_spaces();
    if (is_let || (src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= 'a' && src[pos] <= 'z')) {
        char name[8];
        int n = 0;
        while (((src[pos] >= 'A' && src[pos] <= 'Z') || (src[pos] >= 'a' && src[pos] <= 'z')) && n < 7) {
            char lc = src[pos]; if (lc >= 'a' && lc <= 'z') lc -= 'a' - 'A';
            name[n++] = lc; pos++;
        }
        name[n] = '\0';
        if (!eat_char('=')) {
            puts("BASIC syntax error near: ");
            puts(src + pos - 1);
            puts("\n");
            return -1;
        }
        variable_t *v = get_var(name, 1);
        if (!v) { puts("BASIC error: out of variables\n"); return -1; }
        long val;
        char s[64]; s[0] = '\0';
        if (!eval_expr(&val, s, sizeof(s))) { puts("BASIC syntax error in assignment\n"); return -1; }
        v->value = val;
        if (s[0] != '\0') { v->is_string = 1; strcpy(v->strval, s); }
        else v->is_string = 0;
        return 1;
    }

    puts("BASIC syntax error: ");
    puts(src);
    puts("\n");
    return -1;
}

static void exec_line(int idx)
{
    int saved_cur = g_cur_idx;
    g_cur_idx = idx;   /* so FOR can record where its loop body resumes */
    strncpy(src, prog[idx].text, MAX_LINTXT - 1);
    src[MAX_LINTXT - 1] = '\0';
    pos = 0;
    for (;;) {
        int r = exec_statement();
        if (r == -1) { g_cur_idx = saved_cur; return; }  /* error: abort line */
        if (r == 2)  { g_cur_idx = saved_cur; return; }  /* jumped: runner uses g_jump */
        eat_char(';');
        eat_char(':');
        skip_spaces();
        if (at_end()) { g_cur_idx = saved_cur; return; }
    }
}

/* run the loaded program: execute lines in order, honoring jumps */
static void run_program(void)
{
    int idx = 0;
    g_halt = 0;
    while (!g_halt && idx >= 0 && idx < prog_len) {
        g_jump = -1;
        exec_line(idx);
        idx = (g_jump >= 0) ? g_jump : idx + 1;
    }
    gosub_top = 0;
    for_top = 0;
}

/* ---------------- program loading ---------------- */

static int load_line(int lineno, const char *text)
{
    /* insert in sorted order by line number */
    int i = 0;
    while (i < prog_len && prog[i].lineno < lineno) i++;
    if (i < prog_len && prog[i].lineno == lineno) {
        /* replace existing */
        strncpy(prog[i].text, text, MAX_LINTXT - 1);
        prog[i].text[MAX_LINTXT - 1] = '\0';
        return 0;
    }
    if (prog_len >= MAX_LINES) return -1;
    memmove(prog + i + 1, prog + i, (prog_len - i) * sizeof(program_line_t));
    prog[i].lineno = lineno;
    strncpy(prog[i].text, text, MAX_LINTXT - 1);
    prog[i].text[MAX_LINTXT - 1] = '\0';
    prog_len++;
    return 0;
}

static int parse_program_line(char *line)
{
    /* optional leading line number */
    int lineno = -1;
    int i = 0;
    while (line[i] >= '0' && line[i] <= '9') i++;
    if (i > 0) {
        lineno = my_atoi(line);
        while (line[i] == ' ') i++;
        if (line[i] == '\0') return -2;  /* line number with empty body: delete */
    }
    return load_line(lineno < 0 ? 1000000 : lineno, line + i) ? -1 : lineno;
}

void basic_run_file(const char *filename)
{
    static char buf[MAX_FILE_SIZE];
    int n = ramfs_read(filename, buf, MAX_FILE_SIZE);
    if (n < 0) {
        puts("basic: no such file: "); puts(filename); puts("\n");
        return;
    }
    prog_len = 0;
    var_count = 0;
    for_top = 0;
    gosub_top = 0;

    /* split into lines */
    char *p = buf;
    int remaining = n;
    while (remaining > 0) {
        char *nl = NULL;
        for (int i = 0; i < remaining; i++)
            if (p[i] == '\n') { nl = &p[i]; break; }
        int len = nl ? (int)(nl - p) : remaining;
        if (len > 0 && nl && nl[-1] == '\r') len--;
        char line[MAX_LINTXT];
        int cp = len < MAX_LINTXT - 1 ? len : MAX_LINTXT - 1;
        memcpy(line, p, cp);
        line[cp] = '\0';
        parse_program_line(line);
        if (!nl) break;
        p = nl + 1;
        remaining = n - (int)(p - buf);
    }
    puts("[loaded "); putdec(prog_len); puts(" BASIC lines]\n");

    run_program();
}

void basic_interactive(void)
{
    puts("miniBASIC - type program lines (e.g. '10 PRINT \"HI\"').\n");
    puts("Type RUN to execute, LIST to show, END to quit.\n");
    prog_len = 0;
    var_count = 0;

    char line[LINE_MAX];
    for (;;) {
        puts("BASIC> ");
        int len = 0;
        for (;;) {
            int c = getc_blocking();
            if (c == '\r' || c == '\n') { putc('\n'); line[len] = '\0'; break; }
            if (c == 127 || c == 8) { if (len > 0) { len--; puts("\b \b"); } continue; }
            if (c >= 32 && c < 127 && len < LINE_MAX - 1) { line[len++] = c; putc(c); }
        }
        if (len == 0) continue;

        if (strcmp(line, "RUN") == 0) {
            run_program();
            continue;
        }
        if (strcmp(line, "LIST") == 0) {
            for (int i = 0; i < prog_len; i++) {
                putdec(prog[i].lineno); puts(" ");
                puts(prog[i].text);
                putc('\n');
            }
            continue;
        }
        if (strcmp(line, "END") == 0 || strcmp(line, "QUIT") == 0) break;

        parse_program_line(line);
    }
    puts("[BASIC mode exited]\n");
}