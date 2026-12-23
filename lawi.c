/* lawi.c -- law inference engine. One store (relations) + any number of law add-ons. No skill is built in.
 * A skill question "ASK skill X" gathers X's candidates (pages X links to, pages named in X's infobox), gives every
 * candidate the same 10-bit relation code, and asks the skill's law (a machine-authored integer expression, read
 * from its add-on file) which candidate is the answer. Exactly one -> the answer with its path; else DONT_KNOW.
 *   usage: lawi store.wrs [skill.law ...] < questions        (lines: ASK<TAB>skill<TAB>X   or   FEATS<TAB>skill<TAB>X)
 * Code bits: 0 IB (named in X's infobox), 1 BACK (links to X), 2 CAT (in one of the skill's categories), 3 XCAT (an X category
 * contains its name), 4 SHARE (shares a category with X), 5-6 DEG (link-count band), 7-8 NCAT (how many of X's candidates
 * have CAT: 0, 1, 2-3, 4+), 9 ONE (exactly one candidate has IB and CAT). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include "wr_laws.h"
static int32_t N, NP, NR; static const int32_t *name_off, *slot, *out_off, *out_ids, *cat_off, *cat_ids, *red, *fact_off, *f_off;
static const char *names, *fbytes;
static uint32_t fnv(const char *s, size_t n) { uint32_t h = 2166136261u; for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 16777619u; return h; }
static int32_t findn(const char *s, size_t n) {
    int32_t h = L_SLOT((int32_t)fnv(s, n));
    for (;;) { int32_t id = slot[h]; if (id < 0) return -1;
        if ((size_t)(name_off[id + 1] - name_off[id]) == n && !memcmp(names + name_off[id], s, n)) return id; h = L_PROBE(h); }
}
static int32_t pagen(const char *s, size_t n) { int32_t id = findn(s, n); if (id >= NP && id < NP + NR) id = red[id - NP]; return id >= 0 && id < NP ? id : -1; }
static int has(const int32_t *a, int32_t n, int32_t key) {
    if (n <= 0) return 0; const int32_t *b = a;
    while (n > 1) { int32_t h = n >> 1; b += h * L_NEG(b[h - 1] - key); n -= h; }
    return L_EQ0(*b - key);
}
static void pname(int32_t id) { fwrite(names + name_off[id], 1, (size_t)(name_off[id + 1] - name_off[id]), stdout); }
/* ---- law expressions (the add-on's law, evaluated exactly as C int32 with -fwrapv) ---- */
typedef struct { uint32_t v; int u; } V;
static const char *ep; static int32_t ex;
static void ws(void) { while (*ep == ' ') ep++; }
static V e_or(void);
static V prim(void) {
    ws(); V r = {0, 0};
    if (*ep == '(') {
        if (!strncmp(ep, "(int)", 5)) { ep += 5; r = prim(); r.u = 0; return r; }
        if (!strncmp(ep, "(unsigned)", 10)) { ep += 10; r = prim(); r.u = 1; return r; }
        ep++; r = e_or(); ws(); if (*ep == ')') ep++; return r;
    }
    if (*ep == '~') { ep++; r = prim(); r.v = ~r.v; return r; }
    if (*ep == '-') { ep++; r = prim(); r.v = 0u - r.v; return r; }
    if (*ep == 'x') { ep++; r.v = (uint32_t)ex; return r; }
    r.v = (uint32_t)strtol(ep, (char **)&ep, 10); return r;
}
static V e_add(void) { V a = prim(); for (;;) { ws(); if (*ep == '+' ) { ep++; V b = prim(); a.v += b.v; a.u |= b.u; } else if (*ep == '-') { ep++; V b = prim(); a.v -= b.v; a.u |= b.u; } else return a; } }
static V e_sh(void) { V a = e_add(); for (;;) { ws();
    if (ep[0] == '>' && ep[1] == '>') { ep += 2; V b = e_add(); a.v = a.u ? a.v >> (b.v & 31) : (uint32_t)((int32_t)a.v >> (b.v & 31)); }
    else if (ep[0] == '<' && ep[1] == '<') { ep += 2; V b = e_add(); a.v <<= (b.v & 31); } else return a; } }
