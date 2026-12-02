/*
 * marshal_kit.c — ה-kit ב-C: cosine similarity, NOT(cc), NOT(cpp), soft-wrap,
 * חוקים פונקציונליים, ו-marshal של הכול ל-YAML.
 *
 *   marshal_kit <file.cc> <file.cpp> [--out DIR] [--width N] [--yaml PATH]
 *               [--expand-include] [-- FILE ...]
 *
 *   קבצים אחרי "--" נעטפים ב-YAML כמו שהם, בית-בבית (לא שחזור).
 *
 * soft-wrap פעמיים:
 *   בקבצי C/C++  — backslash-newline (הקומפיילר מאחה לפני טוקניזציה)
 *   ב-YAML       — escaped line break בתוך מחרוזת "…" (ה-parser מאחה)
 */
#include "marshal_laws.h"
#include <stdlib.h>
#include <math.h>
#include <errno.h>
#include <sys/stat.h>

/* ═══════════ מחרוזות ═══════════ */
typedef struct { char *p; size_t n, cap; } Str;

static void s_put(Str *s, const char *p, size_t n)
{
    if (s->n + n + ONE > s->cap) {
        s->cap = (s->n + n + ONE) * (ONE + ONE);
        s->p = realloc(s->p, s->cap);
        if (!s->p) { perror("realloc"); exit(EXIT_FAILURE); }
    }
    memcpy(s->p + s->n, p, n);
    s->n += n;
    s->p[s->n] = '\0';
}
static void s_cat(Str *s, const char *z) { s_put(s, z, strlen(z)); }
static void s_chr(Str *s, char c) { s_put(s, &c, ONE); }
static void s_fmt(Str *s, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void s_fmt(Str *s, const char *fmt, ...)
{
    char buf[BUFSIZ];
    va_list ap; va_start(ap, fmt);
    int k = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (k > ZERO) s_put(s, buf, (size_t)k);
}

static Str read_file(const char *path)
{
    Str s = {0};
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "%s: %s\n", path, strerror(errno)); exit(EXIT_FAILURE); }
    char buf[BUFSIZ];
    size_t k;
    while ((k = fread(buf, ONE, sizeof buf, f)) > ZERO) s_put(&s, buf, k);
    fclose(f);
    if (!s.p) s_put(&s, "", ZERO);
    return s;
}

static void write_file(const char *path, const Str *s)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "%s: %s\n", path, strerror(errno)); exit(EXIT_FAILURE); }
    fwrite(s->p, ONE, s->n, f);
    fclose(f);
}

static const char *base_name(const char *p) { const char *b = strrchr(p, '/'); return b ? b + ONE : p; }
static const char *ext_of(const char *p) { const char *e = strrchr(base_name(p), '.'); return e ? e : ""; }

/* ═══════════ UTF-8 ═══════════ */
static size_t u8_len(unsigned char c)
{
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}
static unsigned long u8_decode(const char *p, size_t len)
{
    const unsigned char *u = (const unsigned char *)p;
    switch (len) {
        case 2:  return ((u[0] & 0x1Ful) << 6) | (u[1] & 0x3F);
        case 3:  return ((u[0] & 0x0Ful) << 12) | ((u[1] & 0x3Ful) << 6) | (u[2] & 0x3F);
        case 4:  return ((u[0] & 0x07ul) << 18) | ((u[1] & 0x3Ful) << 12) | ((u[2] & 0x3Ful) << 6) | (u[3] & 0x3F);
        default: return u[0];
    }
}
/* קירוב ל-\p{L}\p{N} של C#: ASCII, Latin, יוונית, קירילית, עברית */
static bool is_word_cp(unsigned long c)
{
    if (c < 0x80) return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
    if (c == 0xAA || c == 0xB5 || c == 0xBA) return true;
    if (c >= 0xC0 && c <= 0x24F) return c != 0xD7 && c != 0xF7;
    if (c >= 0x370 && c <= 0x3FF) return c != 0x375 && c != 0x37E && c != 0x384 && c != 0x385 && c != 0x387;
    if (c >= 0x400 && c <= 0x481) return true;
    if (c >= 0x5D0 && c <= 0x5EA) return true;
    if (c >= 0x5F0 && c <= 0x5F2) return true;
    return false;
}

