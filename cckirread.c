/* CCKIRREAD.C - KIR9 typed graph reader. */

#include "cckir.h"
#include "ccucnid-v66t.h"
#include "ccvla.h"
#define FNSUM_CONSTANTS_ONLY_V63Q
#include "ccfnsummary-v63q.h"
#include <stdlib.h>
#include <string.h>

/* Keep only unresolved type/symbol edges. Integer values are decoded
** once, rather than retaining their four wire chunks. */
struct tref { INT v0; unsigned v1; char v0kind, v1kind; };
struct sref {
    SYMBOL *sym;
    INT val;
    unsigned type, next, tag;
    char valkind, tagkind;
};
static TYPE **last_types; static unsigned last_nt;
static SYMBOL **module_syms; static unsigned module_ns, module_cs;
static SYMBOL **local_syms; static unsigned local_ns;
/* Imported nodes share one graph-owned arena. Index zero is reserved
** for null; all other node addresses are stable until clear_graph(). */
static NODE *last_nodes; static unsigned last_nn;
static int last_mainf;
/* IDs of definitions classified as inline-only by the final parser
** trailer. Keep only the IDs, not graphs or another symbol table. */
static unsigned *inline_ids_v66m;
static unsigned inline_count_v66m, inline_cap_v66m;
static int inline_protocol_v66m;
static int long_protocol_v66n;

static SYMBOL root_symbol;
extern void kir_backend_root_v62c(SYMBOL *);
extern void kir_backend_release_v62c(SYMBOL *);

extern int labmax(void);
extern void labset(int), labrename(SYMBOL *, unsigned int);

static int get36(FILE *, INT *);
static int readrec(FILE *, unsigned *, INT *, unsigned *);
static INT unpackint(const INT *);
static void clear_graph(void);
static void clear_module(void);
static int nodelinks(int);
static SYMBOL *getsymid(unsigned);
static SYMBOL *ensuresym(unsigned);

/* Builtin types are shared with the generator's type table.  In
** particular, synthesized arithmetic must see the same int type as
** the input graph.  Qualified and noncanonical types remain owned
** by the graph.
*/
static int
builtin_type(TYPE *t)
{
    return t && t->Tspec < TS_MAX && typeptr[t->Tspec] == t;
}

static int
nodelinks(int op)
{
    switch (op) {
    case Q_IDENT: case N_VLA: case N_VLARST:
    case N_ICONST: case N_PCONST: case N_ECONST:
    case N_FCONST: case N_SCONST: case N_VCONST:
        return 0;
    default:
        return 1;
    }
}

static NODE *
getnodeid(unsigned INT id)
{
    return id && id <= last_nn ? &last_nodes[id-1] : NULL;
}

#if KCC_PHASE_GEN
/* Reserve the imported prefix while nodeinit resets the synthesis pool.
** Larger graphs remain heap-owned, with the whole static pool available. */
unsigned
kir_static_nodes_v67c(void)
{
    return last_nodes == nodes ? last_nn : 0;
}
#endif

/* Diagnostics are infrequent. Equality tests avoid subtraction of
** pointers into unrelated node pools, and never inspect an alien node. */
int
kir_nodeidx_v64u(NODE *p)
{
    unsigned i;
    for (i = 0; i < last_nn; ++i)
        if (p == &last_nodes[i]) return (int)i+1;
    return -1;
}

static int
get36(FILE *fp, INT *v)
{
    int c, i;
    unsigned INT u;

    /* Only the low four bits of the first octet belong to the word. */
    c = getc(fp);
    if (c == EOF) return -1;
    u = (unsigned INT)(c & 017);
    for (i = 0; i < 4; ++i) {
        c = getc(fp);
        if (c == EOF) return -1;
        u = (u << 8) | (unsigned INT)(c & 0377);
    }
    *v = (INT)u;
    return 0;
}

