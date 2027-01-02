/* SPDX-License-Identifier: MPL-2.0 */
/* AmperBeats (frueher FM1DT): 8 Sample-Spuren, Delay und Hall, ein 16-Schritt-Sequenzer und 16 Musterplaetze im Stil des Digitakt.
 *  - Effekte: Kanal 9 mit den Digitakt-Nummern (Delay 85-92, Hall 24-31); Anteile je Spur CC 82 / 83.
 *  - Menue FX (Taste FX, ganzer Bildschirm mit 4 Regler-Grafiken): Seite DELAY / HALL, je 4 Werte an K1-K4.
 *    Delay-Zeit in 18 Notenwerten (normal, Triole, punktiert); zu lang fuer das Tempo: halbiert.
 *    FX oeffnet das Menue, jeder weitere Druck schaltet DELAY <-> HALL um. HOME schliesst das Menue.
 *  - Menue FILTER (Taste EDIT), fuer die gewaehlte Spur: Seite FILTER (Frequenz, Resonanz, Typ, Huellkurvenstaerke)
 *    und HUELLK. (Attack, Decay, Sustain, Release der Filter-Huellkurve). Ein anderer Menue-Knopf wechselt das Menue.
 *  - Menue AMP (Taste ENV), fuer die gewaehlte Spur: Seite HUELLK. (Attack, Hold, Decay, Uebersteuerung) und
 *    PEGEL (Lautstaerke, Panorama, Delay-Anteil, Hall-Anteil).
 *  - Live-Aufnahme: REC halten + PLAY. Was gespielt wird (weisse Tasten 1-8, MIDI-Noten Kanal 1-8 und 10), landet auf
 *    dem naechsten Schritt; eine gehaltene schwarze Spurtaste loescht, worueber die Wiedergabe laeuft. REC beendet.
 *  - Linke Regler: SELECT waehlt die Spur, PRESETS ihr Sample (kurz nach dem Drehen spielt es einmal an).
 *  - HOME: ohne Menue schaltet um zwischen SEQUENZER (das Raster auf dem ganzen Bildschirm) und REGLER (die 8 Werte
 *    der Pult-Reihen als Regler, 3/3/2); in einem Menue: zurueck zur zuletzt gezeigten Ansicht.
 *  - Eigene Samples: die Sample-Bank im Flash (0x97000 .. 0xD7FFF), vom Rechner ueber die Companion-Dienste als Datei
 *    "samples" geschrieben (die Sample-Werkstatt). CC 19 waehlt je Spur den Platz; ohne Bank spielen die Test-Klaenge.
 *  - Muster: SAVE halten + weisse Taste 1-16 = dorthin speichern; SAVE kurz = auf den aktuellen Platz speichern;
 *    SEQ halten + weisse Taste 1-16 = laden (laeuft der Sequenzer: am Ende des Durchgangs). Ein Muster haelt die
 *    Schritte, die Pult-Werte aller Spuren und das Tempo. Beim Einschalten: das zuletzt verwendete.
 *  - Spielen: die ersten 8 weissen Tasten (F3 .. F4) = Spur 1-8, oder MIDI-Note auf Kanal 1-8 (Note 60 = Original).
 *    Kanal 10 (Auto-Kanal): spielt die gewaehlte Spur chromatisch. Die ersten 8 schwarzen Tasten waehlen eine Spur.
 *  - REC: Schritt-Eingabe. Die 16 weissen Tasten sind die 16 Schritte der gewaehlten Spur (an / aus).
 *  - PLAY: Start / Stopp des Sequenzers, dazu MIDI Start / Stopp. Der MIDI-Takt laeuft immer.
 *  - ALGORITHM-Regler: Tempo 30..300 BPM.
 *  - Controller auf Kanal 1-8 mit den Digitakt-Nummern (dsp/engine.c sagt, welche schon wirken).
 * Zeit: der 10-kHz-Tick ist der Taktgeber; er stempelt jeden Schritt mit plat_ticks24, der Audio-Interrupt loest ihn
 * genau einen Block spaeter an der passenden Stelle im Block aus (samplegenau, ohne Schwanken).
 * Teil des Unity-Builds von fm1-base; dsp/ ist eigene o2-Einheit. */
#include "fastmath.h"
#include "dsp/engine.h"

#define AUTO_CH 10u                       /* 1-basiert */
#define FX_CH 9u
#define STEPS 16u
static const uint8_t WHITE[16] = PLAT_WHITE_KEYS;           /* Taste je Schritt */
static const uint8_t BLACK[11] = PLAT_BLACK_KEYS;           /* die ersten 8: Spurwahl */
#define TRACK_KEY WHITE                                     /* Spielen: die ersten 8 weissen Tasten */

static uint8_t dj_cut = 127u;           /* Dark Matter 2.1: knop 1 = altijd masterfilter, 127 open */
static uint8_t dm_auto;                 /* auto-DJ langs de route (PLAY vasthouden / ARP) */
static uint8_t dm_bars;                 /* maten in auto-DJ sinds laatste wissel */
static uint32_t dm_play_down;           /* PLAY ingedrukt op (ms), 0 = los */
static uint8_t dm_play_long;
static uint8_t idea_valid_fwd;  /* 2.2: gezet door IDEA-code onderaan; pat_apply wist hem */            /* PLAY lang genoeg vastgehouden = auto-DJ */
static uint8_t dm_play_was_running;     /* PLAY ingedrukt terwijl sequencer liep */
static const uint8_t DM_ROUTE[16] = {0,8,1,9,4,10,2,11,13,3,6,14,15,5,12,7}; /* route 1-9-2-10-5-11-3-12-14-4-7-15-16-6-13-8 */
static const uint8_t DM_PART[4] = {1,12,3,2};  /* wit 13-16: GROOVE, HEAVY(PEAK4), BREAK, PEAK */
#define DM_IDEA_NAMES {"ACID303", "FMSTAB", "STEELPAD", "SQUELCH", "PERC", "DARKDRN", "TEXTURE", "BASSLN"}
#define DM_IDEA_ALLOW {0x6F6F, 0x54D0, 0x0101, 0x44C4, 0xFFFF, 0x0001, 0x0101, 0xDDCD}
#define DM_IDEA_MUST {0x0001, 0, 0x0001, 0, 0, 0x0001, 0x0001, 0}
#define DM_IDEA_DENS {{{3,5},{7,9},{3,5},{8,11}}, {{0,0},{2,3},{0,1},{2,4}}, {{1,2},{2,2},{1,1},{2,2}}, {{1,2},{3,4},{1,2},{3,5}}, {{3,5},{8,12},{4,7},{11,15}}, {{1,1},{1,1},{1,1},{1,1}}, {{1,1},{1,1},{1,1},{1,2}}, {{2,3},{4,4},{2,4},{5,8}}}
#define DM_IDEA_TUNED {1, 1, 1, 0, 0, 1, 1, 1}
#define DM_IDEA_RT {0, 0, 0, 1, 1, 0, 0, 0}
static uint32_t dm_route_next(int32_t cur, int32_t dir) {
    uint32_t i; for (i=0;i<16u;i++) if (DM_ROUTE[i]==(uint32_t)cur) return DM_ROUTE[(i+(dir>0?1u:15u))&15u];
    return 1u;
}
static volatile uint32_t bpm = 135u;   /* Dark Matter: 135 BPM */
static volatile uint16_t seq[ENG_TRACKS] = {                /* Dark Matter Patterns 0.6 groove */
    0x4d4du,                                                /* ACID303 motief: 0 2 3 6 8 10 11 14 */
    0x1010u,                                                /* FMSTAB antwoord: 4 12 */
    0x0000u,                                                /* STEELPAD: - */
    0x0000u,                                                /* SQUELCH: - */
    0x0000u,                                                /* METALHIT: - */
    0x0001u,                                                /* DARKDRN: 0 */
    0x0000u,                                                /* TEXTURE: - */
    0x0000u,                                                /* SCREECH: - */
};
static volatile uint32_t play_step = 0xFFu;                 /* der Musterschritt, der gerade klingt (0xFF: steht) */
static volatile uint8_t tlen[8] = {16, 16, 16, 16, 16, 16, 16, 16};   /* Laenge jeder Spur (1..16) */
static volatile uint8_t mute;               /* stumme Spuren (Bits): der Sequenzer spielt sie nicht */
static volatile uint8_t mlen = 16;          /* Musterlaenge: dann beginnen alle Spuren neu (und das Muster wechselt) */
static uint32_t trk_step(uint32_t t, uint32_t m) { return m % tlen[t]; }   /* der Schritt der Spur beim Musterschritt m */

/* ---------------------------------------------------------------- Muster --- */
/* die gespeicherten CCs je Spur: die Spurparameter des Digitakt (Kanal 1-8) */
static const uint8_t PCC[] = {3, 4, 5, 7, 10, 13, 14, 16, 17, 18, 19, 20, 21, 22, 23, 61, 63,
                              70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 94, 95,
                              102, 103, 104, 105, 106, 107, 108, 109, 110, 112, 113, 114, 115, 116, 117, 118, 119};
#define NPCC (sizeof PCC)
#define NPAT 16u
#define PAT_PER_OBJ 8u
typedef struct {
    uint16_t steps[ENG_TRACKS];
    uint8_t cc[ENG_TRACKS][NPCC];
    uint16_t bpm;
    uint8_t used, rsv;
    uint8_t fx[16];                       /* die Effektwerte (FXCC) */
    uint8_t swing, mute;                  /* Swing 0..30 (= 50..80 %); stumme Spuren (Bits, ab 0.25; vorher 0) */
} pat_t;
typedef struct {                          /* Muster bis 0.16 (ohne Swing): werden beim Laden uebernommen */
    uint16_t steps[ENG_TRACKS];
    uint8_t cc[ENG_TRACKS][NPCC];
    uint16_t bpm;
    uint8_t used, rsv;
    uint8_t fx[16];
} pat016_t;
static const uint8_t FXCC[16] = {24, 25, 26, 27, 28, 29, 30, 31, 85, 86, 87, 88, 89, 90, 91, 92};
typedef struct {                          /* Muster aus 0.3 (ohne Effekte): werden beim Laden uebernommen */
    uint16_t steps[ENG_TRACKS];
    uint8_t cc[ENG_TRACKS][NPCC];
    uint16_t bpm;
    uint8_t used, rsv;
} pat03_t;
typedef struct {                          /* ein Speicherobjekt: 8 Muster */
    uint32_t magic;
    pat_t p[PAT_PER_OBJ];
} patobj_t;
#define PAT_MAGIC 0x46445033u             /* "FDP3": mit Swing */
#define PAT_MAGIC_016 0x46445032u         /* "FDP2": 0.4 .. 0.16 */
#define PAT_MAGIC_03 0x46445031u          /* "FDP1": 0.3 */
#define SET_MAGIC 0x46445331u             /* "FDS1" */
typedef char pat_fits[sizeof(patobj_t) <= PLAT_STORE_MAX ? 1 : -1];

static patobj_t bank[NPAT / PAT_PER_OBJ];
static volatile int32_t pat_cur;          /* der Platz, von dem das Muster kam / wohin SAVE kurz speichert */
static volatile int32_t pat_pending = -1; /* wird beim naechsten Schritt 1 (oder sofort im Stand) geladen */
static volatile uint8_t edited;           /* seit dem Laden / Speichern veraendert */
/* Einstellungen des Geraets: bleiben, wenn ein anderes Muster geladen wird */
static struct {
    uint32_t magic;
    uint8_t cur, clock, startstop, master;
    uint8_t comp[ENG_CMP_N], rsv;
} settings;
static volatile uint8_t swing;            /* 0..30: jedes zweite 16tel spaeter (50..80 %) */
static uint32_t set_dirty_at;             /* Einstellungen geaendert: spaeter speichern (Flash schonen) */

static pat_t *pat(uint32_t i) { return &bank[i / PAT_PER_OBJ].p[i % PAT_PER_OBJ]; }

/* ------------------------------------------------------------- Locks --- */
/* Parameter-Locks: ein Schritt einer Spur spielt mit eigenem Wert fuer einen Spur-CC (einem aus PCC). Bis 40 je
 * Muster; sie gelten von ihrem Schritt bis zum naechsten Anschlag der Spur, dann zaehlt wieder der Spurwert. */
#define NLOCK 40u
#define LK_FREE 0xFFu
typedef struct { uint8_t pos, cc, val; } lock_t;   /* pos: Spur << 4 | Schritt */
/* Bedingungen je Schritt: bis 20 je Muster. Gespeichert wie ein Lock: pos, Art (cc), Wert. */
#define NCOND 20u
enum { CD_NONE, CD_PROB, CD_AB, CD_1ST, CD_N1ST, CD_PRE, CD_NPRE, CD_N };
#define AB_N 35u                          /* A:B mit B = 2..8: 1:2 2:2 1:3 2:3 3:3 ... 8:8 */
/* gespeichert (OBJ_LOCK): je Muster die Locks, die Laengen (8 Spuren, dann das Muster; 0 = 16), die Bedingungen */
static struct {
    uint32_t magic;
    lock_t l[NPAT][NLOCK];
    uint8_t len[NPAT][ENG_TRACKS + 1u];
    lock_t cd[NPAT][NCOND];
} lkstore;
#define LK_MAGIC 0x46444C33u              /* "FDL3": mit Bedingungen */
#define LK_MAGIC_020 0x46444C32u          /* "FDL2": 0.20, Locks und Laengen */
#define LK_MAGIC_018 0x46444C31u          /* "FDL1": 0.18-0.19, nur Locks */
typedef char lk_fits[sizeof lkstore <= PLAT_STORE_MAX ? 1 : -1];
static lock_t lk[NLOCK];                  /* die des jetzigen Musters (wie seq[]: gespeichert erst mit SAVE) */
/* Retrig: als Locks mit eigenen Nummern (keine Spur-CCs): wie oft je Schritt, Lautstaerkeverlauf */
#define LK_RT 126u                        /* Wert 1..5: 2x 3x 4x 6x 8x */
#define LK_RTF 127u                       /* Wert 0..127, 64 = gleich laut */
static const uint8_t RT_COUNT[6] = {1, 2, 3, 4, 6, 8};
static lock_t cd[NCOND];                  /* die Bedingungen des jetzigen Musters */
static uint8_t tpass[ENG_TRACKS];         /* Durchlaeufe jeder Spur seit Start / Musterwechsel */
static uint8_t tpre;                      /* je Spur: hat die letzte Bedingung gespielt (fuer PRE) */
static uint32_t cd_rng = 0x1234567u;
static void ab_of(uint32_t idx, uint32_t *a, uint32_t *b)   /* Index -> A:B */
{
    uint32_t B = 2;
    while (idx >= B && B < 8u) {
        idx -= B;
        B++;
    }
    *a = idx + 1u;
    *b = B;
}
/* die gerade wirkenden Locks je Spur: welcher CC, und der Spurwert darunter */
#define NOV 16u
static uint8_t ov_n[ENG_TRACKS], ov_cc[ENG_TRACKS][NOV], ov_base[ENG_TRACKS][NOV];

static int lock_ok(uint32_t cc)           /* lockbar: die Spur-CCs des Musters */
{
    uint32_t k;
    for (k = 0; k < NPCC; k++)
        if (PCC[k] == cc)
            return 1;
    return 0;
}
static int ov_find(uint32_t t, uint32_t cc)
{
    uint32_t k;
    for (k = 0; k < ov_n[t]; k++)
        if (ov_cc[t][k] == cc)
            return (int)k;
    return -1;
}
static uint32_t trk_base(uint32_t t, uint32_t cc)   /* der Spurwert (ohne einen wirkenden Lock) */
{
    int k = ov_find(t, cc);
    return k >= 0 ? ov_base[t][k] : eng_get(t, cc);
}
static void trk_set(uint32_t t, uint32_t cc, uint32_t v)   /* den Spurwert setzen (gilt sofort, auch ueber einen Lock) */
{
    int k = ov_find(t, cc);
    if (k >= 0)
        ov_base[t][k] = (uint8_t)v;
    eng_cc(t, cc, v);
}
static void ov_restore(uint32_t t)        /* die Locks der Spur enden: zurueck zu den Spurwerten */
{
    while (ov_n[t]) {
        ov_n[t]--;
        eng_cc(t, ov_cc[t][ov_n[t]], ov_base[t][ov_n[t]]);
    }
}
static void ov_apply(uint32_t t, uint32_t cc, uint32_t v)   /* einen Lock jetzt wirken lassen */
{
    if (ov_find(t, cc) < 0 && ov_n[t] < NOV) {
        ov_cc[t][ov_n[t]] = (uint8_t)cc;
        ov_base[t][ov_n[t]] = (uint8_t)eng_get(t, cc);
        ov_n[t]++;
    }
    eng_cc(t, cc, v);
}
static void locks_trig(uint32_t t, uint32_t step)   /* Audio-Interrupt: die Spur schlaegt an: ihre Locks dieses Schritts */
{
    uint32_t k, pos = t << 4 | step;
    ov_restore(t);
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos == pos && lk[k].cc < LK_RT)   /* (Retrig ist kein Klangwert) */
            ov_apply(t, lk[k].cc, lk[k].val);
}
static int lock_find(uint32_t t, uint32_t step, uint32_t cc)
{
    uint32_t k, pos = t << 4 | step;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos == pos && lk[k].cc == cc)
            return (int)k;
    return -1;
}
static int lock_set(uint32_t t, uint32_t step, uint32_t cc, uint32_t v)   /* 0 gut, -1 voll */
{
    int k = lock_find(t, step, cc);
    uint32_t i;
    if (k < 0)
        for (i = 0; i < NLOCK && k < 0; i++)
            if (lk[i].pos == LK_FREE)
                k = (int)i;
    if (k < 0)
        return -1;
    lk[k].cc = (uint8_t)cc;
    lk[k].val = (uint8_t)v;
    lk[k].pos = (uint8_t)(t << 4 | step);
    edited = 1;
    return 0;
}
static uint32_t lock_clear(uint32_t t, uint32_t step)   /* alle Locks eines Schritts; die Anzahl */
{
    uint32_t k, n = 0, pos = t << 4 | step;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos == pos) {
            lk[k].pos = LK_FREE;
            n++;
        }
    for (k = 0; k < NCOND; k++)           /* (die Bedingung des Schritts auch) */
        if (cd[k].pos == pos) {
            cd[k].pos = LK_FREE;
            n++;
        }
    if (n)
        edited = 1;
    return n;
}
static int cond_find(uint32_t t, uint32_t step)
{
    uint32_t k, pos = t << 4 | step;
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos == pos)
            return (int)k;
    return -1;
}
static int cond_set(uint32_t t, uint32_t step, uint32_t type, uint32_t val)   /* 0 gut, -1 voll; Art 0: weg */
{
    int k = cond_find(t, step);
    uint32_t i;
    edited = 1;
    if (type == CD_NONE) {
        if (k >= 0)
            cd[k].pos = LK_FREE;
        return 0;
    }
    if (k < 0)
        for (i = 0; i < NCOND && k < 0; i++)
            if (cd[i].pos == LK_FREE)
                k = (int)i;
    if (k < 0)
        return -1;
    cd[k].cc = (uint8_t)type;
    cd[k].val = (uint8_t)val;
    cd[k].pos = (uint8_t)(t << 4 | step);
    return 0;
}
static uint32_t cond_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < NCOND; k++)
        n += cd[k].pos != LK_FREE;
    return n;
}
static int cond_pass(uint32_t t, uint32_t step)   /* Audio-Interrupt: spielt der Schritt diesmal? */
{
    int k = cond_find(t, step);
    uint32_t a, b, ok;
    if (k < 0)
        return 1;
    switch (cd[k].cc) {
    case CD_PROB:
        cd_rng = cd_rng * 1664525u + 1013904223u;
        ok = (cd_rng >> 8) % 100u < cd[k].val;
        break;
    case CD_AB:
        ab_of(cd[k].val, &a, &b);
        ok = tpass[t] % b == a - 1u;
        break;
    case CD_1ST: ok = tpass[t] == 0u; break;
    case CD_N1ST: ok = tpass[t] != 0u; break;
    case CD_PRE: return tpre >> t & 1u;   /* (PRE selbst zaehlt nicht als vorige Bedingung) */
    case CD_NPRE: return !(tpre >> t & 1u);
    default: return 1;
    }
    if (ok)
        tpre |= (uint8_t)(1u << t);
    else
        tpre &= (uint8_t)~(1u << t);
    return (int)ok;
}
static uint32_t cond_steps(uint32_t t)    /* Schritte der Spur mit Bedingung (Bits) */
{
    uint32_t k, m = 0;
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos != LK_FREE && cd[k].pos >> 4 == t)
            m |= 1u << (cd[k].pos & 15u);
    return m;
}
static uint32_t track_clear(uint32_t t)   /* Schritte, Locks und Bedingungen einer Spur weg */
{
    uint32_t k;
    seq[t] = 0;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos != LK_FREE && lk[k].pos >> 4 == t)
            lk[k].pos = LK_FREE;
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos != LK_FREE && cd[k].pos >> 4 == t)
            cd[k].pos = LK_FREE;
    edited = 1;
    return 0;
}
/* eine Spur als Ganzes: Rhythmus, Laenge, Klang, Locks, Bedingungen (Zwischenablage, auch ueber Muster hinweg) */
typedef struct {
    uint8_t valid, len, nl, nc;
    uint16_t steps;
    uint8_t snd[NPCC];
    lock_t l[NLOCK], c[NCOND];            /* (pos: nur der Schritt) */
} trkclip_t;
static trkclip_t clip;
static void clip_take(trkclip_t *c, uint32_t a)
{
    uint32_t k;
    c->steps = seq[a];
    c->len = tlen[a];
    for (k = 0; k < NPCC; k++)
        c->snd[k] = (uint8_t)trk_base(a, PCC[k]);
    c->nl = c->nc = 0;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos != LK_FREE && lk[k].pos >> 4 == a)
            c->l[c->nl++] = (lock_t){(uint8_t)(lk[k].pos & 15u), lk[k].cc, lk[k].val};
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos != LK_FREE && cd[k].pos >> 4 == a)
            c->c[c->nc++] = (lock_t){(uint8_t)(cd[k].pos & 15u), cd[k].cc, cd[k].val};
    c->valid = 1;
}
static uint32_t clip_put(const trkclip_t *c, uint32_t b)   /* in Spur b einsetzen; wie viele nicht passten */
{
    uint32_t k, i, miss = 0;
    (void)track_clear(b);
    for (k = 0; k < NPCC; k++)
        trk_set(b, PCC[k], c->snd[k]);
    for (k = 0; k < c->nl; k++) {
        for (i = 0; i < NLOCK && lk[i].pos != LK_FREE; i++)
            ;
        if (i < NLOCK)
            lk[i] = (lock_t){(uint8_t)(b << 4 | c->l[k].pos), c->l[k].cc, c->l[k].val};
        else
            miss++;
    }
    for (k = 0; k < c->nc; k++) {
        for (i = 0; i < NCOND && cd[i].pos != LK_FREE; i++)
            ;
        if (i < NCOND)
            cd[i] = (lock_t){(uint8_t)(b << 4 | c->c[k].pos), c->c[k].cc, c->c[k].val};
        else
            miss++;
    }
    tlen[b] = c->len;
    seq[b] = c->steps;
    edited = 1;
    return miss;
}
static uint32_t track_copy(uint32_t a, uint32_t b)   /* Spur a nach b im Muster, mit Klang */
{
    static trkclip_t tmp;
    if (a == b)
        return 0;
    clip_take(&tmp, a);
    return clip_put(&tmp, b);
}
static uint32_t lock_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < NLOCK; k++)
        n += lk[k].pos != LK_FREE;
    return n;
}
static void lock_del(uint32_t t, uint32_t step, uint32_t cc)
{
    int k = lock_find(t, step, cc);
    if (k >= 0) {
        lk[k].pos = LK_FREE;
        edited = 1;
    }
}
static uint32_t rt_steps(uint32_t t)      /* die Schritte der Spur mit Retrig (Bits) */
{
    uint32_t k, m = 0;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos != LK_FREE && lk[k].pos >> 4 == t && lk[k].cc == LK_RT)
            m |= 1u << (lk[k].pos & 15u);
    return m;
}
static uint32_t lock_steps(uint32_t t)    /* die Schritte der Spur mit Locks (Bits) */
{
    uint32_t k, m = 0;
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos != LK_FREE && lk[k].pos >> 4 == t && lk[k].cc < LK_RT)
            m |= 1u << (lk[k].pos & 15u);
    return m;
}