/* ═══════════ הסרת הערות ═══════════ */
static size_t skip_literal(const char *s, size_t n, size_t i)
{
    char q = s[i];
    size_t j = i + ONE;
    while (j < n && s[j] != q && s[j] != '\n') j += s[j] == '\\' ? 2 : 1;
    return j + ONE < n ? j + ONE : n;
}

static Str strip_comments(const char *s, size_t n)
{
    Str o = {0};
    s_put(&o, "", ZERO);
    for (size_t i = ZERO; i < n; i++) {
        char c = s[i];
        if (c == '"' || c == '\'') { size_t j = skip_literal(s, n, i); s_put(&o, s + i, j - i); i = j - ONE; }
        else if (c == '/' && i + ONE < n && s[i + ONE] == '/') {
            while (i < n && s[i] != '\n') i++;
            if (i < n) s_chr(&o, '\n');
        }
        else if (c == '/' && i + ONE < n && s[i + ONE] == '*') {
            const char *e = NULL;
            for (size_t k = i + 2; k + ONE < n; k++) if (s[k] == '*' && s[k + ONE] == '/') { e = s + k; break; }
            i = e ? (size_t)(e - s) + ONE : n;
            s_chr(&o, ' ');
        }
        else s_chr(&o, c);
    }
    return o;
}