static int
readhead(FILE *fp, unsigned *kind, unsigned *np)
{
    INT k,n;
    if (get36(fp,&k) || get36(fp,&n) || k<=0 ||
        k>KIR_REC_VLA_OBJECT || n<0 || n>KIR_MAX_RECORD_WORDS)
        return -1;
    *kind=(unsigned)k; *np=(unsigned)n;
    return 0;
}

static int
readbody(FILE *fp, INT *w, unsigned n)
{
    unsigned i;
    if (n>KIR_FIXED_WORDS) return -1;
    for (i=0;i<n;++i)
        if (get36(fp,&w[i])) return -1;
    return 0;
}

static int
readrec(FILE *fp, unsigned *kind, INT *w, unsigned *np)
{
    return readhead(fp,kind,np) || readbody(fp,w,*np) ? -1 : 0;
}

static INT
unpackint(const INT *s)
{
    unsigned INT u=0; int i;
    for(i=KIR_INT_CHUNKS-1;i>=0;--i) u=(u<<18)|((unsigned INT)s[i]&0777777U);
    return (INT)u;
}

static SYMBOL *
getsymid(unsigned id)
{
    unsigned idx;
    if (id == 0U)
        return NULL;
    if (((unsigned INT)id & KIR_LOCAL_ID_FLAG) != 0) {
        idx = (unsigned)((unsigned INT)id & KIR_LOCAL_ID_MASK);
        return idx <= local_ns ? local_syms[idx] : NULL;
    }
    return id <= module_ns ? module_syms[id] : NULL;
}

static SYMBOL *
ensuresym(unsigned id)
{
    unsigned idx, nc;
    SYMBOL **nv;
    SYMBOL *s;

    if (id == 0U)
        return NULL;
    if (((unsigned INT)id & KIR_LOCAL_ID_FLAG) != 0) {
        idx = (unsigned)((unsigned INT)id & KIR_LOCAL_ID_MASK);
        if (idx == 0U || idx > local_ns)
            return NULL;
        if (local_syms[idx] == NULL)
            local_syms[idx] = (SYMBOL *)calloc(1, sizeof(SYMBOL));
        return local_syms[idx];
    }
    if (id > module_cs) {
        nc = module_cs ? module_cs : 64U;
        while (nc < id) nc *= 2U;
        nv = (SYMBOL **)realloc(module_syms, (nc + 1U) * sizeof(SYMBOL *));
        if (nv == NULL) return NULL;
        memset(nv + module_cs + 1U, 0,
            (nc - module_cs) * sizeof(SYMBOL *));
        module_syms = nv;
        module_cs = nc;
    }
    if (id > module_ns) module_ns = id;
    s = module_syms[id];
    if (s == NULL) {
        s = (SYMBOL *)calloc(1, sizeof(SYMBOL));
        if (s == NULL) return NULL;
        module_syms[id] = s;
    }
    return s;
}

static int ucn_protocol_v66t;

static int
read_preamble_v66m(FILE *fp)
{
    char m[KIR_MAGIC_BYTES]; INT v;
    if (fread(m,1,KIR_MAGIC_BYTES,fp)!=KIR_MAGIC_BYTES || get36(fp,&v))
        return -1;
    long_protocol_v66n = 0;
    ucn_protocol_v66t = 0;
    if (!memcmp(m,KIR_MAGIC,KIR_MAGIC_BYTES) && v==KIR_VERSION) return 0;
    if (!memcmp(m,KIR_INLINE_MAGIC_V66M,KIR_MAGIC_BYTES) &&
        v==KIR_INLINE_VERSION_V66M) return 1;
    long_protocol_v66n = 1;
    if (!memcmp(m,KIR_LONG_MAGIC_V66N,KIR_MAGIC_BYTES) &&
        v==KIR_UCN_VERSION_V66T) { ucn_protocol_v66t=1; return 0; }
    if (!memcmp(m,KIR_LONG_INLINE_MAGIC_V66N,KIR_MAGIC_BYTES) &&
        v==KIR_UCN_INLINE_VERSION_V66T) { ucn_protocol_v66t=1; return 1; }
    if (!memcmp(m,KIR_LONG_MAGIC_V66N,KIR_MAGIC_BYTES) &&
        v==KIR_LONG_VERSION_V66N) return 0;
    if (!memcmp(m,KIR_LONG_INLINE_MAGIC_V66N,KIR_MAGIC_BYTES) &&
        v==KIR_LONG_INLINE_VERSION_V66N) return 1;
    return -1;
}