static V e_and(void) { V a = e_sh(); for (;;) { ws(); if (*ep == '&') { ep++; V b = e_sh(); a.v &= b.v; a.u |= b.u; } else return a; } }
static V e_xor(void) { V a = e_and(); for (;;) { ws(); if (*ep == '^') { ep++; V b = e_and(); a.v ^= b.v; a.u |= b.u; } else return a; } }
static V e_or(void) { V a = e_xor(); for (;;) { ws(); if (*ep == '|') { ep++; V b = e_xor(); a.v |= b.v; a.u |= b.u; } else return a; } }
static int32_t law_eval(const char *expr, int32_t x) { ep = expr; ex = x; return (int32_t)e_or().v; }
/* ---- add-ons ---- */
typedef struct { char name[64]; int32_t cats[16]; int ncats; int split; char *lane[1024]; } Skill;
static Skill sk[64]; static int nsk;
static void load_addon(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { perror(path); return; } Skill *s = &sk[nsk]; memset(s, 0, sizeof *s); char line[9000];
    while (fgets(line, sizeof line, f)) { line[strcspn(line, "\n")] = 0;
        if (!strncmp(line, "skill ", 6)) snprintf(s->name, sizeof s->name, "%s", line + 6);
        else if (!strncmp(line, "cat ", 4) && s->ncats < 16) { int32_t id = findn(line + 4, strlen(line + 4)); if (id >= 0) s->cats[s->ncats++] = id; }
        else if (!strncmp(line, "split ", 6)) s->split = atoi(line + 6);
        else if (!strncmp(line, "lane ", 5)) { char *q; long k = strtol(line + 5, &q, 10); if (k >= 0 && k < 1024) s->lane[k] = strdup(q + 1); } }
    fclose(f); if (s->name[0]) nsk++;
}
static int32_t law_of(Skill *s, int32_t c) {   /* lane c >> split sees c's low split bits; a missing lane says 0 */
    if (c < 0 || (c >> s->split) >= 1024) return 0;
    const char *e = s->lane[c >> s->split]; return e ? law_eval(e, c & ((1 << s->split) - 1)) & 1 : 0; }
static Skill *skill(const char *n) { for (int i = 0; i < nsk; i++) if (!strcmp(sk[i].name, n)) return &sk[i]; return NULL; }
/* ---- candidates and codes ---- */
static int32_t cand[100000], code[100000], ib[4096]; static int nib;
static int in_cats(int32_t y, const int32_t *cs, int n) { for (int32_t k = cat_off[y]; k < cat_off[y + 1]; k++) for (int j = 0; j < n; j++) if (cat_ids[k] == cs[j]) return 1; return 0; }
static int share(int32_t a, int32_t b) { for (int32_t i = cat_off[a]; i < cat_off[a + 1]; i++) for (int32_t j = cat_off[b]; j < cat_off[b + 1]; j++) if (cat_ids[i] == cat_ids[j]) return 1; return 0; }
static int xcat(int32_t x, int32_t y) { size_t n = (size_t)(name_off[y + 1] - name_off[y]); const char *yn = names + name_off[y]; if (n < 3) return 0;
    for (int32_t i = cat_off[x]; i < cat_off[x + 1]; i++) { const char *c = names + name_off[cat_ids[i]]; size_t m = (size_t)(name_off[cat_ids[i] + 1] - name_off[cat_ids[i]]);
        for (size_t k = 0; k + n <= m; k++) if (!memcmp(c + k, yn, n)) return 1; } return 0; }
