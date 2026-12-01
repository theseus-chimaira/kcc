/* CCKOPT.C - minimal KPCODED replay driver for the KOPT phase. */

#include "ccsite.h"
#include "cckpcode.h"
#include "ccwideemit-v63a.h"
#include "ccasemit-v63b.h"
#include "ccinitlayout-v64q.h"
#include "ccpackedemit-v63d.h"
#include "cclate-v63h.h"
/* Finalized wire slots are stored in order, never in the KGEN ring. */
#define LATE_AT(b,i) (&(b)[i])
#include "cclate-v63i.h"
#include "cclate-window-v65q.h"
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include "ccswitch-v63p.h"

extern void outinit(void), outdone(int), realcode(PCODE *);
extern void outlab(SYMBOL *), outmidef(SYMBOL *), outmiref(SYMBOL *);
extern void outptr(SYMBOL *, int, INT), outid(char *), outscon(char *, int, int);
extern void outnum(INT), outstr(char *), outnl(void), outpghdr(void);
extern int outflt(int, INT *, int), codeseg(void), dataseg(void), bssseg(void),
    prevseg(int);

char mainname[FNAMESIZE];

static SYMBOL **idtab;
static unsigned int idcap, idused;
static SYMBOL rootsym;
static SYMBOL *globaltail;

/* Mixed-listing input does not exist in KOPT; this satisfies CCOUT's
 * historical optional page-header reference without pulling CCPP in. */
void dmpmlbuf(void) {}

static int
ensure_id(unsigned int id)
{
    SYMBOL **p;
    unsigned int cap, i;

    if (id == 0U || id > 0777777U)
        return -1;
    if (id < idcap && idtab[id] != NULL)
        return 0;
    if (id >= idcap) {
        cap = idcap != 0U ? idcap : 64U;
        while (cap <= id)
            cap *= 2U;
        p = (SYMBOL **)realloc((char *)idtab, cap * sizeof(SYMBOL *));
        if (p == NULL)
            return -1;
        for (i = idcap; i < cap; ++i)
            p[i] = NULL;
        idtab = p;
        idcap = cap;
    }
    if (id > idused) idused = id;
    if (idtab[id] == NULL) {
        idtab[id] = (SYMBOL *)calloc(1, sizeof(SYMBOL));
        if (idtab[id] == NULL)
            return -1;
    }
    return 0;
}

static SYMBOL *
getsym(unsigned INT id)
{
    return id && id <= idused ? idtab[id] : NULL;
}

/* No output instruction or global-declaration list may retain these
** pointers at an external-definition boundary. */
static void
release_symbols_v64s(void)
{
    unsigned int i;
    for (i = 1; i <= idused; ++i) {
        free(idtab[i]);
        idtab[i] = NULL;
    }
    idused = 0;
}

static int
apply_symbol(const INT *w, unsigned int n)
{
    SYMBOL *s;
    SYMBOL *next, *prev, *related;
    unsigned int id;

    if (n < 8U || w[0] <= 0 || w[0] > 0777777U)
        return -1;
    id = (unsigned int)w[0];
    if (ensure_id(id) != 0) return -1;
    s = idtab[id];
    next = s->Snext;
    prev = s->Sprev;
    related = s->Ssym;
    if (kpcode_decode_symbol(w, n, s) != 0) return -1;
    s->Snext = next;
    s->Sprev = prev;
    if (s->Sclass == SC_ISTATIC)
        s->Ssym = related;
    return 0;
}

/* The largest record is a nonlinear switch. Reuse its wire storage
** for the resolved case vector, just as the short-record block reuses
** the same workspace. The case conversion runs toward higher addresses;
** the five-word header provides slack ahead of every unread input. */
union replay_storage_v67b {
    INT words[KPCODE_MAX_RECORD_WORDS];
    struct lablist cases[MAXCASE];
    struct {
        INT words[32];
        PCODE code[KPCODE_MAX_FLUSH_SLOTS];
    } block;
};