/* Short records retain their historical width. Extended records are
** legal only in the new protocol. Verify the size before reading fields. */
static int
kir_name_size_v66n(unsigned n, unsigned fixed)
{
    if (n == fixed + KIR_SHORT_NAME_V66N) return KIR_SHORT_NAME_V66N;
    if (long_protocol_v66n && n == fixed + IDENTSIZE) return IDENTSIZE;
    return 0;
}

static int
kir_read_name_v66n(SYMBOL *s, const INT *w, unsigned width)
{
    unsigned i;
    /* Old writers may leave padding beyond the first NUL. Ignore it,
    ** but never convert an unterminated record into a different name. */
    for (i = 0; i < width && w[i]; ++i)
        s->Sname[i] = (char)w[i];
    if (i == width) return -1;
    while (i < IDENTSIZE) s->Sname[i++] = '\0';
    if (!ucn_protocol_v66t && UCN_NAME_V66T(s->Sname)) return -1;
    return 0;
}

int
kir_read_header(FILE *fp)
{
    clear_module();
    inline_protocol_v66m = read_preamble_v66m(fp);
    if (inline_protocol_v66m < 0) return -1;
    memset(&root_symbol, 0, sizeof(root_symbol));
    kir_backend_root_v62c(&root_symbol);
    return 0;
}

#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
/* The parser already records final classes/flags at module end. Read
** record boundaries without materializing graphs, then reopen the stream.
** Native bootstrap inputs are read-only and need not support fseek. The
** ordinary generation pass still fully validates every graph. */
int
kir_prepare_inline_v66m(FILE **fp, char *name)
{
    unsigned kind, n, i, id, cap, *ids;
    int trailer = 0;
    INT w[KIR_FIXED_WORDS], ignored;
    if (kir_read_header(*fp)) return -1;
    if (!inline_protocol_v66m) return 0;
    for (;;) {
        if (readhead(*fp, &kind, &n)) return -1;
        if (kind == KIR_REC_GLOBAL) {
            trailer = 1;
            if (!kir_name_size_v66n(n,12U) || readbody(*fp, w, n)) return -1;
            if (w[1] != SC_EXTREF ||
                (unpackint(w+2) & (SF_INLINE | SF_INLINE_ONLY_V66M)) !=
                (SF_INLINE | SF_INLINE_ONLY_V66M)) continue;
            if (w[0] <= 0 || (unsigned INT)w[0] >= KIR_LOCAL_ID_FLAG)
                return -1;
            id = (unsigned)w[0];
            if (inline_count_v66m == inline_cap_v66m) {
                cap = inline_cap_v66m ? inline_cap_v66m * 2U : 8U;
                ids = (unsigned *)realloc(inline_ids_v66m,
                                          cap * sizeof(*ids));
                if (!ids) return -1;
                inline_ids_v66m = ids;
                inline_cap_v66m = cap;
            }
            inline_ids_v66m[inline_count_v66m++] = id;
        } else if (kind == KIR_REC_MODULE_END) {
            if (n != 1 || get36(*fp, &ignored)) return -1;
            break;
        } else {
            if (trailer) return -1; /* No graph after final declarations. */
            for (i = 0; i < n; ++i)
                if (get36(*fp, &ignored)) return -1;
        }
    }
    if (fclose(*fp) == EOF) { *fp = NULL; return -1; }
    *fp = fopen(name, "rb");
    return !*fp || read_preamble_v66m(*fp) != 1 ? -1 : 0;
}

#endif