static void infobox_pages(int32_t x) {   /* every page named in X's infobox values: whole value, and every [[link]] inside it */
    nib = 0;
    for (int32_t i = fact_off[x]; i < fact_off[x + 1] && nib < 4000; i++) {
        const char *s = fbytes + f_off[i], *e = fbytes + f_off[i + 1]; const char *t = memchr(s, '\t', (size_t)(e - s)); if (!t) continue; t++;
        while (t < e && *t == ' ') t++; const char *z = e; while (z > t && (z[-1] == ' ')) z--;
        int32_t p = pagen(t, (size_t)(z - t)); if (p >= 0) ib[nib++] = p;
        for (const char *q = t; q + 1 < e; q++) if (q[0] == '[' && q[1] == '[') { const char *a = q + 2, *b = a; while (b < e && *b != ']' && *b != '|') b++;
            int32_t pp = pagen(a, (size_t)(b - a)); if (pp >= 0 && nib < 4000) ib[nib++] = pp; q = b; }
    }
}
static int gather(int32_t x, Skill *s) {
    int n = 0; infobox_pages(x);
    for (int32_t i = out_off[x]; i < out_off[x + 1] && n < 99000; i++) cand[n++] = out_ids[i];
    for (int i = 0; i < nib; i++) { int dup = 0; for (int j = 0; j < n; j++) if (cand[j] == ib[i]) { dup = 1; break; } if (!dup) cand[n++] = ib[i]; }
    int ncat = 0, one = 0;
    for (int i = 0; i < n; i++) { int32_t y = cand[i]; int isib = 0; for (int j = 0; j < nib; j++) if (ib[j] == y) { isib = 1; break; }
        int c = in_cats(y, s->cats, s->ncats); int32_t deg = out_off[y + 1] - out_off[y];
        code[i] = isib | has(out_ids + out_off[y], deg, x) << 1 | c << 2 | xcat(x, y) << 3 | share(x, y) << 4 | (deg >= 1000 ? 3 : deg >= 200 ? 2 : deg >= 50 ? 1 : 0) << 5;
        ncat += c; one += isib & c; }
    int nb = ncat == 0 ? 0 : ncat == 1 ? 1 : ncat <= 3 ? 2 : 3;
    for (int i = 0; i < n; i++) code[i] |= nb << 7 | (one == 1) << 9;
    return n;
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: lawi store.wrs [skill.law ...] < questions\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
    char hd[20]; if (fread(hd, 1, 20, f) != 20 || memcmp(hd, "WRS2", 4)) { fprintf(stderr, "not a store\n"); return 1; }
    int32_t ns; memcpy(&N, hd + 4, 4); memcpy(&NP, hd + 8, 4); memcpy(&NR, hd + 12, 4); memcpy(&ns, hd + 16, 4);
    if (ns < 11 || ns > 16) return 1;
    int64_t len[16]; if (fread(len, 8, (size_t)ns, f) != (size_t)ns) return 1; void *sec[16];
    for (int i = 0; i < ns; i++) { sec[i] = malloc((size_t)len[i] + 4); if (fread(sec[i], 1, (size_t)len[i], f) != (size_t)len[i]) return 1; }   /* each section in its own aligned buffer */
    fclose(f);
    name_off = sec[0]; names = sec[1]; slot = sec[2]; out_off = sec[3]; out_ids = sec[4]; cat_off = sec[5]; cat_ids = sec[6];
    red = sec[7]; fact_off = sec[8]; f_off = sec[9]; fbytes = sec[10];
    for (int i = 2; i < argc; i++) load_addon(argv[i]);
    char line[4096];
    while (fgets(line, sizeof line, stdin)) {
        char *a[3] = {0}; int na = 0; for (char *t = strtok(line, "\t\n"); t && na < 3; t = strtok(NULL, "\t\n")) a[na++] = t;
        if (na < 3) { puts("DONT_KNOW bad question"); continue; }
        int32_t x = pagen(a[2], strlen(a[2])); Skill *s = skill(a[1]);
        if (!strcmp(a[0], "LAW") && s) { printf("%d\n", law_of(s, atoi(a[2]))); continue; }
        if (x < 0) { printf("DONT_KNOW no page named %s\n", a[2]); continue; }
        if (!s) { printf("DONT_KNOW no add-on teaches %s\n", a[1]); continue; }
        int n = gather(x, s);
        if (!strcmp(a[0], "LAW")) { printf("%d\n", law_of(s, atoi(a[2]))); continue; }
        if (!strcmp(a[0], "FEATS")) { for (int i = 0; i < n; i++) { printf("%d ", code[i]); pname(cand[i]); putchar(i + 1 < n ? '\t' : '\n'); } if (!n) putchar('\n'); continue; }
        int hit = -1, k = 0;
        for (int i = 0; i < n; i++) if (law_of(s, code[i])) { hit = i; k++; }
        if (k == 1) { pname(cand[hit]); printf("  [path: "); pname(x); printf(" -%s-> ", s->name); pname(cand[hit]); printf("; code %d]\n", code[hit]); }
        else printf("DONT_KNOW %s\n", k ? "more than one candidate fits the law" : "no candidate fits the law");
    }
    return 0;
}
