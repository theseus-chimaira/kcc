#ifndef CCPARSECFG_H
#define CCPARSECFG_H
/* Private native parser launch manifest. One octet per normalized field;
** each pathname has a one-octet length, then that many nonzero chars.
** A zero input length ends the list. No pointers or native structs cross
** EXEC. The version is independent of the KPT/KIR wire formats. */
#define PARSE_CONFIG_MAGIC "KPC1"
#define PARSE_CONFIG_FIELDS(F) \
    F(clevel, CLEV_STRICT) F(clevkcc, 1) F(clevnocpp, 1) \
    F(cstdmode, CSTD_C99) F(tgcpu, TGCPU_KLX) F(tgarch, TGARCH_KLX) \
    F(tgcsize, 9) F(tgits, 1) F(asmdialect, ASM_GAS) F(longidents, 1) \
    F(optpar, 1) F(optgen, 1) F(optobj, 1) F(optinstrument, 1) \
    F(wrnlev, 9) F(debcsi, KCC_DBG_NULL) F(vrbfun, 1) F(vrbsta, 1)
#ifndef KCC_PARSE_WORKER
#if HOST_DAIMOS && KCC_PHASE_PARSE && defined(__COMPILER_KCC__) && !DEBUG_KCC
#define KCC_PARSE_WORKER 1
#else
#define KCC_PARSE_WORKER 0
#endif
#endif
#endif