int
kir_has_inline_v66m(void)
{
    return inline_count_v66m != 0;
}

static int
kir_omit_inline_v66m(unsigned id)
{
    unsigned i;
    for (i = 0; i < inline_count_v66m; ++i)
        if (inline_ids_v66m[i] == id) return 1;
    return 0;
}

static int
readgraph(FILE *fp, INT *head, unsigned hn, NODE **root, INT *record)
{
    unsigned rootid,nt,ns,nn,curfnid,i,kind,n;
    int parse_start, parse_end, backend_start;
    INT header[KIR_EXT_WORDS];
    INT *w = record;
    struct tref *tr=NULL; struct sref *sr=NULL;
    unsigned nvo=0;
    if (hn!=KIR_EXT_WORDS ||
        (head[KIR_EXT_FNSUMMARY_V63Q] & ~(INT)FNSUM_MASK_V63Q))
        return -1;
    /* Preserve only the graph header before the next fixed record
    ** overwrites the caller's buffer. String records stream directly
    ** into their graph-owned destination. */
    memcpy(header, head, sizeof(header));
    head = header;
    if ((unsigned INT)head[KIR_EXT_ROOT]>0777777U ||
        (unsigned INT)head[KIR_EXT_NTYPE]>0777777U ||
        (unsigned INT)head[KIR_EXT_NSYM]>0777777U ||
        (unsigned INT)head[KIR_EXT_NNODE]>0777777U) return -1;
    rootid=(unsigned)head[KIR_EXT_ROOT]; nt=(unsigned)head[KIR_EXT_NTYPE];
    ns=(unsigned)head[KIR_EXT_NSYM]; nn=(unsigned)head[KIR_EXT_NNODE];
    curfnid=(unsigned)head[KIR_EXT_CURFN];
    parse_start=(int)head[KIR_EXT_PARSELAB_START];
    parse_end=(int)head[KIR_EXT_PARSELAB_END];
    if (parse_end < parse_start || rootid > nn) return -1;
    backend_start=labmax();
    clear_graph();
    /* Keep the two unresolved-edge vectors adjacent. Resolve and free
    ** them before allocating the (often much larger) node arena. */
    last_types=(TYPE**)calloc(nt+1,sizeof(TYPE*));
    local_syms=(SYMBOL**)calloc(ns+1,sizeof(SYMBOL*));
    tr=(struct tref*)calloc(nt+1,sizeof(*tr));
    sr=(struct sref*)calloc(ns,sizeof(*sr));
    if(!last_types||!tr||!local_syms||(ns&&!sr)) goto bad;
    last_nt=nt; local_ns=ns;
    if ((unsigned INT)head[KIR_EXT_NNODE] != nn ||
        nn > ((size_t)-1)/sizeof(NODE)) goto bad;
    for(i=1;i<=nt;++i){ unsigned id,j=0; TYPE*t;
        if(readrec(fp,&kind,w,&n)||kind!=KIR_REC_TYPE||n<14) goto bad;
        id=(unsigned)w[j++]; if(id==0||id>nt||last_types[id]) goto bad;
        t=(TYPE*)calloc(1,sizeof(TYPE)); if(!t) goto bad; last_types[id]=t;
        t->Tspec=(unsigned char)w[j++]; t->Tbytes=(unsigned short)w[j++]; t->Tflag=unpackint(&w[j]); j+=KIR_INT_CHUNKS;
        tr[id].v0kind=(char)w[j++]; tr[id].v0=tr[id].v0kind?w[j]:unpackint(&w[j]); j+=KIR_INT_CHUNKS;
        tr[id].v1kind=(char)w[j++]; tr[id].v1=(unsigned)w[j++];
        if (t->Tspec < TS_MAX && !tr[id].v0kind &&
            tr[id].v1kind == 1 && !tr[id].v1) {
            TYPE *base = typeptr[t->Tspec];
            if (base && base->Tspec == t->Tspec &&
                base->Tflag == t->Tflag && base->Tbytes == t->Tbytes &&
                base->Tsize == (unsigned INT)tr[id].v0 &&
                !base->Tsubt) {
                last_types[id] = base;
                free(t);
            }
        }

    }
    for(i=0;i<ns;++i){ unsigned id,j=0,width; SYMBOL*s; INT refs;
        if(readrec(fp,&kind,w,&n)||kind!=KIR_REC_SYMBOL||
            !(width=kir_name_size_v66n(n,22U))) goto bad;
        id=(unsigned)w[j++]; if(id==0) goto bad;
        s=ensuresym(id); if(!s) goto bad;
        sr[i].sym=s;
        s->Sreg=(char)w[j++]; s->Sclass=(char)w[j++]; s->Sflags=unpackint(&w[j]) | (s->Sflags & SF_ASMREF); j+=KIR_INT_CHUNKS;
        if (kir_read_name_v66n(s,w+j,width)) goto bad;
        j+=width;
        sr[i].valkind=(char)w[j++];
        sr[i].val=sr[i].valkind?w[j]:unpackint(&w[j]); j+=KIR_INT_CHUNKS;
        sr[i].type=(unsigned)w[j++]; sr[i].next=(unsigned)w[j++]; sr[i].tagkind=(char)w[j++]; sr[i].tag=(unsigned)w[j++];
        refs=unpackint(&w[j]); j+=KIR_INT_CHUNKS;
        if (((unsigned INT)id & KIR_LOCAL_ID_FLAG) != 0) s->Srefs=(int)refs;
        else s->Srefs += (int)refs;
        s->Sinit=(char)w[j++]; s->Sused=(char)w[j++];
    }
    for(i=1;i<=nt;++i){ TYPE*t=last_types[i]; if(builtin_type(t)) continue; if(tr[i].v0kind)t->t_v0.t_subt=(unsigned)tr[i].v0<=nt?last_types[(unsigned)tr[i].v0]:NULL; else t->Tsize=(unsigned INT)tr[i].v0; if(tr[i].v1kind==2)t->Tsmtag=getsymid(tr[i].v1); else t->Tsubt=tr[i].v1<=nt?last_types[tr[i].v1]:NULL; }
    for(i=0;i<ns;++i){ SYMBOL*s=sr[i].sym; s->Stype=sr[i].type<=nt?last_types[sr[i].type]:NULL; s->Ssmnext=getsymid(sr[i].next); if(sr[i].valkind)s->Ssym=getsymid((unsigned)sr[i].val); else s->Svalue=sr[i].val; if(sr[i].tagkind==1)s->Ssmtag=getsymid(sr[i].tag); else if(sr[i].tagkind==2)s->Shproto=sr[i].tag<=nt?last_types[sr[i].tag]:NULL; }
    for(i=0;i<ns;++i) {
        SYMBOL *s=sr[i].sym;
        if(s != NULL && s->Sclass == SC_ILABEL && s->Sname[0] == '$') {
            unsigned old=0, j=1;
            while(s->Sname[j]>='0' && s->Sname[j]<='9') {
                old=old*10U+(unsigned)(s->Sname[j]-'0'); ++j;
            }
            if(s->Sname[j]=='\0' && old>(unsigned)parse_start && old<=(unsigned)parse_end)
                labrename(s,(unsigned)backend_start+(old-(unsigned)parse_start));
        }
    }
    labset(backend_start + (parse_end - parse_start));
    /* All type and symbol edges are independent of node addresses.
    ** Retire their scratch arrays before allocating the node arena. */
    free(tr); tr=NULL;
    free(sr); sr=NULL;
#if KCC_PHASE_GEN
    if (nn && nn <= MAXNODE) {
        last_nodes = nodes;
        memset(nodes, 0, nn * sizeof(NODE));
    } else
#endif
        last_nodes=nn ? (NODE*)calloc(nn,sizeof(NODE)) : NULL;
    if (nn&&!last_nodes) goto bad;
    last_nn=nn;
    for (i=1; i<=nn; ++i) {
        NODE *p;
        unsigned j=0;
        unsigned INT id, type, left, right;
        int mode, extra;
        INT *v0;

        if (readrec(fp,&kind,w,&n)
          || kind!=KIR_REC_NODE || n<17) goto bad;
        id=(unsigned INT)w[j++];
        p=getnodeid(id);
        if (!p || p->Nop) goto bad;
        type=(unsigned INT)w[j++];
        if (type>nt) goto bad;
        p->Ntype=last_types[type];
        p->Nflag=(int)unpackint(&w[j]); j+=KIR_INT_CHUNKS;
        if (w[j]<=0 || w[j]>=NTOKDEFS) goto bad;
        p->Nop=(unsigned char)w[j++];
        if ((p->Nflag & NF_FOR_ENTRY_V64H) && p->Nop!=Q_FOR) goto bad;
        if ((p->Nflag & NF_INSTRUMENT_V66F) && p->Nop != N_FUNCTION)
            goto bad;
        if ((p->Nflag & NF_NORETURN_V65V) && p->Nop != N_FNCALL)
            goto bad;
        if (p->Nflag & NF_END_V64I) {
            switch (p->Nop) {
            case Q_RETURN: case Q_GOTO: case Q_BREAK: case Q_CONTINUE:
            case Q_IF: break;
            case N_FNCALL:
                if (!(p->Nflag & NF_NORETURN_V65V)) goto bad;
                break;
            default: goto bad;
            }
        }
        if (p->Nflag & NF_LABEL_V64I) {
            switch (p->Nop) {
            case Q_CASE: case N_LABEL: case Q_DEFAULT: case N_STATEMENT:
            case Q_IF: case Q_DO: case Q_FOR: case Q_SWITCH: case Q_WHILE:
                break;
            default: goto bad;
            }
        }
        p->Nreg=(char)w[j++]; p->sfline=(short)w[j++];
        left=(unsigned INT)w[j++]; right=(unsigned INT)w[j++];
        mode=(int)w[j++]; v0=&w[j]; j+=KIR_INT_CHUNKS;
        extra=(int)w[j++];
        if (nodelinks(p->Nop)) {
            if (left>nn || right>nn) goto bad;
            p->Nleft=getnodeid(left);
            p->Nright=getnodeid(right);
        }
        if (p->Nop==N_ICONST || p->Nop==N_PCONST || p->Nop==N_ECONST) {
            if (mode || extra || n!=j+2*KIR_INT_CHUNKS) goto bad;
            p->Niconst=unpackint(&w[j]); j+=KIR_INT_CHUNKS;
            p->n_var1.n_int=unpackint(&w[j]);
        } else if (p->Nop==N_FCONST) {
            if (mode || extra!=2 || n!=j+2) goto bad;
            p->Nfpwords[0]=w[j++]; p->Nfpwords[1]=w[j++];
        } else if (p->Nop==N_SCONST) {
            if (mode || n!=j || extra<=0 ||
                (unsigned)extra > (unsigned)-1 / STRLIT_STRIDE(p->Nflag))
                goto bad;
            p->Nsclen=extra;
            p->Nsconst=(char*)calloc((unsigned)extra * STRLIT_STRIDE(p->Nflag),1);
            if (!p->Nsconst) goto bad;
        } else {
            if (extra || n!=j) goto bad;
            switch (mode) {
            case 0: break;
            case 1: p->n_var0.n_int=unpackint(v0); break;
            case 2:
                p->n_var0.n_sym=getsymid((unsigned)v0[0]);
                if (v0[0] && !p->n_var0.n_sym) goto bad;
                break;
            case 3:
                if ((unsigned INT)v0[0]>nn) goto bad;
                p->n_var0.n_node=getnodeid((unsigned INT)v0[0]);
                break;
            default: goto bad;
            }
        }
    }
    /* Attach optional metadata directly to its owning objects. */
    for(;;){
        if (readhead(fp,&kind,&n)) goto bad;
        if (kind==KIR_REC_STRING) {
            unsigned off,k,bytes;
            INT id,offset,value;
            NODE *p;
            if (n<2 || get36(fp,&id) || get36(fp,&offset))
                goto bad;
            p=getnodeid((unsigned INT)id);
            if (!p || p->Nop!=N_SCONST || offset<0)
                goto bad;
            bytes=(unsigned)p->Nsclen*STRLIT_STRIDE(p->Nflag);
            if ((unsigned INT)offset>bytes) goto bad;
            off=(unsigned)offset;
            if (n-2>bytes-off) goto bad;
            for (k=2;k<n;++k) {
                if (get36(fp,&value) || value<0 || value>0377)
                    goto bad;
                p->Nsconst[off++]=(char)value;
            }
            continue;
        }
        if (readbody(fp,w,n)) goto bad;
        if (kind==KIR_REC_EXTEND) {
            if (n) goto bad;
            break;
        }
        if(kind==KIR_REC_VLA_TYPE&&n==4) {
            unsigned INT id=(unsigned INT)w[0];
            TYPE *t;
            SYMBOL *bs;
            NODE *bound;
            if (!id || id>nt || (unsigned INT)w[1]>nn) goto bad;
            t=last_types[id];
            if (!tisvla(t) || vlainfoexists_v64u(t)) goto bad;
            bs=getsymid((unsigned)w[2]);
            bound=getnodeid((unsigned INT)w[1]);
            /* Prototype-only types can carry no executable bound or
            ** capture slot. Every present bound/slot must be inttype. */
            if ((w[1] && (!bound || bound->Ntype!=inttype)) ||
                (w[2] && (!bs || bs->Stype!=inttype || !bound)) ||
                (!bound && w[3])) goto bad;
            if (vlainfoadd_v12(t,bound,bs,(int)w[3])!=0) goto bad;
            continue;
        }
        if(kind==KIR_REC_VLA_OBJECT&&n==3) {
            SYMBOL *obj, *base, *mark;
            if(nvo++>=ns) goto bad;
            obj=getsymid((unsigned)w[0]);
            base=getsymid((unsigned)w[1]);
            mark=getsymid((unsigned)w[2]);
            if (!obj || (w[1]&&!base) || (w[2]&&!mark) ||
                vlaobjaddmeta_v12(obj,base,mark)!=0) goto bad;
            continue;
        }
        goto bad;
    }
    curfn = getsymid(curfnid);
    maxauto = unpackint(&head[KIR_EXT_MAXAUTO0]);
    fndimodcalls = (int)(head[KIR_EXT_FNSUMMARY_V63Q] & FNSUM_COUNTS_V63Q);
    fnsavescr = (head[KIR_EXT_FNSUMMARY_V63Q] &
        (tgcpu <= TGCPU_KI ? FNSUM_EARLY_V63Q : FNSUM_LATE_V63Q)) != 0;
    fnabidirect = (char)head[KIR_EXT_ABIDIRECT];
    fnargkeepmask = (char)head[KIR_EXT_ARGKEEP];
    fnargdropmask = (char)head[KIR_EXT_ARGDROP];
    fnargpredropmask = (char)head[KIR_EXT_ARGPREDROP];
    fn_main = (char)head[KIR_EXT_FNMAIN];
    _reg_count = (int)head[KIR_EXT_REGCOUNT];
    stackrefs = (int)head[KIR_EXT_STACKREFS];
    stkgoto = (int)head[KIR_EXT_STKGOTO];
    if (_reg_count < 0 || _reg_count > KIR_EXT_REGIDS) goto bad;
    for (i = 0; i < KIR_EXT_REGIDS; ++i)
        Reg_Id[i] = getsymid((unsigned)head[KIR_EXT_REGID0 + i]);
    *root=getnodeid(rootid); return 0;
bad:
    free(tr); free(sr); clear_graph(); return -1;
}