static void pat_apply(uint32_t i)        /* Audio-Interrupt: ein Muster in Sequenzer und Klang */
{
    const pat_t *m = pat(i);
    uint32_t t, k;
    for (t = 0; t < ENG_TRACKS; t++)
        ov_n[t] = 0;
    for (k = 0; k < NLOCK; k++)          /* die Locks des Platzes (ein leerer Platz: keine) */
        lk[k] = m->used ? lkstore.l[i][k] : (lock_t){LK_FREE, 0, 0};
    mute = m->used ? m->mute : 0u;        /* die stummen Spuren des Musters */
    for (k = 0; k < NCOND; k++)          /* die Bedingungen */
        cd[k] = m->used ? lkstore.cd[i][k] : (lock_t){LK_FREE, 0, 0};
    for (t = 0; t < ENG_TRACKS; t++)
        tpass[t] = 0;
    for (t = 0; t <= ENG_TRACKS; t++) {   /* die Laengen (0 oder leerer Platz: 16) */
        uint32_t L = m->used ? lkstore.len[i][t] : 0u;
        L = L >= 1u && L <= STEPS ? L : STEPS;
        if (t < ENG_TRACKS)
            tlen[t] = (uint8_t)L;
        else
            mlen = (uint8_t)L;
    }
    if (m->used) {
        for (t = 0; t < ENG_TRACKS; t++) {
            seq[t] = m->steps[t];
            for (k = 0; k < NPCC; k++)
                eng_cc(t, PCC[k], m->cc[t][k]);
        }
        if (m->rsv < 2u)                  /* aelter als 0.11: Spur 1 spielt Platz 1 usw. */
            for (t = 0; t < ENG_TRACKS; t++)
                eng_cc(t, 19u, t);
        if (m->rsv < 4u)                  /* aelter als 0.16: die LFO gab es nicht (Tiefe 0, Fade aus, 1/4) */
            for (t = 0; t < ENG_TRACKS; t++) {
                static const uint8_t L[8][2] = {{102, 60}, {103, 0}, {104, 64}, {105, 0},
                                                {106, 0}, {107, 0}, {108, 0}, {109, 64}};
                for (k = 0; k < 8u; k++)
                    eng_cc(t, L[k][0], L[k][1]);
            }
        if (m->rsv < 3u)                  /* aelter als 0.15: Abspielart, Ausschnitt, Bits gab es nicht */
            for (t = 0; t < ENG_TRACKS; t++) {
                eng_cc(t, 17u, 0);
                eng_cc(t, 18u, 0);
                eng_cc(t, 20u, 0);
                eng_cc(t, 21u, 127u);
                eng_cc(t, 22u, 0);
            }
        if (m->bpm >= 30u && m->bpm <= 300u)
            bpm = m->bpm;
        swing = m->swing <= 30u ? m->swing : 0u;
        for (k = 0; k < sizeof FXCC; k++)
            if (FXCC[k] == 85u && m->rsv >= 1u)
                eng_dly_set(m->fx[k]);   /* ab 0.7: der Notenwert */
            else
                eng_fx_cc(FXCC[k], m->fx[k]);   /* (davor: 128stel-Noten, wird umgerechnet) */
    } else {                              /* ein leerer Platz: leeres Muster, der Klang bleibt */
        for (t = 0; t < ENG_TRACKS; t++)
            seq[t] = 0;
    }
    pat_cur = (int32_t)i;
    edited = 0;
    idea_valid_fwd = 0;   /* 2.2 IDEA: presetwissel = origineel terug */
}

static void pat_capture(uint32_t i)      /* Hauptschleife: der jetzige Stand auf Platz i (im RAM) */
{
    pat_t *m = pat(i);
    uint32_t t, k;
    for (t = 0; t < ENG_TRACKS; t++) {
        m->steps[t] = seq[t];
        for (k = 0; k < NPCC; k++)
            m->cc[t][k] = (uint8_t)trk_base(t, PCC[k]);   /* (die Spurwerte, nicht ein gerade wirkender Lock) */
    }
    m->bpm = (uint16_t)bpm;
    m->swing = swing;
    m->mute = mute;
    for (k = 0; k < sizeof FXCC; k++)
        m->fx[k] = (uint8_t)eng_fx_get(FXCC[k]);
    m->used = 1;
    m->rsv = 4;                           /* Format: fx[] Delay-Notenwert (1), CC 19 Platz (2), Quelle (3), LFO (4) */
}

/* Ereignisse vom Tick an den Audio-Interrupt: Zeitstempel und Schritt (EV_STOP: Stopp) */
#define EVQ 32u
#define EV_STOP 0xFFu
#define EV_RT 0x80u                       /* Retrig: 0x80 | Schlag << 3 | Spur */
static volatile uint32_t ev_t[EVQ];
static volatile uint8_t ev_s[EVQ];
static volatile uint32_t ev_w, ev_r;

/* ------------------------------------------------------ Tasten -> Audio --- */
static volatile uint8_t key_on[ENG_TRACKS], key_vel[ENG_TRACKS], key_off[ENG_TRACKS];
static volatile uint8_t prev_on[ENG_TRACKS];   /* Anspielen nach der Sample-Wahl (wird nicht live aufgenommen) */
static volatile uint32_t sel_track;       /* zuletzt gewaehlte Spur (Anzeige, Auto-Kanal) */
static volatile uint32_t last_pkt, last_port, midi_count, ring_lost;

static volatile uint8_t show_fx;         /* die Anzeige zeigt die Effektwerte (der letzte Wert kam auf Kanal 9) */

static volatile uint8_t live;              /* Live-Aufnahme an */
static volatile uint8_t lk_full;            /* ein Lock passte nicht mehr (Meldung) */
static volatile uint16_t erase_mask;       /* Live: diese Spuren loeschen, worueber die Wiedergabe laeuft */
static uint16_t skip_next;                 /* diese Spuren beim naechsten Schritt nicht ausloesen (schon live gespielt) */
static uint32_t since_step;                /* Samples seit dem letzten Schritt (bis zum Anfang dieses Blocks) */

static void live_rec(uint32_t t)           /* Audio-Interrupt: ein live gespielter Ton auf den naechsten Schritt */
{
    uint32_t step_len, s;
    if (!live || play_step >= STEPS || t >= ENG_TRACKS)
        return;
    step_len = 661500u / bpm;              /* eine Sechzehntel in Samples: 44100 * 60 / bpm / 4 */
    if (2u * since_step < step_len)
        s = trk_step(t, play_step);        /* knapp nach dem Schritt: dieser */
    else {                                 /* knapp davor: der naechste, der dann nicht noch einmal klingt */
        s = trk_step(t, play_step + 1u >= mlen ? 0u : play_step + 1u);
        skip_next |= (uint16_t)(1u << t);
    }
    seq[t] |= (uint16_t)(1u << s);
    edited = 1;
}

/* Dark Matter clock-in: externe MIDI-clock (USB/TRS) maakt deze unit slave;
 * zonder externe clock (1 s geen F8) loopt de interne klok weer als master. */
static volatile uint8_t running, want_start, want_stop;
static volatile uint32_t clock_acc, clock_out, rt_lost, ev_lost;
static uint32_t clk_n, step_n;
static uint32_t sw_wait, sw_step;
static uint8_t tk_left[ENG_TRACKS], tk_k[ENG_TRACKS];
static uint32_t tk_wait[ENG_TRACKS], tk_iv[ENG_TRACKS];
static volatile uint8_t ext_sync;
static volatile uint32_t ext_age;
static uint32_t ext_last24;
static void ev_push(uint32_t step);
static void step_push(uint32_t step);
static void ext_step(void)   /* een externe F8: elke 6e is een 16e-stap */
{
    if (!running)
        return;
    if (clk_n % 6u == 0u) {
        if ((step_n & 1u) && swing) {
            if (sw_wait)
                step_push(sw_step);
            sw_step = step_n;
            sw_wait = swing * 3000u / bpm + 1u;
        } else {
            step_push(step_n);
        }
        step_n = step_n + 1u >= mlen ? 0u : step_n + 1u;
    }
    clk_n++;
}

static void midi_in(void)                 /* Audio-Interrupt */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        uint32_t ch = (st & 0x0Fu) + 1u, kind = st & 0xF0u, t;
        if (st >= 0xF8u) {                /* Dark Matter: externe clock/start/stop (USB en TRS) */
            if (st == 0xF8u) {
                uint32_t t24 = plat_midi_in_t24(), iv = t24 - ext_last24;
                ext_last24 = t24;
                ext_sync = 1;
                ext_age = 0;
                if (iv >= 200000u && iv <= 2000000u) {   /* tempo meten: 60e6/interval (24 MHz) */
                    uint32_t nb = 60000000u / iv;
                    bpm = (bpm * 3u + nb) / 4u;
                    if (bpm < 30u) bpm = 30u;
                    if (bpm > 300u) bpm = 300u;
                }
                ext_step();
            } else if (st == 0xFAu) {     /* Start: vanaf stap 1 */
                ext_sync = 1;
                ext_age = 0;
                running = 1;
                clk_n = 0;
                step_n = 0;
                sw_wait = 0;
            } else if (st == 0xFBu) {     /* Continue */
                ext_sync = 1;
                ext_age = 0;
                running = 1;
            } else if (st == 0xFCu) {     /* Stop */
                uint32_t tt;
                running = 0;
                sw_wait = 0;
                for (tt = 0; tt < ENG_TRACKS; tt++)
                    tk_left[tt] = 0;
                ev_push(EV_STOP);
            }
            continue;
        }
        if (st >= 0xF0u)                  /* SysEx e.d.: hier niet */
            continue;
        last_pkt = pkt;
        last_port = (uint32_t)port;
        midi_count++;
        if (ch == FX_CH) {                /* Effekte */
            if (kind == 0xB0u) {
                eng_fx_cc(d1, d2);
                show_fx = 1;
                edited = 1;
            }
            continue;
        }
        if (ch >= 1u && ch <= ENG_TRACKS)
            t = ch - 1u;
        else if (ch == AUTO_CH)
            t = sel_track;
        else
            continue;
        if (kind == 0x90u && d2) {
            ov_restore(t);
            eng_note_on(t, (int32_t)d1 - 60, d2);
            live_rec(t);
            sel_track = t;
        } else if (kind == 0x80u || kind == 0x90u) {
            eng_note_off(t);
        } else if (kind == 0xB0u && ch != AUTO_CH) {
            if (live && play_step < STEPS && (seq[t] >> trk_step(t, play_step) & 1u) && lock_ok(d1)) {
                /* Live-Aufnahme: auf den laufenden Schritt der Spur (nur einer mit Anschlag) */
                if (lock_set(t, trk_step(t, play_step), d1, d2) == 0)
                    ov_apply(t, d1, d2);
                else
                    lk_full = 1;
                sel_track = t;
                show_fx = 0;
                continue;
            }
            trk_set(t, d1, d2);
            sel_track = t;
            show_fx = 0;
            edited = 1;
        }
    }
}

static uint16_t gated;                    /* Spuren, die der Sequenzer gerade haelt */
static uint8_t rt_play;                   /* Spuren, deren Schritt mit Retrig eben gespielt hat */
static uint8_t rt_n[ENG_TRACKS], rt_f[ENG_TRACKS];   /* (Audio) Schlaege des Retrigs; sein Verlauf */
static uint32_t rt_vel(uint32_t t, uint32_t k)   /* Anschlag des k-ten Schlags (0 = der Schritt selbst) */
{
    float f = ((float)rt_f[t] - 64.0f) / 63.0f, x = rt_n[t] > 1u ? (float)k / (float)(rt_n[t] - 1u) : 0.0f, v;
    f = f < -1.0f ? -1.0f : f > 1.0f ? 1.0f : f;
    v = f < 0.0f ? 1.0f + f * x : 1.0f - f * (1.0f - x);   /* leiser werdend / lauter werdend */
    v = 100.0f * v;
    return v < 1.0f ? 1u : (uint32_t)v;
}

static void seq_event(uint32_t step)      /* Audio-Interrupt: ein Schritt (oder Stopp) */
{
    uint32_t t;
    if (step == EV_STOP || !(step & EV_RT)) {   /* Notenlaenge: ein Schritt */
        for (t = 0; t < ENG_TRACKS; t++)
            if (gated >> t & 1u)
                eng_note_off(t);
        gated = 0;
    }
    if (step != EV_STOP && (step & EV_RT)) {   /* ein Schlag eines Retrigs */
        t = step & 7u;
        if (rt_play >> t & 1u) {
            eng_note_on(t, 0, rt_vel(t, step >> 3 & 7u));
            gated |= (uint16_t)(1u << t);
        }
        return;
    }
    if (step == EV_STOP) {
        play_step = 0xFFu;
        rt_play = 0;
        for (t = 0; t < ENG_TRACKS; t++)
            ov_restore(t);
        return;
    }
    if (step == 0u && pat_pending >= 0) { /* der Wechsel am Ende des Durchgangs */
        pat_apply((uint32_t)pat_pending);
        pat_pending = -1;
    } else if (play_step >= STEPS) {      /* eben gestartet: erster Durchlauf */
        for (t = 0; t < ENG_TRACKS; t++)
            tpass[t] = 0;
        tpre = 0;
    } else {                              /* eine Spur beginnt von vorn: ein Durchlauf mehr */
        for (t = 0; t < ENG_TRACKS; t++)
            if (trk_step(t, step) == 0u && tpass[t] < 255u)
                tpass[t]++;
    }
    play_step = step;
    if (live && erase_mask) {             /* Live: gehaltene Spurtasten loeschen diesen Schritt */
        for (t = 0; t < ENG_TRACKS; t++)
            if (erase_mask >> t & 1u)
                seq[t] &= (uint16_t)~(1u << trk_step(t, step));
        edited = 1;
    }
    for (t = 0; t < ENG_TRACKS; t++) {    /* jede Spur an ihrer Stelle (eigene Laenge) */
        uint32_t ts = trk_step(t, step);
        rt_play &= (uint8_t)~(1u << t);
        if ((seq[t] >> ts & 1u) && !(skip_next >> t & 1u) && !(mute >> t & 1u) && cond_pass(t, ts)) {
            int r = lock_find(t, ts, LK_RT), f = lock_find(t, ts, LK_RTF);
            rt_n[t] = r >= 0 ? RT_COUNT[lk[r].val <= 5u ? lk[r].val : 0u] : 1u;
            rt_f[t] = f >= 0 ? lk[f].val : 64u;
            if (rt_n[t] > 1u)
                rt_play |= (uint8_t)(1u << t);
            locks_trig(t, ts);
            eng_note_on(t, 0, rt_n[t] > 1u ? rt_vel(t, 0) : 100u);
            gated |= (uint16_t)(1u << t);
        }
    }
    skip_next = 0;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float buf[2u * APP_BLOCK];
    static float gain_now;
    static uint32_t prev24;
    float gain = (float)master_q12 / 4096.0f * 8300000.0f
                 * ((float)settings.master / 100.0f) * ((float)settings.master / 100.0f);   /* MASTER (100 = normal) */
    uint32_t i, t, now24 = plat_ticks24(), span, done = 0;
    if (n > APP_BLOCK)
        n = APP_BLOCK;
    span = now24 - prev24;
    if (!prev24 || span > 4u * 6000u * PLAT_TICKS_PER_US)   /* erster Aufruf oder Luecke: nicht messen */
        span = 0;
    for (t = 0; t < ENG_TRACKS; t++) {    /* die Tasten des FM-1 */
        if (key_on[t]) {
            key_on[t] = 0;
            ov_restore(t);
            eng_note_on(t, 0, key_vel[t]);
            live_rec(t);
        }
        if (key_off[t]) {
            key_off[t] = 0;
            eng_note_off(t);
        }
        if (prev_on[t]) {
            prev_on[t] = 0;
            eng_note_on(t, 0, 100u);
            eng_note_off(t);              /* (ein Anschlag: Hold "NOTE" endet sofort) */
        }
    }
    eng_set_bpm((float)bpm);
    if (play_step == 0xFFu && pat_pending >= 0) {   /* im Stand: sofort */
        pat_apply((uint32_t)pat_pending);
        pat_pending = -1;
    }
    midi_in();
    /* die Schritte des letzten Blocks, je an ihrer Stelle in diesem (ein Block Verzoegerung, gleichbleibend) */
    while (ev_r != ev_w) {
        uint32_t et = ev_t[ev_r % EVQ], at;
        if ((int32_t)(et - prev24) < 0)   /* (aelter als der letzte Block: sofort) */
            et = prev24;
        if (span && et - prev24 >= span)  /* gehoert in den naechsten Block */
            break;
        at = span ? (et - prev24) * n / span : 0u;   /* < 576000 * 256: passt in 32 Bit */
        if (at > done) {
            eng_render(buf + 2u * done, at - done);
            done = at;
        }
        seq_event(ev_s[ev_r % EVQ]);
        ev_r++;
        since_step = 0u - at;             /* (wird unten um n ergaenzt: n - at Samples seit dem Schritt) */
    }
    since_step += n;
    if (done < n)
        eng_render(buf + 2u * done, n - done);
    prev24 = now24;
    for (i = 0; i < n; i++) {
        float l, r;
        gain_now += (gain - gain_now) * 0.004f;
        l = fm_clampf(buf[2u * i], -1.0f, 1.0f) * gain_now;
        r = fm_clampf(buf[2u * i + 1u], -1.0f, 1.0f) * gain_now;
        lr[2u * i] = (int32_t)l;
        lr[2u * i + 1u] = (int32_t)r;
    }
}

/* ------------------------------------------------------------------ Takt --- */
#define RT(st) (0x0Fu | (uint32_t)(st) << 8)

static void ev_push(uint32_t step)
{
    if (ev_w - ev_r >= EVQ) {
        ev_lost++;
        return;
    }
    ev_t[ev_w % EVQ] = plat_ticks24();
    ev_s[ev_w % EVQ] = (uint8_t)step;
    ev_w++;
}

static void step_push(uint32_t step)      /* (Tick) ein Schritt: melden, und seine Retrigs planen */
{
    uint32_t t;
    ev_push(step);
    for (t = 0; t < ENG_TRACKS; t++) {
        uint32_t ts = trk_step(t, step);
        int r = (seq[t] >> ts & 1u) ? lock_find(t, ts, LK_RT) : -1;
        uint32_t n = r >= 0 ? RT_COUNT[lk[r].val <= 5u ? lk[r].val : 0u] : 1u;
        tk_left[t] = (uint8_t)(n - 1u);
        tk_k[t] = 1;
        tk_iv[t] = 150000u / bpm / n;     /* ein Schritt = 150000/bpm Ticks, gleich geteilt */
        tk_wait[t] = tk_iv[t] ? tk_iv[t] : 1u;
    }
}

void app_tick_fast(void)                 /* 10 kHz: MIDI-Takt (24 je Viertel) und die Schritte (6 Takte je Schritt) */
{
    uint32_t t;
    for (t = 0; t < ENG_TRACKS; t++)      /* Retrig: die weiteren Schlaege */
        if (tk_left[t] && --tk_wait[t] == 0u) {
            ev_push(EV_RT | (uint32_t)tk_k[t] << 3 | t);
            tk_k[t]++;
            tk_left[t]--;
            tk_wait[t] = tk_iv[t] ? tk_iv[t] : 1u;
        }
    if (sw_wait && --sw_wait == 0u)       /* Swing: der verschobene Schritt ist dran */
        step_push(sw_step);
    if (ext_sync && ++ext_age > 10000u)   /* 1 s geen externe F8: weer master */
        ext_sync = 0;
    if (want_stop) {
        want_stop = 0;
        running = 0;
        if (settings.startstop && !plat_midi_rt(RT(0xFCu)))
            rt_lost++;
        sw_wait = 0;                      /* (ein noch wartender Swing-Schritt faellt weg) */
        for (t = 0; t < ENG_TRACKS; t++)
            tk_left[t] = 0;
        ev_push(EV_STOP);
    }
    if (want_start) {
        want_start = 0;
        ext_sync = 0;                     /* lokaal starten = master */
        running = 1;
        if (settings.startstop && !plat_midi_rt(RT(0xFAu)))
            rt_lost++;
        clock_acc = 600000u;             /* der erste Takt sofort: Zaehlzeit 1 */
        clk_n = 0;
        step_n = 0;
    } else if (!ext_sync) {
        clock_acc += bpm * 24u;
    }
    if (!ext_sync && clock_acc >= 600000u) {          /* 600000 = 10000 Ticks/s * 60 s */
        clock_acc -= 600000u;
        if (settings.clock) {            /* die Clock bleibt gleichmaessig, auch mit Swing */
            if (plat_midi_rt(RT(0xF8u)))
                clock_out++;
            else
                rt_lost++;
        }
        if (running) {
            if (clk_n % 6u == 0u) {
                /* Swing: ungerade 16tel um swing/50 eines Schritts spaeter (ein Schritt = 150000/bpm Ticks) */
                if ((step_n & 1u) && swing) {
                    if (sw_wait)          /* (der vorige wartet noch: erst ihn) */
                        step_push(sw_step);
                    sw_step = step_n;
                    sw_wait = swing * 3000u / bpm + 1u;
                } else {
                    step_push(step_n);
                }
                step_n = step_n + 1u >= mlen ? 0u : step_n + 1u;   /* nach der Musterlaenge: von vorn */
            }
            clk_n++;
        }
    }
}

void app_panic(void)
{
    uint32_t t;
    for (t = 0; t < ENG_TRACKS; t++)
        key_off[t] = 1;
}