static Str normalize(const char *s, size_t n)
{
    Str st = strip_comments(s, n), o = {0};
    s_put(&o, "", ZERO);
    bool space = false;
    for (size_t i = ZERO; i < st.n; i++) {
        char c = st.p[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') { space = o.n > ZERO; continue; }
        if (space) { s_chr(&o, ' '); space = false; }
        s_chr(&o, c);
    }
    free(st.p);
    return o;
}

/* ═══════════ יחידות עליונות ═══════════ */
typedef struct { size_t start, end; char *key; } UnitC;
typedef struct { const char *name; Str text; UnitC *u; size_t nu; } SourceC;

static void emit_unit(SourceC *src, size_t *start, size_t end)
{
    Str k = normalize(src->text.p + *start, end - *start);
    if (k.n > ZERO) {
        src->u = realloc(src->u, (src->nu + ONE) * sizeof *src->u);
        src->u[src->nu++] = (UnitC){ *start, end, k.p };
    } else free(k.p);
    *start = end;
}

static void split_units(SourceC *src)
{
    const char *t = src->text.p;
    size_t n = src->text.n, start = ZERO, i = ZERO;
    long depth = ZERO;
    bool line_start = true;
    while (i < n) {
        char c = t[i];
        if (c == '"' || c == '\'') { i = skip_literal(t, n, i); line_start = false; continue; }
        if (c == '/' && i + ONE < n && t[i + ONE] == '/') { while (i < n && t[i] != '\n') i++; continue; }
        if (c == '/' && i + ONE < n && t[i + ONE] == '*') {
            size_t k = i + 2;
            while (k + ONE < n && !(t[k] == '*' && t[k + ONE] == '/')) k++;
            i = k + ONE < n ? k + 2 : n;
            continue;
        }
        if (depth == ZERO && line_start && c == '#') {
            size_t e = i;
            while (e < n && t[e] != '\n') e++;
            e = e < n ? e + ONE : n;
            emit_unit(src, &start, e); i = e; line_start = true; continue;
        }
        if (c == '\n') { line_start = true; i++; continue; }
        if (c != ' ' && c != '\t' && c != '\r') line_start = false;
        if (c == '{' || c == '(' || c == '[') depth++;
        else if (c == '}' || c == ')' || c == ']') {
            depth--;
            if (depth == ZERO && c == '}') {
                size_t j = i + ONE;
                while (j < n && (t[j] == ' ' || t[j] == '\t')) j++;
                if (j < n && t[j] == ';') { emit_unit(src, &start, j + ONE); i = j + ONE; continue; }
                size_t k = j;
                while (k < n && (t[k] == ' ' || t[k] == '\t' || t[k] == '\n' || t[k] == '\r')) k++;
                if (k >= n || t[k] != ';') { emit_unit(src, &start, i + ONE); i++; continue; }
            }
        }
        else if (c == ';' && depth == ZERO) { emit_unit(src, &start, i + ONE); i++; continue; }
        i++;
    }
    if (start < n) emit_unit(src, &start, n);
}

static SourceC load_source(const char *path, const char *name)
{
    SourceC s = { .name = name, .text = read_file(path) };
    split_units(&s);
    return s;
}

static SourceC source_from_text(const char *name, Str text)
{
    SourceC s = { .name = name, .text = text };
    split_units(&s);
    return s;
}

/* פרשנות 25%: #include "x" ← התוכן של x */
static SourceC expand_include(const SourceC *cpp, const SourceC *cc)
{
    Str line = {0}, o = {0};
    s_fmt(&line, "#include \"%s\"", cc->name);
    const char *at = strstr(cpp->text.p, line.p);
    if (!at) { s_put(&o, cpp->text.p, cpp->text.n); }
    else {
        s_put(&o, cpp->text.p, (size_t)(at - cpp->text.p));
        s_put(&o, cc->text.p, cc->text.n);
        const char *rest = at + line.n;
        s_put(&o, rest, cpp->text.n - (size_t)(rest - cpp->text.p));
    }
    free(line.p);
    return source_from_text(cpp->name, o);
}

/* ═══════════ NOT = a − b (multiset של יחידות, בסדר של a) ═══════════ */
static Str trim_nl(const char *p, size_t n)
{
    size_t a = ZERO, b = n;
    while (a < b && p[a] == '\n') a++;
    while (b > a && p[b - ONE] == '\n') b--;
    Str o = {0};
    s_put(&o, p + a, b - a);
    return o;
}

static SourceC not_minus(const SourceC *a, const SourceC *b, const char *name)
{
    bool *used = calloc(b->nu + ONE, sizeof *used);
    Str o = {0};
    s_put(&o, "", ZERO);
    bool first = true;
    for (size_t i = ZERO; i < a->nu; i++) {
        bool found = false;
        for (size_t j = ZERO; j < b->nu && !found; j++)
            if (!used[j] && strcmp(a->u[i].key, b->u[j].key) == ZERO) { used[j] = true; found = true; }
        if (found) continue;
        Str t = trim_nl(a->text.p + a->u[i].start, a->u[i].end - a->u[i].start);
        if (!first) s_cat(&o, "\n\n");
        s_put(&o, t.p ? t.p : "", t.n);
        free(t.p);
        first = false;
    }
    s_chr(&o, '\n');
    free(used);
    return source_from_text(name, o);
}

static SourceC not_cpp(const SourceC *cc, const SourceC *cpp) { return not_minus(cc, cpp, "NOT(cpp)"); }
static SourceC not_cc (const SourceC *cc, const SourceC *cpp) { return not_minus(cpp, cc, "NOT(cc)"); }

/* ═══════════ וקטורים ו-cosine ═══════════ */
typedef struct { char *tok; double w; } Entry;
typedef struct { Entry *e; size_t n; } VecC;

static void v_add(VecC *v, const char *p, size_t n, double w)
{
    for (size_t i = ZERO; i < v->n; i++)
        if (strlen(v->e[i].tok) == n && memcmp(v->e[i].tok, p, n) == ZERO) { v->e[i].w += w; return; }
    v->e = realloc(v->e, (v->n + ONE) * sizeof *v->e);
    char *t = malloc(n + ONE);
    memcpy(t, p, n); t[n] = '\0';
    v->e[v->n++] = (Entry){ t, w };
}

static double v_get(const VecC *v, const char *t)
{
    for (size_t i = ZERO; i < v->n; i++) if (strcmp(v->e[i].tok, t) == ZERO) return v->e[i].w;
    return ZERO;
}

static VecC vec_of(const SourceC *s)
{
    static const char *OPS[] = { "<<", ">>", "::", "->", "++", "--", "==", "!=", "<=", ">=", "&&", "||" };
    Str code = strip_comments(s->text.p, s->text.n);
    VecC v = {0};
    size_t i = ZERO;
    while (i < code.n) {
        size_t len = u8_len((unsigned char)code.p[i]);
        unsigned long cp = u8_decode(code.p + i, len);
        if (is_word_cp(cp)) {
            size_t j = i;
            while (j < code.n) {
                size_t l = u8_len((unsigned char)code.p[j]);
                if (!is_word_cp(u8_decode(code.p + j, l))) break;
                j += l;
            }
            v_add(&v, code.p + i, j - i, ONE); i = j; continue;
        }
        if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\f' || cp == '\v') { i += len; continue; }
        bool op = false;
        for (size_t k = ZERO; k < sizeof OPS / sizeof *OPS && !op; k++)
            if (i + ONE < code.n && code.p[i] == OPS[k][ZERO] && code.p[i + ONE] == OPS[k][ONE]) {
                v_add(&v, code.p + i, 2, ONE); i += 2; op = true;
            }
        if (op) continue;
        v_add(&v, code.p + i, len, ONE); i += len;
    }
    free(code.p);
    return v;
}

static double v_dot(const VecC *a, const VecC *b) { double d = ZERO; for (size_t i = ZERO; i < a->n; i++) d += a->e[i].w * v_get(b, a->e[i].tok); return d; }
static double v_norm(const VecC *a) { double d = ZERO; for (size_t i = ZERO; i < a->n; i++) d += a->e[i].w * a->e[i].w; return sqrt(d); }
static double v_sum(const VecC *a) { double d = ZERO; for (size_t i = ZERO; i < a->n; i++) d += a->e[i].w; return d; }

static VecC v_minus(const VecC *a, const VecC *b)
{
    VecC o = {0};
    for (size_t i = ZERO; i < a->n; i++) {
        double w = a->e[i].w - v_get(b, a->e[i].tok);
        if (w > ZERO) v_add(&o, a->e[i].tok, strlen(a->e[i].tok), w);
    }
    return o;
}

static double cosine(const VecC *a, const VecC *b)
{
    double n = v_norm(a) * v_norm(b);
    return n == ZERO ? ZERO : v_dot(a, b) / n;
}

static double coverage(const VecC *a, const VecC *b)
{
    double t = v_sum(a), c = ZERO;
    for (size_t i = ZERO; i < a->n; i++) c += fmin(a->e[i].w, v_get(b, a->e[i].tok));
    return t == ZERO ? ZERO : c / t;
}

static double cosine_of_difference(const VecC *a, const VecC *b) { VecC d = v_minus(a, b); return cosine(&d, a); }

/* ═══════════ soft-wrap של C/C++: backslash-newline ═══════════ */
static long line_comment_start(const char *l, size_t n)
{
    for (size_t i = ZERO; i + ONE < n; i++) {
        char c = l[i];
        if (c == '"' || c == '\'') {
            size_t j = i + ONE;
            while (j < n && l[j] != c) j += l[j] == '\\' ? 2 : 1;
            i = j;
        }
        else if (c == '/' && l[i + ONE] == '/') return (long)i;
    }
    return -ONE;
}

static void wrap_line(Str *o, const char *l, size_t n, size_t width)
{
    /* היסטים של תווים (codepoints) בשורה */
    size_t *off = malloc((n + ONE) * sizeof *off), m = ZERO;
    for (size_t i = ZERO; i < n; i += u8_len((unsigned char)l[i])) off[m++] = i;
    off[m] = n;
    long cb = line_comment_start(l, n);
    size_t ccp = m;
    if (cb >= ZERO) for (size_t k = ZERO; k <= m; k++) if (off[k] == (size_t)cb) { ccp = k; break; }

    size_t pos = ZERO;
    while (m - pos > width) {
        size_t limit = pos + width - ONE;
        if (ccp < m && limit > ccp) limit = ccp;
        if (limit <= pos) break;
        size_t cut = limit;                                     /* אחרי הרווח האחרון, אחרת ברוחב */
        for (size_t k = limit; k-- > pos;)
            if (l[off[k]] == ' ') { if (k > pos) cut = k + ONE; break; }
        s_put(o, l + off[pos], off[cut] - off[pos]);
        s_cat(o, "\\\n");
        pos = cut;
    }
    s_put(o, l + off[pos], n - off[pos]);
    free(off);
}

static Str soft_wrap(const Str *t, size_t width)
{
    Str o = {0};
    s_put(&o, "", ZERO);
    size_t a = ZERO;
    for (size_t i = ZERO; i <= t->n; i++)
        if (i == t->n || t->p[i] == '\n') {
            wrap_line(&o, t->p + a, i - a, width);
            if (i < t->n) s_chr(&o, '\n');
            a = i + ONE;
        }
    return o;
}

static Str unwrap(const Str *t)
{
    Str o = {0};
    s_put(&o, "", ZERO);
    for (size_t i = ZERO; i < t->n; i++) {
        if (t->p[i] == '\\' && i + ONE < t->n && t->p[i + ONE] == '\n') { i++; continue; }
        s_chr(&o, t->p[i]);
    }
    return o;
}

/* ═══════════ YAML: מחרוזת "…" עם soft-wrap ═══════════ */
static unsigned long long fnv1a64(const char *p, size_t n)
{
    unsigned long long h = 0xcbf29ce484222325ull;
    for (size_t i = ZERO; i < n; i++) { h ^= (unsigned char)p[i]; h *= 0x100000001b3ull; }
    return h;
}

static bool valid_utf8(const char *p, size_t n)
{
    for (size_t i = ZERO; i < n;) {
        size_t l = u8_len((unsigned char)p[i]);
        if (i + l > n) return false;
        if (l == ONE && ((unsigned char)p[i] & 0x80)) return false;
        for (size_t k = ONE; k < l; k++) if (((unsigned char)p[i + k] & 0xC0) != 0x80) return false;
        i += l;
    }
    return true;
}

/* מחרוזת YAML בגרשיים כפולים. שבירה רכה: '\' + newline, ה-parser מאחה בלי רווח.
 * כל שורת מקור מתחילה שורת YAML משלה. רווח בתחילת שורת המשך — מוברח (\ ). */
static void yaml_dq(Str *o, const char *p, size_t n, size_t indent, size_t width)
{
    s_chr(o, '"');
    size_t col = indent;
    bool at_break = false;
    for (size_t i = ZERO; i < n;) {
        size_t len = u8_len((unsigned char)p[i]);
        unsigned long c = u8_decode(p + i, len);
        char esc[16]; const char *u = esc; size_t ul, w;
        switch (c) {
            case '\\': u = "\\\\"; break;
            case '"':  u = "\\\""; break;
            case '\n': u = "\\n";  break;
            case '\t': u = "\\t";  break;
            case '\r': u = "\\r";  break;
            case 0x85:   u = "\\N"; break;
            case 0xA0:   u = "\\_"; break;
            case 0x2028: u = "\\L"; break;
            case 0x2029: u = "\\P"; break;
            case 0xFEFF: u = "\\uFEFF"; break;
            default:
                if (c < 0x20 || c == 0x7F) snprintf(esc, sizeof esc, "\\x%02lX", c);
                else if (c == ' ' && at_break) u = "\\ ";
                else { memcpy(esc, p + i, len); esc[len] = '\0'; }
        }
        ul = strlen(u);
        w = c >= 0x80 && u == esc ? ONE : ul;
        if (col + w + ONE > width && !at_break) {               /* שבירה רכה לפני היחידה */
            s_cat(o, "\\\n");
            for (size_t k = ZERO; k < indent; k++) s_chr(o, ' ');
            col = indent; at_break = true;
            continue;                                            /* מחשבים מחדש: אולי רווח מוברח */
        }
        s_cat(o, u);
        col += w; at_break = false;
        i += len;
        if (c == '\n' && i < n) {                                /* שורת מקור חדשה = שורת YAML חדשה */
            s_cat(o, "\\\n");
            for (size_t k = ZERO; k < indent; k++) s_chr(o, ' ');
            col = indent; at_break = true;
        }
    }
    s_chr(o, '"');
}

typedef struct { const char *path; const char *kind; Str content; } YFile;

/* ═══════════ main ═══════════ */
static const char *opt(int argc, char **argv, const char *name, const char *def)
{
    for (int i = ONE; i + ONE < argc; i++) if (strcmp(argv[i], name) == ZERO) return argv[i + ONE];
    return def;
}

int main(int argc, char **argv)
{
    int dd = argc;
    for (int i = ONE; i < argc; i++) if (strcmp(argv[i], "--") == ZERO) { dd = i; break; }
    const char *pos[2] = { NULL, NULL };
    int np = ZERO;
    for (int i = ONE; i < dd; i++) {
        if (argv[i][ZERO] == '-' && argv[i][ONE] == '-') {
            if (strcmp(argv[i], "--expand-include") != ZERO) i++;
            continue;
        }
        if (np < 2) pos[np++] = argv[i];
    }
    if (np < 2) {
        fprintf(stderr, "usage: marshal_kit <file.cc> <file.cpp> [--out DIR] [--width N] [--yaml PATH] [--expand-include] [-- FILE ...]\n");
        return 2;
    }
    const char *out_dir = opt(dd, argv, "--out", "out");
    size_t width = (size_t)strtoul(opt(dd, argv, "--width", "100"), NULL, 10);
    const char *yaml_path = opt(dd, argv, "--yaml", NULL);
    bool expand = false;
    for (int i = ONE; i < dd; i++) if (strcmp(argv[i], "--expand-include") == ZERO) expand = true;

    SourceC cc = load_source(pos[ZERO], base_name(pos[ZERO]));
    SourceC cpp = load_source(pos[ONE], base_name(pos[ONE]));
    if (expand) cpp = expand_include(&cpp, &cc);

    VecC vcc = vec_of(&cc), vcpp = vec_of(&cpp);
    SourceC ncpp = not_cpp(&cc, &cpp), ncc = not_cc(&cc, &cpp);
    VecC vncpp = vec_of(&ncpp), vncc = vec_of(&ncc);

    Str wcpp = soft_wrap(&ncpp.text, width), wcc = soft_wrap(&ncc.text, width);
    Str ucpp = unwrap(&wcpp), ucc = unwrap(&wcc);
    bool rt = ucpp.n == ncpp.text.n && memcmp(ucpp.p, ncpp.text.p, ucpp.n) == ZERO &&
              ucc.n == ncc.text.n && memcmp(ucc.p, ncc.text.p, ucc.n) == ZERO;

    mkdir(out_dir, 0777);
    Str pcpp = {0}, pcc = {0};
    s_fmt(&pcpp, "%s/not_cpp%s", out_dir, ext_of(pos[ZERO]));
    s_fmt(&pcc,  "%s/not_cc%s",  out_dir, ext_of(pos[ONE]));
    write_file(pcpp.p, &wcpp);
    write_file(pcc.p, &wcc);

    LawReport laws = run_marshal_laws();

    double c1 = cosine(&vcc, &vcpp), c2 = cosine(&vcpp, &vcc);
    printf("cc  = %s   (%zu units, %.0f tokens)\n", cc.name, cc.nu, v_sum(&vcc));
    printf("cpp = %s  (%zu units, %.0f tokens)\n\n", cpp.name, cpp.nu, v_sum(&vcpp));
    printf("cos(cc, cpp)        = %.4f\n", c1);
    printf("cos(cpp, cc)        = %.4f\n", c2);
    printf("cos(cc−cpp, cc)     = %.4f\n", cosine_of_difference(&vcc, &vcpp));
    printf("cos(cpp−cc, cpp)    = %.4f\n", cosine_of_difference(&vcpp, &vcc));
    printf("coverage(cc → cpp)  = %.4f\n", coverage(&vcc, &vcpp));
    printf("coverage(cpp → cc)  = %.4f\n\n", coverage(&vcpp, &vcc));
    printf("NOT(cpp) = cc − cpp : %zu/%zu units\n", ncpp.nu, cc.nu);
    printf("NOT(cc)  = cpp − cc : %zu/%zu units\n", ncc.nu, cpp.nu);
    printf("cos(NOT(cpp), cpp)  = %.4f\n", cosine(&vncpp, &vcpp));
    printf("cos(NOT(cc),  cc)   = %.4f\n\n", cosine(&vncc, &vcc));
    printf("unwrap(wrap(x)) == x : %s\n", rt ? "true" : "false");
    printf("laws: %zu, failures in expected laws: %lu\n", laws.n, law_failures(&laws));

    if (yaml_path) {
        Str y = {0};
        s_cat(&y, "# marshal_kit — כל הקוד, soft-wrap בתוך מחרוזות YAML (\\ בסוף שורה = המשך בלי רווח)\n");
        s_cat(&y, "kit: marshal\n");
        s_fmt(&y, "wrap:\n  width: %zu\n", width);
        s_cat(&y, "  code: \"backslash-newline (C/C++ translation phase 2)\"\n");
        s_cat(&y, "  yaml: \"double-quoted escaped line break\"\n");
        s_fmt(&y, "interpretation:\n  expand_include: %s\n", expand ? "true" : "false");
        s_cat(&y, "similarity:\n");
        s_fmt(&y, "  cc: {name: \"%s\", units: %zu, tokens: %.0f}\n", cc.name, cc.nu, v_sum(&vcc));
        s_fmt(&y, "  cpp: {name: \"%s\", units: %zu, tokens: %.0f}\n", cpp.name, cpp.nu, v_sum(&vcpp));
        s_fmt(&y, "  cos_cc_cpp: %.6f\n  cos_cpp_cc: %.6f\n", c1, c2);
        s_fmt(&y, "  cos_cc_minus_cpp__cc: %.6f\n", cosine_of_difference(&vcc, &vcpp));
        s_fmt(&y, "  cos_cpp_minus_cc__cpp: %.6f\n", cosine_of_difference(&vcpp, &vcc));
        s_fmt(&y, "  coverage_cc_to_cpp: %.6f\n  coverage_cpp_to_cc: %.6f\n", coverage(&vcc, &vcpp), coverage(&vcpp, &vcc));
        s_cat(&y, "not:\n");
        s_fmt(&y, "  not_cpp: {definition: \"cc − cpp\", units: %zu, of: %zu, cos_with_cpp: %.6f}\n", ncpp.nu, cc.nu, cosine(&vncpp, &vcpp));
        s_fmt(&y, "  not_cc: {definition: \"cpp − cc\", units: %zu, of: %zu, cos_with_cc: %.6f}\n", ncc.nu, cpp.nu, cosine(&vncc, &vcc));
        s_fmt(&y, "  roundtrip_unwrap_wrap: %s\n", rt ? "true" : "false");
        s_cat(&y, "laws:\n");
        for (size_t i = ZERO; i < laws.n; i++) {
            s_cat(&y, "  - ");
            yaml_dq(&y, laws.r[i].name, strlen(laws.r[i].name), 6, BUFSIZ);
            s_fmt(&y, ": {expected: %s, checked: %lu, violated: %lu, note: ",
                  laws.r[i].expected ? "true" : "false", laws.r[i].checked, laws.r[i].violated);
            yaml_dq(&y, laws.r[i].note, strlen(laws.r[i].note), 6, BUFSIZ);
            s_cat(&y, "}\n");
        }

        s_cat(&y, "files:\n");
        YFile gen[2] = { { pcpp.p, "generated: NOT(cpp), C soft-wrap", wcpp },
                         { pcc.p,  "generated: NOT(cc), C soft-wrap",  wcc } };
        int nf = argc - dd - ONE;
        for (int i = ZERO; i < nf + 2; i++) {
            YFile f;
            if (i < nf) f = (YFile){ argv[dd + ONE + i], "source: original bytes", read_file(argv[dd + ONE + i]) };
            else f = gen[i - nf];
            bool ok = valid_utf8(f.content.p, f.content.n);
            s_cat(&y, "  - path: ");
            yaml_dq(&y, f.path, strlen(f.path), 6, BUFSIZ);
            s_cat(&y, "\n    kind: ");
            yaml_dq(&y, f.kind, strlen(f.kind), 6, BUFSIZ);
            s_fmt(&y, "\n    bytes: %zu\n    fnv1a64: \"%016llx\"\n", f.content.n, fnv1a64(f.content.p, f.content.n));
            if (!ok) { s_cat(&y, "    content: null  # not UTF-8\n"); continue; }
            s_cat(&y, "    content: ");
            yaml_dq(&y, f.content.p, f.content.n, 6, width);
            s_chr(&y, '\n');
        }
        write_file(yaml_path, &y);
        printf("yaml: %s (%d files)\n", yaml_path, nf + 2);
    }
    return rt && law_failures(&laws) == ZERO ? EXIT_SUCCESS : EXIT_FAILURE;
}