int
kir_read_next(FILE *fp, int *kindp, NODE **root)
{
    unsigned kind,n,width,j,id; INT w[KIR_FIXED_WORDS]; SYMBOL *s, *tail=NULL;
    for (;;) {
        if(readrec(fp,&kind,w,&n)) return -1;
        if (kind == KIR_REC_EXTDEF) {
            unsigned fnid;
            if (n != KIR_EXT_WORDS) return -1;
            fnid = (unsigned)w[KIR_EXT_CURFN];
            if (readgraph(fp, w, n, root, w))
                return -1;
            if (*root && (*root)->Nop == N_FUNCTION &&
                kir_omit_inline_v66m(fnid))
                *root = NULL;
            *kindp = KIR_REC_EXTDEF;
            return 0;
        }
        if(kind==KIR_REC_GLOBAL){
            if(!(width=kir_name_size_v66n(n,12U))) return -1;
            j=0; id=(unsigned)w[j++];
            if(id==0 || ((unsigned INT)id & KIR_LOCAL_ID_FLAG)!=0 || (s=ensuresym(id))==NULL) return -1;
            s->Sclass=(char)w[j++]; s->Sflags=unpackint(&w[j]) | (s->Sflags & SF_ASMREF); j+=KIR_INT_CHUNKS;
            s->Srefs += (int)unpackint(&w[j]); j+=KIR_INT_CHUNKS;
            s->Sinit=(char)w[j++]; s->Sused=(char)w[j++];
            if (kir_read_name_v66n(s,w+j,width)) return -1;
            if (s->Sprev == NULL && root_symbol.Snext != s) {
                if (!tail) {
                    tail=&root_symbol;
                    while(tail->Snext!=NULL) tail=tail->Snext;
                }
                tail->Snext=s; s->Sprev=tail; s->Snext=NULL;
                tail=s;
            }
            continue;
        }
        if(kind==KIR_REC_MODULE_END&&n==1){ last_mainf=(int)w[0]; *root=NULL; *kindp=KIR_REC_MODULE_END; return 0; }
        return -1;
    }
}

