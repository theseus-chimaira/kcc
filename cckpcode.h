#ifndef KCC_CCKPCODE_H
#define KCC_CCKPCODE_H

#include "cc.h"
#include "ccgen.h"

/*
 * KPCODED - versioned machine-oriented stream between KGEN and KOPT.
 *
 * The logical unit is one 36-bit PDP-10 word.  The hosted transport stores
 * each word in five octets (high four bits first); native word-stream I/O can
 * later replace only these transport helpers without changing record layout.
 */
#define KPCODE_MAGIC "KPCODED"
#define KPCODE_MAGIC_BYTES 7
/* v13 adds finalized nonlinear switch dispatch. Prior record layouts
** are unchanged, including canonical target floating words. */
/* v14 adds finalized representation-dependent pointer casts. */
/* v15 adds finalized representation-dependent pointer arithmetic. */
/* v16 adds finalized polymorphic packed scalar accesses. */
/* v17 adds fixed ABI argument stack maps. */
/* v18 adds ABI tail reloads. */
/* v19 streams initializer layout events instead of producer cursor state. */
/* v20 bounds symbol identities to one external definition. */
/* v21 emits complete pointer words and scalar initializer differences. */
/* v22 adds a full-word symbolic initializer (symbol, modular addend). */
/* v23 adds streaming finalized blocks across capacity-only drains. */
/* v24 transfers final unconditional-skip elimination to KOPT. */
/* v25 moves explicit-flush identities and branch fusions to KOPT. */
/* v26 adds a normal-C POPJ result-AC proof in its unused offset. */
/* v27 carries the stable late-static library binding flag. */
/* v28 preserves module-local aliases for 63-character static names. */
/* v29 also carries the module-local mapping for sparse UCN keys. */
/* v30 allows the 2051-word record for a 1023-case switch. */
/* v31 adds finalized native negative constant byte-pointer adjustment. */
/* v32 adds finalized fixed-frame save and restore operations. */
/* v33 adds finalized power-of-two arithmetic and pair stores. */
#define KPCODE_VERSION 33
#define KPCODE_INT_CHUNKS 4
#define KPCODE_WORD_MASK ((unsigned INT)0777777777777)

enum kpcode_record_kind {
    KPCODE_REC_MODULE_BEGIN = 1,
    KPCODE_REC_SYMBOL,
    KPCODE_REC_SYMBOL_LINK,
    KPCODE_REC_GLOBAL_SYMBOL,
    KPCODE_REC_FLUSH_BEGIN,
    KPCODE_REC_PCODE,
    KPCODE_REC_FLUSH_END,
    KPCODE_REC_OUTLAB,
    KPCODE_REC_OUTMIDEF,
    KPCODE_REC_OUTMIREF,
    KPCODE_REC_OUTPTR,
    KPCODE_REC_OUTID,
    KPCODE_REC_OUTSCON,
    KPCODE_REC_OUTNUM,
    KPCODE_REC_OUTFLT,
    KPCODE_REC_OUTNL,
    KPCODE_REC_OUTPGHDR,
    KPCODE_REC_SEGMENT,
    KPCODE_REC_TEXT,
    KPCODE_REC_MODULE_END,
    KPCODE_REC_WIDE_V63A,
    KPCODE_REC_ASM_V63B,
    KPCODE_REC_INIT_V63C,
    KPCODE_REC_INITDIFF_V63C,
    KPCODE_REC_PACKED_V63D,
    KPCODE_REC_SWITCH_V63P,
    KPCODE_REC_SYMSCOPE_V64S,
    KPCODE_REC_WORD36_V65H,
    KPCODE_REC_STREAM_BEGIN_V65L
};

#define KPCODE_MAX_RECORD_WORDS 2051 /* 5 + 2 * 1023 cases */

/* Finalized flush records are a wire contract, not the allocator's
** ring layout. Accept the largest existing producer (256 slots),
** even when the consumer is built with a smaller MAXCODE. */
#define KPCODE_MAX_FLUSH_SLOTS KCC_FINAL_SLOTS_V65L

/* Only these addressing modes use Pptr.  The peephole buffer may retain
** inactive fields from earlier instructions and already-freed graphs. */
#define KPCODE_HAS_SYMBOL(p) \
    (((p)->Ptype & PTF_ADRMODE) >= PTA_MINDEXED && \
     ((p)->Ptype & PTF_ADRMODE) <= PTA_PCONST)

/* KPCODE_REC_SEGMENT operation codes. */
#define KPCODE_SEG_CODE  1
#define KPCODE_SEG_DATA  2
#define KPCODE_SEG_BSS   3
#define KPCODE_SEG_PREV  4

/* Header target_flags packing. */
#define KPCODE_TF_MAPDBL_MASK 03
#define KPCODE_TF_DMOVX       04
#define KPCODE_TF_ADJSP       010
#define KPCODE_TF_ADJBP       020
#define KPCODE_TF_FLTR        040
#define KPCODE_TF_FPIMM       0100
#define KPCODE_TF_ITS         0200

/* Header compile_flags packing. */
#define KPCODE_CF_OPTOBJ      01
#define KPCODE_CF_DELETE      02
#define KPCODE_CF_LONGIDENTS  04

struct kpcode_header {
    INT version; /* decoded stream version; writer uses KPCODE_VERSION */
    INT target_cpu;
    INT target_arch;
    INT target_flags;
    INT asm_dialect;
    INT compile_flags;
};

enum kpcode_pcode_field {
    KPCODE_PCODE_PTYPE = 0,
    KPCODE_PCODE_POP,
    KPCODE_PCODE_PREG,
    KPCODE_PCODE_REG2,
    KPCODE_PCODE_SYMID,
    KPCODE_PCODE_OFFSET0,
    KPCODE_PCODE_OFFSET1,
    KPCODE_PCODE_OFFSET2,
    KPCODE_PCODE_OFFSET3,
    KPCODE_PCODE_AUX00,
    KPCODE_PCODE_AUX01,
    KPCODE_PCODE_AUX02,
    KPCODE_PCODE_AUX03,
    KPCODE_PCODE_AUX10,
    KPCODE_PCODE_AUX11,
    KPCODE_PCODE_AUX12,
    KPCODE_PCODE_AUX13,
    KPCODE_PCODE_WORDS
};

int kpcode_write_word(FILE *, INT);
int kpcode_write_record_start(FILE *, unsigned int, unsigned int);
int kpcode_write_header(FILE *, const struct kpcode_header *);
int kpcode_read_header(FILE *, struct kpcode_header *);
int kpcode_write_record(FILE *, unsigned int, const INT *, unsigned int);
int kpcode_write_symbol(FILE *, unsigned int, const SYMBOL *);
int kpcode_write_pcode(FILE *, const PCODE *, unsigned int);
void kpcode_pack_int(INT *, INT);
int kpcode_read_record(FILE *, unsigned int *, INT *, unsigned int,
    unsigned int *);
int kpcode_decode_symbol(const INT *, unsigned int, SYMBOL *);
int kpcode_decode_pcode(const INT *, unsigned int, PCODE *, SYMBOL *);
INT kpcode_unpack_int(const INT *);

#endif
