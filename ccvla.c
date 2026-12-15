/* CCVLA.C - shared variable-length-array metadata. */

#include "cc.h"
#include "ccvla.h"
#include <stdlib.h>

struct vla_codegen_info {
    TYPE *type;
    NODE *bound;
    SYMBOL *boundsym;
    int captured;
    struct vla_codegen_info *next;
};

struct vlaobj {
    SYMBOL *object;
    SYMBOL *base;
    SYMBOL *mark;
    struct vlaobj *next;
};

static struct vla_codegen_info *vlainfos;
static struct vlaobj *vlaobjs;

static struct vla_codegen_info *
vlafind(TYPE *t)
{
    struct vla_codegen_info *v;
    for (v = vlainfos; v != NULL; v = v->next)
        if (v->type == t)
            return v;
    return NULL;
}

#if !KCC_PHASE_PARSE
/* Imported VLA records may not redefine an existing type's metadata. */
int
vlainfoexists(TYPE *t)
{
    return vlafind(t) != NULL;
}
#endif

static struct vlaobj *
vlaobjfind(SYMBOL *s)
{
    struct vlaobj *v;
    for (v = vlaobjs; v != NULL; v = v->next)
        if (v->object == s)
            return v;
    return NULL;
}

int
vlainfoadd(TYPE *t, NODE *bound, SYMBOL *boundsym, int captured)
{
    struct vla_codegen_info *v;

    if (t == NULL)
        return -1;
    v = vlafind(t);
    if (v == NULL) {
        v = (struct vla_codegen_info *)calloc(1, sizeof(*v));
        if (v == NULL)
            return -1;
        v->type = t;
        v->next = vlainfos;
        vlainfos = v;
    }
    v->bound = bound;
    v->boundsym = boundsym;
    v->captured = captured != 0;
    return 0;
}

#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
void
vlaboundsetsym(TYPE *t, SYMBOL *s)
{
    struct vla_codegen_info *v = vlafind(t);
    if (v != NULL)
        v->boundsym = s;
}
#endif

NODE *
vlaboundexpr(TYPE *t)
{
    struct vla_codegen_info *v = vlafind(t);
    return v != NULL ? v->bound : NULL;
}

int
vlaboundcaptured(TYPE *t)
{
    struct vla_codegen_info *v = vlafind(t);
    return v != NULL ? v->captured : 0;
}

void
vlaboundsetcaptured(TYPE *t)
{
    struct vla_codegen_info *v = vlafind(t);
    if (v != NULL)
        v->captured = 1;
}

SYMBOL *
vlaboundsym(TYPE *t)
{
    struct vla_codegen_info *v = vlafind(t);
    return v != NULL ? v->boundsym : NULL;
}

/* Only array dimensions contribute to the runtime object extent.
** Do not follow pointers or aggregate type links. */
int
vla_array(TYPE *t)
{
    while (t && t->Tspec == TS_ARRAY) {
        if (tisvla(t)) return 1;
        t = t->Tsubt;
    }
    return 0;
}

/* Return the single-word extent of one array dimension. A declared
** object's bound must be captured in its hidden local; a type-name
** may instead evaluate its own bound expression. */
NODE *
vla_bound(TYPE *t, int require_saved)
{
    SYMBOL *s;
    NODE *n;

    if (!tisvla(t)) return ndeficonst(t->Tsize);
    s = vlaboundsym(t);
    n = s ? ndefident(s) :
        (require_saved ? NULL : vlaboundexpr(t));
    if (!n || n->Ntype != inttype)
        efatal("VLA: missing or invalid address-word bound");
    return n;
}

/* Runtime sizeof and stack allocation measure the same C-byte extent.
** All operands are already address words; no source-language conversion
** or wide intermediate arithmetic is necessary for valid target objects. */
NODE *
vla_bytes(TYPE *t, int require_saved)
{
    extern INT sizetype(TYPE *);
    NODE *count, *sub;
    INT bytes;

    if (!t) return ndeficonst(0);
    if (t->Tspec == TS_ARRAY) {
        count = vla_bound(t, require_saved);
        sub = vla_bytes(t->Tsubt, require_saved);
        return ndef(Q_MPLY,inttype,0,count,sub);
    }
    if (tispacked(t))
        bytes = t->Tbytes;
    else if (tischar(t))
        bytes = 1;
    else if (tisscalar(t))
        bytes = (tbitsize(t)+TGSIZ_CHAR-1)/TGSIZ_CHAR;
    else
        bytes = sizetype(t)*(TGSIZ_WORD/TGSIZ_CHAR);
    return ndeficonst(bytes);
}

int
vlaobjaddmeta(SYMBOL *object, SYMBOL *base, SYMBOL *mark)
{
    struct vlaobj *v;

    if (object == NULL)
        return -1;
    v = vlaobjfind(object);
    if (v == NULL) {
        v = (struct vlaobj *)calloc(1, sizeof(*v));
        if (v == NULL)
            return -1;
        v->object = object;
        v->next = vlaobjs;
        vlaobjs = v;
    }
    v->base = base;
    v->mark = mark;
    return 0;
}

SYMBOL *
vlabase(SYMBOL *s)
{
    struct vlaobj *v = vlaobjfind(s);
    return v != NULL ? v->base : NULL;
}

#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
void
vlaobjmark(SYMBOL *s, SYMBOL *mark)
{
    struct vlaobj *v = vlaobjfind(s);
    if (v != NULL) {
        v->mark = mark;
        return;
    }
    int_error("vlaobjmark: missing VLA object");
}
#endif

SYMBOL *
vlaobjmarkget(SYMBOL *s)
{
    struct vlaobj *v = vlaobjfind(s);
    return v != NULL ? v->mark : NULL;
}

void
vlaclear(void)
{
    struct vla_codegen_info *vi, *vin;
    struct vlaobj *vo, *von;

    for (vi = vlainfos; vi != NULL; vi = vin) {
        vin = vi->next;
        free(vi);
    }
    for (vo = vlaobjs; vo != NULL; vo = von) {
        von = vo->next;
        free(vo);
    }
    vlainfos = NULL;
    vlaobjs = NULL;
}
