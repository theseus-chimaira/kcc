#ifndef KCC_CCKIR_H
#define KCC_CCKIR_H

#include "cc.h"

/* KIR9 - pointer-free typed parse-tree stream between KPARSE and KGEN. */
#define KIR_MAGIC "KIR9"
#define KIR_MAGIC_BYTES 4
#define KIR_VERSION 9 /* Function instrumentation eligibility */
/* Explicit ISO-inline dialects need final linkage before generation.
** Distinct magic/version prevents an old KGEN from accepting the stream. */
#define KIR_INLINE_MAGIC_V66M "KIRX"
#define KIR_INLINE_VERSION_V66M 10
#define KIR_INT_CHUNKS 4
#define KIR_MAX_RECORD_WORDS 512
/* Largest non-string record is the fixed symbol record. String payloads
** are streamed directly, retaining KIR7 record sizes on the wire. */
#define KIR_FIXED_WORDS (22 + IDENTSIZE)
#define KIR_SHORT_NAME_V66N 32U
#define KIR_LONG_MAGIC_V66N "KIRL"
#define KIR_LONG_VERSION_V66N 11
#define KIR_LONG_INLINE_MAGIC_V66N "KIRM"
#define KIR_LONG_INLINE_VERSION_V66N 12
/* UCN keys add a sparse internal-name interpretation to symbol records. */
#define KIR_UCN_VERSION_V66T 13
#define KIR_UCN_INLINE_VERSION_V66T 14
#define KIR_LOCAL_ID_FLAG ((unsigned INT)020000000000)
#define KIR_LOCAL_ID_MASK ((unsigned INT)017777777777)

enum kir_record_kind {
    KIR_REC_EXTDEF = 1,
    KIR_REC_TYPE,
    KIR_REC_SYMBOL,
    KIR_REC_NODE,
    KIR_REC_STRING,
    KIR_REC_EXTEND,
    KIR_REC_MODULE_END,
    KIR_REC_GLOBAL,
    KIR_REC_VLA_TYPE,
    KIR_REC_VLA_OBJECT
};

#define KIR_EXT_REGIDS (R_MAXREG - R_MAX_NOPRESERVE)
enum kir_extdef_field {
    KIR_EXT_ROOT = 0,
    KIR_EXT_NTYPE,
    KIR_EXT_NSYM,
    KIR_EXT_NNODE,
    KIR_EXT_CURFN,
    KIR_EXT_MAXAUTO0,
    KIR_EXT_MAXAUTO1,
    KIR_EXT_MAXAUTO2,
    KIR_EXT_MAXAUTO3,
    KIR_EXT_ABIDIRECT,
    KIR_EXT_ARGKEEP,
    KIR_EXT_ARGDROP,
    KIR_EXT_ARGPREDROP,
    KIR_EXT_FNMAIN,
    KIR_EXT_REGCOUNT,
    KIR_EXT_STACKREFS,
    KIR_EXT_STKGOTO,
    KIR_EXT_PARSELAB_START,
    KIR_EXT_PARSELAB_END,
    KIR_EXT_FNSUMMARY_V63Q,
    KIR_EXT_REGID0,
    KIR_EXT_WORDS = KIR_EXT_REGID0 + KIR_EXT_REGIDS
};

int kir_write_header(FILE *);
int kir_write_extdef(FILE *, NODE *);
int kir_write_tentative(FILE *, NODE *);
int kir_write_globals(FILE *, SYMBOL *);
int kir_write_module_end(FILE *, int);

int kir_read_header(FILE *);
int kir_prepare_inline_v66m(FILE **, char *);
int kir_has_inline_v66m(void);
int kir_read_next(FILE *, int *, NODE **);
int kir_read_mainflag(void);
void kir_free_graph(NODE *);
void kir_free_module(void);

#endif