/* Validate all case and label operands before producing any output.
** Do not create symbols for unknown references in a malformed record. */
static SYMBOL *
switch_sym_v63p(INT id)
{
    if (id<=0 || (unsigned INT)id>=idcap || !idtab[id] ||
        idtab[id]->Sclass!=SC_ILABEL || !idtab[id]->Sname[0])
        return NULL;
    return idtab[id];
}

static int
replay_switch_v63p(union replay_storage_v67b *storage, unsigned int n)
{
    int i, count, ac, tmp, first;
    INT *w = storage->words;
    struct lablist item;
    SYMBOL *def;

    if (sizeof(item) > 2 * sizeof(INT) || n<SWITCH_HEAD_V63P || w[0]<1 || w[0]>014 ||
        w[1]<1 || w[1]>013 || w[0]==w[1] || w[0]==w[1]+1 ||
        w[2]<1 || w[4]<6 || w[4]>MAXCASE ||
        w[2]>(INT)INT_MAX-w[4] || n!=SWITCH_HEAD_V63P+2*w[4])
        return -1;
    def=switch_sym_v63p(w[3]);
    if (!def) return -1;
    count=(int)w[4];
    ac=(int)w[0]; tmp=(int)w[1]; first=(int)w[2];
    for (i=0;i<count;++i) {
        item.caseval=w[SWITCH_HEAD_V63P+2*i];
        item.label=switch_sym_v63p(w[SWITCH_HEAD_V63P+2*i+1]);
        if (!item.label) return -1;
        memcpy(&storage->cases[i], &item, sizeof(item));
    }
    switch_emit_v63p(ac,tmp,first,def,storage->cases,count);
    return 0;
}

static char *
unpack_string(INT *w, unsigned int n, unsigned int prefix)
{
    char *s = (char *)w;
    unsigned int len, i, j;
    unsigned INT packed;

    /* Character accesses may alias the input words. Read each packed
    ** word before overwriting its storage, and decode forward into the
    ** header/payload space. The terminator fits in the header slack.
    ** No pointer into this workspace survives the synchronous emitter. */
    if (prefix >= n || w[prefix] < 0 ||
        (unsigned INT)w[prefix] > 4U * (n - prefix - 1U))
        return NULL;
    len = (unsigned int)w[prefix];
    if (n != prefix + 1U + (len + 3U)/4U)
        return NULL;
    for (i = 0; i < len; i += 4U) {
        packed = (unsigned INT)w[prefix + 1U + i/4U];
        for (j = 0; j < 4U && i + j < len; ++j)
            s[i+j] = (char)((packed >> (24 - 8*j)) & 0377U);
    }
    s[len] = '\0';
    return s;
}

static void
set_header_state(const struct kpcode_header *h)
{
    INT f;

    tgcpu = (int)h->target_cpu;
    tgarch = (int)h->target_arch;
    asmdialect = (int)h->asm_dialect;
    f = h->target_flags;
    tgmachuse.mapdbl = (int)(f & KPCODE_TF_MAPDBL_MASK) - 1;
    tgmachuse.dmovx = (f & KPCODE_TF_DMOVX) != 0;
    tgmachuse.adjsp = (f & KPCODE_TF_ADJSP) != 0;
    tgmachuse.adjbp = (f & KPCODE_TF_ADJBP) != 0;
    tgmachuse.fltr = (f & KPCODE_TF_FLTR) != 0;
    tgmachuse.fpimm = (f & KPCODE_TF_FPIMM) != 0;
    tgits = (f & KPCODE_TF_ITS) != 0;
    optobj = (h->compile_flags & KPCODE_CF_OPTOBJ) != 0;
    delete = (h->compile_flags & KPCODE_CF_DELETE) != 0;
    longidents = (h->compile_flags & KPCODE_CF_LONGIDENTS) != 0;
}