/* ---------------------------------------------------------- Dark Matter --- */
/* DM-AMPER-P 1.2 TEST (hardere testversie naast gepubliceerde 1.1, hard-techno
 * richting Heavy Distortion Session; alleen samples rauwer/hypnotischer via
 * tools/gen_dm_patterns12.py, speelwijze/steps/route/cutoffs/filter-LFO/
 * levels exact 1.1, acid HOLD 21 / DEC 48 / DRV 9, geen kick). Eerste
 * 1.2-boot forceert preset-update 1-16 (rsv 0xE0, backup!).
 * DM-AMPER-P 1.1 TEST (Ah Dek-klankkleuren, naast goedgekeurde 1.0):
 * Stephan keurde 1.0 op hardware goed ("perfect") en koos daarna
 * Ah Deks geluiden namaken. Alleen samples veranderd richting
 * Ghost Obelisks/THE TOWER-wereld (eigen synthese + Stephans pack,
 * geen audio uit video): donkerdere/hollere acid, diepere FM-staalstab
 * met langere decay, donkerdere STEELPAD met tragere attack, vocalere
 * squelch met minder crush, drogere lagere metal/rattle, diepere
 * drone/texture/hall, rondere langere BASSLN. Speelwijze, steps,
 * route, cutoffs, filter-LFO's, levels exact 1.0; acid HOLD 21 /
 * DEC 48 / DRV 9, geen kick. Eerste 1.1-boot forceert preset-update
 * 1-16 (rsv 0xDF, backup!).
 * DM-AMPER-P 1.0 TEST (Ghost Obelisks-stijl, naast 0.9.2):
 * Ah Dek-werkwijze: 8 sporen als synthkolommen (1 ACID303,
 * 2 FMSTAB lead/stab, 3 STEELPAD, 4 SQUELCH, 5 METALHIT/
 * ratelpercussie, 6 DARKDRN, 7 TEXTURE, 8 BASSLN), cutoff per
 * kolom als hoofdinstrument (zwarte toets = spoor, EDIT -> FILTER
 * FREQ = knop 1; wit 9-16 = mute per laag). Presets starten de
 * lagen deels gesloten (cutoffs 8-16 stappen lager dan 0.9.2,
 * levels +2 op antwoord/steelpad ter compensatie) zodat Stephan
 * ze live opendraait; filter-locks openen alleen als accent en
 * blijven onder het 0.9.2-plafond. Elke kolom (behalve BASSLN-sub)
 * heeft een trage filter-LFO (CC105 dest FILTER, diepte 70-74,
 * snelheid 1/2..8 maten per kolom) zodat lagen ademen zonder
 * handen. Sounds/steps/route/Eb-pickups/STEELPAD/ratelpercussie/
 * BASSLN exact 0.9.2; acid HOLD 21 / DEC 48 / DRV 9, geen kick.
 * Geen echte DJ-masterfilter: de engine heeft er geen; globale
 * overgang = presetwissel + mutes + cutoff per laag.
 * Eerste 1.0-boot forceert preset-update 1-16 (rsv 0xDE, backup!).
 * 0.9.2: mooie aansluitende patterns (Stephan).
 * Sounds/levels/percussie/BASSLN exact 0.9.1 (STEELPAD i.p.v.
 * INDCHORD), acid HOLD 21 / DEC 48 / DRV 9, geen kick. Alleen
 * overgangen muzikaal gemaakt als set-route:
 * 1 INTRO -> 9 INTRO 2 -> 2 GROOVE -> 10 GROOVE 3 -> 5 GROOVE 2
 * -> 11 GROOVE 4 -> 3 PEAK -> 12 PEAK 3 -> 14 FILL -> 4 BREAK
 * -> 7 BREAK 2 -> 15 REBUILD -> 16 TRANSIT -> 6 PEAK 2
 * -> 13 PEAK 4 -> 8 OUTRO.
 * - Vraag/antwoord over presetgrenzen: elke preset (behalve outro)
 *   eindigt met acid+bassline Eb-pickup op stap 14 (was Ab) en
 *   percussie-tom/retrig-brug op 15; volgende preset lost op met
 *   acid F + steelpad/drone op stap 0. Break/fill/transit kregen
 *   de acid-pickup erbij (fill met delay-throw over de brug).
 * - STEELPAD als verbindende laag: stap 8 (Ab-lock) nu ook in
 *   intro/intro2/break/transit, stap 0 F als slottoon in outro;
 *   texture-bed loopt nu ook door FILL heen.
 * - Geleidelijke intensiteit langs de route: acid-filter ramp
 *   70-78-88-92-94-96-100-102 (intro->peak), fill 98, break
 *   78/74 met meer delay/reverb, rebuild 88, transit 82,
 *   peak 100/104, outro 66; geen abrupte filter-sprongen meer.
 * Eerste 0.9.2-boot forceert preset-update 1-16 (rsv 0xDD, backup!).
 * 0.9.1: alleen INDCHORD vervangen door STEELPAD.
 * Stephan: 0.9 bijna goed, maar INDCHORD geen mooi geluid. Nieuw
 * op spoor 3 / slot 2: donkere holle industriële pad/stab, één
 * gestemde F-toon (geen vol distorted akkoord), FM/staalresonantie
 * uit zijn pack als laag, trage attack/beweging, donker lowpass,
 * lichte saturatie (generator gen_dm_patterns091.py, FFT-piek
 * 87,9 Hz = F2; tune-lock stap 8 -> Ab). Stappen exact als 0.9,
 * level 92->100 (enkele toon draagt zachter dan akkoord), filter
 * 76->72, drive 44->18 (geen distortion-wash). CHORD2-slot bestaat
 * niet meer (slot 10 = TOMF-percussie sinds 0.7). Rest exact 0.9:
 * percussie, BASSLN, acid HOLD 21 / DEC 48 / DRV 9. Eerste
 * 0.9.1-boot forceert preset-update 1-16 (rsv 0xDC, backup!).
 * 0.9: meer percussie + aparte rolling bassline
 * (GEEN kick, geen beatrol: ritme van Beats-unit), 135 BPM F mineur.
 * Sporen: 1 acid303 2 fm-stab 3 steelpad 4 squelch 5 percussie
 * (metalhit/tom/rattle via CC19) 6 dark-drone 7 texture
 * 8 bassline (BASSLN via pattern-CC19=9; screech alleen nog als
 * lock in break/fill/transit). Extra slots: 8 acidhot 9 BASSLN
 * 10 TOMF 11 glitch-metal 12 RATTLE 13 hall-drone 14 harsh 15 ghost.
 * Stephan: percussie in 0.8 te weinig; bassline erbij, anders dan
 * de 303 acid bass. Acid blijft exact HOLD 21 / DEC 48 / DRV 9 in
 * alle presets (DM_TRK, geen lock op CC79/80/81 voor spoor 0) en
 * niet overheersend; motief F F Ab Eb | F F C Ab en samenhang blijven.
 * - Meer percussie zonder kick: spoor 5 level 104->118 (peak 120),
 *   dichtere metal/tom/rattle-stappen in groove/peak (9-11 stappen),
 *   retrig-ratels ook op stap 9, FILL rattle-opbouw 1/4/7/9 voor de
 *   tom-roll, intro/break hoorbaarder (rattle op 11) maar spaarzaam.
 * - Tweede percussie-accentlaag op het ongebruikte antwoordspoor
 *   (squelch-spoor bij fm-stab-presets en omgekeerd): RATTLE via
 *   pattern-CC19=12 op stappen 2/6/10/14 (groove/peak/rebuild),
 *   links gepand, retrig-ratel op 14. In de gaten van het motief,
 *   geen tweede beatmachine.
 * - Bassline: BASSLN (generator gen_dm_patterns09.py, slot 9 was
 *   fmstab2) = diepe ronde sub (sine F1 + F2, lichte saturatie, LP,
 *   geen resonantie/squelch), bewust anders dan de 303. Rolling
 *   off-beat op 2/6/10/14 (F...Eb), peak paren 2/3/6/7/10/11/14/15
 *   (Ab/Eb/C-locks), intro/break spaarzaam op 10/14. Vult de
 *   Beats-kick aan zonder kick te zijn. Lock-ruimte in peak
 *   vrijgemaakt door acidhot/fmstab2- en antwoord-filter-locks eruit.
 * Eerste 0.9-boot forceert preset-update 1-16 (rsv 0xDB, backup!);
 * daarna lege plekken. Bank-fix en clock-in behouden. */
