/* CCVLA.C - shared variable-length-array metadata. */

#include "cc.h"
#include "ccvla.h"
#include <stdlib.h>

struct vlainfo_v12 {
    TYPE *type;
    NODE *bound;
    SYMBOL *boundsym;
    int captured;
    struct vlainfo_v12 *next;
};

struct vlaobj_v12 {
    SYMBOL *object;
    SYMBOL *base;
    SYMBOL *mark;
    struct vlaobj_v12 *next;
};

static struct vlainfo_v12 *vlainfos_v12;
static struct vlaobj_v12 *vlaobjs_v12;

static struct vlainfo_v12 *
vlafind_v12(TYPE *t)
{
    struct vlainfo_v12 *v;
    for (v = vlainfos_v12; v != NULL; v = v->next)
        if (v->type == t)
            return v;
    return NULL;
}

#if !KCC_PHASE_PARSE
/* Imported VLA records may not redefine an existing type's metadata. */
int
vlainfoexists_v64u(TYPE *t)
{
    return vlafind_v12(t) != NULL;
}
#endif

static struct vlaobj_v12 *
vlaobjfind_v12(SYMBOL *s)
{
    struct vlaobj_v12 *v;
    for (v = vlaobjs_v12; v != NULL; v = v->next)
        if (v->object == s)
            return v;
    return NULL;
}

int
vlainfoadd_v12(TYPE *t, NODE *bound, SYMBOL *boundsym, int captured)
{
    struct vlainfo_v12 *v;

    if (t == NULL)
        return -1;
    v = vlafind_v12(t);
    if (v == NULL) {
        v = (struct vlainfo_v12 *)calloc(1, sizeof(*v));
        if (v == NULL)
            return -1;
        v->type = t;
        v->next = vlainfos_v12;
        vlainfos_v12 = v;
    }
    v->bound = bound;
    v->boundsym = boundsym;
    v->captured = captured != 0;
    return 0;
}

#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
void
vlaboundsetsym_v12(TYPE *t, SYMBOL *s)
{
    struct vlainfo_v12 *v = vlafind_v12(t);
    if (v != NULL)
        v->boundsym = s;
}
#endif

NODE *
vlaboundexpr_v11(TYPE *t)
{
    struct vlainfo_v12 *v = vlafind_v12(t);
    return v != NULL ? v->bound : NULL;
}

int
vlaboundcaptured_v12(TYPE *t)
{
    struct vlainfo_v12 *v = vlafind_v12(t);
    return v != NULL ? v->captured : 0;
}

void
vlaboundsetcaptured_v12(TYPE *t)
{
    struct vlainfo_v12 *v = vlafind_v12(t);
    if (v != NULL)
        v->captured = 1;
}

SYMBOL *
vlaboundsym_v11(TYPE *t)
{
    struct vlainfo_v12 *v = vlafind_v12(t);
    return v != NULL ? v->boundsym : NULL;
}

/* Only array dimensions contribute to the runtime object extent.
** Do not follow pointers or aggregate type links. */
int
vla_array_v64y(TYPE *t)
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
vla_bound_v64y(TYPE *t, int require_saved)
{
    SYMBOL *s;
    NODE *n;

    if (!tisvla(t)) return ndeficonst(t->Tsize);
    s = vlaboundsym_v11(t);
    n = s ? ndefident(s) :
        (require_saved ? NULL : vlaboundexpr_v11(t));
    if (!n || n->Ntype != inttype)
        efatal("VLA: missing or invalid address-word bound");
    return n;
}

/* Runtime sizeof and stack allocation measure the same C-byte extent.
** All operands are already address words; no source-language conversion
** or wide intermediate arithmetic is necessary for valid target objects. */
NODE *
vla_bytes_v64y(TYPE *t, int require_saved)
{
    extern INT sizetype(TYPE *);
    NODE *count, *sub;
    INT bytes;

    if (!t) return ndeficonst(0);
    if (t->Tspec == TS_ARRAY) {
        count = vla_bound_v64y(t, require_saved);
        sub = vla_bytes_v64y(t->Tsubt, require_saved);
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
vlaobjaddmeta_v12(SYMBOL *object, SYMBOL *base, SYMBOL *mark)
{
    struct vlaobj_v12 *v;

    if (object == NULL)
        return -1;
    v = vlaobjfind_v12(object);
    if (v == NULL) {
        v = (struct vlaobj_v12 *)calloc(1, sizeof(*v));
        if (v == NULL)
            return -1;
        v->object = object;
        v->next = vlaobjs_v12;
        vlaobjs_v12 = v;
    }
    v->base = base;
    v->mark = mark;
    return 0;
}

SYMBOL *
vlabase_v11(SYMBOL *s)
{
    struct vlaobj_v12 *v = vlaobjfind_v12(s);
    return v != NULL ? v->base : NULL;
}

#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
void
vlaobjmark_v12(SYMBOL *s, SYMBOL *mark)
{
    struct vlaobj_v12 *v = vlaobjfind_v12(s);
    if (v != NULL) {
        v->mark = mark;
        return;
    }
    int_error("vlaobjmark_v12: missing VLA object");
}
#endif

SYMBOL *
vlaobjmarkget_v12(SYMBOL *s)
{
    struct vlaobj_v12 *v = vlaobjfind_v12(s);
    return v != NULL ? v->mark : NULL;
}

void
vlaclear_v12(void)
{
    struct vlainfo_v12 *vi, *vin;
    struct vlaobj_v12 *vo, *von;

    for (vi = vlainfos_v12; vi != NULL; vi = vin) {
        vin = vi->next;
        free(vi);
    }
    for (vo = vlaobjs_v12; vo != NULL; vo = von) {
        von = vo->next;
        free(vo);
    }
    vlainfos_v12 = NULL;
    vlaobjs_v12 = NULL;
}