static int
replay(FILE *fp)
{
    struct kpcode_header h;
    /* KPCODE_MAX_RECORD_WORDS includes the largest switch.  Do not place this fixed streaming
     * buffer on the small native process stack: KOPT is non-reentrant and
     * processes only one record at a time. */
    /* A finalized block needs only short PCODE/symbol records. Reuse
    ** the ordinary large record buffer for that block's storage. */
    static union replay_storage_v67b storage;
    INT *w;
    unsigned int capacity;
    unsigned int kind, n;
    char *s;
    SYMBOL *sym;
    PCODE p;
    int count = 0, active = 0, i;

    if (kpcode_read_header(fp, &h) != 0)
        return -1;
    set_header_state(&h);
    memset((char *)&rootsym, 0, sizeof(rootsym));
    symbol = &rootsym;
    globaltail = &rootsym;

    for (;;) {
        w = active ? storage.block.words : storage.words;
        capacity = active ? sizeof(storage.block.words)/sizeof(INT)
            : KPCODE_MAX_RECORD_WORDS;
        if (kpcode_read_record(fp, &kind, w, capacity, &n) != 0)
            return -1;
        /* Only symbol metadata and instructions may occur within a
        ** finalized block; labels, text and fixed expansions are barriers. */
        if (active && kind != KPCODE_REC_PCODE &&
            kind != KPCODE_REC_SYMBOL && kind != KPCODE_REC_SYMBOL_LINK &&
            kind != KPCODE_REC_FLUSH_END)
            return -1;
        switch (kind) {
        case KPCODE_REC_STREAM_BEGIN_V65L:
            if (n || active || !optobj) return -1;
            active = 2;
            count = 0;
            break;
        case KPCODE_REC_FLUSH_BEGIN:
            if (n || active || !optobj) return -1;
            active = 1;
            count = 0;
            break;
        case KPCODE_REC_FLUSH_END:
            if (n || !active) return -1;
            late_block_v63i(storage.block.code, 0, count, LATE_ALL_LIVE_V63I);
            for (i = 0; i < count; ++i)
                realcode(&storage.block.code[i]);
            active = 0;
            break;
        case KPCODE_REC_MODULE_BEGIN:
            if (n < 2U) return -1;
            debcsi = (int)w[0];
            s = unpack_string(w, n, 1);
            if (s == NULL || strlen(s) >= FNAMESIZE) return -1;
            strcpy(inpfname, s);
            outinit();
            break;
        case KPCODE_REC_SYMBOL:
            if (apply_symbol(w, n) != 0) return -1;
            break;
        case KPCODE_REC_SYMBOL_LINK:
            if (n != 2U || w[0] <= 0 || w[1] <= 0) return -1;
            sym = getsym((unsigned INT)w[0]);
            if (sym == NULL) return -1;
            sym->Ssym = getsym((unsigned INT)w[1]);
            if (sym->Ssym == NULL) return -1;
            break;
        case KPCODE_REC_SYMSCOPE_V64S:
            if (n || globaltail != &rootsym ||
                init_depth_v64q || init_width_v64q)
                return -1;
            release_symbols_v64s();
            init_loc_v64q = 0;
            break;
        case KPCODE_REC_GLOBAL_SYMBOL:
            if (n != 1U || w[0] <= 0) return -1;
            sym = getsym((unsigned INT)w[0]);
            if (sym == NULL) return -1;
            if (sym->Sprev == NULL && sym != symbol) {
                sym->Sprev = globaltail;
                globaltail->Snext = sym;
                globaltail = sym;
            }
            break;
        case KPCODE_REC_PCODE:
            if (n != KPCODE_PCODE_WORDS) return -1;
            sym = w[KPCODE_PCODE_SYMID] != 0
                ? getsym((unsigned INT)w[KPCODE_PCODE_SYMID]) : NULL;
            if (w[KPCODE_PCODE_SYMID] != 0 && sym == NULL) return -1;
            if (kpcode_decode_pcode(w, n, &p, sym) != 0) return -1;
            if (active) {
                if (count >= KPCODE_MAX_FLUSH_SLOTS) {
                    if (active != 2) return -1;
                    count = late_capacity_v65q(storage.block.code, count);
                }
                storage.block.code[count++] = p;
            } else realcode(&p);
            break;
        case KPCODE_REC_SWITCH_V63P:
            if (replay_switch_v63p(&storage,n)!=0) return -1;
            break;
        case KPCODE_REC_PACKED_V63D:
            if (n != PACKED_RECORD_WORDS_V63D || packed_emit_v63d(w) != 0)
                return -1;
            break;
        case KPCODE_REC_INIT_V63C:
            if (n != 3 + KPCODE_INT_CHUNKS ||
                w[0] < 1 || w[0] > INIT_LAYOUT_SCALAR_V64W ||
                w[1] || w[2] < 0 || w[2] > 0777777L*TGSIZ_WORD)
                return -1;
            for (i = 3; i < 3 + KPCODE_INT_CHUNKS; ++i)
                if (w[i] < 0 || w[i] > 0777777) return -1;
            if (init_layout_v64q((int)w[0], 0, (int)w[2],
                    kpcode_unpack_int(w+3)) != 0)
                return -1;
            break;
        case KPCODE_REC_INITDIFF_V63C:
            if ((n != 3U && n != 4U && n != 5U) || w[0] <= 0 || w[1] <= 0)
                return -1;
            {
                SYMBOL *left = getsym((unsigned INT)w[0]);
                SYMBOL *right = getsym((unsigned INT)w[1]);
                if (!left || !right) return -1;
                if (n == 3U) {
                    if (w[2] < 0 || w[2] > TGSIZ_LONGLONG ||
                        init_diff_v63c(left, right, (int)w[2]) != 0)
                        return -1;
                } else if (n == 4U) {
                    if (w[2]<1 || w[2]>TGSIZ_WORD || w[3]<0 || w[3]>3 ||
                        init_scalar_diff_v64w(left,right,(int)w[2],(int)w[3])!=0)
                        return -1;
                } else if (w[2] ||
                           w[3] < 1 || w[3] > TGSIZ_WORD || w[4] ||
                           init_run_v64q((int)w[3], 0, left, right) != 0)
                    return -1;
            }
            break;
        case KPCODE_REC_ASM_V63B:
            if (!n || (h.version < 33 &&
                (w[0] == ASM_POWER2_V67A || w[0] == ASM_STORE_PAIR_V67A)) ||
                asm_emit_v63b(w, n) != 0) return -1;
            break;
        case KPCODE_REC_WIDE_V63A:
            if (n != WIDE_WORDS_V63A || wide_emit_v63a(w) != 0)
                return -1;
            break;
        case KPCODE_REC_OUTLAB:
            if (n != 1U || (sym = getsym((unsigned INT)w[0])) == NULL) return -1;
            outlab(sym);
            break;
        case KPCODE_REC_OUTMIDEF:
            if (n != 1U || (sym = getsym((unsigned INT)w[0])) == NULL) return -1;
            outmidef(sym);
            break;
        case KPCODE_REC_OUTMIREF:
            if (n != 1U || (sym = getsym((unsigned INT)w[0])) == NULL) return -1;
            outmiref(sym);
            break;
        case KPCODE_REC_WORD36_V65H:
            if (n != 2U || w[0] <= 0 ||
                (sym = getsym((unsigned INT)w[0])) == NULL ||
                init_word36_v65h(sym,w[1]) != 0)
                return -1;
            break;
        case KPCODE_REC_OUTPTR:
            if (n != 3U) return -1;
            sym = w[0] != 0 ? getsym((unsigned INT)w[0]) : NULL;
            if (w[0] != 0 && sym == NULL) return -1;
            if (w[1]<0 || w[1]>TGSIZ_WORD ||
                init_pointer_v64w(sym,(int)w[1],w[2])!=0)
                return -1;
            break;
        case KPCODE_REC_OUTID:
        case KPCODE_REC_TEXT:
            s = unpack_string(w, n, 0);
            if (s == NULL) return -1;
            if (kind == KPCODE_REC_OUTID) outid(s); else outstr(s);
            break;
        case KPCODE_REC_OUTSCON:
            {
                int len, bits;
                if (n < 3U || w[0] != w[2] || w[1] < 1 ||
                    w[1] > TGSIZ_WORD) return -1;
                len = (int)w[0]; bits = (int)w[1];
                s = unpack_string(w, n, 2);
                if (s == NULL) return -1;
                outscon(s, len, bits);
            }
            break;
        case KPCODE_REC_OUTNUM:
            if (n != KPCODE_INT_CHUNKS) return -1;
            outnum(kpcode_unpack_int(w));
            break;
        case KPCODE_REC_OUTFLT:
            if (n != 4U) return -1;
            {
                INT fw[2]; fw[0] = w[2]; fw[1] = w[3];
                outflt((int)w[0], fw, (int)w[1]);
            }
            break;
        case KPCODE_REC_OUTNL: outnl(); break;
        case KPCODE_REC_OUTPGHDR: outpghdr(); break;
        case KPCODE_REC_SEGMENT:
            if (n != 2U) return -1;
            switch ((int)w[0]) {
            case KPCODE_SEG_CODE: codeseg(); break;
            case KPCODE_SEG_DATA: dataseg(); break;
            case KPCODE_SEG_BSS: bssseg(); break;
            case KPCODE_SEG_PREV: prevseg((int)w[1]); break;
            default: return -1;
            }
            break;
        case KPCODE_REC_MODULE_END:
            if (n != 1U || init_layout_done_v64q() != 0) return -1;
            outdone((int)w[0]);
            return 0;
        default:
            return -1;
        }
    }
    return -1;
}