static const uint16_t DM_STEPS[16][ENG_TRACKS] = {
    {0x4909, 0x0000, 0x0100, 0x4040, 0x8880, 0x0001, 0x0001, 0x4400},   /* 1 intro: steelpad verbindt vanaf stap 8 */
    {0x6d6d, 0x9090, 0x0101, 0x4444, 0xf2d2, 0x0001, 0x0001, 0x4444},   /* 2 groove */
    {0x6f6f, 0x9090, 0x0101, 0x4444, 0xfaf2, 0x0001, 0x0001, 0xcccc},   /* 3 peak */
    {0x4809, 0x0000, 0x0100, 0x4040, 0x8890, 0x0001, 0x0001, 0x5400},   /* 4 break: acid-pickup stap 14 -> break 2 */
    {0x6d6d, 0x4444, 0x0101, 0x9090, 0xf2d2, 0x0001, 0x0001, 0x4444},   /* 5 groove 2 */
    {0x6f6f, 0x4444, 0x0101, 0x9090, 0xfaf2, 0x0001, 0x0001, 0xcccc},   /* 6 peak 2 */
    {0x4101, 0x4040, 0x0100, 0x0000, 0x8880, 0x0001, 0x0001, 0x4400},   /* 7 break 2 */
    {0x4101, 0x0000, 0x0001, 0x4000, 0x8880, 0x0001, 0x0001, 0x0400},   /* 8 outro: steelpad F als slottoon */
    {0x4908, 0x0000, 0x0100, 0x4040, 0x8888, 0x0001, 0x0001, 0x4400},   /* 9 intro 2: steelpad verbindt */
    {0x6d6d, 0x9090, 0x0101, 0x4444, 0xf2d2, 0x0001, 0x0001, 0x4444},   /* 10 groove 3 */
    {0x4d6d, 0x4444, 0x0101, 0x9090, 0xf2f2, 0x0001, 0x0001, 0x4444},   /* 11 groove 4 */
    {0x6f6f, 0x9090, 0x0101, 0x4444, 0xfaf2, 0x0001, 0x0001, 0xcccc},   /* 12 peak 3 */
    {0x6fef, 0x9010, 0x0101, 0x4444, 0xfaf2, 0x0001, 0x0001, 0xcccc},   /* 13 peak 4 */
    {0x404d, 0x0000, 0x0100, 0x0044, 0xfe92, 0x0001, 0x0001, 0x4044},   /* 14 fill: acid-pickup 14 + texture-bed door de brug */
    {0x4d4d, 0x9000, 0x0001, 0x4444, 0xf2b2, 0x0001, 0x0001, 0x4444},   /* 15 rebuild */
    {0x4809, 0x0000, 0x0100, 0x0040, 0xe880, 0x0001, 0x0001, 0x4400},   /* 16 transit: acid-pickup 14 -> peak 2 */
};
static const uint8_t DM_SWING[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   /* strak op Beats-grid */
static const char *const DM_PAT_NAME[16] = {"1 INTRO", "2 GROOVE", "3 PEAK HEAVY", "4 BREAK",
                                           "5 GROOVE 2", "6 PEAK2 HEAVY", "7 BREAK 2", "8 OUTRO",
                                           "9 INTRO 2", "10 GROOVE 3", "11 GROOVE 4", "12 PEAK3 HEAVY",
                                           "13 PEAK4 HEAVY", "14 FILL BREAK", "15 REBUILD", "16 TRANSIT"};
/* spoorwaarden voor alle patronen: {spoor, CC, waarde}, 255 = einde.
 * CC95 level, 74 filter, 75 reso, 76 filtertype, 77 filter-env, 81 drive,
 * 82 delay-send, 83 reverb-send, 10 pan, 17/80 loop-decay, 102/105/109 LFO.
 * Acid terug (level 96, HOLD 21 / DEC 48 / DRV 9 exact), antwoord
 * 100-104, percussie 118, steelpad-onderlaag 100, bed 76-98; sends in
 * dezelfde familie = een gedeelde ruimte. */
static const uint8_t DM_TRK[][3] = {
    {0, 95, 96}, {0, 74, 78}, {0, 75, 84}, {0, 77, 96}, {0, 79, 21}, {0, 80, 48}, {0, 81, 9}, {0, 82, 48}, {0, 83, 32},
    {0, 102, 88}, {0, 105, 21}, {0, 109, 74},                           /* acid303 kolom + filter-LFO 2 maten */
    {1, 95, 106}, {1, 74, 84}, {1, 81, 36}, {1, 82, 52}, {1, 83, 44}, {1, 10, 72}, {1, 102, 80}, {1, 105, 21}, {1, 109, 72},   /* fm-stab lead-kolom + filter-LFO 1 maat */
    {2, 95, 102}, {2, 74, 62}, {2, 81, 18}, {2, 82, 34}, {2, 83, 48}, {2, 10, 58}, {2, 102, 96}, {2, 105, 21}, {2, 109, 72},   /* steelpad-kolom + filter-LFO 4 maten */
    {3, 95, 102}, {3, 74, 80}, {3, 76, 86}, {3, 75, 92}, {3, 81, 40}, {3, 82, 56}, {3, 83, 40}, {3, 10, 56}, {3, 102, 72}, {3, 105, 21}, {3, 109, 72}, /* squelch-kolom + filter-LFO 1/2 maat */
    {4, 95, 118}, {4, 74, 94}, {4, 76, 86}, {4, 81, 38}, {4, 82, 44}, {4, 83, 42}, {4, 10, 74}, {4, 102, 64}, {4, 105, 21}, {4, 109, 70},   /* percussie-kolom metal/tom/rattle + filter-LFO 1/4, geen kick */
    {5, 95, 98}, {5, 74, 58}, {5, 17, 80}, {5, 80, 112}, {5, 82, 20}, {5, 83, 60},
    {5, 102, 96}, {5, 105, 21}, {5, 109, 72},                           /* dark-drone kolom + filter-LFO 4 maten */
    {6, 95, 76}, {6, 74, 56}, {6, 17, 80}, {6, 80, 112}, {6, 82, 24}, {6, 83, 64}, {6, 10, 52}, {6, 102, 104}, {6, 105, 21}, {6, 109, 70},   /* texture-kolom + filter-LFO 8 maten */
    {7, 95, 76}, {7, 74, 78}, {7, 82, 58}, {7, 83, 60},                /* screech: alleen overgang */
    {255, 0, 0},
};
/* per patroon: {patroon, spoor, CC, waarde} (spoor 8 = effect) */
static const uint8_t DM_PAT[][4] = {
    {0, 0, 74, 60}, {0, 5, 74, 57}, {0, 4, 95, 94}, {0, 6, 95, 82}, {0, 8, 88, 72}, {0, 8, 25, 98},
    {1, 0, 74, 78}, {1, 1, 74, 86}, {1, 5, 74, 64}, {1, 6, 95, 56}, {1, 8, 88, 64}, {1, 8, 25, 90},
    {2, 0, 74, 90}, {2, 0, 95, 104}, {2, 1, 74, 98}, {2, 1, 95, 106}, {2, 4, 95, 110}, {2, 5, 74, 67}, {2, 6, 95, 56}, {2, 8, 88, 60}, {2, 8, 25, 78},
    {3, 0, 74, 68}, {3, 5, 74, 59}, {3, 4, 95, 96}, {3, 6, 95, 84}, {3, 8, 88, 76}, {3, 8, 25, 104},
    {4, 0, 74, 84}, {4, 3, 74, 88}, {4, 5, 74, 64}, {4, 6, 95, 56}, {4, 8, 88, 64}, {4, 8, 25, 90},
    {5, 0, 74, 90}, {5, 0, 95, 104}, {5, 3, 74, 98}, {5, 3, 95, 104}, {5, 4, 95, 110}, {5, 5, 74, 67}, {5, 6, 95, 56}, {5, 8, 88, 60}, {5, 8, 25, 78},
    {6, 0, 74, 64}, {6, 2, 74, 64}, {6, 4, 95, 92}, {6, 5, 74, 58}, {6, 6, 95, 82}, {6, 8, 88, 76}, {6, 8, 25, 104},
    {7, 0, 74, 56}, {7, 4, 95, 88}, {7, 5, 74, 56}, {7, 6, 95, 80},
    {8, 0, 74, 68}, {8, 4, 95, 94}, {8, 5, 74, 57}, {8, 6, 95, 82}, {8, 8, 88, 70}, {8, 8, 25, 96},
    {9, 0, 74, 82}, {9, 1, 74, 88}, {9, 5, 74, 64}, {9, 6, 95, 56}, {9, 8, 88, 64}, {9, 8, 25, 90},
    {10, 0, 74, 86}, {10, 3, 74, 82}, {10, 4, 95, 110}, {10, 5, 74, 63}, {10, 6, 95, 64}, {10, 8, 88, 64}, {10, 8, 25, 92},
    {11, 0, 74, 92}, {11, 0, 95, 104}, {11, 1, 74, 100}, {11, 1, 95, 106}, {11, 4, 95, 110}, {11, 5, 74, 67}, {11, 6, 95, 56}, {11, 8, 88, 60}, {11, 8, 25, 78},
    {12, 0, 74, 94}, {12, 0, 95, 106}, {12, 1, 74, 100}, {12, 1, 95, 108}, {12, 4, 95, 110}, {12, 5, 74, 68}, {12, 6, 95, 56}, {12, 8, 88, 60}, {12, 8, 25, 76},
    {13, 0, 74, 88}, {13, 2, 74, 88}, {13, 4, 95, 110}, {13, 8, 88, 80}, {13, 8, 25, 100},
    {14, 0, 74, 78}, {14, 1, 74, 80}, {14, 4, 95, 108}, {14, 5, 74, 56}, {14, 6, 95, 60},
    {15, 0, 74, 72}, {15, 4, 95, 100}, {15, 5, 74, 58}, {15, 6, 95, 82}, {15, 8, 88, 76}, {15, 8, 25, 104},
    {0, 3, 19, 12}, {0, 3, 95, 88}, {0, 3, 74, 92}, {0, 3, 81, 26}, {0, 3, 82, 36}, {0, 3, 83, 34}, {0, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {0, 7, 19, 9}, {0, 7, 95, 84}, {0, 7, 74, 56}, {0, 7, 81, 14}, {0, 7, 82, 8}, {0, 7, 83, 14}, {0, 7, 10, 64}, {0, 7, 79, 34}, {0, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {1, 3, 19, 12}, {1, 3, 95, 96}, {1, 3, 74, 92}, {1, 3, 81, 26}, {1, 3, 82, 36}, {1, 3, 83, 34}, {1, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {1, 7, 19, 9}, {1, 7, 95, 104}, {1, 7, 74, 56}, {1, 7, 81, 14}, {1, 7, 82, 8}, {1, 7, 83, 14}, {1, 7, 10, 64}, {1, 7, 79, 34}, {1, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {2, 3, 19, 12}, {2, 3, 95, 104}, {2, 3, 74, 92}, {2, 3, 81, 26}, {2, 3, 82, 36}, {2, 3, 83, 34}, {2, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {2, 7, 19, 9}, {2, 7, 95, 112}, {2, 7, 74, 56}, {2, 7, 81, 14}, {2, 7, 82, 8}, {2, 7, 83, 14}, {2, 7, 10, 64}, {2, 7, 79, 34}, {2, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {3, 3, 19, 12}, {3, 3, 95, 88}, {3, 3, 74, 92}, {3, 3, 81, 26}, {3, 3, 82, 36}, {3, 3, 83, 34}, {3, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {3, 7, 19, 9}, {3, 7, 95, 86}, {3, 7, 74, 56}, {3, 7, 81, 14}, {3, 7, 82, 8}, {3, 7, 83, 14}, {3, 7, 10, 64}, {3, 7, 79, 34}, {3, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {4, 1, 19, 12}, {4, 1, 95, 96}, {4, 1, 74, 92}, {4, 1, 81, 26}, {4, 1, 82, 36}, {4, 1, 83, 34}, {4, 1, 10, 52},   /* 0.9 tweede percussie: rattle */
    {4, 7, 19, 9}, {4, 7, 95, 104}, {4, 7, 74, 56}, {4, 7, 81, 14}, {4, 7, 82, 8}, {4, 7, 83, 14}, {4, 7, 10, 64}, {4, 7, 79, 34}, {4, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {5, 1, 19, 12}, {5, 1, 95, 104}, {5, 1, 74, 92}, {5, 1, 81, 26}, {5, 1, 82, 36}, {5, 1, 83, 34}, {5, 1, 10, 52},   /* 0.9 tweede percussie: rattle */
    {5, 7, 19, 9}, {5, 7, 95, 112}, {5, 7, 74, 56}, {5, 7, 81, 14}, {5, 7, 82, 8}, {5, 7, 83, 14}, {5, 7, 10, 64}, {5, 7, 79, 34}, {5, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {6, 1, 19, 12}, {6, 1, 95, 88}, {6, 1, 74, 92}, {6, 1, 81, 26}, {6, 1, 82, 36}, {6, 1, 83, 34}, {6, 1, 10, 52},   /* 0.9 tweede percussie: rattle */
    {6, 7, 19, 9}, {6, 7, 95, 84}, {6, 7, 74, 56}, {6, 7, 81, 14}, {6, 7, 82, 8}, {6, 7, 83, 14}, {6, 7, 10, 64}, {6, 7, 79, 34}, {6, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {7, 3, 19, 12}, {7, 3, 95, 88}, {7, 3, 74, 92}, {7, 3, 81, 26}, {7, 3, 82, 36}, {7, 3, 83, 34}, {7, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {7, 7, 19, 9}, {7, 7, 95, 80}, {7, 7, 74, 56}, {7, 7, 81, 14}, {7, 7, 82, 8}, {7, 7, 83, 14}, {7, 7, 10, 64}, {7, 7, 79, 34}, {7, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {8, 3, 19, 12}, {8, 3, 95, 88}, {8, 3, 74, 92}, {8, 3, 81, 26}, {8, 3, 82, 36}, {8, 3, 83, 34}, {8, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {8, 7, 19, 9}, {8, 7, 95, 84}, {8, 7, 74, 56}, {8, 7, 81, 14}, {8, 7, 82, 8}, {8, 7, 83, 14}, {8, 7, 10, 64}, {8, 7, 79, 34}, {8, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {9, 3, 19, 12}, {9, 3, 95, 96}, {9, 3, 74, 92}, {9, 3, 81, 26}, {9, 3, 82, 36}, {9, 3, 83, 34}, {9, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {9, 7, 19, 9}, {9, 7, 95, 104}, {9, 7, 74, 56}, {9, 7, 81, 14}, {9, 7, 82, 8}, {9, 7, 83, 14}, {9, 7, 10, 64}, {9, 7, 79, 34}, {9, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {10, 1, 19, 12}, {10, 1, 95, 96}, {10, 1, 74, 92}, {10, 1, 81, 26}, {10, 1, 82, 36}, {10, 1, 83, 34}, {10, 1, 10, 52},   /* 0.9 tweede percussie: rattle */
    {10, 7, 19, 9}, {10, 7, 95, 100}, {10, 7, 74, 56}, {10, 7, 81, 14}, {10, 7, 82, 8}, {10, 7, 83, 14}, {10, 7, 10, 64}, {10, 7, 79, 34}, {10, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {11, 3, 19, 12}, {11, 3, 95, 104}, {11, 3, 74, 92}, {11, 3, 81, 26}, {11, 3, 82, 36}, {11, 3, 83, 34}, {11, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {11, 7, 19, 9}, {11, 7, 95, 112}, {11, 7, 74, 56}, {11, 7, 81, 14}, {11, 7, 82, 8}, {11, 7, 83, 14}, {11, 7, 10, 64}, {11, 7, 79, 34}, {11, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {12, 3, 19, 12}, {12, 3, 95, 104}, {12, 3, 74, 92}, {12, 3, 81, 26}, {12, 3, 82, 36}, {12, 3, 83, 34}, {12, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {12, 7, 19, 9}, {12, 7, 95, 114}, {12, 7, 74, 56}, {12, 7, 81, 14}, {12, 7, 82, 8}, {12, 7, 83, 14}, {12, 7, 10, 64}, {12, 7, 79, 34}, {12, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {13, 3, 19, 12}, {13, 3, 95, 88}, {13, 3, 74, 92}, {13, 3, 81, 26}, {13, 3, 82, 36}, {13, 3, 83, 34}, {13, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {13, 7, 19, 9}, {13, 7, 95, 92}, {13, 7, 74, 56}, {13, 7, 81, 14}, {13, 7, 82, 8}, {13, 7, 83, 14}, {13, 7, 10, 64}, {13, 7, 79, 34}, {13, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {14, 3, 19, 12}, {14, 3, 95, 96}, {14, 3, 74, 92}, {14, 3, 81, 26}, {14, 3, 82, 36}, {14, 3, 83, 34}, {14, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {14, 7, 19, 9}, {14, 7, 95, 100}, {14, 7, 74, 56}, {14, 7, 81, 14}, {14, 7, 82, 8}, {14, 7, 83, 14}, {14, 7, 10, 64}, {14, 7, 79, 34}, {14, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {15, 3, 19, 12}, {15, 3, 95, 88}, {15, 3, 74, 92}, {15, 3, 81, 26}, {15, 3, 82, 36}, {15, 3, 83, 34}, {15, 3, 10, 52},   /* 0.9 tweede percussie: rattle */
    {15, 7, 19, 9}, {15, 7, 95, 86}, {15, 7, 74, 56}, {15, 7, 81, 14}, {15, 7, 82, 8}, {15, 7, 83, 14}, {15, 7, 10, 64}, {15, 7, 79, 34}, {15, 7, 80, 72},   /* 0.9 bassline BASSLN */
    {255, 0, 0, 0},
};
/* locks: {patroon, spoor, stap, CC, waarde}; CC16 tune, CC74 filter, CC82 delay-throw,
 * CC19 sample, CC126 retrig (1=2x 2=3x 3=4x 4=6x), CC127 retrig-fade */
static const uint8_t DM_LOCK[][5] = {
    {0, 0, 3, 16, 72}, {0, 0, 11, 16, 82}, {0, 0, 14, 16, 90}, {0, 0, 3, 74, 84},
    {0, 4, 15, 19, 10}, {0, 4, 15, 16, 82}, {0, 4, 15, 126, 1}, {0, 4, 15, 127, 52},
    {0, 5, 0, 19, 13}, {1, 0, 3, 16, 72}, {1, 0, 6, 16, 90}, {1, 0, 11, 16, 82},
    {1, 0, 14, 16, 90}, {1, 0, 5, 16, 72}, {1, 0, 13, 16, 90}, {1, 0, 3, 74, 92},
    {1, 0, 3, 82, 72}, {1, 0, 11, 74, 92}, {1, 0, 11, 82, 72}, {1, 1, 4, 16, 82},
    {1, 1, 4, 74, 92}, {1, 1, 7, 16, 72}, {1, 1, 12, 16, 90}, {1, 1, 12, 74, 92},
    {1, 1, 15, 16, 64}, {1, 2, 8, 16, 72}, {1, 4, 1, 19, 12}, {1, 4, 1, 126, 2},
    {1, 4, 1, 127, 36}, {1, 4, 7, 16, 82}, {1, 4, 9, 19, 12}, {1, 4, 13, 19, 10},
    {1, 4, 13, 16, 90}, {1, 4, 15, 19, 10}, {1, 4, 15, 16, 82}, {1, 4, 15, 126, 1},
    {1, 4, 15, 127, 52}, {2, 0, 3, 16, 72}, {2, 0, 6, 16, 90}, {2, 0, 11, 16, 82},
    {2, 0, 14, 16, 90}, {2, 0, 1, 16, 95}, {2, 0, 5, 16, 72}, {2, 0, 13, 16, 90},
    {2, 0, 3, 74, 98}, {2, 0, 3, 82, 80}, {2, 0, 11, 74, 98}, {2, 0, 11, 82, 80},
    {2, 1, 4, 16, 82}, {2, 1, 7, 16, 72}, {2, 1, 12, 16, 90},
    {2, 1, 15, 16, 64}, {2, 2, 8, 16, 72}, {2, 4, 1, 19, 12},
    {2, 4, 1, 126, 3}, {2, 4, 1, 127, 36}, {2, 4, 5, 19, 12}, {2, 4, 5, 126, 3},
    {2, 4, 5, 127, 36}, {2, 4, 7, 16, 82}, {2, 4, 7, 126, 1}, {2, 4, 7, 127, 52},
    {2, 4, 9, 19, 12}, {2, 4, 13, 19, 10}, {2, 4, 13, 16, 90}, {2, 4, 15, 19, 10},
    {2, 4, 15, 16, 82}, {2, 4, 15, 126, 3}, {2, 4, 15, 127, 52}, {3, 0, 3, 16, 72},
    {3, 0, 11, 16, 82}, {3, 0, 3, 74, 84}, {3, 4, 7, 16, 82}, {3, 4, 15, 19, 10},
    {3, 4, 15, 16, 82}, {3, 4, 15, 126, 1}, {3, 4, 15, 127, 52}, {3, 7, 12, 19, 15},
    {3, 5, 0, 19, 13}, {4, 0, 3, 16, 72}, {4, 0, 6, 16, 90}, {4, 0, 11, 16, 82},
    {4, 0, 14, 16, 90}, {4, 0, 5, 16, 72}, {4, 0, 13, 16, 90}, {4, 0, 3, 74, 92},
    {4, 0, 3, 82, 72}, {4, 0, 11, 74, 92}, {4, 0, 11, 82, 72}, {4, 3, 4, 16, 82},
    {4, 3, 4, 74, 92}, {4, 3, 7, 16, 72}, {4, 3, 12, 16, 90}, {4, 3, 12, 74, 92},
    {4, 3, 15, 16, 64}, {4, 2, 8, 16, 72}, {4, 4, 1, 19, 12}, {4, 4, 1, 126, 2},
    {4, 4, 1, 127, 36}, {4, 4, 7, 16, 82}, {4, 4, 9, 19, 12}, {4, 4, 13, 19, 10},
    {4, 4, 13, 16, 90}, {4, 4, 15, 19, 10}, {4, 4, 15, 16, 82}, {4, 4, 15, 126, 1},
    {4, 4, 15, 127, 52}, {5, 0, 3, 16, 72}, {5, 0, 6, 16, 90}, {5, 0, 11, 16, 82},
    {5, 0, 14, 16, 90}, {5, 0, 1, 16, 95}, {5, 0, 5, 16, 72}, {5, 0, 13, 16, 90},
    {5, 0, 3, 74, 98}, {5, 0, 3, 82, 80}, {5, 0, 11, 74, 98}, {5, 0, 11, 82, 80},
    {5, 3, 4, 16, 82}, {5, 3, 7, 16, 72}, {5, 3, 12, 16, 90},
    {5, 3, 15, 16, 64}, {5, 2, 8, 16, 72}, {5, 4, 1, 19, 12},
    {5, 4, 1, 126, 3}, {5, 4, 1, 127, 36}, {5, 4, 5, 19, 12}, {5, 4, 5, 126, 3},
    {5, 4, 5, 127, 36}, {5, 4, 7, 16, 82}, {5, 4, 7, 126, 1}, {5, 4, 7, 127, 52},
    {5, 4, 9, 19, 12}, {5, 4, 13, 19, 10}, {5, 4, 13, 16, 90}, {5, 4, 15, 19, 10},
    {5, 4, 15, 16, 82}, {5, 4, 15, 126, 3}, {5, 4, 15, 127, 52}, {6, 0, 14, 16, 90},
    {6, 2, 8, 16, 72}, {6, 4, 15, 19, 10}, {6, 4, 15, 16, 82}, {6, 4, 15, 126, 1},
    {6, 4, 15, 127, 52}, {6, 5, 0, 19, 13}, {7, 0, 14, 16, 72}, {7, 4, 15, 19, 10},
    {7, 4, 15, 16, 82}, {7, 4, 15, 126, 1}, {7, 4, 15, 127, 52}, {8, 0, 3, 16, 72},
    {8, 0, 11, 16, 82}, {8, 0, 14, 16, 90}, {8, 0, 3, 74, 84}, {8, 4, 7, 16, 82},
    {8, 4, 15, 19, 10}, {8, 4, 15, 16, 82}, {8, 4, 15, 126, 1}, {8, 4, 15, 127, 52},
    {8, 5, 0, 19, 13}, {9, 0, 3, 16, 72}, {9, 0, 6, 16, 90}, {9, 0, 11, 16, 95},
    {9, 0, 14, 16, 90}, {9, 0, 5, 16, 72}, {9, 0, 13, 16, 90}, {9, 0, 3, 74, 92},
    {9, 0, 3, 82, 72}, {9, 0, 11, 74, 92}, {9, 0, 11, 82, 72}, {9, 1, 4, 16, 82},
    {9, 1, 4, 74, 92}, {9, 1, 7, 16, 72}, {9, 1, 12, 16, 90}, {9, 1, 12, 74, 92},
    {9, 1, 15, 16, 64}, {9, 2, 8, 16, 72}, {9, 4, 1, 19, 12}, {9, 4, 1, 126, 2},
    {9, 4, 1, 127, 36}, {9, 4, 7, 16, 82}, {9, 4, 9, 19, 12}, {9, 4, 13, 19, 10},
    {9, 4, 13, 16, 90}, {9, 4, 15, 19, 10}, {9, 4, 15, 16, 82}, {9, 4, 15, 126, 1},
    {9, 4, 15, 127, 52}, {10, 0, 3, 16, 72}, {10, 0, 6, 16, 90}, {10, 0, 11, 16, 82},
    {10, 0, 14, 16, 90}, {10, 0, 5, 16, 72}, {10, 0, 3, 74, 92}, {10, 0, 3, 82, 72},
    {10, 0, 11, 74, 92}, {10, 0, 11, 82, 72}, {10, 3, 4, 16, 82}, {10, 3, 4, 74, 92},
    {10, 3, 7, 16, 72}, {10, 3, 12, 16, 90}, {10, 3, 12, 74, 92}, {10, 3, 15, 16, 64},
    {10, 2, 8, 16, 72}, {10, 4, 1, 19, 12}, {10, 4, 1, 126, 2}, {10, 4, 1, 127, 36},
    {10, 4, 9, 19, 12}, {10, 4, 15, 19, 10}, {10, 4, 15, 16, 82}, {10, 4, 15, 126, 1},
    {10, 4, 15, 127, 52}, {11, 0, 3, 16, 72}, {11, 0, 6, 16, 90}, {11, 0, 11, 16, 95},
    {11, 0, 14, 16, 90}, {11, 0, 1, 16, 95}, {11, 0, 5, 16, 72}, {11, 0, 13, 16, 90},
    {11, 0, 3, 74, 98}, {11, 0, 3, 82, 80}, {11, 0, 11, 74, 98}, {11, 0, 11, 82, 80},
    {11, 1, 4, 16, 82}, {11, 1, 7, 16, 72}, {11, 1, 12, 16, 90},
    {11, 1, 15, 16, 64}, {11, 2, 8, 16, 72}, {11, 4, 1, 19, 12},
    {11, 4, 1, 126, 3}, {11, 4, 1, 127, 36}, {11, 4, 5, 19, 12}, {11, 4, 5, 126, 3},
    {11, 4, 5, 127, 36}, {11, 4, 7, 16, 82}, {11, 4, 7, 126, 1}, {11, 4, 7, 127, 52},
    {11, 4, 9, 19, 12}, {11, 4, 13, 19, 10}, {11, 4, 13, 16, 90}, {11, 4, 15, 19, 10},
    {11, 4, 15, 16, 82}, {11, 4, 15, 126, 3}, {11, 4, 15, 127, 52}, {12, 0, 3, 16, 72}, {12, 0, 6, 16, 90},
    {12, 0, 11, 16, 95}, {12, 0, 14, 16, 90}, {12, 0, 1, 16, 95}, {12, 0, 5, 16, 72},
    {12, 0, 13, 16, 90}, {12, 0, 7, 16, 95}, {12, 0, 3, 74, 98}, {12, 0, 3, 82, 80},
    {12, 0, 11, 74, 98}, {12, 0, 11, 82, 80}, {12, 1, 4, 16, 82}, {12, 1, 12, 16, 90}, {12, 1, 15, 16, 64}, {12, 2, 8, 16, 72},
    {12, 4, 1, 19, 12}, {12, 4, 1, 126, 3}, {12, 4, 1, 127, 36}, {12, 4, 5, 19, 12},
    {12, 4, 5, 126, 3}, {12, 4, 5, 127, 36}, {12, 4, 7, 16, 82}, {12, 4, 7, 126, 1},
    {12, 4, 7, 127, 52}, {12, 4, 9, 19, 12}, {12, 4, 13, 19, 10}, {12, 4, 13, 16, 90},
    {12, 4, 15, 19, 10}, {12, 4, 15, 16, 82}, {12, 4, 15, 126, 3}, {12, 4, 15, 127, 52},
    {13, 0, 3, 16, 72},
    {13, 0, 6, 16, 90}, {13, 0, 3, 74, 84}, {13, 2, 8, 16, 72}, {13, 4, 10, 19, 10},
    {13, 4, 10, 16, 64}, {13, 4, 12, 19, 11}, {13, 4, 12, 126, 2}, {13, 4, 12, 127, 52},
    {13, 4, 13, 19, 10}, {13, 4, 13, 16, 72}, {13, 4, 13, 126, 2}, {13, 4, 13, 127, 52},
    {13, 4, 14, 19, 10}, {13, 4, 14, 16, 82}, {13, 4, 14, 126, 3}, {13, 4, 14, 127, 52},
    {13, 4, 15, 19, 10}, {13, 4, 15, 16, 95}, {13, 4, 15, 126, 4}, {13, 4, 15, 127, 52},
    {13, 7, 14, 19, 14}, {14, 0, 3, 16, 72}, {14, 0, 6, 16, 90}, {14, 0, 11, 16, 82},
    {14, 0, 14, 16, 90}, {14, 0, 3, 74, 84}, {14, 1, 12, 16, 90}, {14, 1, 12, 74, 92},
    {14, 1, 15, 16, 64}, {14, 4, 7, 16, 82}, {14, 4, 13, 19, 10}, {14, 4, 13, 16, 90},
    {14, 4, 15, 19, 10}, {14, 4, 15, 16, 82}, {14, 4, 15, 126, 1}, {14, 4, 15, 127, 52},
    {15, 0, 3, 16, 72}, {15, 0, 11, 16, 82}, {15, 0, 3, 74, 84}, {15, 4, 13, 19, 10},
    {15, 4, 13, 16, 90}, {15, 4, 14, 19, 10}, {15, 4, 14, 16, 82}, {15, 4, 14, 126, 2},
    {15, 4, 14, 127, 52}, {15, 4, 15, 19, 10}, {15, 4, 15, 16, 82}, {15, 4, 15, 126, 1},
    {15, 4, 15, 127, 52}, {15, 7, 14, 19, 15}, {15, 5, 0, 19, 13},
    {1, 4, 4, 95, 72}, {1, 4, 12, 95, 72}, {1, 4, 7, 126, 1}, {1, 4, 7, 127, 52},
    {4, 4, 4, 95, 72}, {4, 4, 12, 95, 72}, {4, 4, 7, 126, 1}, {4, 4, 7, 127, 52},
    {9, 4, 4, 95, 72}, {9, 4, 12, 95, 72}, {9, 4, 7, 126, 1}, {9, 4, 7, 127, 52},
    {10, 4, 4, 95, 72}, {10, 4, 7, 16, 82}, {10, 4, 12, 95, 72}, {10, 4, 13, 19, 10}, {10, 4, 13, 16, 90},
    {2, 4, 4, 95, 76}, {2, 4, 12, 95, 76}, {5, 4, 4, 95, 76}, {5, 4, 12, 95, 76},
    {11, 4, 4, 95, 76}, {11, 4, 12, 95, 76}, {12, 4, 4, 95, 76}, {12, 4, 12, 95, 76},
    {14, 4, 1, 19, 12}, {14, 4, 1, 126, 2}, {14, 4, 1, 127, 36}, {14, 4, 4, 95, 72}, {14, 4, 9, 19, 12},
    {13, 4, 11, 19, 12}, {13, 4, 11, 126, 2}, {13, 4, 11, 127, 36},
    {1, 7, 14, 16, 90}, {4, 7, 14, 16, 90}, {9, 7, 14, 16, 90}, {10, 7, 14, 16, 90},
    {14, 7, 14, 16, 90}, {2, 7, 7, 16, 72}, {2, 7, 14, 16, 90}, {2, 7, 15, 16, 82},
    {5, 7, 7, 16, 72}, {5, 7, 14, 16, 90}, {5, 7, 15, 16, 82}, {11, 7, 7, 16, 72},
    {11, 7, 14, 16, 90}, {11, 7, 15, 16, 82}, {12, 7, 7, 16, 72}, {12, 7, 14, 16, 90},
    {12, 7, 15, 16, 82}, {0, 7, 14, 16, 90}, {3, 7, 14, 16, 90}, {6, 7, 14, 16, 90},
    {8, 7, 14, 16, 90}, {1, 3, 14, 126, 2}, {1, 3, 14, 127, 36}, {2, 3, 14, 126, 2},
    {2, 3, 14, 127, 36}, {4, 1, 14, 126, 2}, {4, 1, 14, 127, 36}, {5, 1, 14, 126, 2},
    {5, 1, 14, 127, 36}, {9, 3, 14, 126, 2}, {9, 3, 14, 127, 36}, {10, 1, 14, 126, 2},
    {10, 1, 14, 127, 36}, {11, 3, 14, 126, 2}, {11, 3, 14, 127, 36}, {12, 3, 14, 126, 2},
    {12, 3, 14, 127, 36}, {14, 3, 14, 126, 2}, {14, 3, 14, 127, 36}, {1, 4, 9, 126, 2},
    {1, 4, 9, 127, 36}, {4, 4, 9, 126, 2}, {4, 4, 9, 127, 36}, {9, 4, 9, 126, 2},
    {9, 4, 9, 127, 36}, {10, 4, 9, 126, 2}, {10, 4, 9, 127, 36}, {0, 4, 11, 19, 12},
    {0, 4, 11, 126, 2}, {0, 4, 11, 127, 36}, {3, 4, 11, 19, 12}, {3, 4, 11, 126, 2},
    {3, 4, 11, 127, 36}, {6, 4, 11, 19, 12}, {6, 4, 11, 126, 2}, {6, 4, 11, 127, 36},
    {7, 4, 11, 19, 12}, {7, 4, 11, 126, 2}, {7, 4, 11, 127, 36}, {8, 4, 11, 19, 12},
    {8, 4, 11, 126, 2}, {8, 4, 11, 127, 36}, {15, 4, 11, 19, 12}, {15, 4, 11, 126, 2},
    {15, 4, 11, 127, 36}, {13, 4, 1, 19, 12}, {13, 4, 1, 126, 2}, {13, 4, 1, 127, 36},
    {13, 4, 9, 19, 12}, {13, 4, 9, 126, 3}, {13, 4, 9, 127, 36},
    {0, 2, 8, 16, 72}, {8, 2, 8, 16, 72}, {3, 2, 8, 16, 72}, {15, 2, 8, 16, 72},   /* 0.9.2 steelpad-verbindingslaag stap 8 -> Ab */
    {3, 0, 14, 16, 90}, {13, 0, 14, 16, 90}, {15, 0, 14, 16, 90},   /* 0.9.2 acid Eb-pickup stap 14 -> F stap 0 volgende preset */
    {13, 0, 14, 82, 80},   /* fill-pickup delay-throw over de brug */
    {255, 0, 0, 0, 0},
};
/* locks: zie telling in DARK-MATTER.md, max per patroon < NLOCK 40 */
/* voorwaarden: geen. Probability/A:B brak de samenhang; 0.7 speelt
 * elk preset elke maat exact hetzelfde, vergrendeld op Beats (0.8). */
static const uint8_t DM_COND[][5] = {
    {255, 0, 0, 0, 0},
};
/* spoorlengtes: geen polymeter meer; alle sporen 16 stappen. */
static const uint8_t DM_LEN[][3] = {
    {255, 0, 0},
};
static void dm_seed(int force)
{
    uint32_t i, t, k, seeded = 0;
    for (i = 0; i < 16u; i++) {
        pat_t *m = pat(i);
        if (m->used && !force)
            continue;                                                     /* eigen patroon: laten staan (force: eerste DM-boot) */
        for (t = 0; t < ENG_TRACKS; t++) {
            m->steps[t] = DM_STEPS[i][t];
            for (k = 0; k < NPCC; k++)
                m->cc[t][k] = (uint8_t)eng_get(t, PCC[k]);                /* engine-defaults (incl. sampleplek = spoor) */
        }
        for (k = 0; DM_TRK[k][0] != 255u; k++) {
            uint32_t cc = DM_TRK[k][1], j;
            for (j = 0; j < NPCC; j++)
                if (PCC[j] == cc)
                    m->cc[DM_TRK[k][0]][j] = DM_TRK[k][2];
        }
        for (k = 0; k < sizeof FXCC; k++)
            m->fx[k] = (uint8_t)eng_fx_get(FXCC[k]);
        m->fx[8] = 9;                                                     /* delay: gepunteerde 8e (index 9) */
        m->fx[11] = 62;                                                   /* delay-feedback: glue + throws, niet wassen */
        m->fx[7] = 92;                                                   /* reverb-volume: een gedeelde, iets grotere ruimte */
        for (k = 0; DM_PAT[k][0] != 255u; k++) {
            if (DM_PAT[k][0] != i)
                continue;
            if (DM_PAT[k][1] >= ENG_TRACKS) {                             /* effectwaarde */
                uint32_t j;
                for (j = 0; j < sizeof FXCC; j++)
                    if (FXCC[j] == DM_PAT[k][2])
                        m->fx[j] = DM_PAT[k][3];
            } else {
                uint32_t j;
                for (j = 0; j < NPCC; j++)
                    if (PCC[j] == DM_PAT[k][2])
                        m->cc[DM_PAT[k][1]][j] = DM_PAT[k][3];
            }
        }
        m->bpm = 135;
        m->swing = DM_SWING[i];
        m->mute = 0;
        m->rsv = 4;
        m->used = 1;
        seeded |= 1u << i;
        for (k = 0; k < NLOCK; k++)
            lkstore.l[i][k] = (lock_t){LK_FREE, 0, 0};
        for (k = 0; k < NCOND; k++)
            lkstore.cd[i][k] = (lock_t){LK_FREE, 0, 0};
        memset(lkstore.len[i], 0, ENG_TRACKS + 1u);
        for (k = 0; DM_LEN[k][0] != 255u; k++)
            if (DM_LEN[k][0] == i)
                lkstore.len[i][DM_LEN[k][1]] = DM_LEN[k][2];
    }
    for (k = 0; DM_LOCK[k][0] != 255u; k++) {
        uint32_t i2 = DM_LOCK[k][0], j;
        if (!(seeded >> i2 & 1u))
            continue;   /* alleen vers gezette patronen: geen dubbele locks per boot */
        for (j = 0; j < NLOCK; j++)
            if (lkstore.l[i2][j].pos == LK_FREE) {
                lkstore.l[i2][j] = (lock_t){(uint8_t)(DM_LOCK[k][1] << 4 | DM_LOCK[k][2]),
                                            DM_LOCK[k][3], DM_LOCK[k][4]};
                break;
            }
    }
    for (k = 0; DM_COND[k][0] != 255u; k++) {
        uint32_t i2 = DM_COND[k][0], j;
        if (!(seeded >> i2 & 1u))
            continue;
        for (j = 0; j < NCOND; j++)
            if (lkstore.cd[i2][j].pos == LK_FREE) {
                lkstore.cd[i2][j] = (lock_t){(uint8_t)(DM_COND[k][1] << 4 | DM_COND[k][2]),
                                             DM_COND[k][3], DM_COND[k][4]};
                break;
            }
    }
}

#include "dark_matter_logo.h"
void app_splash(void)                                /* Dark Matter Techno Beats (AmperBeats-fork) */
{
    uint32_t pos = 0, i;
    lcd_fill(0, 0, 240, 240, 0);
    cv_begin(DM_SPLASH_W, DM_SPLASH_H, 0);
    for (i = 0; i < sizeof DM_SPLASH_RLE && pos < (uint32_t)(DM_SPLASH_W * DM_SPLASH_H); i++) {
        uint32_t run = (DM_SPLASH_RLE[i] >> 4) + 1u, c = DM_SPLASH_RLE[i] & 15u, q;
        if (c)
            for (q = 0; q < run && pos + q < (uint32_t)(DM_SPLASH_W * DM_SPLASH_H); q++)
                cv_px[pos + q] = swap16(DM_SPLASH_PAL[c]);
        pos += run;
    }
    cv_blit(0, 24);
    cv_begin(240, 56, 0);
    cv_text((240 - text_w(&FONT_B, "TECHNO PATTERNS")) / 2, 0, &FONT_B, "TECHNO PATTERNS", C_WHITE);
    cv_text((240 - text_w(&FONT_S, "DM-AMPER-P 2.4  based on AmperBeats")) / 2, 28, &FONT_S,
            "DM-AMPER-P 2.4  based on AmperBeats", RGB(150, 150, 158));
    cv_blit(0, 140);
}

static void bank_load(void);

void app_init(void)
{
    uint32_t o;
    eng_dj_set(0, 127);   /* Dark Matter DJ 2.0 */
    eng_init();
    for (o = 0; o < NPAT / PAT_PER_OBJ; o++) {
        int got = plat_store_load(OBJ_PAT0 + o, &bank[o], sizeof bank[o]);
        if (got == (int)(4u + PAT_PER_OBJ * sizeof(pat016_t)) && bank[o].magic == PAT_MAGIC_016) {
            /* bis 0.16: rueckwaerts umkopieren (das neue Muster ist laenger), ohne Swing */
            uint32_t i = PAT_PER_OBJ;
            const uint8_t *raw = (const uint8_t *)&bank[o] + 4u;
            while (i--) {
                pat016_t old;
                memcpy(&old, raw + i * sizeof(pat016_t), sizeof old);
                memcpy(&bank[o].p[i], &old, sizeof old);
                bank[o].p[i].swing = 0;
                bank[o].p[i].mute = 0;
            }
            bank[o].magic = PAT_MAGIC;
        } else if (got == (int)(4u + PAT_PER_OBJ * sizeof(pat03_t)) && bank[o].magic == PAT_MAGIC_03) {
            /* 0.3: rueckwaerts umkopieren (das neue Muster ist laenger), Effekte auf die Grundwerte */
            uint32_t i = PAT_PER_OBJ, k;
            const uint8_t *raw = (const uint8_t *)&bank[o] + 4u;
            while (i--) {
                pat03_t old;
                memcpy(&old, raw + i * sizeof(pat03_t), sizeof old);
                memcpy(&bank[o].p[i], &old, sizeof old);
                for (k = 0; k < sizeof FXCC; k++)
                    bank[o].p[i].fx[k] = (uint8_t)eng_fx_get(FXCC[k]);
                bank[o].p[i].rsv = 1;
                bank[o].p[i].swing = 0;
                bank[o].p[i].mute = 0;
            }
            bank[o].magic = PAT_MAGIC;
        } else if (got != (int)sizeof bank[o] || bank[o].magic != PAT_MAGIC) {
            uint32_t i;
            for (i = 0; i < PAT_PER_OBJ; i++)
                bank[o].p[i].used = 0;
            bank[o].magic = PAT_MAGIC;
        }
    }
    {
        int got = plat_store_load(OBJ_LOCK, &lkstore, sizeof lkstore);
        uint32_t i, k;
        if (got == (int)(4u + sizeof lkstore.l) && lkstore.magic == LK_MAGIC_018) {   /* 0.18/0.19: Laengen 16 */
            memset(lkstore.len, 0, sizeof lkstore.len);
            memset(lkstore.cd, LK_FREE, sizeof lkstore.cd);
        } else if (got == (int)(4u + sizeof lkstore.l + sizeof lkstore.len) && lkstore.magic == LK_MAGIC_020) {
            memset(lkstore.cd, LK_FREE, sizeof lkstore.cd);   /* 0.20: noch keine Bedingungen */
        } else if (got != (int)sizeof lkstore || lkstore.magic != LK_MAGIC) {   /* (noch nichts: alle frei) */
            for (i = 0; i < NPAT; i++)
                for (k = 0; k < NLOCK; k++)
                    lkstore.l[i][k] = (lock_t){LK_FREE, 0, 0};
            memset(lkstore.len, 0, sizeof lkstore.len);
            memset(lkstore.cd, LK_FREE, sizeof lkstore.cd);
        }
        lkstore.magic = LK_MAGIC;
    }
    for (o = 0; o < NLOCK; o++)
        lk[o] = (lock_t){LK_FREE, 0, 0};
    memset(cd, LK_FREE, sizeof cd);
    {
        int got = plat_store_load(OBJ_SETTINGS, &settings, sizeof settings);
        uint32_t k;
        if (got < 5 || settings.magic != SET_MAGIC || settings.cur >= NPAT)
            settings.cur = 1;   /* Dark Matter: start op groove (patroon 2) */
        if (got != (int)sizeof settings || settings.magic != SET_MAGIC) {   /* (bis 0.16: nur der Platz) */
            settings.clock = 1;
            settings.startstop = 1;
            settings.master = 100;
            for (k = 0; k < ENG_CMP_N; k++)
                settings.comp[k] = (uint8_t)eng_comp_get(k);   /* die Grundwerte der Klangerzeugung */
            settings.rsv = 0;
        }
        settings.magic = SET_MAGIC;
        if (settings.rsv != 0xEBu) {      /* eerste 2.4-boot: presets 1-16 geforceerd vervangen (backup!) */
            dm_seed(1);
            settings.rsv = 0xEBu;
            settings.cur = 1u;   /* 2.1: PLAY start direct in GROOVE */
            settings.cur = 1;
            for (k = 0; k < ENG_CMP_N; k++)
                settings.comp[k] = (uint8_t)eng_comp_get(k);
            set_dirty_at = plat_ms() + 2000u;
            if (!set_dirty_at)
                set_dirty_at = 1u;
        } else {
            dm_seed(0);
        }
        for (k = 0; k < ENG_CMP_N; k++)
            eng_comp_set(k, settings.comp[k]);
    }
    pat_cur = settings.cur;
    if (pat(settings.cur)->used)          /* das zuletzt verwendete; sonst das Startmuster */
        pat_pending = settings.cur;
    bank_load();
}

/* ------------------------------------------------------------ Sample-Bank --- */
#define BANK_LO 0x97000u                  /* bis vor die Musterplaetze (OBJ_PAT0 bei 0xD8000) */
#define BANK_ROOM (0xD8000u - BANK_LO)
#define BANK_HEAD 4096u                   /* Kopf und Verzeichnis: der erste Sektor, zuletzt geschrieben */
#define BANK_MAGIC 0x42534446u            /* "FDSB" */
static uint8_t bank_head[BANK_HEAD];      /* waehrend des Schreibens: der Kopf im RAM */
static uint32_t bank_erased;              /* geloescht bis hierhin (Bytes ab BANK_LO) */
static uint8_t bank_writing;

static uint32_t crc32_step(uint32_t c, const uint8_t *p, uint32_t n)   /* zlib (ohne Vor- und Nachinvertieren) */
{
    static uint32_t tab[256];
    uint32_t i, k;
    if (!tab[1])
        for (i = 0; i < 256u; i++) {
            uint32_t r = i;
            for (k = 0; k < 8u; k++)
                r = r & 1u ? 0xEDB88320u ^ (r >> 1) : r >> 1;
            tab[i] = r;
        }
    while (n--)
        c = tab[(c ^ *p++) & 0xFFu] ^ (c >> 8);
    return c;
}
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* eine Bank pruefen: Kopf (head, 4096 Bytes) und die Daten im Flash dahinter; 0 = gut */
static int bank_check(const uint8_t *head, const uint8_t *flash, uint32_t *total_out)
{
    uint32_t total = rd32(head + 8), n = (uint32_t)(head[6] | head[7] << 8), i, c;
    if (rd32(head) != BANK_MAGIC || (head[4] | head[5] << 8) != 1u || n > 127u || total < BANK_HEAD || total > BANK_ROOM)
        return -1;
    for (i = 0; i < n; i++) {
        const uint8_t *e = head + 16u + 32u * i;
        uint32_t off = rd32(e + 12), fr = rd32(e + 16), rate = rd32(e + 20), fmt = e[24];
        uint32_t bytes = fmt == 0u ? 2u * fr : 132u * ((fr + 255u) / 256u);
        if (fmt > 1u || !fr || rate < 1000u || rate > 400000u || off < BANK_HEAD || (off & 3u) || bytes > total - off)
            return -1;
    }
    c = crc32_step(0xFFFFFFFFu, head + 16, BANK_HEAD - 16u);
    c = crc32_step(c, flash + BANK_HEAD, total - BANK_HEAD);
    if ((c ^ 0xFFFFFFFFu) != rd32(head + 12))
        return -1;
    if (total_out)
        *total_out = total;
    return 0;
}

static uint32_t bank_total;               /* die Groesse der gueltigen Bank (0: keine) */
static void bank_load(void)
{
    /* Dark Matter 0.3.1: een bestaande samplebank in flash (bijv. uit AmperBeats/
     * Sample Workshop) wordt genegeerd; de ingebouwde Dark Matter-samples spelen
     * altijd. De oude bank blijft ongemoeid in flash staan (niet gewist), maar
     * heeft geen voorrang meer. */
    bank_total = 0;
    eng_bank_set(0);
}

int app_file_busy(void) { return play_step != 0xFFu; }   /* waehrend der Sequenzer laeuft: nicht schreiben */
int app_file(uint32_t i, plat_file_info_t *f)
{
    if (i)
        return -1;
    f->name = "samples";
    f->kind = PLAT_FK_BANK;
    f->flags = PLAT_FF_READ;          /* Dark Matter: bank genegeerd, niet schrijven/wissen */
    f->size = bank_writing ? 0u : bank_total;
    f->room = BANK_ROOM;
    return 0;
}
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n)
{
    const uint8_t *b = plat_data(BANK_LO);
    if (i || !b || off > bank_total || n > bank_total - off)
        return -1;
    memcpy(dst, b + off, n);
    return 0;
}
int app_file_begin(uint32_t i, uint32_t size)
{
    (void)size;
    if (1 || i)                           /* Dark Matter 0.3.1: geen bank-upload (ingebouwd speelt altijd) */
        return -1;
    eng_bank_set(0);                      /* ab jetzt: die Test-Klaenge; die alte Bank ist ungueltig */
    bank_total = 0;
    if (plat_data_erase(BANK_LO) != 0)
        return -1;
    bank_erased = BANK_HEAD;
    bank_writing = 1;
    return 0;
}
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n)
{
    if (i || !bank_writing || off > BANK_ROOM || n > BANK_ROOM - off)
        return -1;
    if (off < BANK_HEAD) {                /* der Kopf: im RAM, ins Flash erst am Schluss */
        uint32_t k = n < BANK_HEAD - off ? n : BANK_HEAD - off;
        memcpy(bank_head + off, src, k);
        off += k, src += k, n -= k;
    }
    while (n) {
        while (bank_erased < off + n) {   /* die Sektoren loeschen, die jetzt erreicht werden */
            if (plat_data_erase(BANK_LO + bank_erased) != 0)
                return -1;
            bank_erased += 4096u;
        }
        if (plat_data_write(BANK_LO + off, src, n) != 0)
            return -1;
        n = 0;
    }
    return 0;
}
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    const uint8_t *b = plat_data(BANK_LO);
    uint32_t c, total;
    if (i || !bank_writing || !b)
        return -1;
    bank_writing = 0;
    /* das Ganze so, wie es jetzt im Flash steht (der Kopf noch im RAM), gegen die Pruefsumme des Rechners */
    c = crc32_step(0xFFFFFFFFu, bank_head, size < BANK_HEAD ? size : BANK_HEAD);
    if (size > BANK_HEAD)
        c = crc32_step(c, b + BANK_HEAD, size - BANK_HEAD);
    if ((c ^ 0xFFFFFFFFu) != crc || bank_check(bank_head, b, &total) != 0 || total != size)
        return -1;
    if (plat_data_write(BANK_LO, bank_head, BANK_HEAD) != 0)   /* der Kopf zuletzt: erst jetzt gilt die Bank */
        return -1;
    bank_load();
    return bank_total ? 0 : -1;
}
int app_file_delete(uint32_t i)
{
    if (1 || i)                           /* Dark Matter 0.3.1: oude bank niet wissen, alleen negeren */
        return -1;
    eng_bank_set(0);
    bank_total = 0;
    bank_writing = 0;
    return plat_data_erase(BANK_LO);
}

static int pat_save(uint32_t i)          /* Hauptschleife: auf Platz i speichern; 0 = gut */
{
    uint32_t o = i / PAT_PER_OBJ;
    pat_capture(i);
    if (plat_store_save(OBJ_PAT0 + o, &bank[o], sizeof bank[o]) != 0)
        return -1;
    {
        uint8_t L[ENG_TRACKS + 1u];
        uint32_t t;
        for (t = 0; t < ENG_TRACKS; t++)  /* (16 als 0: wie ein nie gesetzter Platz) */
            L[t] = tlen[t] >= STEPS ? 0u : tlen[t];
        L[ENG_TRACKS] = mlen >= STEPS ? 0u : mlen;
        if (memcmp(lkstore.len[i], L, sizeof L) || memcmp(lkstore.l[i], lk, sizeof lk)
            || memcmp(lkstore.cd[i], cd, sizeof cd)) {   /* nur wenn anders */
            memcpy(lkstore.len[i], L, sizeof L);
            memcpy(lkstore.l[i], lk, sizeof lk);
            memcpy(lkstore.cd[i], cd, sizeof cd);
            if (plat_store_save(OBJ_LOCK, &lkstore, sizeof lkstore) != 0)
                return -1;
        }
    }
    pat_cur = (int32_t)i;
    edited = 0;
    if (settings.cur != i) {
        settings.cur = (uint8_t)i;
        (void)plat_store_save(OBJ_SETTINGS, &settings, sizeof settings);
    }
    return 0;
}

/* -------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint8_t rec;                          /* Schritt-Eingabe an */
    uint8_t rec_combo, rec_used;          /* REC gehalten: mit PLAY kombiniert / schon verbraucht (Live beendet) */
    uint32_t preview_at;                  /* PRESETS gedreht: dann anspielen (0: nichts) */
    uint8_t save_used, seq_used;          /* SAVE / SEQ gehalten und dabei ein Platz gewaehlt */
    int8_t hold;                          /* Schritt-Eingabe: der gehaltene Schritt (-1 keiner) */
    uint8_t hold_new, hold_used;          /* ... eben gesetzt / fuer Locks benutzt (dann beim Loslassen nicht loeschen) */
    uint8_t trk_used;                     /* eine Spurtaste wurde zum Kopieren / Leeren benutzt */
    uint8_t menu;                         /* MENU_NONE oder eins der Menues */
    uint8_t view;                         /* ohne Menue: VIEW_SEQ oder VIEW_CTRL */
    uint8_t page[8];                      /* je Menue die zuletzt gewaehlte Seite */
    uint8_t redraw;                       /* Bits: R_HEAD, R_GRID, R_PARAM, R_FOOT */
} ui;
enum { R_HEAD = 1, R_GRID = 2, R_PARAM = 4, R_FOOT = 8, R_ALL = 15 };
enum { MENU_NONE, MENU_FX, MENU_FLT, MENU_AMP, MENU_SRC, MENU_LFO, MENU_GLO, MENU_TRIG, MENU_N };
enum { VIEW_SEQ, VIEW_CTRL };

/* die Menues: Kuerzel, Taste, Art (0 Effekte Kanal 9, 1 Spur, 2 Global, 3 Schritt), Seiten zu je 4 Werten
 * (CCs; Global: G_*; Schritt: T_*) */
enum { T_COND = 1, T_VAL, T_RT, T_FADE };
typedef struct { const char *title; uint8_t cc[4]; const char *name[4]; } mpage_t;
enum { G_CLOCK = 1, G_SS, G_MASTER, G_SWING, G_THR, G_RATIO, G_ATK, G_REL, G_MAKEUP, G_MIX, G_SC };
static const struct { const char *tag; uint8_t button, track, npg; mpage_t pg[3]; } MENUS[MENU_N] = {
    [MENU_FX] = {"FX", B_FX, 0, 2, {{"DELAY", {85, 88, 86, 92}, {"TIME", "FDBK", "PING", "VOL"}},
                                 {TXT("HALL", "REVERB"), {24, 25, 27, 31}, {"PRE", "DEC", "TONE", "VOL"}}}},
    [MENU_FLT] = {"FLT", B_EDIT, 1, 2, {{"FILTER", {74, 75, 76, 77}, {"FREQ", "RESO", "TYPE", "ENV"}},
                                     {TXT("HUELLK.", "ENVELOPE"), {70, 71, 72, 73}, {"ATK", "DEC", "SUS", "REL"}}}},
    [MENU_AMP] = {"AMP", B_ENV, 1, 2, {{TXT("HUELLK.", "ENVELOPE"), {78, 79, 80, 81}, {"ATK", "HOLD", "DEC", "DRV"}},
                                    {TXT("PEGEL", "LEVEL"), {95, 10, 82, 83}, {"LEV", "PAN", "DEL", "REV"}}}},
    [MENU_LFO] = {"LFO", B_LFO, 1, 2, {{"LFO", {102, 106, 105, 109}, {"SPD", "WAVE", "DEST", "DEP"}},
                                    {TXT("LFO-ART", "LFO MODE"), {108, 107, 104, 0}, {"MODE", "PHAS", "FADE", ""}}}},
    [MENU_SRC] = {"SRC", B_SEL, 1, 2, {{"SAMPLE", {16, 17, 18, 23}, {"TUNE", "PLAY", "BITS", "LEV"}},
                                    {TXT("AUSSCHN.", "SLICE"), {20, 21, 22, 19}, {"STRT", "LEN", "LOOP", "SMPL"}}}},
    [MENU_GLO] = {"GLO", B_GLO, 2, 3, {{"GLOBAL", {G_CLOCK, G_SS, G_MASTER, G_SWING}, {"CLK", "S/S", "MST", "SWNG"}},
                                       {TXT("KOMPR.", "COMPR."), {G_THR, G_RATIO, G_ATK, G_REL}, {"THR", "RAT", "ATK", "REL"}},
                                       {TXT("KOMPR. 2", "COMPR. 2"), {G_MAKEUP, G_MIX, G_SC, 0}, {"GAIN", "MIX", "SC", ""}}}},
    [MENU_TRIG] = {"TRIG", B_ARP, 3, 1, {{TXT("SCHRITT", "STEP"), {T_COND, T_VAL, T_RT, T_FADE}, {"COND", "VAL", "RTRG", "FADE"}}}},
};
static const char *const COND_NAME[CD_N] = {TXT("AUS", "OFF"), "%", "A:B", "1ST", "!1ST", "PRE", "!PRE"};
static const char *const PLAYMODE[4] = {TXT("VOR", "FWD"), TXT("RUECK", "REV"), "LOOP", "R-LOOP"};
static const char *const LFO_WAVE[7][2] = {{"TRI", TXT("DREIECK", "TRIANGLE")}, {"SIN", TXT("SINUS", "SINE")}, {"SQR", TXT("RECHTECK", "SQUARE")}, {"SAW", TXT("SAEGE", "SAW")},
                                           {"EXP", "EXPONENT."}, {"RMP", TXT("RAMPE", "RAMP")}, {"RND", TXT("ZUFALL", "RANDOM")}};
static const char *const LFO_DEST[ENG_LFO_DEST] = {TXT("TON", "PITCH"), "FILTER", "RESO", TXT("LAUT", "VOL"), "PAN", "DELAY", TXT("HALL", "REVERB"), "START", "BITS"};
static const char *const LFO_MODE[5] = {TXT("FREI", "FREE"), "TRIG", "HOLD", TXT("EINMAL", "ONCE"), TXT("HALB", "HALF")};
static uint32_t menu_page(void) { return ui.page[ui.menu] % MENUS[ui.menu].npg; }
static const mpage_t *menu_pg(void) { return &MENUS[ui.menu].pg[menu_page()]; }
static uint32_t glob_get(uint32_t g)
{
    switch (g) {
    case G_CLOCK: return settings.clock;
    case G_SS: return settings.startstop;
    case G_MASTER: return settings.master;
    case G_SWING: return swing;
    default: return g >= G_THR && g <= G_SC ? eng_comp_get(g - G_THR) : 0u;
    }
}
static void glob_turn(uint32_t g, int32_t e)
{
    int32_t v = (int32_t)glob_get(g), d = e > 0 ? 1 : -1;
    switch (g) {
    case G_CLOCK: settings.clock = e > 0; break;
    case G_SS: settings.startstop = e > 0; break;
    case G_MASTER: v += e; settings.master = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v); break;
    case G_SWING:                         /* gehoert zum Muster */
        v += d;
        swing = (uint8_t)(v < 0 ? 0 : v > 30 ? 30 : v);
        edited = 1;
        return;
    case G_RATIO: case G_SC:              /* Stufen */
        v += d;
        eng_comp_set(g - G_THR, (uint32_t)(v < 0 ? 0 : v));
        break;
    default:
        v += e;
        eng_comp_set(g - G_THR, (uint32_t)(v < 0 ? 0 : v));
        break;
    }
    if (g >= G_THR)
        settings.comp[g - G_THR] = (uint8_t)eng_comp_get(g - G_THR);
    set_dirty_at = plat_ms() + 2000u;     /* in 2 s speichern (nicht bei jeder Rastung) */
    if (!set_dirty_at)
        set_dirty_at = 1u;
}
static int lock_mode(void) { return ui.rec && ui.hold >= 0; }
static int held_track(uint32_t keys)      /* die gehaltene Spurtaste (-1 keine) */
{
    uint32_t k;
    for (k = 0; k < ENG_TRACKS; k++)
        if (keys >> BLACK[k] & 1u)
            return (int)k;
    return -1;
}   /* ein Schritt gehalten: Drehen setzt Locks */
static uint32_t trig_get(uint32_t id)    /* TRIG-Menue: Bedingung und Retrig des gehaltenen Schritts */
{
    int k;
    if (id == T_RT || id == T_FADE) {
        k = lock_mode() ? lock_find(sel_track, (uint32_t)ui.hold, id == T_RT ? LK_RT : LK_RTF) : -1;
        return k >= 0 ? lk[k].val : (id == T_RT ? 0u : 64u);
    }
    k = lock_mode() ? cond_find(sel_track, (uint32_t)ui.hold) : -1;
    if (k < 0)
        return 0;
    return id == T_COND ? cd[k].cc : cd[k].val;
}
static void trig_turn(uint32_t id, int32_t e)
{
    int32_t type = (int32_t)trig_get(T_COND), val = (int32_t)trig_get(T_VAL), d = e > 0 ? 1 : -1;
    if (!lock_mode()) {
        app_say(TXT("REC AN UND", "TURN ON REC"), TXT("SCHRITT HALTEN", "HOLD A STEP"));
        return;
    }
    ui.hold_used = 1;
    if (id == T_RT || id == T_FADE) {     /* Retrig: als Lock; AUS / gleich laut: der Lock faellt weg */
        uint32_t h = (uint32_t)ui.hold;
        int32_t v = (int32_t)trig_get(id) + (id == T_RT ? d : e);
        if (id == T_RT) {
            v = v < 0 ? 0 : v > 5 ? 5 : v;
            if (!v) {
                lock_del(sel_track, h, LK_RT);
                lock_del(sel_track, h, LK_RTF);
                return;
            }
        } else {
            v = v < 0 ? 0 : v > 127 ? 127 : v;
            if (trig_get(T_RT) == 0u) {
                app_say(TXT("ERST RTRG", "SET RTRG"), TXT("EINSTELLEN", "FIRST"));
                return;
            }
            if (v == 64) {
                lock_del(sel_track, h, LK_RTF);
                return;
            }
        }
        if (lock_set(sel_track, h, id == T_RT ? LK_RT : LK_RTF, (uint32_t)v) != 0)
            app_say(TXT("LOCKS VOLL", "LOCKS FULL"), "40");
        return;
    }
    if (id == T_COND) {
        type += d;
        type = type < 0 ? 0 : type >= (int32_t)CD_N ? (int32_t)CD_N - 1 : type;
        val = type == CD_PROB ? 50 : 0;   /* (neue Art: ihr Grundwert) */
    } else if (type == CD_PROB) {
        val += e;
        val = val < 1 ? 1 : val > 100 ? 100 : val;
    } else if (type == CD_AB) {
        val += d;
        val = val < 0 ? 0 : val >= (int32_t)AB_N ? (int32_t)AB_N - 1 : val;
    } else {
        return;
    }
    if (cond_set(sel_track, (uint32_t)ui.hold, (uint32_t)type, (uint32_t)val) != 0)
        app_say(TXT("BEDINGUNGEN VOLL", "CONDITIONS FULL"), "20");
}
static uint32_t menu_get(uint32_t cc)
{
    if (MENUS[ui.menu].track == 3u)
        return trig_get(cc);
    if (MENUS[ui.menu].track == 1u && lock_mode()) {   /* der Lock des gehaltenen Schritts, sonst der Spurwert */
        int k = lock_find(sel_track, (uint32_t)ui.hold, cc);
        if (k >= 0)
            return lk[k].val;
    }
    return MENUS[ui.menu].track == 2u ? glob_get(cc) : MENUS[ui.menu].track ? trk_base(sel_track, cc) : eng_fx_get(cc);
}
static void trk_write(uint32_t cc, uint32_t v)   /* ein Spurwert aus dem Menue: als Lock, wenn ein Schritt gehalten ist */
{
    if (lock_mode()) {
        ui.hold_used = 1;
        if (lock_set(sel_track, (uint32_t)ui.hold, cc, v) != 0)
            lk_full = 1;
        return;
    }
    trk_set(sel_track, cc, v);
}
static int32_t semis_of(uint32_t v)       /* CC 16 -> Halbtoene, wie die Klangerzeugung rundet */
{
    float sv = ((float)v - 64.0f) * (24.0f / 63.0f);
    return (int32_t)(sv + (sv >= 0.0f ? 0.5f : -0.5f));
}
static int32_t discrete(uint32_t cur, uint32_t n, int32_t e)   /* n Stufen: eine weiter, Wert in der Mitte der Stufe */
{
    int32_t t = (int32_t)(cur * n / 128u) + (e > 0 ? 1 : -1);
    t = t < 0 ? 0 : t > (int32_t)n - 1 ? (int32_t)n - 1 : t;
    return (t * 128 + 64) / (int32_t)n;
}
static void menu_turn(uint32_t cc, int32_t e)   /* ein Regler im Menue */
{
    int32_t v;
    if (!cc)                              /* (leerer Platz) */
        return;
    if (MENUS[ui.menu].track == 2u) {
        glob_turn(cc, e);
        return;
    }
    if (MENUS[ui.menu].track == 3u) {
        trig_turn(cc, e);
        return;
    }
    v = (int32_t)menu_get(cc) + e;
    if (!MENUS[ui.menu].track) {
        if (cc == 86u)                    /* Ping-Pong: aus / an */
            v = e > 0 ? 127 : 0;
        if (cc == 85u)                    /* Delay-Zeit: die 18 Notenwerte */
            eng_dly_set((uint32_t)(v < 0 ? 0 : v));
        else
            eng_fx_cc(cc, (uint32_t)(v < 0 ? 0 : v > 127 ? 127 : v));
        return;
    }
    if (cc == 76u) {                      /* Filtertyp: 7 Stufen, je in der Mitte ihres Bereichs */
        int32_t t = (int32_t)(menu_get(cc) * 7u / 128u) + (e > 0 ? 1 : -1);
        v = (t < 0 ? 0 : t > 6 ? 6 : t) * 18 + 9;
    }
    if (cc == 102u)                       /* LFO: Notenwert, Welle, Ziel, Modus in Stufen */
        v = discrete(menu_get(cc), ENG_LFO_N, e);
    if (cc == 106u)
        v = discrete(menu_get(cc), 7u, e);
    if (cc == 105u)
        v = discrete(menu_get(cc), ENG_LFO_DEST, e);
    if (cc == 108u)
        v = discrete(menu_get(cc), 5u, e);
    if (cc == 17u) {                      /* Abspielart: 4 Stufen, je in der Mitte ihres Bereichs */
        int32_t t = (int32_t)(menu_get(cc) * 4u / 128u) + (e > 0 ? 1 : -1);
        v = (t < 0 ? 0 : t > 3 ? 3 : t) * 32 + 16;
    }
    if (cc == 16u) {                      /* Tonhoehe: ganze Halbtoene je Rastung */
        int32_t st = semis_of(menu_get(cc)) + (e > 0 ? 1 : -1);
        st = st < -24 ? -24 : st > 24 ? 24 : st;
        v = 64 + (st * 63 + (st >= 0 ? 12 : -12)) / 24;
    }
    if (cc == 19u) {                      /* Sample-Platz, dann kurz anspielen */
        int32_t slots = (int32_t)eng_sample_slots();
        v = (int32_t)menu_get(cc) + (e > 0 ? 1 : -1);
        v = v < 0 ? 0 : v > slots - 1 ? slots - 1 : v;
        ui.preview_at = plat_ms() + 150u;
        if (!ui.preview_at)
            ui.preview_at = 1u;
    }
    trk_write(cc, (uint32_t)(v < 0 ? 0 : v > 127 ? 127 : v));
}

static void text_cat(char *d, const char *s);
static void uint_text(uint32_t u, char *b);

/* Zeiten wie in der Klangerzeugung: (v/127)^3 * 6 s */
static void time_text(uint32_t v, char *b)
{
    float x = (float)v / 127.0f, sec = x * x * x * 6.0f;
    char n[12];
    b[0] = 0;
    if (sec < 1.0f) {
        uint_text((uint32_t)(sec * 1000.0f + 0.5f), b);
        text_cat(b, " MS");
    } else {
        uint32_t ds = (uint32_t)(sec * 10.0f + 0.5f);
        uint_text(ds / 10u, b);
        text_cat(b, TXT(",", "."));
        uint_text(ds % 10u, n);
        text_cat(b, n);
        text_cat(b, " S");
    }
}

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void uint_text(uint32_t u, char *b)
{
    char t[12];
    int n = 0;
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw |= R_ALL;
    if (ann_on()) {
        char t[48] = "";
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}


/* ------------------------------------------------ Dark Matter 2.2 IDEA ---
 * EDIT vasthouden + wit 3 = IDEA: nieuwe partij voor het gekozen spoor
 * (SELECT), tijdens spelen, elke druk een nieuwe variant. EDIT + wit 1 =
 * UNDO (vorige partij terug), EDIT + wit 4 = IDEA ALL (alle sporen).
 * HOME herstelt de originele presetpartijen; presetwissel laadt sowieso
 * het origineel uit de bank. IDEA schrijft alleen live in RAM (seq/lk/cd),
 * nooit in flash; alleen SAVE slaat expliciet op zoals bestaand.
 * Generator eigen stijl, muzikaal begrensd: materiaal uit bestaande
 * presetpartijen van hetzelfde spoor (muteren/lenen), euclidische en
 * antwoord-patronen (stap 7/10/14), dichtheid naar deel (intro/groove/
 * break/peak), alleen toegestane stappen per spoorrol. Tune-locks alleen
 * bestaande F-mineur-waarden 64/72/82/90/95 (F/Ab/C/Eb/F); nooit locks op
 * CC79/80/81/95 (acid HOLD 21/DEC 48/DRV 9 en levels blijven exact). */
/* idea_valid = idea_valid_fwd (hierboven) */
#define idea_valid idea_valid_fwd               /* er is een IDEA-variant actief (undo/orig beschikbaar) */
static uint8_t idea_mask;                /* sporen van de laatste IDEA (undo) */
static uint16_t idea_prev_steps[ENG_TRACKS], idea_orig_steps[ENG_TRACKS];
static lock_t idea_prev_lk[NLOCK], idea_orig_lk[NLOCK];
static lock_t idea_prev_cd[NCOND], idea_orig_cd[NCOND];
static uint16_t idea_var;                /* variantnummer, telt per IDEA-druk */
static uint32_t idea_rng_state = 0x9E3779B9u;
static const char *const DM_TRK_NAME[ENG_TRACKS] = DM_IDEA_NAMES;
static uint32_t idea_rng(void)
{
    uint32_t x = idea_rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    idea_rng_state = x ? x : 0x9E3779B9u;
    return idea_rng_state;
}
static uint32_t idea_rnd(uint32_t n) { return n ? (idea_rng() >> 8) % n : 0u; }
static uint32_t idea_hits(uint32_t m) { uint32_t n = 0; while (m) { n += m & 1u; m >>= 1; } return n; }
static uint32_t idea_part(uint32_t p)    /* 0 intro, 1 groove, 2 break, 3 peak */
{
    if (p == 2u || p == 5u || p == 11u || p == 12u) return 3u;
    if (p == 3u || p == 6u || p == 13u) return 2u;
    if (p == 0u || p == 7u || p == 8u || p == 15u) return 0u;
    return 1u;
}
/* toegestane stappen, verplichte stappen, dichtheid min/max per deel
 * (intro/groove/break/peak), getuned (tune-locks), retrig-kans */
static const uint16_t IDEA_ALLOW[ENG_TRACKS] = DM_IDEA_ALLOW;
static const uint16_t IDEA_MUST[ENG_TRACKS] = DM_IDEA_MUST;
static const uint8_t IDEA_DENS[ENG_TRACKS][4][2] = DM_IDEA_DENS;
static const uint8_t IDEA_TUNED[ENG_TRACKS] = DM_IDEA_TUNED;
static const uint8_t IDEA_RT[ENG_TRACKS] = DM_IDEA_RT;
static void idea_snap(uint16_t *steps, lock_t *l, lock_t *c)
{
    uint32_t t, k;
    for (t = 0; t < ENG_TRACKS; t++) steps[t] = seq[t];
    for (k = 0; k < NLOCK; k++) l[k] = lk[k];
    for (k = 0; k < NCOND; k++) c[k] = cd[k];
}
static void idea_restore(uint8_t mask, const uint16_t *steps, const lock_t *l, const lock_t *c)
{
    uint32_t t, k, i;
    for (t = 0; t < ENG_TRACKS; t++)
        if (mask >> t & 1u) seq[t] = steps[t];
    for (k = 0; k < NLOCK; k++)
        if (lk[k].pos != LK_FREE && (mask >> (lk[k].pos >> 4) & 1u)) lk[k].pos = LK_FREE;
    for (k = 0; k < NLOCK; k++)
        if (l[k].pos != LK_FREE && (mask >> (l[k].pos >> 4) & 1u)) {
            for (i = 0; i < NLOCK && lk[i].pos != LK_FREE; i++) ;
            if (i < NLOCK) lk[i] = l[k];
        }
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos != LK_FREE && (mask >> (cd[k].pos >> 4) & 1u)) cd[k].pos = LK_FREE;
    for (k = 0; k < NCOND; k++)
        if (c[k].pos != LK_FREE && (mask >> (c[k].pos >> 4) & 1u)) {
            for (i = 0; i < NCOND && cd[i].pos != LK_FREE; i++) ;
            if (i < NCOND) cd[i] = c[k];
        }
    edited = 1;
    ui.redraw |= R_ALL;
}
static uint32_t idea_gen(uint32_t t, uint32_t part)
{
    uint32_t allow = IDEA_ALLOW[t], must = IDEA_MUST[t];
    uint32_t lo = IDEA_DENS[t][part][0], hi = IDEA_DENS[t][part][1];
    uint32_t target = lo + idea_rnd(hi - lo + 1u), cand = 0, tries, s;
    uint32_t strat = idea_rnd(4u);
    if (strat == 0u) {                   /* muteren: huidige partij als materiaal */
        cand = seq[t] & allow;
        for (tries = 0; tries < 3u; tries++) {
            s = idea_rnd(16u);
            if ((allow >> s & 1u) && !(must >> s & 1u)) cand ^= 1u << s;
        }
    } else if (strat == 1u) {            /* lenen: partij van hetzelfde spoor uit een preset van dit deel */
        uint32_t src = (uint32_t)pat_cur, n;
        for (n = 0; n < 24u; n++) {
            uint32_t p = idea_rnd(16u);
            if (idea_part(p) == part) { src = p; break; }
        }
        cand = DM_STEPS[src][t] & allow;
        for (tries = 0; tries < 2u; tries++) {
            s = idea_rnd(16u);
            if ((allow >> s & 1u) && !(must >> s & 1u) && idea_rnd(2u)) cand ^= 1u << s;
        }
    } else if (strat == 2u) {            /* euclidisch: target hits gelijk verdeeld, geroteerd */
        uint32_t rot = idea_rnd(16u), i;
        for (i = 0; i < 16u; i++)
            if (target && (i * target) % 16u < target) cand |= 1u << ((i + rot) & 15u);
        cand &= allow;
    } else {                             /* antwoord: skelet + antwoorden op stap 7/10/14 (idx 6/9/13) */
        static const uint8_t ANS[6] = {6, 9, 13, 14, 7, 10};
        cand = seq[t] & 0x1111u & allow;
        for (tries = 0; tries < 6u && idea_hits(cand | must) < target; tries++) {
            s = ANS[(tries + idea_rnd(6u)) % 6u];
            if (allow >> s & 1u) cand |= 1u << s;
        }
    }
    cand |= must;
    cand &= allow | must;
    for (tries = 0; tries < 64u && idea_hits(cand) < target; tries++) {
        s = idea_rnd(16u);
        if (allow >> s & 1u) cand |= 1u << s;
    }
    for (tries = 0; tries < 64u && idea_hits(cand) > hi; tries++) {
        s = idea_rnd(16u);
        if ((cand >> s & 1u) && !(must >> s & 1u)) cand &= ~(1u << s);
    }
    return cand;
}
static void idea_locks(uint32_t t, uint32_t cand)
{
    static const uint8_t TUNE[6] = {72, 82, 90, 64, 72, 82};   /* F-mineur: Ab C Eb F */
    uint32_t k, s, last = 0xFFu;
    for (k = 0; k < NLOCK; k++) {        /* locks op weggevallen stappen en verboden CC's weg */
        if (lk[k].pos == LK_FREE || lk[k].pos >> 4 != t) continue;
        s = lk[k].pos & 15u;
        if (!(cand >> s & 1u) || lk[k].cc == 79u || lk[k].cc == 80u || lk[k].cc == 81u || lk[k].cc == 95u
            || (IDEA_TUNED[t] && lk[k].cc == 16u) || lk[k].cc == LK_RT || lk[k].cc == LK_RTF)
            lk[k].pos = LK_FREE;
    }
    for (k = 0; k < NCOND; k++)
        if (cd[k].pos != LK_FREE && cd[k].pos >> 4 == t && !(cand >> (cd[k].pos & 15u) & 1u))
            cd[k].pos = LK_FREE;
    if (IDEA_TUNED[t])
        for (s = 0; s < 16u; s++) {
            if (!(cand >> s & 1u)) continue;
            if (s == 14u) (void)lock_set(t, s, 16u, 90u);            /* Eb-pickup naar F */
            else if (s == 8u && idea_hits(cand) <= 2u) (void)lock_set(t, s, 16u, 72u);
            else if (s && idea_rnd(100u) < 55u) (void)lock_set(t, s, 16u, TUNE[idea_rnd(6u)]);
            else if (!s && idea_hits(cand) == 1u && idea_rnd(2u)) (void)lock_set(t, s, 16u, 72u);
        }
    if (idea_rnd(100u) < 60u) {          /* een filter-lock binnen bestaande grenzen */
        for (k = 0; k < 16u; k++) {
            s = idea_rnd(16u);
            if (cand >> s & 1u) { (void)lock_set(t, s, 74u, 60u + idea_rnd(45u)); break; }
        }
    }
    for (s = 0; s < 16u; s++) if (cand >> s & 1u) last = s;
    if (IDEA_RT[t] && last >= 11u && last < 16u && idea_rnd(100u) < 40u) {
        (void)lock_set(t, last, LK_RT, 1u + idea_rnd(3u));
        (void)lock_set(t, last, LK_RTF, 36u + idea_rnd(17u));
    }
}
static void idea_apply_track(uint32_t t, uint32_t part)
{
    uint32_t cand = seq[t], n;
    for (n = 0; n < 6u; n++) {
        cand = idea_gen(t, part);
        if (cand != seq[t]) break;
    }
    if (cand == seq[t]) {                /* toch iets nieuws: een toegestane antwoordstap omklappen */
        uint32_t s;
        for (s = 0; s < 16u && cand == seq[t]; s++)   /* eerst een hit erbij */
            if ((IDEA_ALLOW[t] >> s & 1u) && !(cand >> s & 1u)
                && idea_hits(cand) <= IDEA_DENS[t][part][1]) cand |= 1u << s;
        for (s = 0; s < 16u && cand == seq[t]; s++)   /* anders een niet-verplichte eraf */
            if ((IDEA_ALLOW[t] >> s & 1u) && !(IDEA_MUST[t] >> s & 1u) && (cand >> s & 1u)) cand &= ~(1u << s);
    }
    seq[t] = (uint16_t)cand;
    idea_locks(t, cand);
}
static void idea_press(uint32_t all)
{
    uint32_t part = idea_part(pat_pending >= 0 ? (uint32_t)pat_pending : (uint32_t)pat_cur);
    char a[24] = "", n[8];
    idea_rng_state ^= plat_ms() * 2654435761u + (uint32_t)idea_var * 40503u + sel_track * 97u + 1u;
    if (!idea_valid) idea_snap(idea_orig_steps, idea_orig_lk, idea_orig_cd);
    idea_snap(idea_prev_steps, idea_prev_lk, idea_prev_cd);
    idea_var++;
    if (all) {
        uint32_t t;
        idea_mask = 0xFFu;
        for (t = 0; t < ENG_TRACKS; t++) idea_apply_track(t, part);
        text_cat(a, "IDEA ALL");
    } else {
        idea_mask = (uint8_t)(1u << sel_track);
        idea_apply_track(sel_track, part);
        text_cat(a, "IDEA ");
        text_cat(a, DM_TRK_NAME[sel_track]);
    }
    idea_valid = 1;
    edited = 1;
    ui.menu = MENU_NONE;
    uint_text(idea_var, n);
    {
        char b[16] = "VARIANT ";
        text_cat(b, n);
        app_say(a, b);
    }
    ui.redraw |= R_ALL;
}
static void idea_undo(void)
{
    if (!idea_valid || !idea_mask) { app_say("NO UNDO", "EDIT+W3 IDEA"); return; }
    idea_restore(idea_mask, idea_prev_steps, idea_prev_lk, idea_prev_cd);
    app_say("UNDO IDEA", idea_mask == 0xFFu ? "ALL" : DM_TRK_NAME[sel_track]);
    idea_mask = 0;
    ui.menu = MENU_NONE;
}
static int idea_restore_orig(void)       /* HOME: originele presetpartijen terug */
{
    if (!idea_valid) return 0;
    idea_restore(0xFFu, idea_orig_steps, idea_orig_lk, idea_orig_cd);
    idea_valid = 0;
    idea_mask = 0;
    return 1;
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys, k;
    if ((ui.btn ^ btn) >> B_EDIT & 1u) ui.redraw |= R_ALL;   /* 2.2 tools-banner */
    touch_poll();
    keys = touch_keys();
    if ((btn >> B_OCTDN & 1u) || (btn >> B_OCTUP & 1u)) {   /* Laenge: OCT- die Spur, OCT+ das Muster */
        int mst = (int)(btn >> B_OCTUP & 1u);
        char a[16] = "", n[8];
        if (!(ui.btn >> B_OCTDN & 1u) && !(ui.btn >> B_OCTUP & 1u))
            ui.redraw |= R_ALL;           /* (eben gedrueckt: Laenge zeigen) */
        for (k = 0; k < STEPS; k++) {
            uint32_t bit = 1u << WHITE[k];
            if ((keys & bit) && !(ui.keys & bit)) {
                if (mst)
                    mlen = (uint8_t)(k + 1u);
                else
                    tlen[sel_track] = (uint8_t)(k + 1u);
                edited = 1;
                ui.redraw |= R_ALL;
            }
        }
        if (ui.redraw & R_ALL) {
            if (mst)
                text_cat(a, TXT("MUSTER", "PATTERN"));
            else {
                text_cat(a, TXT("SPUR ", "TRACK "));
                uint_text(sel_track + 1u, n);
                text_cat(a, n);
            }
            text_cat(a, TXT(" LAENGE", " LENGTH"));
            uint_text(mst ? mlen : tlen[sel_track], n);
            app_say(a, n);
        }
    } else if ((btn >> B_SAVE & 1u) || (btn >> B_SEQ & 1u)) {   /* ein Musterplatz: weisse Taste 1-16 */
        for (k = 0; k < NPAT; k++) {
            uint32_t bit = 1u << WHITE[k];
            char n[8];
            if (!(keys & bit) || (ui.keys & bit))
                continue;
            uint_text(k + 1u, n);
            if (btn >> B_SAVE & 1u) {
                ui.save_used = 1;
                app_say(pat_save(k) == 0 ? TXT("GESPEICHERT", "SAVED") : TXT("FEHLER", "ERROR"), n);
            } else {
                ui.seq_used = 1;
                dm_auto = 0;
                pat_pending = (int32_t)k;
                app_say(DM_PAT_NAME[k], "");   /* Dark Matter preset-naam */
            }
        }
    } else if ((btn >> B_EDIT & 1u) && !ui.rec && !live) {   /* Dark Matter 2.2: EDIT vasthouden = tools */
        for (k = 0; k < 16u; k++) {
            uint32_t bit = 1u << WHITE[k];
            if (!((keys & bit) && !(ui.keys & bit))) continue;
            if (k == 2u) idea_press(0);          /* wit 3: IDEA gekozen spoor */
            else if (k == 0u) idea_undo();       /* wit 1: UNDO */
            else if (k == 3u) idea_press(1);     /* wit 4: IDEA ALL */
            else app_say("W1 UNDO W3 IDEA", "W4 IDEA ALL");
        }
    } else if (ui.rec) {                         /* Schritt-Eingabe: weisse Taste = Schritt an / aus, halten = Locks */
        for (k = 0; k < STEPS; k++) {
            uint32_t bit = 1u << WHITE[k];
            if ((keys & bit) && !(ui.keys & bit) && ui.hold < 0) {   /* gedrueckt: leer -> gleich setzen */
                ui.hold = (int8_t)k;
                ui.hold_used = 0;
                ui.hold_new = !(seq[sel_track] >> k & 1u);
                if (ui.hold_new) {
                    seq[sel_track] |= (uint16_t)(1u << k);
                    edited = 1;
                }
                ui.redraw |= R_ALL;
            } else if (!(keys & bit) && (ui.keys & bit) && ui.hold == (int8_t)k) {   /* losgelassen */
                if (!ui.hold_new && !ui.hold_used) {   /* ein gesetzter Schritt, nur getippt: weg, mit seinen Locks */
                    seq[sel_track] &= (uint16_t)~(1u << k);
                    (void)lock_clear(sel_track, k);
                    edited = 1;
                }
                ui.hold = -1;
                ui.redraw |= R_ALL;
            }
        }
    } else if (live) {                    /* Live-Aufnahme: weisse Taste 1-8 = Spur spielen (wie bisher) */
        for (k = 0; k < ENG_TRACKS; k++) {
            uint32_t bit = 1u << TRACK_KEY[k];
            if ((keys & bit) && !(ui.keys & bit)) {
                key_vel[k] = touch_vel(TRACK_KEY[k]);
                key_on[k] = 1;
                sel_track = k;
                ui.redraw |= R_ALL;
            } else if (!(keys & bit) && (ui.keys & bit)) {
                key_off[k] = 1;
            }
        }
    } else {                              /* Dark Matter 2.1 HOME: wit 1-8 = mute spoor, 9-12 = route, 13-16 = delen */
        for (k = 0; k < ENG_TRACKS; k++) {
            uint32_t mb = 1u << WHITE[k];
            if ((keys & mb) && !(ui.keys & mb)) {
                char n[8];
                mute ^= (uint8_t)(1u << k);
                edited = 1;
                uint_text(k + 1u, n);
                app_say(mute >> k & 1u ? "MUTE TRACK" : "ON TRACK", n);
                ui.redraw |= R_ALL;
            }
        }
        for (k = 8; k < 16u; k++) {
            uint32_t bit = 1u << WHITE[k];
            if ((keys & bit) && !(ui.keys & bit)) {
                uint32_t target;
                dm_auto = 0;              /* handmatig kiezen heeft voorrang op auto-DJ */
                if (k == 8u) target = dm_route_next(pat_pending >= 0 ? pat_pending : pat_cur, -1);
                else if (k == 9u) target = dm_route_next(pat_pending >= 0 ? pat_pending : pat_cur, 1);
                else if (k == 10u) target = 0u;          /* INTRO */
                else if (k == 11u) target = 7u;          /* OUTRO */
                else target = DM_PART[k - 12u];          /* GROOVE / HEAVY / BREAK / PEAK */
                pat_pending = (int32_t)target;
                app_say(DM_PAT_NAME[target], k == 8u ? "ROUTE PREV" : k == 9u ? "ROUTE NEXT" : "");
                ui.redraw |= R_ALL;
            }
        }
    }
    if (!ui.rec && !live) {   /* Dark Matter 2.1: zwarte toetsen zijn ALTIJD punch-ins (uitzondering: REC/live, daar spoor kiezen/wissen) */
        static const char *const DJ_NAME[11] = {"GATE", "CRUSH", "LOWCUT", "DROP", "WASH", "ROLL",
                                                "PUMP", "DRIVE", "RISER", "SUB", "STUTTER"};
        uint32_t mask = 0;
        for (k = 0; k < 11u; k++) {
            if (keys >> BLACK[k] & 1u)
                mask |= 1u << k;
            if ((keys >> BLACK[k] & 1u) && !(ui.keys >> BLACK[k] & 1u))
                app_say(DJ_NAME[k], "HOLD");
        }
        eng_dj_set(mask, dj_cut);
    } else
        eng_dj_set(0, dj_cut);
    for (k = 0; k < ENG_TRACKS && (ui.rec || live) && !(btn >> B_SAVE & 1u) && !(btn >> B_SEQ & 1u); k++) {   /* REC/live: schwarze Taste 1-8: Spur waehlen */
        uint32_t bit = 1u << BLACK[k];
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t a;
            for (a = 0; ui.rec && a < ENG_TRACKS; a++)   /* REC: eine andere Spurtaste gehalten -> von dort kopieren */
                if (a != k && (keys >> BLACK[a] & 1u) && (ui.keys >> BLACK[a] & 1u)) {
                    char m[24] = "", n[8];
                    uint32_t miss = track_copy(a, k);
                    text_cat(m, TXT("SPUR ", "TRACK "));
                    uint_text(a + 1u, n);
                    text_cat(m, n);
                    text_cat(m, " > ");
                    uint_text(k + 1u, n);
                    text_cat(m, n);
                    app_say(m, miss ? TXT("NICHT ALLES PASSTE", "NOT ALL FITTED") : TXT("KOPIERT", "COPIED"));
                    ui.trk_used = 1;
                    break;
                }
            sel_track = k;
            show_fx = 0;
            ui.redraw |= R_ALL;
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (k == B_PLAY && (btn >> B_REC & 1u) && !ui.rec_used) {   /* REC + PLAY: Live-Aufnahme */
            ui.rec_combo = 1;
            ui.rec = 0;
            live = 1;
            if (!running)
                want_start = 1;
            app_say("LIVE", TXT("AUFNAHME", "RECORDING"));
        } else if (k == B_PLAY) {   /* Dark Matter 2.1: tik = start/stop, vasthouden = auto-DJ */
            dm_play_down = plat_ms() ? plat_ms() : 1u;
            dm_play_long = 0;
            dm_play_was_running = running;
            if (!running) {
                want_start = 1;
                app_say(DM_PAT_NAME[pat_cur], "PLAY");
            }
        } else if (k == B_SAVE && ui.rec && held_track(keys) >= 0) {   /* REC + Spurtaste + SAVE: Spur merken */
            char n[8];
            uint32_t t = (uint32_t)held_track(keys);
            ui.save_used = 1;             /* (nicht speichern beim Loslassen) */
            clip_take(&clip, t);
            uint_text(t + 1u, n);
            app_say(TXT("SPUR GEMERKT", "TRACK COPIED"), n);
        } else if (k == B_SEQ && ui.rec && held_track(keys) >= 0) {   /* REC + Spurtaste + SEQ: Spur einfuegen */
            char n[8];
            uint32_t t = (uint32_t)held_track(keys);
            ui.seq_used = 1;
            if (!clip.valid)
                app_say(TXT("NICHTS", "NOTHING"), TXT("GEMERKT", "COPIED"));
            else {
                uint32_t miss = clip_put(&clip, t);
                uint_text(t + 1u, n);
                app_say(miss ? TXT("NICHT ALLES PASSTE", "NOT ALL FITTED") : TXT("EINGEFUEGT IN SPUR", "PASTED TO TRACK"), n);
            }
            ui.redraw |= R_ALL;
        } else if (k == B_SAVE) {
            ui.save_used = 0;
        } else if (k == B_SEQ) {
            ui.seq_used = 0;
        } else if (k == B_REC) {          /* gedrueckt: Live beenden; sonst entscheidet das Loslassen */
            ui.rec_combo = 0;
            ui.rec_used = 0;
            if (live) {
                live = 0;
                ui.rec_used = 1;
                app_say("LIVE", TXT("AUS", "OFF"));
            }
        } else if (k == B_HOME) {         /* Dark Matter 2.1: HOME brengt je altijd terug naar het speelscherm */
            ui.menu = MENU_NONE;
            ui.view = VIEW_SEQ;
            ui.rec = 0;
            ui.hold = -1;
            app_say(DM_PAT_NAME[pat_cur], idea_restore_orig() ? "ORIGINAL" : "HOME");
            ui.redraw |= R_ALL;
        } else if (k == B_ARP && !ui.rec) {   /* Dark Matter 2.1: ARP buiten REC = auto-DJ aan/uit (in REC TRIG-menu) */
            dm_auto = (uint8_t)!dm_auto;
            dm_bars = 0;
            if (dm_auto && !running)
                want_start = 1;
            app_say(dm_auto ? "AUTO DJ ON" : "AUTO DJ OFF", dm_auto ? "ROUTE 8 BARS" : "");
            ui.redraw |= R_ALL;
        } else {
            uint32_t m;
            for (m = 1; m < MENU_N; m++)
                if (MENUS[m].button == k) {
                    if (ui.menu == m)     /* offen: zur naechsten Seite (bei zwei: hin und her) */
                        ui.page[m] = (uint8_t)((ui.page[m] + 1u) % MENUS[m].npg);
                    else                  /* oeffnen, auf der zuletzt gewaehlten Seite */
                        ui.menu = (uint8_t)m;
                    ui.redraw |= R_ALL;
                }
        }
    }
    if ((ui.btn >> B_REC & 1u) && !(btn >> B_REC & 1u) && !ui.rec_combo && !ui.rec_used) {   /* REC allein */
        ui.rec = (uint8_t)!ui.rec;
        ui.hold = -1;
        app_say(TXT("SCHRITTE", "STEP ENTRY"), ui.rec ? TXT("EINGEBEN", "ON") : TXT("AUS", "OFF"));
    }
    if (dm_play_down && (btn >> B_PLAY & 1u) && !dm_play_long && plat_ms() - dm_play_down >= 600u) {
        dm_play_long = 1;                 /* PLAY vasthouden: auto-DJ langs de route */
        dm_auto = 1;
        dm_bars = 0;
        app_say("AUTO DJ ON", "ROUTE 8 BARS");
        ui.redraw |= R_ALL;
    }
    if (dm_play_down && !(btn >> B_PLAY & 1u)) {   /* PLAY losgelaten */
        if (!dm_play_long && dm_play_was_running) { /* tik terwijl het liep: stoppen (ook auto-DJ) */
            want_stop = 1;
            live = 0;
            dm_auto = 0;
            app_say("STOP", "");
        }
        dm_play_down = 0;
        dm_play_long = 0;
    }
    {                                     /* Live: die gehaltenen schwarzen Spurtasten loeschen */
        uint16_t m = 0;
        if (live)
            for (k = 0; k < ENG_TRACKS; k++)
                if (keys >> BLACK[k] & 1u)
                    m |= (uint16_t)(1u << k);
        erase_mask = m;
    }
    if ((ui.btn >> B_SAVE & 1u) && !(btn >> B_SAVE & 1u) && !ui.save_used) {
        char n[8];
        uint_text((uint32_t)pat_cur + 1u, n);
        app_say(pat_save((uint32_t)pat_cur) == 0 ? TXT("GESPEICHERT", "SAVED") : TXT("FEHLER", "ERROR"), n);
    }
    for (k = 0; k < NE; k++) {
        int32_t e = plat_enc((int)k);
        if (e && k == EN_K1) {   /* Dark Matter 2.1: knop 1 is ALTIJD masterfilter, ook in een menu */
            int32_t v = (int32_t)dj_cut + e * 2;
            char n[8];
            dj_cut = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            eng_dj_set(eng_dj_get() & 0x7FFu, dj_cut);
            uint_text(dj_cut, n);
            app_say("MASTER FILTER", n);
            ui.redraw |= R_ALL;
        }
        if (e && k >= EN_K2 && k <= EN_K4 && ui.menu != MENU_NONE) {   /* menuwaarden op K2-K4 (K1 blijft master) */
            if (MENUS[ui.menu].track < 2u)
                edited = 1;
            menu_turn(menu_pg()->cc[k - EN_K2], e);
            ui.redraw |= R_PARAM;
        }
        if (e && k >= EN_K2 && k <= EN_K4 && ui.menu == MENU_NONE && !ui.rec) {
            /* Dark Matter 2.1 laagspelen zonder menu: K2 cutoff, K3 reso, K4 level van gekozen spoor */
            static const uint8_t DM_KCC[3] = {74, 75, 95};
            static const char *const DM_KNAME[3] = {"CUTOFF", "RESO", "LEVEL"};
            uint32_t cc = DM_KCC[k - EN_K2];
            int32_t v = (int32_t)trk_base(sel_track, cc) + e * 2;
            char n[8], tn[24] = "";
            v = v < 0 ? 0 : v > 127 ? 127 : v;
            trk_write(cc, (uint32_t)v);
            edited = 1;
            text_cat(tn, eng_sample_name(sel_track));
            text_cat(tn, " ");
            text_cat(tn, DM_KNAME[k - EN_K2]);
            uint_text((uint32_t)v, n);
            app_say(tn, n);
            ui.redraw |= R_ALL;
        }
        if (e && k == EN_SELECT) {        /* Spur waehlen */
            int32_t v = (int32_t)sel_track + (e > 0 ? 1 : -1);
            char n[24];
            sel_track = (uint32_t)(v < 0 ? 0 : v > (int32_t)ENG_TRACKS - 1 ? (int32_t)ENG_TRACKS - 1 : v);
            show_fx = 0;
            n[0] = 0;
            text_cat(n, eng_sample_name(sel_track));
            {
                char tn[12] = TXT("SPUR ", "TRACK ");
                uint_text(sel_track + 1u, tn + 5);
                app_say(tn, n);
            }
            ui.redraw |= R_ALL;
        }
        if (e && k == EN_PRESET && ui.menu != MENU_NONE) {   /* 2.1: 4e menuwaarde (K1 is masterfilter) */
            if (MENUS[ui.menu].track < 2u)
                edited = 1;
            menu_turn(menu_pg()->cc[3], e);
            ui.redraw |= R_PARAM;
        }
        if (e && k == EN_PRESET && ui.menu == MENU_NONE) {        /* Sample der gewaehlten Spur */
            int32_t slots = (int32_t)eng_sample_slots();
            int32_t v = (int32_t)eng_get(sel_track, 19u) + e;
            char n[24], tn[8];
            if (lock_mode()) {           /* Schritt gehalten: Sample-Lock */
                int lkk = lock_find(sel_track, (uint32_t)ui.hold, 19u);
                v = (lkk >= 0 ? (int32_t)lk[lkk].val : (int32_t)trk_base(sel_track, 19u)) + e;
            }
            v = v < 0 ? 0 : v > slots - 1 ? slots - 1 : v;
            trk_write(19u, (uint32_t)v);
            edited = 1;
            uint_text((uint32_t)v + 1u, tn);
            n[0] = 0;
            text_cat(n, eng_sample_name(sel_track));
            app_say(tn, n);
            ui.preview_at = plat_ms() + 150u;   /* erst wenn das Drehen pausiert */
            if (!ui.preview_at)
                ui.preview_at = 1u;
            ui.redraw |= R_ALL;
        }
        if (e && k == EN_ALGO) {          /* Tempo */
            int32_t b = (int32_t)bpm + e;
            char n[8];
            bpm = (uint32_t)(b < 30 ? 30 : b > 300 ? 300 : b);
            edited = 1;
            uint_text(bpm, n);
            app_say("TEMPO", n);
        }
    }
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t lit = keys, dim = 0, ps = play_step < STEPS ? trk_step(sel_track, play_step) : 0xFFu, s = seq[sel_track];
        uint32_t bl = btn | (running ? 1u << B_PLAY : 0u) | (ui.rec ? 1u << B_REC : 0u) | (edited ? 1u << B_SAVE : 0u)
                      | (live && (plat_ms() / 250u & 1u) ? 1u << B_REC : 0u)
                      | (ui.menu != MENU_NONE ? 1u << MENUS[ui.menu].button : 0u);
        if ((btn >> B_SAVE & 1u) || (btn >> B_SEQ & 1u)) {   /* die Plaetze: belegt schwach, aktuell hell */
            lit = keys | 1u << WHITE[pat_cur];
            for (k = 0; k < NPAT; k++)
                if (pat(k)->used)
                    dim |= 1u << WHITE[k];
        } else if ((btn >> B_OCTDN & 1u) || (btn >> B_OCTUP & 1u)) {   /* Laenge: die Schritte bis zum Ende hell */
            uint32_t L = btn >> B_OCTUP & 1u ? mlen : tlen[sel_track];
            for (k = 0; k < L; k++)
                lit |= 1u << WHITE[k];
        } else if (ui.rec) {                     /* gesetzte Schritte schwach, der laufende hell */
            for (k = 0; k < tlen[sel_track] && k < mlen; k++)
                if (s >> k & 1u)
                    dim |= 1u << WHITE[k];
            if (ps < STEPS)
                lit |= 1u << WHITE[ps];
        } else if (live) {
            for (k = 0; k < ENG_TRACKS; k++)
                if (eng_sounding(k))
                    lit |= 1u << TRACK_KEY[k];
        } else {   /* Dark Matter 2.1: wit 1-8 mute (zwak=aan), 9-12 route, 13-16 delen (helder=actief deel) */
            for (k = 0; k < ENG_TRACKS; k++) {
                if (eng_sounding(k) && !(mute >> k & 1u))
                    lit |= 1u << WHITE[k];
                else if (!(mute >> k & 1u))
                    dim |= 1u << WHITE[k];
            }
            for (k = 8; k < 12u; k++)
                dim |= 1u << WHITE[k];
            for (k = 0; k < 4u; k++) {
                if ((int32_t)DM_PART[k] == (pat_pending >= 0 ? pat_pending : pat_cur))
                    lit |= 1u << WHITE[12u + k];
                else
                    dim |= 1u << WHITE[12u + k];
            }
            if (dm_auto && (plat_ms() / 250u & 1u))
                lit |= 1u << WHITE[9];    /* auto-DJ: NEXT knippert */
            if (btn >> B_EDIT & 1u) {     /* 2.2 tools: wit 1 UNDO, 3 IDEA, 4 IDEA ALL */
                lit |= 1u << WHITE[0] | 1u << WHITE[2] | 1u << WHITE[3];
                dim &= ~(1u << WHITE[0] | 1u << WHITE[2] | 1u << WHITE[3]);
            }
        }
        plat_lights(bl, lit, 0, dim, 1);
    }
}

void app_input_only(void) { input(); }

static void preview_tick(uint32_t now)   /* Hauptschleife: nach dem Drehen an PRESETS einmal anspielen */
{
    if (ui.preview_at && (int32_t)(now - ui.preview_at) >= 0) {
        ui.preview_at = 0;
        prev_on[sel_track] = 1;
    }
}

/* die 8 Reihen des Pults: Kurzname und CC */
static const struct { const char *name; uint8_t cc; } ROWS[8] = {
    {"LEV", 95}, {"FREQ", 74}, {"RESO", 75}, {"DEL", 82},
    {"REV", 83}, {"ATK", 78}, {"DEC", 80}, {"DRV", 81},
};
static const struct { const char *name; uint8_t cc; } FXROWS[8] = {   /* Kanal 9 */
    {"TIME", 85}, {"FDBK", 88}, {"PING", 86}, {"DVOL", 92},
    {"PRE", 24}, {"DEC", 25}, {"TONE", 27}, {"RVOL", 31},
};

/* ein Regler als Grafik: Bogen von links unten ueber oben nach rechts unten, der Wert hell, dazu ein Zeiger */
static void knob(int32_t cx, int32_t cy, int32_t rad, float frac)
{
    uint32_t s, ns = 64u, lit = (uint32_t)(frac * 64.0f + 0.5f);
    for (s = 0; s <= ns; s++) {
        float a = 2.3562f + 4.7124f * (float)s / (float)ns;
        int32_t x = cx + (int32_t)(fm_cosf(a) * (float)rad), y = cy + (int32_t)(fm_sinf(a) * (float)rad);
        cv_rect(x - 2, y - 2, 5, 5, s <= lit && frac > 0.0f ? C_HI : C_LINE);
    }
    {
        float a = 2.3562f + 4.7124f * frac;
        int32_t x = cx + (int32_t)(fm_cosf(a) * (float)(rad - 9)), y = cy + (int32_t)(fm_sinf(a) * (float)(rad - 9));
        cv_line(cx, cy, x, y, C_WHITE);
        cv_line(cx + 1, cy, x + 1, y, C_WHITE);
        cv_line(cx, cy + 1, x, y + 1, C_WHITE);
        cv_rect(cx - 2, cy - 2, 5, 5, C_WHITE);
    }
}

static void text_mid(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void draw_menu(uint8_t r)          /* das Menue auf dem ganzen Bildschirm, in drei Streifen */
{
    char t[40], n[12];
    uint32_t i, pg = menu_page(), now = plat_ms(), halved = 0, ms;
    const mpage_t *P = menu_pg();
    int trk = MENUS[ui.menu].track;
    ms = eng_dly_ms(eng_fx_get(85), bpm, &halved);
    if (r & (R_HEAD | R_PARAM)) {         /* oben: Menue, Seite */
        cv_begin(240, 44, C_BLACK);
        if (now < ui.msg_until) {
            int32_t x = cv_text(8, 10, &FONT_B, ui.msg[0], C_WHITE);
            cv_text(x + 8, 10, &FONT_B, ui.msg[1], C_HI);
        } else {
            int32_t x = cv_text(8, 6, &FONT_M, MENUS[ui.menu].tag, C_HI);
            cv_text(x + 12, 6, &FONT_M, P->title, C_WHITE);
        }
        {
            char pn[6] = {(char)('1' + pg), '/', (char)('0' + MENUS[ui.menu].npg), 0};
            cv_text(232 - text_w(&FONT_M, pn), 6, &FONT_M, pn, C_GRAY);
        }
        cv_rect(0, 42, 240, 2, C_LINE);
        cv_blit(0, 0);
    }
    if (r & R_PARAM) {                    /* Mitte: die 4 Regler, wie K1-K4 am Geraet */
        cv_begin(240, 168, C_BLACK);
        for (i = 0; i < 4u; i++) {
            int32_t cx = 30 + (int32_t)i * 60;
            uint32_t cc = P->cc[i], v;
            if (!cc)                      /* leerer Platz */
                continue;
            v = menu_get(cc);
            uint32_t ctype = trig_get(T_COND);
            float frac = trk == 3 ? (cc == T_RT ? (float)v / 5.0f : cc == T_FADE ? (float)v / 127.0f
                                     : cc == T_COND ? (float)v / (float)(CD_N - 1u)
                                     : ctype == CD_PROB ? (float)v / 100.0f
                                     : ctype == CD_AB ? (float)v / (float)(AB_N - 1u) : 0.0f)
                         : trk == 2 ? (cc == G_CLOCK || cc == G_SS ? (float)v : cc == G_SWING ? (float)v / 30.0f
                                     : cc == G_RATIO ? (float)v / 3.0f : cc == G_SC ? (float)v / 8.0f : (float)v / 127.0f)
                         : !trk && cc == 85u ? (float)v / (float)(ENG_DLY_N - 1u)
                         : !trk && cc == 86u ? (v >= 64u ? 1.0f : 0.0f)
                         : trk && cc == 76u ? (float)(v * 7u / 128u) / 6.0f
                         : trk && cc == 17u ? (float)(v * 4u / 128u) / 3.0f
                         : trk && cc == 102u ? (float)(v * ENG_LFO_N / 128u) / (float)(ENG_LFO_N - 1u)
                         : trk && cc == 106u ? (float)(v * 7u / 128u) / 6.0f
                         : trk && cc == 105u ? (float)(v * ENG_LFO_DEST / 128u) / (float)(ENG_LFO_DEST - 1u)
                         : trk && cc == 108u ? (float)(v * 5u / 128u) / 4.0f
                         : trk && cc == 19u ? (float)v / (float)(eng_sample_slots() > 1u ? eng_sample_slots() - 1u : 1u)
                         : (float)v / 127.0f;
            const char *big = n, *sub1 = "", *sub2 = "";
            char s2[16];
            s2[0] = 0;
            knob(cx, 32, 24, frac);
            text_mid(cx, 62, text_w(&FONT_M, P->name[i]) <= 58 ? &FONT_M : &FONT_B, P->name[i],
                     trk == 1 && lock_mode() && lock_find(sel_track, (uint32_t)ui.hold, cc) >= 0 ? C_WHITE : C_GRAY);
            uint_text(v, n);
            if (trk == 3) {               /* Bedingung und Retrig des gehaltenen Schritts */
                if (cc == T_RT) {
                    if (!v)
                        big = TXT("AUS", "OFF");
                    else {
                        uint_text(RT_COUNT[v <= 5u ? v : 0u], n);
                        text_cat(n, "X");
                        sub1 = TXT("PRO SCHRITT", "PER STEP");
                    }
                } else if (cc == T_FADE) {
                    n[0] = v > 64u ? '+' : v < 64u ? '-' : ' ';
                    uint_text(v > 64u ? v - 64u : 64u - v, n + (v == 64u ? 0 : 1));
                    sub1 = v < 64u ? TXT("LEISER", "SOFTER") : v > 64u ? TXT("LAUTER", "LOUDER") : TXT("GLEICH", "EVEN");
                } else if (cc == T_COND)
                    big = COND_NAME[v < CD_N ? v : 0];
                else if (ctype == CD_PROB) {
                    uint_text(v, n);
                    text_cat(n, "%");
                } else if (ctype == CD_AB) {
                    uint32_t a, b;
                    ab_of(v, &a, &b);
                    uint_text(a, n);
                    text_cat(n, ":");
                    uint_text(b, s2);
                    text_cat(n, s2);
                    s2[0] = 0;
                    sub1 = TXT("DURCHLAUF", "CYCLE");
                } else {
                    big = "-";
                }
                if (cc == T_COND && !lock_mode())
                    sub1 = TXT("SCHRITT HALTEN", "HOLD A STEP");
            } else if (trk == 2) {        /* Global */
                switch (cc) {
                case G_CLOCK: case G_SS:
                    big = v ? TXT("AN", "ON") : TXT("AUS", "OFF");
                    break;
                case G_MASTER:
                    sub1 = v == 100u ? "NORMAL" : "";
                    break;
                case G_SWING:
                    uint_text(50u + v, n);
                    text_cat(n, "%");
                    sub1 = v ? "" : TXT("KEIN SWING", "NO SWING");
                    break;
                case G_THR: case G_MAKEUP: {
                    float db = cc == G_THR ? eng_comp_thr_db(v) : eng_comp_makeup_db(v);
                    int32_t d10 = (int32_t)(db * 10.0f + (db >= 0.0f ? 0.5f : -0.5f));
                    uint32_t a = (uint32_t)(d10 < 0 ? -d10 : d10);
                    n[0] = d10 < 0 ? '-' : d10 > 0 ? '+' : 0;
                    n[1] = 0;
                    uint_text(a / 10u, s2);
                    text_cat(n, s2);
                    if (a % 10u) {
                        text_cat(n, TXT(",", "."));
                        uint_text(a % 10u, s2);
                        text_cat(n, s2);
                    }
                    s2[0] = 0;
                    sub1 = "DB";
                    break;
                }
                case G_RATIO: {
                    static const char *const R[4] = {"2:1", "4:1", "8:1", "MAX"};
                    big = R[v & 3u];
                    break;
                }
                case G_ATK: case G_REL: {
                    float msv = cc == G_ATK ? eng_comp_atk_ms(v) : eng_comp_rel_ms(v);
                    if (msv < 10.0f) {
                        uint32_t d = (uint32_t)(msv * 10.0f + 0.5f);
                        uint_text(d / 10u, s2);
                        text_cat(s2, TXT(",", "."));
                        uint_text(d % 10u, t);
                        text_cat(s2, t);
                        text_cat(s2, " MS");
                    } else if (msv < 1000.0f) {
                        uint_text((uint32_t)(msv + 0.5f), s2);
                        text_cat(s2, " MS");
                    } else {
                        uint32_t d = (uint32_t)(msv / 100.0f + 0.5f);
                        uint_text(d / 10u, s2);
                        text_cat(s2, TXT(",", "."));
                        uint_text(d % 10u, t);
                        text_cat(s2, t);
                        text_cat(s2, " S");
                    }
                    sub1 = s2;
                    break;
                }
                case G_MIX:
                    uint_text(v * 100u / 127u, n);
                    text_cat(n, "%");
                    break;
                case G_SC:
                    if (!v)
                        big = TXT("AUS", "OFF");
                    else {
                        n[0] = 'S';
                        n[1] = 'P';
                        uint_text(v, n + 2);
                        sub1 = eng_sample_name(v - 1u);
                    }
                    break;
                default:
                    break;
                }
            } else if (trk) {             /* Spurwerte */
                if (cc == 74u) {          /* Frequenz in Hz */
                    uint32_t hz = (uint32_t)(20.0f * fm_exp2f((float)v * (10.2f / 127.0f)) + 0.5f);
                    if (hz >= 1000u) {
                        uint_text(hz / 1000u, s2);
                        text_cat(s2, TXT(",", "."));
                        uint_text(hz % 1000u / 100u, t);
                        text_cat(s2, t);
                        text_cat(s2, " KHZ");
                    } else {
                        uint_text(hz, s2);
                        text_cat(s2, " HZ");
                    }
                    sub1 = s2;
                } else if (cc == 76u) {
                    big = eng_flt_name(v);
                } else if (cc == 77u) {   /* Staerke: 64 = keine */
                    n[0] = v > 64u ? '+' : v < 64u ? '-' : ' ';
                    uint_text(v > 64u ? v - 64u : 64u - v, n + (v == 64u ? 0 : 1));
                } else if (cc == 70u || cc == 71u || cc == 73u || cc == 78u) {
                    time_text(v, s2);
                    sub1 = s2;
                } else if (cc == 79u || cc == 80u) {   /* 127: Hold = solange die Note klingt, Decay = bis zum Ende */
                    if (v >= 127u)
                        sub1 = cc == 79u ? "NOTE" : TXT("BIS ENDE", "TO END");
                    else {
                        time_text(v, s2);
                        sub1 = s2;
                    }
                } else if (cc == 102u) {  /* LFO-Tempo: Notenwert und Dauer einer Schwingung */
                    uint32_t ms = eng_lfo_ms(v, bpm);
                    big = eng_lfo_name(v);
                    if (ms < 1000u) {
                        uint_text(ms, s2);
                        text_cat(s2, " MS");
                    } else {
                        uint_text(ms / 1000u, s2);
                        text_cat(s2, TXT(",", "."));
                        uint_text(ms % 1000u / 100u, t);
                        text_cat(s2, t);
                        text_cat(s2, " S");
                    }
                    sub1 = s2;
                } else if (cc == 106u) {
                    big = LFO_WAVE[v * 7u / 128u][0];
                    sub1 = LFO_WAVE[v * 7u / 128u][1];
                } else if (cc == 105u) {
                    big = LFO_DEST[v * ENG_LFO_DEST / 128u];
                } else if (cc == 108u) {
                    big = LFO_MODE[v * 5u / 128u];
                } else if (cc == 109u || cc == 104u) {   /* Tiefe / Fade: 64 = keine */
                    n[0] = v > 64u ? '+' : v < 64u ? '-' : ' ';
                    uint_text(v > 64u ? v - 64u : 64u - v, n + (v == 64u ? 0 : 1));
                    if (cc == 104u)
                        sub1 = v < 64u ? TXT("EINBLENDEN", "FADE IN") : v > 64u ? TXT("AUSBLENDEN", "FADE OUT") : TXT("AUS", "OFF");
                } else if (cc == 107u) {  /* Startpunkt in Grad */
                    uint_text(v * 360u / 128u, s2);
                    text_cat(s2, TXT(" GRAD", " DEG"));
                    sub1 = s2;
                } else if (cc == 16u) {   /* Halbtoene */
                    int32_t st = semis_of(v);
                    n[0] = st > 0 ? '+' : st < 0 ? '-' : ' ';
                    uint_text((uint32_t)(st < 0 ? -st : st), n + (st ? 1 : 0));
                    sub1 = TXT("HALBTON", "SEMITONE");
                } else if (cc == 17u) {
                    big = PLAYMODE[v * 4u / 128u];
                } else if (cc == 18u) {   /* Bit-Reduktion */
                    if (!v)
                        big = TXT("AUS", "OFF");
                    else {
                        uint_text(16u - v * 14u / 127u, n);
                        sub1 = "BIT";
                    }
                } else if (cc == 20u || cc == 21u || cc == 22u) {   /* Ausschnitt in ms des Samples */
                    uint32_t len = eng_sample_ms((uint32_t)sel_track);
                    uint32_t st = len * eng_get(sel_track, 20u) / 128u;
                    uint32_t en = st + (len - st) * eng_get(sel_track, 21u) / 127u;
                    uint32_t x = cc == 20u ? st : cc == 21u ? en - st : st + (en - st) * v / 128u;
                    uint_text(x, s2);
                    text_cat(s2, " MS");
                    sub1 = s2;
                    if (cc == 22u && eng_get(sel_track, 17u) < 64u)
                        sub2 = TXT("(NUR LOOP)", "(LOOP ONLY)");
                } else if (cc == 19u) {   /* Platz und Name */
                    uint_text(v + 1u, n);
                    sub1 = eng_sample_name((uint32_t)sel_track);
                } else if (cc == 10u) {   /* Panorama */
                    if (v == 64u)
                        big = TXT("MITTE", "CENTER");
                    else {
                        n[0] = v < 64u ? 'L' : 'R';
                        uint_text(v < 64u ? 64u - v : v - 64u, n + 1);
                    }
                }
            } else if (cc == 85u) {       /* Notenwert, Art, Millisekunden */
                uint32_t k = eng_dly_kind(v);
                big = eng_dly_name(v);
                sub1 = k == 1u ? TXT("TRIOLE", "TRIPLET") : k == 2u ? TXT("PUNKT.", "DOTTED") : "";
                uint_text(ms, s2);
                text_cat(s2, " MS");
                sub2 = s2;
            } else if (cc == 86u) {
                big = v >= 64u ? TXT("AN", "ON") : TXT("AUS", "OFF");
            } else if (cc == 24u) {       /* Vorverzoegerung in ms */
                uint_text(v * 200u / 127u, s2);
                text_cat(s2, " MS");
                sub1 = s2;
            } else if (cc == 25u) {       /* Hall-Laenge in Sekunden */
                uint32_t ds = (uint32_t)(3.0f * fm_exp2f((float)v * (5.06f / 127.0f)) + 0.5f);
                uint_text(ds / 10u, s2);
                text_cat(s2, TXT(",", "."));
                uint_text(ds % 10u, t);
                text_cat(s2, t);
                text_cat(s2, " S");
                sub1 = s2;
            }
            if (text_w(&FONT_L, big) <= 58)       /* der Wert so gross wie moeglich */
                text_mid(cx, 88, &FONT_L, big, C_HI);
            else
                text_mid(cx, 93, text_w(&FONT_M, big) <= 58 ? &FONT_M : &FONT_B, big, C_HI);
            text_mid(cx, 126, text_w(&FONT_B, sub1) <= 58 ? &FONT_B : &FONT_XS, sub1, C_GRAY);
            text_mid(cx, 146, text_w(&FONT_B, sub2) <= 58 ? &FONT_B : &FONT_XS, sub2, C_GRAY);
        }
        cv_blit(0, 44);
    }
    if (r & (R_PARAM | R_FOOT)) {         /* unten: eine Zeile */
        cv_begin(240, 28, C_BLACK);
        cv_rect(0, 0, 240, 2, C_LINE);
        if (trk == 3) {                   /* Bedingungen: welcher Schritt, wie viele belegt */
            t[0] = 0;
            if (lock_mode()) {
                text_cat(t, TXT("SCHRITT ", "STEP "));
                uint_text((uint32_t)ui.hold + 1u, n);
                text_cat(t, n);
                text_cat(t, "  ");
            } else {
                text_cat(t, TXT("REC + SCHRITT HALTEN  ", "REC + HOLD A STEP  "));
            }
            text_cat(t, "(");
            uint_text(cond_count(), n);
            text_cat(t, n);
            text_cat(t, "/20)");
            text_mid(120, 7, &FONT_S, t, lock_mode() ? C_HI : C_GRAY);
        } else if (trk == 1 && lock_mode()) {   /* Lock-Eingabe: welcher Schritt */
            t[0] = 0;
            text_cat(t, TXT("LOCK SCHRITT ", "LOCK STEP "));
            uint_text((uint32_t)ui.hold + 1u, n);
            text_cat(t, n);
            text_cat(t, "  (");
            uint_text(lock_count(), n);
            text_cat(t, n);
            text_cat(t, "/40)");
            text_mid(120, 7, &FONT_S, t, C_HI);
        } else if (trk == 2 && pg > 0u) {   /* Kompressor: wie viel er gerade wegnimmt */
            uint32_t gr = eng_comp_gr10(), w = gr > 200u ? 200u : gr;
            t[0] = 0;
            text_cat(t, TXT("ABSENK. ", "GAIN RED. "));
            uint_text(gr / 10u, n);
            text_cat(t, n);
            text_cat(t, TXT(",", "."));
            uint_text(gr % 10u, n);
            text_cat(t, n);
            text_cat(t, " DB");
            cv_text(8, 7, &FONT_S, t, C_WHITE);
            cv_rect(150, 13, 82, 6, C_LINE);
            cv_rect(150, 13, (int32_t)(w * 82u / 200u), 6, C_HI);
        } else if (trk == 2) {
            text_mid(120, 7, &FONT_S, TXT("SWING GEHOERT ZUM MUSTER", "SWING IS SAVED PER PATTERN"), C_GRAY);
        } else if (trk) {                 /* die Spur, fuer die das Menue gilt */
            t[0] = 0;
            text_cat(t, TXT("SPUR ", "TRACK "));
            uint_text(sel_track + 1u, n);
            text_cat(t, n);
            text_cat(t, "  ");
            text_cat(t, eng_sample_name(sel_track));
            text_mid(120, 7, &FONT_S, t, C_WHITE);
        } else if (halved && pg == 0u) {
            t[0] = 0;
            text_cat(t, TXT("ZU LANG: HALBIERT", "TOO LONG: HALVED"));
            text_mid(120, 7, &FONT_S, t, C_HI);
        }
        cv_blit(0, 212);
    }
}

static void draw(void)
{
    char t[48], n[12];
    uint32_t i, now = plat_ms(), sel = sel_track;

    uint8_t r = ui.redraw;
    static uint8_t last_layout = 0xFFu;
    uint8_t layout = ui.menu ? (uint8_t)(10u + ui.menu) : ui.view;
    ui.redraw = 0;
    if (layout != last_layout) {          /* andere Ansicht: einmal ganz leeren, dann alles neu */
        last_layout = layout;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        r = R_ALL;
    }
    if (ui.menu != MENU_NONE) {
        draw_menu(r);
        if (ui.btn >> B_EDIT & 1u) {      /* Dark Matter 2.2: tools zolang EDIT vastgehouden wordt */
            cv_begin(240, 20, C_BLACK);
            cv_text(8, 3, &FONT_XS, "W1 UNDO  W3 IDEA  W4 IDEA ALL", C_HI);
            cv_blit(0, 220);
        }
        return;
    }
    /* Kopf */
    if (r & R_HEAD) {
    cv_begin(240, 30, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(8, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        int32_t x;
        t[0] = 0;
        text_cat(t, DM_PAT_NAME[pat_cur]);   /* Dark Matter 2.1: deel + preset op het speelscherm */
        if (dm_auto)
            text_cat(t, " AUTO");
        x = cv_text(8, 6, &FONT_B, t, C_WHITE);
        if (edited)
            cv_text(x + 2, 6, &FONT_B, "*", C_HI);
        if (pat_pending >= 0) {
            t[0] = 0;
            text_cat(t, "> ");
            uint_text((uint32_t)pat_pending + 1u, n);
            text_cat(t, n);
            cv_text(x + 14, 6, &FONT_B, t, C_HI);
        }
    }
    t[0] = 0;
    text_cat(t, "CPU ");
    uint_text(plat_cpu_pct(), n);
    text_cat(t, n);
    text_cat(t, "%  ");
    uint_text(bpm, n);
    text_cat(t, n);
    text_cat(t, " BPM");
    if (live)
        text_cat(t, "  LIVE");
    else if (ui.rec)
        text_cat(t, "  REC");
    if (now >= ui.msg_until)              /* (eine Meldung hat Vorrang) */
        cv_text(232 - text_w(&FONT_XS, t), 10, &FONT_XS, t, running ? C_HI : C_GRAY);
    cv_blit(0, 0);
    }

    if (ui.view == VIEW_SEQ) {
        /* das Raster auf dem ganzen Bildschirm: 8 Spuren x 16 Schritte, in zwei Streifen zu je 4 Spuren */
        uint32_t half, ps = play_step, st;
        if (!(r & R_GRID))
            return;
        for (half = 0; half < 2u; half++) {
            cv_begin(240, 96, C_BLACK);
            for (i = 4u * half; i < 4u * half + 4u; i++) {
                int32_t y = (int32_t)(i - 4u * half) * 24;
                int on = eng_sounding(i);
                uint32_t bits = seq[i], lmask = lock_steps(i), tl = tlen[i] < mlen ? tlen[i] : mlen;   /* (was nie erreicht wird: Strich) */
                uint32_t tps = ps < STEPS ? trk_step(i, ps) : 0xFFu;   /* der laufende Schritt dieser Spur */
                uint32_t cmask = cond_steps(i), rmask = rt_steps(i);
                if (i == sel)
                    cv_rect(0, y + 1, 240, 23, C_LINE);
                uint_text(i + 1u, n);
                if (mute >> i & 1u)               /* stumm: M statt der Nummer */
                    cv_text(2, y + 5, &FONT_S, "M", C_HI);
                else
                    cv_text(3, y + 5, &FONT_S, n, i == sel ? C_WHITE : C_GRAY);
                cv_text(16, y + 5, text_w(&FONT_S, eng_sample_name(i)) <= 66 ? &FONT_S : &FONT_XS, eng_sample_name(i),
                        on ? C_HI : (i == sel ? C_WHITE : C_GRAY));
                for (st = 0; st < STEPS; st++) {
                    int32_t x = 84 + (int32_t)st * 9 + (int32_t)(st / 4u) * 3;
                    uint16_t col = (bits >> st & 1u) ? (st == tps ? C_WHITE : (mute >> i & 1u) ? C_GRAY : C_HI)
                                                     : (st == tps ? C_GRAY : C_DIM);
                    if (st >= tl) {               /* hinter dem Ende der Spur: nur ein Strich */
                        cv_rect(x, y + 19, 7, 2, C_DIM);
                        continue;
                    }
                    cv_rect(x, y + 4, 7, 17, col);
                    if ((lmask >> st & 1u) && (bits >> st & 1u))   /* mit Locks: ein Strich unten */
                        cv_rect(x + 1, y + 16, 5, 3, st == tps ? C_HI : C_BLACK);
                    if ((cmask >> st & 1u) && (bits >> st & 1u))   /* mit Bedingung: ein Punkt oben */
                        cv_rect(x + 2, y + 6, 3, 3, st == tps ? C_HI : C_BLACK);
                    if ((rmask >> st & 1u) && (bits >> st & 1u)) {   /* mit Retrig: zwei Striche in der Mitte */
                        cv_rect(x + 1, y + 10, 5, 1, st == tps ? C_HI : C_BLACK);
                        cv_rect(x + 1, y + 13, 5, 1, st == tps ? C_HI : C_BLACK);
                    }
                }
            }
            cv_blit(0, 36 + (int32_t)half * 96);
        }
        cv_begin(240, 16, C_BLACK);   /* Dark Matter 2.1: wit doet wat hier staat */
        cv_text(8, 2, &FONT_XS, ui.btn >> B_EDIT & 1u ? "W1 UNDO  W3 IDEA  W4 IDEA ALL"
                                : "W1-8 MUTE W9/10 ROUTE EDIT=IDEA", C_GRAY);
        cv_text(232 - text_w(&FONT_XS, "K1 FILTER"), 2, &FONT_XS, "K1 FILTER", C_HI);
        cv_blit(0, 224);
        return;
    }

    /* REGLER: die 8 Pult-Reihen der gewaehlten Spur (oder die Effekte, wenn zuletzt Kanal 9 kam): zwei Spalten zu je
     * 4 Reihen (links Reihe 1-4, rechts 5-8), grosse Raeder, der Name daneben, ohne Zahlen */
    if (!(r & R_PARAM))
        return;
    cv_begin(240, 28, C_BLACK);
    t[0] = 0;
    if (show_fx) {
        text_cat(t, TXT("EFFEKTE KANAL 9", "EFFECTS CHANNEL 9"));
    } else {
        text_cat(t, TXT("SPUR ", "TRACK "));
        uint_text(sel + 1u, n);
        text_cat(t, n);
        text_cat(t, " ");
        text_cat(t, eng_sample_name(sel));
    }
    cv_rect(0, 0, 240, 1, C_LINE);
    text_mid(120, 3, text_w(&FONT_M, t) <= 236 ? &FONT_M : &FONT_S, t, C_WHITE);
    cv_blit(0, 32);
    {
        uint32_t row, c;
        for (row = 0; row < 4u; row++) {
            cv_begin(240, 45, C_BLACK);
            for (c = 0; c < 2u; c++) {
                uint32_t k = row + 4u * c;
                int32_t x0 = (int32_t)c * 120;
                uint32_t v = show_fx ? eng_fx_get(FXROWS[k].cc) : trk_base(sel, ROWS[k].cc);
                float frac = show_fx && FXROWS[k].cc == 85u ? (float)v / (float)(ENG_DLY_N - 1u)
                             : show_fx && FXROWS[k].cc == 86u ? (v >= 64u ? 1.0f : 0.0f) : (float)v / 127.0f;
                knob(x0 + 28, 24, 19, frac);
                cv_text(x0 + 56, 11, &FONT_M, show_fx ? FXROWS[k].name : ROWS[k].name, C_GRAY);
            }
            cv_blit(0, 60 + (int32_t)row * 45);
        }
    }
}

void app_ui_init(void)
{
    ui.hold = -1;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw |= R_ALL;
}

void app_frame(void)
{
    static uint32_t next, last_midi, last_sound, last_step;
    uint32_t now = plat_ms(), snd = 0, i;
    input();
    preview_tick(now);
    ann_tick(now);
    for (i = 0; i < ENG_TRACKS; i++)
        snd |= (uint32_t)eng_sounding(i) << i;
    if (dm_auto && running && play_step == 0u && last_step != 0u && last_step < STEPS) {
        if (++dm_bars >= 8u) {            /* auto-DJ: elke 8 maten volgende route-preset op de maat */
            dm_bars = 0;
            pat_pending = (int32_t)dm_route_next(pat_cur, 1);
        }
    }
    if (play_step != last_step || snd != last_sound) {   /* Lauflicht: nur das Raster */
        last_step = play_step;
        last_sound = snd;
        ui.redraw |= R_GRID;
    }
    {                                     /* Muster gewechselt, vorgemerkt oder veraendert */
        static int32_t last_pat = -2, last_pend = -2;
        static uint8_t last_edit = 2;
        if (pat_cur != last_pat || pat_pending != last_pend || edited != last_edit) {
            last_pat = pat_cur;
            last_pend = pat_pending;
            last_edit = edited;
            ui.redraw |= R_ALL;
        }
    }
    if (midi_count != last_midi) {        /* ein Pult-Wert: Werte, Fuss, Raster (Sample-Namen) */
        last_midi = midi_count;
        ui.redraw |= R_PARAM | R_FOOT | R_HEAD | R_GRID;
    }
    {                                     /* die Sample-Bank gewechselt: alles neu */
        static uint32_t last_bank = 0xFFFFFFFFu;
        if (eng_bank_count() != last_bank) {
            last_bank = eng_bank_count();
            ui.redraw |= R_ALL;
        }
    }
    if (lk_full) {
        lk_full = 0;
        app_say(TXT("LOCKS VOLL", "LOCKS FULL"), "40");
    }
    if (set_dirty_at && (int32_t)(now - set_dirty_at) >= 0) {   /* Einstellungen des Geraets speichern */
        set_dirty_at = 0;
        (void)plat_store_save(OBJ_SETTINGS, &settings, sizeof settings);
    }
    if (ui.menu == MENU_GLO && menu_page() > 0u) {   /* Kompressor-Anzeige: 10-mal je Sekunde */
        static uint32_t next_gr;
        if ((int32_t)(now - next_gr) >= 0) {
            next_gr = now + 100u;
            ui.redraw |= R_FOOT;
        }
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw |= R_ALL;
    }
    if (now >= next) {                    /* CPU-Anzeige */
        next = now + 500u;
        ui.redraw |= R_HEAD;
    }
    if (ui.redraw)
        draw();
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "running"))
        *got = running;
    else if (!strcmp(what, "step"))
        *got = (int)play_step;
    else if (!strncmp(what, "fx", 2))    /* fxN: Effektwert CC N */
        *got = (int)eng_fx_get((uint32_t)atoi(what + 2));
    else if (!strcmp(what, "since"))
        *got = (int)since_step;
    else if (!strcmp(what, "dj"))
        *got = 1;                          /* 2.1: punch-ins altijd aan, geen modus */
    else if (!strcmp(what, "auto"))
        *got = dm_auto;
    else if (!strcmp(what, "idea"))
        *got = idea_var;
    else if (!strcmp(what, "ideavalid"))
        *got = idea_valid;
    else if (!strcmp(what, "djmask"))
        *got = (int)(eng_dj_get() & 0x7FFu);
    else if (!strcmp(what, "djcut"))
        *got = dj_cut;
    else if (!strcmp(what, "live"))
        *got = live;
    else if (!strcmp(what, "rec"))
        *got = ui.rec;
    else if (!strcmp(what, "view"))
        *got = ui.view;
    else if (!strcmp(what, "bank"))
        *got = (int)eng_bank_count();
    else if (!strcmp(what, "menu"))
        *got = ui.menu;
    else if (!strcmp(what, "mute"))
        *got = mute;
    else if (!strcmp(what, "ncond"))
        *got = (int)cond_count();
    else if (!strncmp(what, "tpass", 5))
        *got = tpass[atoi(what + 5) & 7];
    else if (!strcmp(what, "mlen"))
        *got = mlen;
    else if (!strncmp(what, "tlen", 4))
        *got = tlen[atoi(what + 4) & 7];
    else if (!strcmp(what, "nlock"))
        *got = (int)lock_count();
    else if (!strcmp(what, "hold"))
        *got = ui.hold;
    else if (!strcmp(what, "swing"))
        *got = swing;
    else if (!strcmp(what, "master"))
        *got = settings.master;
    else if (!strcmp(what, "clock"))
        *got = settings.clock;
    else if (!strcmp(what, "ss"))
        *got = settings.startstop;
    else if (!strcmp(what, "clkout"))
        *got = (int)clock_out;
    else if (!strncmp(what, "cmp", 3))   /* cmpN: Kompressor-Wert N */
        *got = (int)eng_comp_get((uint32_t)atoi(what + 3));
    else if (!strcmp(what, "gr"))
        *got = (int)eng_comp_gr10();
    else if (!strcmp(what, "page"))
        *got = (int)menu_page();
    else if (!strcmp(what, "pat"))
        *got = (int)pat_cur;
    else if (!strcmp(what, "edited"))
        *got = edited;
    else if (!strcmp(what, "pending"))
        *got = (int)pat_pending;
    else if (!strcmp(what, "extsync"))
        *got = ext_sync;
    else if (!strcmp(what, "bpm"))
        *got = (int)bpm;
    else if (!strncmp(what, "seq", 3))   /* seqT: das Muster der Spur T */
        *got = (int)seq[atoi(what + 3) % ENG_TRACKS];
    else if (!strcmp(what, "lost"))
        *got = (int)(rt_lost + ev_lost);
    else if (!strcmp(what, "sel"))
        *got = (int)sel_track;
    else if (!strncmp(what, "sounding", 8))
        *got = eng_sounding((uint32_t)atoi(what + 8));
    else if (!strncmp(what, "cc", 2))    /* ccT_N: Spur T (0..7), CC N */
        *got = (int)eng_get((uint32_t)atoi(what + 2), (uint32_t)atoi(strchr(what, '_') + 1));
    else
        return 0;
    return 1;
}
#endif