int kir_read_mainflag(void){ return last_mainf; }

static void
clear_graph(void)
{
    unsigned i;
#if KCC_GEN_HELPERS_V65A
    /* Release synthesized types before the imported types they reference. */
    extern void kir_graph_types_release_v65a(void);
    kir_graph_types_release_v65a();
#endif
    vlaclear_v12();
    curfn = NULL;
    for (i = 0; i < KIR_EXT_REGIDS; ++i)
        Reg_Id[i] = NULL;
    _reg_count = 0;
    for (i=0; i<last_nn; ++i)
        if (last_nodes[i].Nop==N_SCONST) free(last_nodes[i].Nsconst);
    for(i=1;i<=local_ns;++i) if(local_syms&&local_syms[i]) free(local_syms[i]);
    for(i=1;i<=last_nt;++i) if(last_types&&last_types[i]&&!builtin_type(last_types[i])) free(last_types[i]);
#if KCC_PHASE_GEN
    if (last_nodes != nodes)
#endif
        free(last_nodes);
    free(local_syms); free(last_types);
    last_nodes=NULL; local_syms=NULL; last_types=NULL; last_nn=local_ns=last_nt=0;
}

static void
clear_module(void)
{
    unsigned i;
    clear_graph();
    kir_backend_release_v62c(&root_symbol);
    for(i=1;i<=module_ns;++i) if(module_syms&&module_syms[i]) free(module_syms[i]);
    free(module_syms); module_syms=NULL; module_ns=module_cs=0;
    free(inline_ids_v66m); inline_ids_v66m=NULL;
    inline_count_v66m=inline_cap_v66m=0; inline_protocol_v66m=0; long_protocol_v66n=0;
    memset(&root_symbol,0,sizeof(root_symbol));

}

void kir_free_graph(NODE *root){ (void)root; clear_graph(); }
void kir_free_module(void){ clear_module(); }