#if HOST_DAIMOS
extern void daimos_unlink_path(char *);
#endif

int
main(int argc, char **argv)
{
    FILE *infile;
    char *inname = NULL, *outname = NULL;
    int i, rc;
#if HOST_DAIMOS
    int delete_input = 0;
#endif

    for (i = 1; i < argc; ++i) {
#if HOST_DAIMOS
        if (!strcmp(argv[i], "-D"))
            delete_input = 1;
        else
#endif
        if (!strcmp(argv[i], "-o") && i + 1 < argc)
            outname = argv[++i];
        else if (!strncmp(argv[i], "-R=", 3))
            outname = argv[i] + 3;
        else if (inname == NULL)
            inname = argv[i];
        else {
            fprintf(stderr, "usage: kopt input.kp2 -R=output.s\n");
            return 2;
        }
    }
    if (inname == NULL || outname == NULL) {
        fprintf(stderr, "usage: kopt input.kp2 -R=output.s\n");
        return 2;
    }
    infile = fopen(inname, "rb");
    if (infile == NULL) {
        fprintf(stderr, "kopt: cannot open %s\n", inname);
        return 1;
    }
    out = fopen(outname, "w");
    if (out == NULL) {
        fclose(infile);
#if HOST_DAIMOS
        if (delete_input)
            daimos_unlink_path(inname);
#endif
        fprintf(stderr, "kopt: cannot create %s\n", outname);
        return 1;
    }
    outmsgs = stderr;
    rc = replay(infile);
    if (init_layout_done_v64q() != 0) rc = -1;
    release_symbols_v64s();
    free(idtab);
    fclose(infile);
    fclose(out);
#if HOST_DAIMOS
    if (delete_input)
        daimos_unlink_path(inname);
#endif
    return rc == 0 ? 0 : 1;
}
