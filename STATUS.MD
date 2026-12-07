## 2026-12-06: TLZ target halfword output correction

Hosted realcode P_AND lowering complemented a host-width INT
and shifted by 18 without truncating to the target halfword.
Limit the extracted complement to 18 bits. Old compiler emits
oversized TLZ operands; new compiler emits exact legal operands.
39 immediate checks and 234 PDP-6 SIMH mask-result checks pass.
V19 DAS executable/bundle rebuilt with corrected KCC exactly
matches the qualified old-compiler pair. Adopted source only,
no full compiler/native bootstrap requalification or install.
See pdp10-doc/TOOLCHAIN/KCC-TLZ-HOST-WIDTH-20261206-V1.MD.

## 2026-12-06: corrected host compiler release

Main source rebuild byte-identical to the private KCC qualified
for VLA aggregate return and DAS V14. User authorized release.
The shared runtime and native bootstrap remain unchanged;
native KGEN and full ABI qualification are separate work.

## 2026-12-06: dynamic-frame aggregate-result ABI correction

Fixed hidden aggregate return pointers and 3/4-word register-result
spill slots in VLA-bearing functions. All fixed slots use AC14 with
the fixed-frame displacement; non-VLA paths unchanged. Pinned old
1c01dc1 reproduces installed KCC assembly exactly. Independent
PDP-6 SIMH/D6FS probes: eight old negative controls fail, eight
corrected optimized/unoptimized cases pass. Includes 5-word result
with stack arguments, 3/4-word register results and retained VLA
data. Source correction adopted, no shared-prefix installation or
native compiler self-host qualification. See
pdp10-doc/TOOLCHAIN/KCC-VLA-AGGREGATE-RETURN-20261206-V1.MD.

## v66u Additional C99 translation limits and restrict compatibility (2026-12-01)

Raise the switch limit to 1023 cases and KPCODED to version 30
(2051-word records). Accept older compatible versions with their
original 2048-word record cap. Include frames are allocated only
while active, allowing 15 nested includes; quoted includes search
the physical including directory even after a logical #line change.
Literal blocks grow without moving committed literal references;
only the in-progress literal may move, and reset frees the arena.
Restrict participates in qualified type compatibility and parameter
adjustment, without alias-based optimization. Repeated qualifiers
are accepted in explicit C99 mode. Default nine-bit ABI unchanged.

New conformance fixtures: baseline KCC 154/264, GCC 528/528;
candidate KCC 264/264. Expanded shared KCC replay 1892/1892,
86 sources across 22 profiles. Remaining v66g active failures
55/55; 132 retired invalid oracles have verified replacements.
Policy 282/282 with 673 rejected adversarial controls; hosted
phase identity 138/138, complete phase gate PASS. Five native
images validate structurally. Image+BSS words: KCC/KCPP 36872,
KPARSE 64535, KGEN 61350, KOPT 30102. Native execution and peak
RAM, exhaustive conformance beyond individual limit probes, and
fresh full-matrix replay remain open.

## v66t UCN identifier identity (2026-12-01)

Recognize UCNs in raw identifier and pp-number tokens, preserving raw
spelling for preprocessing, stringizing and paste. Validate ISO C99
Annex D ranges and noninitial digit rule. Canonical lowercase BMP
encoding is $$U with $hhhh escapes; short/long spellings share identity.
Names beyond the assembler key width use sparse full-name interning and
unique $$J module-local keys, with ordinary symbol size unchanged. No
hash identity or truncation. External names beyond assembler capacity
are rejected; extended internal names use existing static serial mapping.
__func__ uses the original decoded name with target execution conversion.
KIR long versions 13/14 and KPCODED29 carry the new key interpretation;
old ASCII streams remain readable; falsely downgraded UCN streams reject.
C-SIX representation and nine-bit ABI unchanged.

Shared KCC 1628/1628, no failures. Focused KCC 132/132, GCC 132/220
(44 original UCN compile failures, 44 new identity fixture ICEs).
New multi-unit KCC 22/22, GCC 0/44 compile_fail, hosted split 24/24,
2/2 downgrade rejections. Guard 1630/1630, policy 282/282 with 673
controls; 130 phase comparisons and prior linkage/diagnostic gates pass.
C-SIX identity and text preprocessing round-trip execute correctly.
Native image+BSS KCC/KCPP 37228 (+1027), KPARSE 65220 (+1080),
KGEN 61278 (+18), KOPT 30090 (+74). Five DXRs validate; only 316
words nominal KPARSE headroom, actual native execution/peak RAM open.
All registered shared C99 KCC tests pass; wider conformance review and
full matrix, historical oracle cleanup and native memory remain open.

## v66s UCN literal conversion (2026-12-01)

Shared UCN decoder for lexer and #if checks exact hexadecimal length,
reserved basic characters, surrogates and scalar range. Narrow literals
map representable code points directly to target bytes, otherwise to '?';
wide literals retain the code point. Default 9-bit ABI and C-SIX storage
unchanged. Legacy 7-bit mapping compile checks pass. No new byte widths.
UCN identifiers remain open; the 63-character internal-name minimum
requires lossless extended storage.

Focused KCC 176/176, GCC 264/308 (44 policy failures: out-of-range UCN
warned but not rejected). Shared KCC 1518/1540, only identifier UCN
compilation fails (22). Guard 1498/1498, policy 282/282 and 673 rejected
controls. Phase identity 124/124, linkage suites 24/24 each, constraint
180/180 and limit diagnostics 40/40. UCN literal diagnostic and width
mapping checks 40/40. C-SIX/packed ASCII7/ASCII identical KPT and assembly.
Native image+BSS KCC/KCPP 36201 (+111), KPARSE 64140 (+48), KGEN 61260,
KOPT 30016; BSS unchanged, five DXRs validate. Native execution and peak
RAM unverified. Next UCN identifiers.

## v66r C99 translation limits (2026-12-01)

Macro formal count reaches 127 (126 named plus variadic slot for
variadic definitions). NUL-terminated parameter-name prefix replaces
8-bit prefix length; argument codes 1..127 fit ASCII and the signed
macro count. Expansion descriptors allocated to actual parameter count,
released before final rescan; definition name table is transient. Macro
body allocation failure and >65535-character encoded body fail closed.
63 conditional levels plus sentinel; overflow fatal, not parent-state
corruption. ABI argument collector counts full list iteratively instead
of discarding suffix after 64; bounded clients see exact count, full
clients use four local slots and exact heap vector for larger calls.
No external stream or C-SIX format change.

Five focused fixtures 330/330 (KCC 110, GCC 220); two original limit
sources now 44/44 KCC, three new shared sources. Final shared KCC replay
1386/1430, only 44 UCN compilation failures; no runtime/ICE/unexpected
success. Pre-final allocation-error-path-only change guard 1322/1322;
final policy 282/282, 673 negative controls, phase byte identity 118/118,
inline and identifier phase links 24/24 each, exact constraints 180/180,
new limit diagnostics cross 20/20 and hosted integrated/KCPP 40/40.
C-SIX gate passes. Native image+BSS KCC/KCPP 36090 (+107), KPARSE
64092, KGEN 61260 (+50), KOPT 30016; five DXRs validate. Native guest
execution and peak RAM unverified. Next UCN identifiers/narrow literals.

## v66q installed toolchain checkpoint (2026-12-01)

Compiler implementation 8c89974 and DAS/DAS2 0be5de8 installed in
$PDP10_PREFIX (/home/theseus/cross). All 81 staged entries match;
10 updated or new, 71 unchanged. Prior files backed up. Installed
KCC SHA256 ed128436933facc4a2826a4ff9146832670cf867baa6cf2257662b193395e42d.
Installed shared C99 replay 1276/1364, exact match to staged results;
88 known compile failures, no additional failures. Installed DAS
long-name/phase/link gate, KCC diagnostic gate 60/60, identifier
multi-unit 22/22 and policy 282/282 with 673 rejected controls pass.
No GCC binary or source modifications. Native installation/execution
and peak RAM not established by this host installation.
Current selected matrix 44894 KCC cells; 1630 unsupported across 85
sources. Complete matrix replay, historical test oracle retirement and
stale-test purge remain open. Next compiler work: macro argument count,
conditional nesting, UCN identifiers and narrow literals. Remaining
restrict type compatibility and broader C99 conformance review open.
Evidence and backup: /home/theseus/tmp/kcc-das-install-v66q-20261201-v1.MFvl6L.

## v66q strict C99 constraints (2026-12-01)

Reject VLA (including nested dimensions and typedefs), void and function
compound-literal types before temporary allocation; preserve valid pointer
to VLA and incomplete-array literals. Restrict base qualification checks
the typedef element type, and temporary pointer declarator flags diagnose
function-pointer qualification when the referent becomes known. Do not
retain restrict for type compatibility or alias optimization; no record
size change. Inline tag-only declarations now diagnosed at file and block
scope. Freestanding main policy unchanged.

Original three KCC negative fixtures 66/66; 13 new shared sources
(12 negative, one semantic) 286/286 KCC. All 330 negative cells have the
intended diagnostic, no ICE. GCC 484/704 (132 invalid inline accepted,
44 multidimensional VLA compound-literal ICE, 44 legal typedef/VLA
pointer fixture rejected); no GCC implementation changes. KCC guard
1212/1212, policy 282/282 with 673 rejected controls; phase identity
108/108, both linkage suites 24/24. Additional exact diagnostics 60/60
cross, 180/180 hosted integrated/core/full (host -O0 rebuild).
Full shared C99 replay 1276/1364, 88 compile failures only: argument
count, conditional nesting, UCN identifiers and narrow UCN literals
(22 each). No run failures or unexpected successes. Inventory clean.
Native image+BSS KPARSE 64092 (+152), KCC/KCPP 35983, KGEN 61210,
KOPT 30016 unchanged. BSS unchanged, five DXRs validate; native guest
execution/peak RAM unverified. 73 staged files match tested prefix,
shared installation deferred. Next: remaining translation limits and UCN.

## v66p trigraph translation and C-SIX source identity (2026-12-01)

Recognize trigraphs on decoded physical characters before line splicing.
Keep phase-1 lookahead and phase-2 lexer replay distinct and include-local;
handle overlapping question marks, translated backslashes, consecutive
backslashes and include directives at EOF. Raw CCSRC, C-SIX/S6REC and
public formats unchanged. Native source spelling is preserved by CSIX;
translation occurs after decoding, not during storage conversion.

Original and new strict trigraph fixtures 132/132 across compilers
(KCC 44, GCC 88); 22 former KCC compile failures fixed. Actual CSIX
converter and independent encoder match for five fixtures, including
packed ASCII7 input; exact roundtrip, KPT/assembly identity for ASCII,
packed ASCII7 and C-SIX, mixed includes, strict C89/C99 EOF include and
malformed escape rejection pass. Guard 860/860 on final compiler,
policy 282/282 with 673 rejected controls; phase identity 106/106,
inline and identifier phase linkage 24/24 each; digraph and _Pragma
text checks pass. Inventory/ownership clean. No GCC source modifications.
Native image+BSS KCC/KCPP 35983 (+61; image +29, BSS +32), KPARSE
63940, KGEN 61210, KOPT 30016 unchanged. Five DXRs validate; actual
native guest execution and peak RAM unverified. 73 staged files match
tested prefix, shared install deferred. Next: missing strict constraint
diagnostics (VLA compound literals, restrict, inline).

## v66o strict address-of-array/function (2026-12-01)

Strict ANSI C formerly fell through to the pre-ANSI rejection of unary
& on array/function operands. Select the existing correct ANSI path.
For array-valued subscripts, restore the original pointer arithmetic
type and remove the lvalue flag before evaluation. This also fixes a
static initializer ICE and a zero-index optimizer ICE. Complete packed
byte-array addresses start at the first element, not the right-justified
scalar byte position. No new IR format or optimizer policy.

Original base_vla 22/22 KCC cells now pass. Four new shared sources:
array/function semantics, static packed-array addresses, bit-field
and rvalue constraints. KCC focused 110/110, GCC 132/220; GCC still
rejects base_vla in strict mode (44) and fails local byte-row pointer
arithmetic/access (44, exit 5). Keep all tests active. KCC 816/816 guard,
policy 282/282 with 673 rejected controls; phase identity 100/100 plus
8 static-byte identities, 24 actual static-byte phase executions,
24 inline and 24 identifier linkage executions. Inventory/ownership
clean. Native image+BSS KPARSE 63940 (+21), KGEN 61210 (+13), other
images unchanged; BSS unchanged, all five DXRs validate. Native peak
RAM/execution unverified. 73 staged files, no shared installation.
Next: trigraphs, then strict constraint diagnostics.

## v66n 63-character C identifier identity (2026-12-01)

Full C identifier storage grows from 32 to 64 characters including NUL.
Strict C99/GNU99 diagnoses identifiers beyond 63 instead of silently
colliding. File-scope 63-character static symbols receive a stable
module-local $$I ordinal in Smaplab; external spelling stays intact.
KIRL v11 (legacy dialects), KIRM v12 (ISO inline) preserve short
records at their old widths and allow extended 64-character records.
KIR9/KIRX short inputs remain accepted. KPCODED v28 transports the
long-static ordinal; v27 short streams remain accepted. Old readers
reject new formats. Unterminated long KIR names fail closed.

Shared original and new namespace fixtures: KCC 44/44, GCC 88/88.
Separate-unit links KCC 22/22, GCC 44/44. Phase identity 96/96,
inline multi-unit 24/24 and identifier multi-unit 24/24; genuine
v66m streams replay byte-identically, incompatible/unterminated
records rejected. KCC guard 728/750 after retry of a concurrent
GCC installation race; 22 known strict base_vla compilation failures
unchanged. Policy 282/282 with 673 rejected controls. Inventory and
ownership clean. No GCC source modifications.
Native image+BSS KCC/KCPP 35922 (+27), KPARSE 63919 (+63), KGEN
61197 (+134), KOPT 30016 (+107). Every allocated full symbol grows
by eight target words; size work deferred. All five DXRs validate;
native guest/peak RAM unverified. 73 staged files match tested
private prefix; shared installation/full sweep remain open.
Next: strict address-of-array in base_vla, remaining C99 constraints.

## v66m ISO C99 inline linkage (2026-12-01)

Explicit C99/GNU99 modes track every file-scope declaration; at module
end only bodies declared exclusively inline without extern are inline
only. Always call the external definition; no new inlining optimizer.
Defer constraints on modifiable local statics and internal references
(including unevaluated expressions and parameter bounds), because late
external declarations can make the body an external definition. Keep
hosted assembly spool for the integrated compiler and hosted KCC1.
Native KPARSE writes inline-aware KIRX (version 10); KGEN scans final
linkage then reopens the input, omits inline-only bodies and transports
actual emitted reference marks to KOPT. Legacy KIR9 remains single pass.
88 new KCC cells; guard 706/706, policy 282/282 with 673 rejected
controls, phase identity 92/92. Cross multi-unit 22/22, hosted phase
multi-unit 24/24 plus six single-unit executions and real missing/
duplicate provider link failures. Inventory and ownership clean.
Native KCC/KCPP 35895 words, KPARSE 63856 (+377), KGEN 61063 (+275),
KOPT 29909 (+28), all DXRs validate; 15 existing warnings. Size target
not a gate for this increment. Native guest execution/peak RAM not
verified. Optional native direct KCC1 diagnoses pending ISO inline
bodies rather than emitting them incorrectly; deployed split pipeline
is the supported native implementation. Empty inline tag declaration
diagnostic gap remains. 73 staged files match tested private prefix;
no shared install or full sweep. See freestanding C99 roadmap.

## v66l C99 qualified/static array parameters (2026-12-01)

Adjust bracket const/volatile qualifiers onto the parameter pointer;
accept static minimum extents and restrict without assuming new
optimization promises. Prototype-only VLA extents have a distinct
canonical type flag, not a fabricated runtime bound. Normalize
function signatures independently of definition parameter objects;
retain actual VLA bound evaluation and runtime stride. Diagnose
misplaced qualifiers/static and explicit [*] in definitions.
Three new 22-cell KCC fixtures, guard 552/552, policy 282/282 with
673 rejected controls, 92/92 phase cases, 11 accepted forms and 15
negative dialect/constraint probes. Inventory and ownership clean.
Native KPARSE 63479 words (+393), KGEN 60788 (+24), KCC/KCPP 35895,
KOPT 29881 unchanged. No BSS increase; all DXRs validate, 15 existing
warnings. KPARSE nominal 64K headroom only 2057 words before runtime
storage. 73 staged files match tested prefix. No shared install or
native guest peak RAM claim. ISO inline linkage design discussed,
not implemented. See the freestanding C99 roadmap.

## v66k C99 _Pragma and shared pragma repairs (2026-12-01)

Execute the parenthesized-string operator after final macro rescan,
not during argument prescan/stringization. Destringize only quote and
backslash escapes, reuse the directive lexer and dispatcher, preserve
adjacent token boundaries in -E, and retain the explicit C89 mode.
Reset include-once state before first token processing; match complete
pragma names, bound title parsing, and preserve valid request_library
in text output instead of writing to a null assembler stream. Send
message diagnostics to outmsgs. Two new 22-cell KCC fixtures, final
316/316 preprocessor/header guard, 282/282 policy with 673 rejected
controls, 90/90 phase cases, text and 12 negative cases pass. Both
include-once forms match across integrated/KCPP/KCC1. Native KCC/KCPP
35895 words (+273), KPARSE 63086, KGEN 60764, KOPT 29881 unchanged.
No BSS growth; all DXRs validate, 15 existing warnings. Staged 73 files
match tested prefix. No shared install, full sweep or native peak RAM
claim. Existing STDC floating-control semantics and legacy native
pragma transport need separate review. See freestanding C99 roadmap.

## v66j C99 digraphs and macro argument/rescan repair (2026-12-01)

Recognize all six digraph punctuators in C99/extension modes, retain
spelling during macro substitution/stringization/pasting and normalize
before returning cooked tokens. Explicit C89 mode unchanged. No token
record or phase stream numbering change. Fix empty single-parameter
macro invocation and rescan pasted names with the active macro in the
hideset; remove obsolete preclassification. Three unchanged historical
upstream digraph/paste sources now have 22 KCC cells each, plus a new
22-cell strict C99 regression. Preprocessor/header guard 250/250,
policy 282/282 with 673 rejected controls, phase gate 88/88, text -E
round trip/dialect/three negative controls pass. All five DXRs validate;
KCC/KCPP 35622 words (+142), KPARSE 63086, KGEN 60764, KOPT 29881
unchanged. No BSS increase. Staged installation matches tested 73
files. Shared prefix, full matrix and native peak RAM not verified.
See pdp10-doc TOOLCHAIN/KCC-FREESTANDING-C99-20261201-V1.MD.

## v66i freestanding C99 header increment (2026-12-01)

All seven mandatory freestanding headers are now present; correct
stddef/va_list typedefs, strict offsetof and target predefined macros.
Strict header matrix 22/22, variadic guards 44/44 and 18/18, policy
282/282, split phase identity and all five native DXRs pass. KCC/KCPP
35480 words image+BSS (+33); KPARSE 63086, KGEN 60764, KOPT 29881
unchanged. Existing native warning count 15. No full C99 compliance,
full matrix, native guest RAM or shared installation claim. See
pdp10-doc TOOLCHAIN/KCC-FREESTANDING-C99-20261201-V1.MD.

## KCC HISTORICAL RUNTIME CLOSURE (2026-11-24, V43)

Commit b57fa3e rebases the v38 repair onto cdcadb0. Both signed and
unsigned integral DImode memory and ABI transfers use the duplicated
low-word sign bit; internal register arithmetic uses 71 value bits.
Nonnegative enums use the unsigned word-compatible integer type;
enumerator constants retain int. Small-magnitude wide division uses
native IDIV before the restoring divider, preserving signed results.

All six historical failures still reproduced before installation.
Rebased staged compiler: 6/6 repaired cells and 169/169 guards PASS,
plus seven existing ABI/language compatibility scripts. Installed
recheck: 6/6 PASS with unchanged step budgets. Installed hosted SHA256:
ec336dcde92a22311a2dba69d6940daea466a7296d4fc8668aebfef5106c6602.
Testkit de81287 records exact evidence. Zero active historical KCC
failures in the v28 cohort. No full sweep or native execution/RAM
measurement. Independent native KGEN edits remain separate.

## KCC AUTOMATIC INITIALIZER CALL LIVENESS (2026-11-24, V1917)

Both first-call parameter-liveness scanners in `ccdecl.c` now check
automatic declaration initializers instead of skipping executable
`N_DATA` nodes. Calls, VLA bounds, aggregate initialization and
unproven expressions stop the volatile-register fast path. Simple
call-free scalar initialization remains eligible. The preservation
capacity check also uses the same single-reference condition as the
subsequent parameter binding pass.

The v37d compiler miscompiled the DAIMOS PURE service PI wrapper:
its initial `mach_pi_disable()` call destroyed incoming AC arguments,
and the later TRANSITION update did not address the process pointer.
The corrected wrapper retains AC1--AC3 in preserved AC10--AC12 and
updates the descriptor through the saved pointer.

The standalone `kcc-init-abi-v1917` PDP-6 regression in daimos-testkit
fails on v37d (exit 1) and passes with optimization enabled and disabled
on the repaired compiler. The original v1612 PURE service regression,
including its unsafe READY negative control, also passes. No new
compiler data fields or target permanent RAM are required. The hosted
compiler build is warning-free; native KCC itself was not rebuilt.

Installed hosted compiler SHA256:
`934fdfcefd1eba0c0df9fdee1704f659dc60c3ce02ba1daec0d0111218049b13`.
Previous binary retained at
`$TMPDIR/kcc-init-abi-v1917.QNVdcI/kcc-before-v1917`.

## KCC RUNTIME REPAIRS (2026-11-24, V37D)

COMMITS B929249, F7D138C, C8618FB FIX UL SUFFIXES, GNU MEMORY BUILTIN
PROTOTYPES, FLOATING CONSTANT FOLDING, CONVERSION HELPER ARGUMENT
LIVENESS, DOUBLE COMPARISONS, WIDE SHIFT COUNTS, MULTIPLY BIT 70,
UNSIGNED REMAINDER COMPARISON, AND TWO-WORD SCALAR TRUTH.
CONSTANT LOGICAL RHS FOLDING AVOIDS A SYNTHETIC COMPARISON CRASH.
INSTALLED HOSTED SHA256:
6CC10D24CE39AD7FE2B9362F63EDAFE06BC04EA9F9B4906E94266CD39FB5C2C4.
STRICT INSTALLED REPLAY: 97/103 HISTORICAL RUNTIME CELLS PASS;
66/66 NEW REGRESSION CELLS PASS. SIX RUNTIME FAILURES REMAIN.
PRIME INTERVAL PASSED A LARGER-BUDGET DIAGNOSTIC, BUT STANDARD
BUDGET IS UNCHANGED. ENUM BIT-FIELD AND KARATSUBA UNION CASES OPEN.
NO FULL SWEEP OR GCC WORK. NATIVE EXECUTION AND RAM NOT MEASURED.

## NATIVE WIDTH LITERAL SUPPORT (2026-11-24, V36C)

KCC CODE COMMIT C9E688E IMPLEMENTS WIDE CHARACTER AND STRING LITERALS
WITH THE EXISTING 36-BIT INT AND WCHAR_T TYPE. MIXED PREFIXES PROMOTE
ONLY THE CURRENT LITERAL. ORDINARY STRINGS REMAIN ONE OCTET PER ELEMENT;
NINTH-BIT NARROW AND WIDE STRINGS USE TWO AND FIVE OCTETS RESPECTIVELY
IN THE EXISTING POOL. NO NEW PER-NODE FIELDS OR PERMANENT POOL.
KIR1 TRANSPORT PRESERVES EXPLICIT STORAGE FLAGS AND OCTET ORDER.
THE HOST SOURCE READER NOW PRESERVES BIT 7 IN BYTE FILES; PACKED
SEVEN-BIT ASCII AND C-SIX ARE UNCHANGED.

INSTALLED EXACT REPLAY: 44/44 HISTORICAL CELLS AND 22/22 NEW REGRESSION
CELLS PASS. KCC REMAINING COHORT: 103 RUNTIME, ZERO COMPILE/LINK.
HOSTED SPLIT PHASE -O/-N TRANSPORT AND FOUR NATIVE PDP-6 PHASE MODULE
CROSS-COMPILATIONS PASS. NATIVE EXECUTION AND RAM MEASUREMENTS REMAIN
UNVERIFIED. INSTALLED HOSTED BINARY SHA256:
58D1028F6CF42F5FC80A31DF8BC9EB5A02C17450B790BBCACEB33A6E1B550525.

## KCC HISTORICAL FAILURE SCOPE (2026-11-24, V36A)

GNU ZERO-SIZE AGGREGATES ARE INTENTIONALLY UNSUPPORTED IN KCC;
THEIR 22 HISTORICAL CELLS ARE EXCLUDED WITHOUT COUNTING THEM AS PASS.
GCC COVERAGE IS UNCHANGED. THE INSTALLED V35E C99 SCOPE RECHECK
PASSES FOUR MORE ORIGINAL CELLS. THE KCC BACKLOG IS 147 CELLS:
22 WIDE LITERAL COMPILATION FAILURES AND 125 RUNTIME FAILURES.
THE EXISTING 36-BIT INTEGER TYPE IS SUFFICIENT FOR WCHAR_T;
THE REMAINING WIDE LITERAL WORK IS NOT A NEW SCALAR TYPE.
NO COMPILER IMPLEMENTATION CHANGE WAS MADE IN THIS STEP.

## HOSTED KCC C99 AND GNU FRONT-END REPAIRS (2026-11-24, V35E)

CCSTMT NOW CREATES C99 CONTROL-STATEMENT AND SUBSTATEMENT SCOPES,
INCLUDING VLA CLEANUP AND LOOKAHEAD SYMBOL REBINDING. CCPP PRESERVES
LITERAL # IN OBJECT-LIKE MACROS. CCGEN2 CLASSIFIES COMPOUND LITERAL
LVALUE STORAGE BEFORE GENERATING ITS ADDRESS. GNU MODES ACCEPT VOID
RETURN EXPRESSIONS, __ALIGNOF__/__ALIGNOF, AND VOID POINTER ARITHMETIC
IN NATIVE C BYTE UNITS. STRICT MODES RETAIN THE REJECTIONS.
HOSTED CCLEX USES ONE STRTOD CONVERSION FOR DECIMAL LITERALS INSTEAD
OF ROUNDING EACH DIGIT; THE NATIVE LEXER IS NOT CHANGED BY THAT PATH.
THE TARGET EXPONENT RANGE AND THE EXISTING 53-BIT HOST DOUBLE
INTERMEDIATE LIMIT REMAIN UNCHANGED.

ALL 62 SELECTED HISTORICAL KCC CELLS PASSED THE INSTALLED V35E REPLAY.
THE STAGED VLA/MACRO GUARD SUITE PASSED 88/88. THE ADAPTED NATIVE
FLOATING RANGE TEST AND GNU ALIGNMENT/VOID POINTER TEST PASSED ALL 22
KCC PROFILES IN STAGING. HOSTED BINARY SHA256:
61784964A4044FFDC7FCA2906F070FDEBE44EA207DDD51C45CBA7C70950F3A9C.
CODE COMMIT 178DAC0. NATIVE COMPILER EXECUTION IS NOT CLAIMED.

## KCC MACRO ARGUMENT RECURSION SUPPRESSION (2026-11-24, V34)

CCPP.C MARGS() NOW PRESERVES IS_MHID ON IDENTIFIER TOKENS COPIED
FROM AN ALREADY EXPANDED REPLACEMENT LIST. PREVIOUSLY TOKIZE()
DISCARDED THE MARKER, CAUSING RECURSIVE MACROS TO EXPAND AGAIN.
THE NESTED STPCPY ASSERTION IN HISTORICAL MACRO1.C NOW PASSES.
NO TOKEN FIELDS OR RUNTIME DEPENDENCIES WERE ADDED.

STAGED STRICT MACRO REGRESSION: 60/60 PASS. INSTALLED EXACT
CONSOLE-FREE HISTORICAL CPP REPLAY: 20/20 PASS (16 GCC, FOUR KCC).
THE PREVIOUS 50 HISTORICAL LINK-FAILURE CELLS ARE NOW CUMULATIVELY
CLOSED; NO FULL SWEEP OR NATIVE COMPILER VALIDATION IS CLAIMED.
INSTALLED KCC SHA256:
84C1C95A8C4CDDAE3C578930AC69AD784080188C529133D1E5F788BBF15AD621.
TESTKIT COMMIT BCAD78F RECORDS THE REGRESSION AND EXACT RESULTS.

## KCC STATIC INLINE REACHABILITY (2026-11-24, V32, HOSTED CROSS)

THE ORIGINAL `20011115-1.C` KCC LINKER BUG IS REPAIRED FOR THE
UNIX-HOSTED CROSS COMPILER. `CCSTMT.C` CONSTANT-FOLDS EQUALITY OF
TWO DESIGNATORS OF THE SAME FUNCTION AFTER ORDINARY TYPE CHECKS.
`CCGEN1.C` DOES NOT GENERATE A PROVABLY DEAD STATEMENT TAIL, EVEN
UNDER `-N`, BUT PRESERVES ANY SUFFIX CONTAINING A GOTO OR SWITCH
LABEL. THE ORIGINAL `FOO == FOO` NOW RETURNS TRUE WITHOUT EMITTING
A REFERENCE TO `FOO` FROM `BAR`.

TO FIX THE SECOND, INDEPENDENT CAUSE, `CCGEN.C` SPOOLS INTERNAL
`STATIC INLINE` FUNCTION BODIES INTO A TEMPORARY FILE ON HOST_UNIX.
IT RETAINS ONLY ONE SMALL METADATA RECORD PER DEFERRED DEFINITION
AND ITS ACTUALLY EMITTED SYMBOL REFERENCES; NO PARSE TREE OR FULL
ASSEMBLER BODY REMAINS IN RAM. ROOT CODE AND DATA MARK REFERENCED
SYMBOLS, A BOUNDED MONOTONE REACHABILITY CLOSURE SELECTS LIVE
DEFINITIONS, AND ONLY SELECTED BODIES ARE REPLAYED IN SOURCE ORDER.
`CCOUT.C` PRESERVES ASSEMBLER SEGMENT STATE AND ISSUES `.EXTERN`
ONLY FOR REAL LIVE SYMBOL DEPENDENCIES. REQUIRED RELOCATIONS ARE
NOT DISCARDED. THE DEAD `FOO` BODY AND ITS `UNDEFINED_REFERENCE`
DEPENDENCY ARE NOW ABSENT FROM THE OUTPUT IN BOTH OPT AND NOOPT.

THE UNMODIFIED FOUR ORIGINAL GUEST CELLS NOW PASS 4/4. TWO NEW
22-CELL REGRESSIONS VERIFY TRANSITIVE AND RECURSIVE INLINE USES,
FUNCTION POINTER INITIALIZATION, REQUIRED EXTERNAL `ABORT`
REFERENCES, ABSENCE OF DEAD EXTERNAL DEPENDENCIES AND PRESERVED
BRANCH/GOTO LABEL TARGETS. THE BROADER V32 STAGED KCC TESTKIT
SELECTION PASSES 216/216 FRESH STRICT CELLS, PLUS THE 22/22
INDEPENDENT BRANCH/LABEL REGRESSION. THE EXACT 34 ORIGINAL KCC
LINK-FAILING CELLS RETEST AS **30 PASS, FOUR LINK_FAIL**. THE
REMAINING FOUR NEED A REAL HOSTED `PUTS` CONSOLE; NO BARE-METAL
STUB WAS INTRODUCED.

INSTALLED KCC V32 SHA256:
`AAEB1D409DABC1C5ADE71C36F763CCA2727CBD86050CC5FC69B986227C160017`.
THE PREVIOUS INSTALLED V31 BINARY IS SAVED AT
`$TMPDIR/pdp10-kcc-inline-v32/kcc-before-v32`; THE COMPILER
FREESTANDING ARCHIVE IS BYTE-FOR-BYTE UNCHANGED.

THE DEFERRED-EMISSION IMPLEMENTATION IS GUARDED BY HOST_UNIX;
NATIVE DAIMOS KGEN NEEDS AN EQUIVALENT SPOOL BASED ON ITS VERIFIED
FILE SERVICES, NOT AN UNVERIFIED `TMPFILE()` DEPENDENCY. NATIVE
KGEN HAS NOT BEEN CLAIMED REPAIRED. ORIGINAL GNU EXTENDED-ASM
CONSTRAINT SYNTAX FAILS ON BOTH V31 AND V32 AS A SEPARATE
UNIMPLEMENTED FRONT-END FEATURE. SEE TESTKIT HISTORY
`PDP10-KCC-STATIC-INLINE-REACHABILITY-20261124-v32.md`.

## KCC FUNCTION-MACRO AND ALLOCA REPAIRS (2026-11-24, V30/V31)

THE INSTALLED KCC NOW CORRECTLY RESCANS FUNCTION-LIKE MACRO
INVOCATIONS THAT CROSS THE END OF AN ENCLOSING REPLACEMENT LIST.
THE NARROW V30 `CCPP.C` FIX RESTORES MACRO ELIGIBILITY ONLY AT THAT
BOUNDARY, WHILE PRESERVING OBJECT-LIKE RECURSION HIDING. THE ORIGINAL
GCC HISTORICAL `MACRO3.C` AND NEIGHBOR `MACRO6.C` NO LONGER LEAVE
AN UNDEFINED EXTERNAL `C`; THE NEW 22-CELL KCC MACRO REGRESSION
ALSO PASSES. THE ORIGINAL `STRP1.C` STRINGIFICATION REMAINS
`"1+H(2)"` (LOWERCASE IN THE SOURCE), NOT AN OVEREXPANDED STRING.

V31 SUPPORTS UNDECLARED DIRECT `ALLOCA(SIZE)` AND
`__BUILTIN_ALLOCA(SIZE)` AS REAL CALLER-FRAME ALLOCATIONS, USING
THE EXISTING VLA FRAME AND PRESERVED AC14 ANCHOR. IT ROUNDS 9-BIT
C BYTE SIZES TO 36-BIT STACK WORDS, RETURNS A NATIVE NINE-BIT BYTE
POINTER, AND RESTORES SP FROM AC14 ON RETURN. NO EXTERNAL ALLOCA
HELPER, NEW GLOBAL DATA BUFFER OR HOSTED LIBRARY DEPENDENCY IS
INTRODUCED. THE UNUSED EXTERN DECLARATION IS NO LONGER EMITTED.

THE UNCHANGED ORIGINAL `20020314-1.C` (22 CELLS), NEW REAL STORAGE
AND LIFETIME REGRESSION (22 CELLS), ORIGINAL HISTORICAL MACRO CASES
(8 CELLS), NEW MACRO REGRESSION (22 CELLS), AND TWO EXISTING VLA
SOURCES (44 CELLS) MAKE UP A **118/118** STRICT PASSING TESTKIT
SUITE. THE WHOLE SET WAS EXECUTED AFRESH WITH BOTH STAGED AND
INSTALLED KCC, FOUR PARALLEL JOBS, ZERO OLD-GREEN CHECKPOINTS.
THE INSTALLED KCC SHA256 IS
`FDC96AB684E5575F8759FB4042354230D15388189F41C2EDAED799B8136E4D29`.
THE PREVIOUS BINARY WAS SAVED IN
`$TMPDIR/pdp10-kcc-linker-v31/kcc-before-v31`.
THE CORE COMPILER FREESTANDING ARCHIVE REMAINS UNCHANGED.

THE FRESH 34-CELL HISTORICAL KCC LINK-ERROR RECHECK NOW REPORTS
26 PASS AND EIGHT REAL LINK_FAIL. FOUR NEED KCC REACHABILITY-AWARE
STATIC-INLINE FUNCTION EMISSION; FOUR NEED A REAL HOSTED `PUTS`
CONSOLE (NOT A FAKE FREESTANDING STUB). THESE ARE NOT FIXED AND
NO FULL COMPILER SWEEP HAS BEEN CLAIMED. TESTKIT EVIDENCE:
`HISTORY/PDP10-KCC-LINKER-MACRO-ALLOCA-20261124-V31.MD`.

## KCC WIDE-COMPARE RETURN AND PRESERVED MULTIPLY SCRATCH (2026-11-24, V24/V25)

TWO OPTIMIZER-ONLY RUNTIME TIMEOUT FAMILIES HAVE BEEN CORRECTED IN
`CCGEN2.C`, WITHOUT CHANGING GUEST INSTRUCTION OR WALL-CLOCK LIMITS.

V24: 71-BIT SIGNED/UNSIGNED RELATIONAL BRANCHES EMIT THEIR FINAL
`JUMPN FLAG,.+2` DIRECTLY THROUGH `CODESTR()`. THE SUBSEQUENT FALSE
EDGE `P_JRST` WAS LEFT IN THE PEEPHOLE BUFFER. A REACHABLE THEN-ARM
`RETURN BL;` COULD BE DISCARDED BY `DEADJUMP()` AS DEAD CODE, SINCE
IT SAW ONLY AN UNCONDITIONALLY-EXECUTED BUFFERED JRST. `GBOOLEAN()`
NOW FLUSHES THAT JRST AT THE WIDE RELATIONAL BOUNDARY, BEFORE CODE
GENERATION OF THE REACHABLE RETURN. NO CHANGE TO ORDINARY ONE-WORD
PREDICATES OR CALLING CONVENTIONS WAS REQUIRED.

V25: `GDIMODEMUL()` ISSUED `MUL 7,6`, WHICH WRITES BOTH AC7 AND
AC10. THE SCRATCH FINDER USED `RFREE()`, WHICH DOES NOT TRACK
CALLEE-PRESERVED REGISTER VARIABLES. AC10 HELD A LIVE RESULT_TYPE
POINTER, SO THE MULTIPLICATION DESTROYED IT AND SUBSEQUENT STORES
CORRUPTED GUEST MEMORY. `GDIMODE_TRY_AC()` AND `GDIMODE_TRY_PAIR()`
ARE NOW BOUNDED TO VOLATILE EXPRESSION ACCUMULATORS AC1..AC7 AND
HONOR DIRECT ARGUMENT PRESERVATION. THE PRODUCT AC PAIR IS RESERVED
BEFORE THE CROSS-PRODUCT SCRATCH. UNDER REGISTER PRESSURE, THE
EXISTING VREG SPILL/RELOAD PATH REESTABLISHES A LEGAL PAIR; NO
PERMANENT REGISTER, RAM BUFFER OR RUNTIME LIBRARY WAS ADDED.

THE DIVISION/MODULO GENERATOR REQUIRES MORE THAN SEVEN SCRATCH ACS.
AN EARLY OVER-BROAD VOLATILE-ONLY ALLOCATOR EXPERIMENT THEREFORE
FAILED ALL 22 KCC PROFILES OF THE EXISTING 71-BIT DIVMOD TEST AT
COMPILE TIME. THIS WAS DETECTED DURING THE EXPANDED REGRESSION SWEEP
AND NOT ACCEPTED. THE FINAL DESIGN USES A SEPARATE BOUNDED
`GDIMODE_TRY_SAVED_AC()` ALLOCATOR FOR THE RESTORING DIVIDER ALONE:
IT MAY ALLOCATE PRESERVED AC10..AC14 ONLY BECAUSE THE DIVIDER
ALREADY PUSHES AND RESTORES EVERY SUCH SCRATCH. ORDINARY INLINE
COMPARISON AND MULTIPLICATION STILL USE VOLATILE AC1..AC7.
THIS ALSO EXCLUDES THE RESERVED AC15/16 FROM THE DIVIDER SEARCH.

THE FINAL INSTALLED KCC WAS REBUILT WITH THIS SEPARATE DIVIDER
ALLOCATION PATH AND PASSED A FRESH **440/440** KCC-CELL STRICT
REGRESSION SWEEP OF 20 EXISTING LONG-LONG, DIMODE, DIVISION,
MODULO, COMPARISON, SHIFT AND RELATED SEMANTIC SOURCES. THE FIRST
OVER-BROAD ALLOCATOR'S 22 DIVMOD COMPILER ICE RESULTS ARE GONE.
NO PRIOR GREEN CHECKPOINT WAS SKIPPED.
THE FOUR-SOURCE TIMEOUT ACCEPTANCE WAS THEN INDEPENDENTLY REPEATED
WITH THE FINAL REBUILT COMPILER: **88/88 PASS**, FOR **528/528**
TOTAL FRESH, DISTINCT KCC CELLS ACROSS BOTH CHECKPOINT SELECTIONS.
HISTORICAL V25 INSTALLED `$HOME/cross/bin/kcc` SHA256 (SUPERSEDED BY V31):
`1045034ddd9cc98b61232366bbbe291d3d1f2d5d2b4e48d3f5cfce578927a64f`.

THE TWO ORIGINAL UPSTREAM TESTS `20020402-3.C` AND `20001203-2.C`,
AND THEIR TWO NEW FOCUSED RED-OLD/GREEN-NEW TESTKIT REGRESSIONS,
PASS **88/88** INSTALLED-KCC PDP-6/KA10/KI10/KS10 PROFILE CELLS,
STRICT EXIT POLICY. THE ORIGINAL 22 KCC TIMEOUT RECORDS ARE
CONFIRMED REPAIRED. THE HISTORICAL 135-TIMEOUT SNAPSHOT IS NOW
FULLY ACCOUNTED FOR ACROSS GCC AND KCC, BUT THAT DOES NOT ASSERT
THAT ALL CURRENT COMPILER RUNTIME FAILURES ARE RESOLVED.

SEE PDP10-TESTKIT HISTORY
`PDP10-KCC-WIDE-CONDITIONAL-RETURN-20261124-v24.md` AND
`PDP10-KCC-MULTIPLY-PRESERVED-REGISTER-20261124-v25.md`.

## KCC GNU MEMORY BUILTINS AND STATIC LINKAGE (2026-11-23, V13)

KCC NOW RECOGNIZES THE EXACT GNU CALL NAMES `__builtin_memcpy`,
`__builtin_memset`, AND `__builtin_strcmp` WHEN USED AS UNDECLARED
FUNCTIONS. CCSTMT.C GIVES THEM CORRECT POINTER/SIZE PARAMETER TYPES;
CCOUT.C EMITS CALLS TO THE EXISTING FREESTANDING MEMCPY, MEMSET, AND
STRCMP ENTRY POINTS. THERE ARE NO NEW RUNTIME HELPERS OR TEST STUBS.

BUILTIN SYMBOLS RETAIN THEIR OWN COMPILER IDENTITIES. IN LONG-IDENTIFIER
ASSEMBLER MODE, INTERNAL-LINKAGE SYMBOLS RECEIVE A '$' PREFIX SO A
SOURCE-DEFINED STATIC STRCMP (OR MEMCPY/MEMSET) CANNOT INTERCEPT AN
EXPLICIT GNU BUILTIN CALL. HISTORICAL SIXBIT INTERNAL MAPPING IS
UNCHANGED FOR LEGACY NONLONG MODE.

ALL 110 KCC CELLS IN FIVE UNMODIFIED GCC UPSTREAM SOURCES PREVIOUSLY
FAILED TO LINK WITH UNDEFINED `__builtin_*` SYMBOLS. USING A STAGED
KCC AND THE ACTUAL INSTALLED FREESTANDING LIBRARY, ALL 110 NOW PASS
TARGET COMPILATION, LINKING AND EXECUTION. THE NEW C89 SHADOWING
REGRESSION PASSES ALL 22 KCC CELLS; 16 ADJACENT STATIC-LINKAGE
COMPILATION CHECKS MATCH THE OLD INSTALLED KCC STATUS EXACTLY.

RESULTS AND REPRODUCTION ARE IN PDP10-TESTKIT HISTORY
`KCC-GNU-MEMLIB-UPSTREAM-RETEST-20261123-v13.md`, WITH FINISHED
DOCUMENTATION IN PDP10-DOC TOOLCHAIN
`KCC-GNU-MEMORY-BUILTINS-20261123-V13.MD`.

THE INSTALLED COMPILER IN `$PDP10_PREFIX` WAS NOT REPLACED.
THE NATIVE DAIMOS PHASE BUILD IS NOT CLAIMED VERIFIED BY THESE HOSTED
AND TARGET-EXECUTION CHECKS.

## KCC GAS TWO-WORD FLOAT LITERALS WITHOUT DAS RAM GROWTH (2026-11-23, V1843)

THE KI10/KS10 GCC-TO-KCC FLOATING STRUCT ABI TEST EXPOSED KCC'S
HISTORICAL TWO-LINE INSTRUCTION LITERAL OUTPUT, FOR EXAMPLE
`DMOVE 6,[0202400000000` FOLLOWED BY `0]` ON THE NEXT LINE.
DAS ALREADY ACCEPTS THE EQUIVALENT ONE-LINE `DMOVE
6,[0202400000000,0]`, BUT NOT THE SPLIT SOURCE OPERAND.
DMOVE/DMOVEM THEMSELVES WERE VALID.

`ccout.c` NOW EMITS A COMMA BETWEEN THE TWO WORDS OF GAS-DIALECT
CODE LITERALS, INCLUDING BOTH MAPPED AND UNMAPPED CONSTANT PATHS.
STATIC TWO-WORD DOUBLE DATA STILL EMITS AS TWO DISTINCT DATA WORDS;
NON-GAS OUTPUT PRESERVES ITS HISTORICAL FORMAT. THIS DOES NOT ADD
A RUNTIME ADAPTER OR INCREASE DAIMOS/DAS RESIDENT MEMORY.

THE V1843 KI10/KS10 NATIVE REAL-CPU TEST PASSES ALL FOUR KCC
NOOPT/OPT CELLS, CHECKING ORIGINAL DAS ASSEMBLY, DOUBLE-LITERAL
INSTRUCTIONS, AND INITIALIZED DOUBLE DATA. THE V1840 CROSS-COMPILER
FLOAT/DOUBLE-CONTAINING STRUCTURE ABI TEST PASSES ALL 32 MIXED
DIRECTIONS/CPU/OPTIMIZATION CELLS, AS DOES THE V1842 NATURALLY
ALIGNED 9-BIT BYTE/36-BIT WORD AGGREGATE ABI TEST (32 CELLS).
ALL THREE WERE REPEATED AGAINST THE INSTALLED COMPILER.

THE ORIGINAL DAS SOURCE/BINARY WAS RESTORED AFTER A REJECTED
READER-EXPANSION EXPERIMENT. UNMODIFIED NATIVE DAS PHASE1 IS
ALREADY OVER ITS 034000-OCTAL-WORD RESIDENT LIMIT AT 035216;
THE PRODUCER-SIDE FIX DOES NOT GROW IT. THAT SEPARATE NATIVE
SIZE ISSUE REMAINS OPEN.

INSTALLED KCC SHA256:
`d40828f32210ab6128614b10e35780e6588675d7524f612d4af28b43e1aaa6ba`.
PREVIOUS BINARY:
`~/backups/kcc-gas-double-literal-v1843-20261123/`.
SEE `pdp10-doc/TOOLCHAIN/
KCC-GAS-DOUBLE-LITERALS-FLOAT-AGGREGATE-20261123-V1843.MD`.

## PDP-6 INDIRECT-CALL TARGET SAVED ACROSS ARGUMENT LOWERING (2026-11-23, V1830)

KCC'S ORDINARY INDIRECT-CALL GENERATOR PREVIOUSLY LOADED THE FUNCTION
TARGET INTO AC16 BEFORE EVALUATING ARGUMENTS. PDP-6 BYTE-POINTER
ADJUSTMENT EXPANSIONS ALSO USE AC16 AS SCRATCH, AND CLOBBERED A LIVE
COMPARATOR TARGET. IN A SOURCE-BUILT DAIMOS PDP-6 GUEST, GCC CALLING
KCC-BUILT LIBC `qsort()` TRAPPED WITH `UUO 777740000007
350000000071`, SHELL STATUS 126. A BARE-METAL STEP TRACE FOUND
`PUSHJ 17,0(16)` AT PC 002455 WITH AC16=0 WHILE AC13 STILL HELD
THE VALID COMPARATOR TARGET 001007.

`ccgen2.c:gcall()` NOW EVALUATES EACH INDIRECT DESIGNATOR ONCE,
PUSHES THE COMPUTED TARGET DIRECTLY TO ONE TEMPORARY STACK WORD,
AND RELOADS AC16 IMMEDIATELY BEFORE THE INDIRECT PUSHJ. THE STACK
SLOT IS REMOVED AFTER OUTGOING ARGUMENTS. THIS HANDLES BYTE-POINTER
SCRATCH USE AND CALLS WITH MORE THAN FOUR ARGUMENT WORDS WITHOUT
ADDING GLOBAL DATA OR AN ABI ADAPTER.

NEW `daimos-testkit` V1830 REGRESSION TESTS PASS ALL EIGHT PDP-6,
KA10, KI10 AND KS10 NOOPT/OPT CELLS, INCLUDING A FIVE-ARGUMENT
INDIRECT CALL WITH A STACK ARGUMENT, A NESTED CALL EVALUATED INSIDE
ARGUMENTS AND A ZERO-ARGUMENT INDIRECT CALL. THE PRE-FIX INSTALLED KCC
FAILED THE PDP-6 NOOPT CASE; THE REPAIRED COMPILER PASSES.
THE REAL SOURCE-BUILT DAIMOS `daimos-gcc-kcc-qsort-v1829` GUEST
NOW PASSES WITH THE REPAIRED KCC, INCLUDING GCC COMPARATOR CALLBACKS,
RECORD PRESERVATION AND PROCESS EXIT STATUS ZERO. A REGENERATED
DAIMOS `libc.a` ALSO BUILDS WITH THE REPAIRED INSTALLED KCC.

THE COMPILER-ONLY INSTALL UNDER `$PDP10_PREFIX/bin/kcc` MATCHES
THE BUILT EXECUTABLE SHA256
`bc2781c96189c04e893d714873f64e7ffa108a800a30d240dbcb1045eb6ba273`.
THE PRE-FIX BINARY WAS BACKED UP UNDER
`~/backups/kcc-before-indirect-target-v1830-20261123/`.
OTHER KCC/GCC VARIADIC AND GENERAL LIBC ABI CLAIMS REMAIN SEPARATE.

## PDP-6 DIRECT ABI PARAMETER LIVENESS THROUGH CALLS (2026-11-21, V3)

KCC NOW PASSES THE COMPLETE ACTIVE C89 9/18/36-BIT POINTER
TORTURE REPLACEMENT IN BOTH REAL PDP-6 NOOPT AND OPT GUESTS.
THE THIRD, INDEPENDENT BUG WAS IN `ccdecl.c` DIRECT ABI
PARAMETER PROMOTION: A PARAMETER USED BOTH IN AN INDIRECT
CALL AND AFTER IT COULD BE TREATED AS DEAD AT THE FIRST
CALL. THE INCOMING AC1 WAS THEN REUSED BY THE CALL, AND A
LATER BYTE-POINTER COMPARISON READ A TRANSIENT STACK WORD
ADDRESS INSTEAD OF THE ORIGINAL S=9 POINTER. REAL PDP-6
COMPARISON WORDS WERE `001100002503` AND `000000001511`.

THE FIRST-CALL-DROP OPTIMIZATION NOW REQUIRES EXACTLY ONE
COMPLETED-TREE PARAMETER REFERENCE BEFORE RETAINING AN
INCOMING CALL-VOLATILE ARGUMENT AC. MULTI-READ PARAMETERS
USE THE EXISTING NORMAL PRESERVED-AC BINDING. THE EXACT
ONE-READ ZERO-COPY FAST PATH REMAINS ENABLED; NO PERMANENT
RAM, ADDITIONAL OBJECT FORMAT OR RUNTIME LIBRARY WAS ADDED.

FOUR INDEPENDENT C89 POINTER TEST SOURCES PASS ALL SIX
KCC/GCC PDP-6 OPTIMIZATION PROFILES EXCEPT THE LARGER
TORTURE SOURCE'S FOUR KNOWN GCC FAILURES. THE LARGE SOURCE
ITSELF PASSES BOTH KCC NOOPT AND KCC OPT, WITH `fail_id=0`.
THE THREE KS10 STACK/DIRECT/DEEP CALL ABI GATES PASS AND
THE ORIGINAL 71-BIT CONVERSION EVIDENCE REMAINS VALID.

THE HISTORICAL `old.tort.c` WAS REMOVED AND REPLACED WITH
AN ACTIVE C89 COMPANION. GCC O0 STILL FAILS DECIMAL ID 21;
GCC O1/O2/OS FAIL DECIMAL ID 28. THE ORIGINAL P1 SLOT
REMAINS BLOCKED. THE FULL SWEEP REMAINS DEFERRED.

## PDP-6 POLYMORPHIC POINTER EQUALITY REGISTER LIVENESS (2026-11-21, V2)

THE OPTIMIZED KCC BOOL CODE GENERATOR PREVIOUSLY LOST THE FIRST
S=18 POINTER WHILE CANONICALIZING THE SECOND OPERAND OF `==`/`!=`.
THE `gptrcanoncmp()` PATH MAY EMIT LABELS AND NEED PHYSICAL
SCRATCH ACCUMULATORS. AN OPTIMIZED REAL PDP-6 GUEST RECORDED
IDENTICAL INPUT AND RETURN POINTER WORDS (`002200002402`), YET
GENERATED A `CAME` BETWEEN A CLOBBERED S-FIELD SCRATCH REGISTER
AND THE SECOND POINTER. THIS WAS A COMPILER REGISTER-LIVENESS BUG,
NOT INVALID C89 POINTER COMPARISON SEMANTICS.

`gboolop()` NOW HOLDS THE FIRST COMPLETED CANONICAL POINTER
IN ONE TEMPORARY STACK WORD WHILE THE SECOND CANONICALIZATION
RUNS, RELOADS IT WITH BOTH VREGS LIVE, AND POPS THE TEMPORARY
*BEFORE* GENERATING THE SKIP INSTRUCTION. NO SKIP CAN OMIT
STACK CLEANUP. NO PERMANENT RAM TABLE OR CALL-SITE HELPER WAS
ADDED. THE THREE-ARGUMENT HALFWORD POINTER TEST NOW PASSES
ALL SIX KCC/GCC PDP-6 PROFILES, AS DOES THE EARLIER INDIRECT
`void *` ROUNDTRIP TEST. THE LARGER REPLACEMENT
`pdp10-byte-pointer-torture-v1.c` NOW PASSES UNDER KCC OPT.

THE FULL REPLACEMENT REMAINS A GENUINE RUN_FAIL IN KCC NOOPT
(DECIMAL ID 10; SIMH PRINTS OCTAL `000000000012`), AND IN
GCC O0 (ID 21) AND GCC O1/O2/OS (ID 28).
THE HISTORICAL ORIGINAL `old.tort.c` REMAINS BLOCKED IN THE
P1 LEDGER. ALL THREE SEPARATE KS10 MIXED-ABI REGRESSIONS PASS;
EXISTING GCC/KCC ORIGINAL CONVERSION EVIDENCE IS UNCHANGED.

## PDP-6 VOID-POINTER PRESERVATION ACROSS FUNCTION BOUNDARIES (2026-11-21, V1)

THE `ccgen2.c` POINTER-CAST LOWERER NOW PRESERVES THE ORIGINAL
SELF-DESCRIBING POINTER WORD WHEN CONVERTING `void *` TO `void *`.
THE OLD PATH COULD RESYNTHESIZE AN S=9 POINTER DURING A VOLATILE
`void *` LOCAL STORE/RELOAD, EVEN WHEN THE CALLER PASSED A NATIVE
S=18 POINTER. THIS DESTROYED THE ORIGINAL ELEMENT WIDTH AND
THE DATA ADDRESS. TYPE ERASURE IS NOT PERMISSION TO RE-ENCODE
THE POINTER AS A CHARACTER POINTER.

THE NEW PATH IS A TRUE NO-OP WITH NO INSTRUCTIONS, HEAP, STACK,
OR ADDITIONAL RUNTIME TABLES. THE C89 `pdp10-void-pointer-roundtrip-locator-v1.c`
EXECUTES ON THE REAL PDP-6 GUEST IN ALL SIX KCC/GCC PROFILES:
KCC NOOPT/OPT NOW BOTH PASS, WHERE EACH PREVIOUSLY FAILED WITH
MASK `01002` (OCTAL, 18-BIT POINTER IDENTITY AND DATA).
GCC O0/O1/O2/OS CONTINUE TO PASS. THE THREE INSTALLED v1735
KCC/GCC KS10 MIXED STACK/DIRECT/DEEP ABI GATES ALSO PASS,
AS DOES THE IMMUTABLE HISTORICAL `conversion.c` EVIDENCE.

THE LARGER `pdp10-byte-pointer-torture-v1.c` IS STILL NOT
RESOLVED: KCC NOOPT STILL FAILS AT DECIMAL ID 10 (OCTAL `012`),
WHILE KCC OPT AT THIS HISTORICAL CHECKPOINT FAILED AT DECIMAL
ID 12 (OCTAL `014`). THEY ARE DIFFERENT POINTER FAILURES.
THE GCC MODES RETAIN THEIR OWN
DISTINCT FAIL IDS. THE HISTORICAL P1 `old.tort.c` IS STILL
BLOCKED; NO FULL SWEEP IS CLAIMED.

## KCC GCC-ABI PURE STACK SUFFIX (2026-11-21, V1735)

THE DIRECT ONE-WORD ARGUMENT PATH NOW EMITS PDP-10 PUSH FOR A PURE
STACK-ONLY ARGUMENT SUFFIX WHEN NO STACK ARGUMENT IS AN INCOMING
REGISTER IDENTIFIER. THE RESERVED-SLOT PATH REMAINS IN USE FOR
SIDE-EFFECTING OR NESTED CALLS AND FOR STACK-PASSED REGISTER
IDENTIFIERS. THE STACK OFFSET AND CALL CLEANUP STILL ACCOUNT FOR
THE EXACT NUMBER OF OUTGOING WORDS; NO NEW STATIC OR HEAP STATE.

THE VERSIONED PDP10-TESTKIT V1735 PHYSICAL FIVE/SIX-ARGUMENT,
NESTED-CALL, MIXED-CALL-DEPTH AND DIRECT KCC/GCC ABI GATES PASS.
WITH DAIMOS DSH TWO-WORD P10FOLD, THE IMAGE IS 035751 OCTAL,
BSS 001763, BELOW THE 036000 EXEC LIMIT. THE UNMODIFIED INSTALLED
KCC PRODUCES 036154 WITH THE SAME FOLD FLOOR (NEGATIVE CONTROL).

## PDP-6 KCC ORIGINAL CONVERSION.C FULL NATIVE PASS (2026-11-21, V2)

THE UNCHANGED UPSTREAM `conversion.c` NOW PASSES BOTH NATIVE PDP-6
KCC NOOPT AND OPT GUEST PROFILES WITH THE REAL COMPILER AND REAL
FREESTANDING FP ABI.  THE ORIGINAL HISTORICAL ABORT ASSERTIONS
ARE INTACT.  EIGHT INDEPENDENT SIGNED, UNSIGNED, CONSTANT-FOLDING,
AND D-FORMAT CONVERSION REGRESSIONS PASS ALL SIX KCC/GCC PDP-6
COMPILER PROFILES: 48 ADDITIONAL NATIVE GUEST PASS.

THREE OWNING COMPILER ERRORS WERE CORRECTED:
1. `cceval.c` NOW NORMALIZES INTEGER CONSTANTS TO THEIR DECLARED
   PDP-10 TARGET WIDTH BEFORE HOST FLOATING CONVERSION.  FOLDING
   `(float)~0U` MUST USE THE 36-BIT VALUE, NOT A HOST 64-BIT MASK.
2. `ccout.c` NOW CONSTRUCTS THE CANONICAL 36+35-BIT PDP-10
   D-FORMAT CONSTANT WORD PAIR IN BOTH STATIC DATA AND LITERALS.
   NEGATIVE VALUES USE A FULL TWO-WORD TWO'S COMPLEMENT WITH
   CARRY FROM THE LOW CONTINUATION WORD.
3. `ccgen2.c` SELECTS REAL ABI HELPERS FOR SIGNED 36-BIT INTEGER
   TO DOUBLE AND SIGNED DOUBLE TO 36-BIT INTEGER.  THE SEPARATE
   `runtime/libc/kcc-libc-fp36-signed-df-pdp6-v1.s` PROVIDES
   `__kcc_floatsidf` AND `__kcc_fixdfsi`, REUSING THE PREVIOUSLY
   VALIDATED UNSIGNED FULL-PRECISION D-FORMAT HELPERS.  ITS
   VERSIONED ARCHIVE `libp10fp36-signed-df-pdp6-v1.a` HAS SHA256
   `fad2b3371567a2dde082bfbe2227220cd183ec9322eef6eaba763efd5f252b73`.
   BOTH KCC/GCC INSTALLED COPIES ARE BYTE-IDENTICAL.  THE
   PREVIOUS `libp10fp36-pdp6-v1.a` AND `libp10c-v2.a` ARCHIVES
   REMAIN BYTE-FOR-BYTE UNCHANGED.

THIS CLOSES THE **KCC PDP-6 ORIGINAL EXECUTION**, NOT THE
WHOLE HISTORICAL P1 SOURCE: GCC O0/O1/O2/OS STILL FAIL TO LINK
ON THE GENUINE MISSING GNU 71-BIT `__fixunssfdi` HELPER.
THEREFORE P1 CONSTRUCTION REMAINS 55 COVERED / 12 BLOCKED.
OTHER PDP-10 CPU TARGETS AND A FULL SWEEP ARE NOT CLAIMED.

## NATIVE PDP-6 SIGNED/UNSIGNED 36-BIT FP CORRECTION (2026-11-20, V1)

THE PDP-6/KA10 OUTPUT PATH'S OLD FSC-ONLY INTEGER-TO-FLOAT
CONVERSION RETURNED AN UNNORMALIZED FRACTION, AND ITS OLD
FIX PATH COULD NOT HANDLE THE SIGNED MINIMUM OR AN UNSIGNED
RESULT WITH BIT 35 SET.  ADDITIONALLY, UNSIGNED SI-TO-DF
CONVERSION DISCARDED LOW INTEGER BITS.  THESE ARE REAL
COMPILER/ABI ERRORS, NOT TEST OBLIGATIONS TO WEAKEN.

THE KCC CODE GENERATOR `ccgen2.c` NOW SELECTS AN ACTUAL
ABI HELPER CALL FOR PDP-6 36-BIT SIGNED AND UNSIGNED SF
CONVERSIONS AND UNSIGNED D-FORMAT CONVERSIONS, WITH NORMAL
REGISTER-SPILL/LIVENESS CONTROL AND EXACT ARGUMENT WORDS.
THE SIX REAL ENTRY POINTS LIVE IN THE SEPARATE VERSIONED
`runtime/libc/kcc-libc-fp36-pdp6-v1.s` AND ARCHIVE
`libp10fp36-pdp6-v1.a` (SHA256
`de4aa2f79db32c5c95747a658c2f4d6366e69efbb626b0f2ff3b21f847e2e7b2`).
THE KCC AND GCC FREESTANDING ARCHIVES MATCH BYTE-FOR-BYTE;
THE EXISTING `libp10c-v2.a` IS UNCHANGED.  THE HELPERS
USE BOUNDED STACK, NO HEAP, NO SYSCALLS AND NO WRITABLE
GLOBAL TABLES.  SIGNED SF REUSES THE VERIFIED UNSIGNED
MAGNITUDE CONVERTER FOR EXACT MINIMUM AND TIES-TO-EVEN.

TEN KCC PDP-6 NOOPT/OPT NATIVE GUEST RESULTS PASS FIVE
SIX-PROFILE CONVERSION ORACLES, INCLUDING SIGNED MINIMUM,
UNSIGNED MAXIMUM AND HALF-ULP ROUNDING.  THE UNCHANGED
UPSTREAM `conversion.c` IS STILL NOT COMPLETE: KCC NOOPT
ABORTS AT ORIGINAL SOURCE LINE 266 (SIGNED DF TO SIGNED
36-BIT MINIMUM), AND KCC OPT ABORTS AT LINE 58 (`fnear`
OF UPPER UNSIGNED TO SF).  DO NOT CLAIM ORIGINAL SOURCE
PASS OR COMPLETE D-FORMAT/71-BIT COVERAGE.  TESTKIT
EVIDENCE HAS 48 ACTUAL RESULTS, 230 SHA256-PINNED RAW
ARTIFACTS, AND 13 NEGATIVE CONTROLS.  P1 CONSTRUCTION
REMAINS 55 COVERED / 12 BLOCKED.  FULL SWEEP DEFERRED.

## REAL C-LOCALE ISPRINT/ISSPACE RUNTIME (2026-11-20, V1)

KCC NOW OWNS A PDP-6-COMPATIBLE, NO-HEAP, NO-STACK,
NO-WRITABLE-STATE C-LOCALE CLASSIFIER IN
`runtime/libc/kcc-libc-ctype-c-locale-v1.s`.  IT EXPORTS THE
REAL `isprint` AND `isspace` FUNCTIONS.  THE C-LOCALE RULES
APPLY OVER THE ENTIRE 9-BIT UNSIGNED CHAR DOMAIN (0000..0777)
AND EOF: PRINTABLE IS 040..0176, SPACE IS 011..015 OR 040.
THIS DOES NOT CLAIM UNICODE OR UTF-9 CHARACTER PROPERTIES.

THE INDEPENDENT ARCHIVE `libp10ctype-c-locale-v1.a` IS BUILT
AND INSTALLED INTO BOTH KCC AND GCC COMPILER FREESTANDING
DIRECTORIES FROM ONE KCC SOURCE, WITH EXACT BINARY PARITY
(SHA256 `790b064ecef6857d98c9a30b326c638af839b70931b19fc603fbe9b10aee99a3`).
THE EXISTING `libp10c-v2.a` REMAINS BYTE-IDENTICAL TO ITS
PREVIOUS ARCHIVE AND ITS HISTORICAL TEST EVIDENCE.  THE KCC
TARGET `ctype.h` NOW DECLARES `isprint` AS WELL AS `isspace`.

THE UNCHANGED HISTORICAL `991112-1.c` AND `980707-1.c` BOTH
PASS ALL SIX NATIVE PDP-6 KCC/GCC PROFILES, USING THE REAL
INSTALLED CLASSIFIER, NOT A TEST STUB OR AN OS LIBRARY.  A
SEPARATE TEST ALSO PASSES ALL SIX PROFILES FOR EVERY 9-BIT
CHARACTER VALUE, EOF, AND ACTUAL INDIRECT FUNCTION CALLS.
THE PREVIOUS MISSING-ISPRINT/MISSING-ISSPACE GUEST FAILURES
ARE PRESERVED AS HISTORICAL PRE-PROVIDER EVIDENCE.  THE
TESTKIT P1 CONSTRUCTION LEDGER NOW HAS 55 COVERED AND
12 BLOCKED HISTORICAL SOURCES; OTHER CPUS AND FULL UTF-9
CLASSIFICATION ARE NOT VERIFIED.

## KCC STDARG VA_END ARGUMENT EVALUATION (2026-11-20, V1)

KCC'S TARGET `self/include/stdarg.h` PREVIOUSLY DEFINED
`va_end(ap)` AS `((void)0)`.  THAT IS INCORRECT FOR AN ARGUMENT
EXPRESSION WITH SIDE EFFECTS: IN PARTICULAR, UPSTREAM
`va-arg-21.c` USES `va_end(**ap_ptr++)`, WHICH MUST ADVANCE
THE `va_list **` POINTER EVEN THOUGH THIS KCC ABI REQUIRES NO
RUNTIME `va_list` TEARDOWN.  THE PREVIOUS MACRO DISCARDED THE
ARGUMENT ENTIRELY.

THE MACRO NOW EXPANDS TO `((void)(ap))`, EVALUATING ITS ARGUMENT
EXACTLY ONCE WITHOUT ADDING ANY REQUIRED TEARDOWN OR A CALL.
THE GCC HEADER DELEGATION THROUGH `#include_next` IS UNCHANGED.
THE INSTALL TARGET `install-headers` WAS RUN WITH
`KCCLIBDIR=$PDP10_PREFIX/lib/kcc`; THE INSTALLED HEADER IS
BYTE-IDENTICAL TO THE CORRECTED SOURCE, SHA256
`f966aa2588b7d59dbf2bf704ffd87fb67097673455ee77fe86d8a75232f23e7f`.

THE PINNED PDP10-TESTKIT ORIGINAL HEADER AND NATIVE REPORTS
PREVIOUSLY RECORDED TWO REAL KCC PDP-6 `run_fail` RESULTS AT
`fail_id=4`.  WITH THE CORRECTED DEVELOPMENT SOURCE HEADER,
BOTH KCC NOOPT/OPT PDP-6 GUESTS PASS.  WITH THE CORRECTED
*INSTALLED* HEADER AND NO `KCC_INCLUDE_DIR` OVERRIDE,
ALL SIX KCC/GCC NATIVE PDP-6 PROFILES PASS, AND AN INDEPENDENT
KCC VARIADIC RETURN-TYPE TEST PASSES IN BOTH OPTIMIZATION MODES.
ALL GUESTS USE THE COMPILER-OWNED C LIBRARY; THE ORIGINAL
`va-arg-21.c` STILL NEEDS REAL HOSTED `malloc` AND `vprintf`
AND WAS NOT CLAIMED TO PASS.  OTHER CPUS, THE FULL VARARGS ABI
AND THE COMPLETE COMPILER MATRIX REMAIN UNTESTED.

## COMPOUND ASSIGNMENT / IDIV IMMEDIATE CORRECTNESS (2026-11-16, V1393)

KCC'S CONSTANT COMPOUND-ASSIGNMENT FOLDER INCORRECTLY REWROTE
`X *= -1`, SIGNED `X /= -1`, AND `X ^= -1` TO R-VALUE UNARY
EXPRESSIONS. A DISCARDED RESULT COULD THEN DELETE THE ENTIRE STORE;
EVEN WHEN A VALUE WAS USED, THE LVALUE WAS NOT UPDATED. THE SAME
ISSUE APPLIED TO FLOATING `*= -1.0` AND `/= -1.0`. CCEVAL.C NOW
RETAINS THE SEMANTIC COMPOUND ASSIGNMENT IN THESE CASES, PRESERVING
SINGLE EVALUATION OF COMPLEX LVALUES. NO NEW DATA STRUCTURES OR
TARGET RESIDENT STORAGE WERE ADDED.

AN INDEPENDENT FAILURE REMAINED AFTER THAT CORRECTION: FOLDING
`MOVE S,[-1]` FOLLOWED BY `IDIV R,S` INTO `IDIVI R,-1` MADE AN
UNSIGNED 18-BIT EFFECTIVE ADDRESS THE DIVISOR INSTEAD OF THE
SIGNED FULL-WORD -1. CCCODE.C NOW REFUSES THIS FOLD FOR NEGATIVE
OR ABOVE-18-BIT CONSTANT DIVISORS, WHILE PRESERVING LEGAL IMMEDIATE
DIVISORS AND THE ORIGINAL REGISTER DIVISION INSTRUCTION OTHERWISE.

THE PDP10-TESTKIT COMPOUND-NEGATING-ASSIGN-V1 REGRESSION EXECUTES
OPTIMIZED AND UNOPTIMIZED KCC OUTPUT ON PDP-6, KA10, KI10 AND KS10:
EIGHT EXECUTIONS PASS. THE TEST COVERS SIMPLE VALUES, POINTER
POST-INCREMENT LVALUES, UNSIGNED MULTIPLICATION, AND FLOATING
MULTIPLICATION/DIVISION. THE INDEPENDENT MINIMAL SIGNED-DIVIDE
CASE WAS OBSERVED FAILING AT -O BEFORE THE CCCODE FIX, WHILE -N
PASSED; THE CORRECTED BUILD PASSES ALL FOUR CPU TARGETS. NO COMPLETE
COMPILER MATRIX ACCEPTANCE IS IMPLIED.

## SYMBOLIC ADDI CONSTANT-INDEX FOLD (2026-11-10, V1392)

THE HOSTED KCC OPTIMIZER'S FOLDPLUS PASS CAN REWRITE A SYMBOLIC
`ADDI R,SYMBOL` INTO A SELF-INDEXED `MOVEI R,SYMBOL(R)`. DURING
DAIMOS PURE-RAM BACKING-RESTORE DEVELOPMENT, A LARGER OPTIMIZED
TEST FIXTURE EXPOSED A DEPENDENCY FAILURE: A CONSTANT ARRAY-ELEMENT
STORE TO `SWAP_SLOTS[1]` WAS EMITTED AS
`MOVEM 7,SWAP_SLOTS(1)` WITHOUT AN EFFECTIVE AC1 DEFINITION ON
THE EXECUTED PATH. THE EXPECTED DESTINATION WAS `SWAP_SLOTS+1`.
THE INCORRECT WRITE LOST A MOUNT-SLOT BIT OF AN IMMUTABLE EXECUTABLE
BACKING KEY. THIS WAS A COMPILER CODE-GENERATION ERROR, NOT A
PRODUCTION PURE-DROP OR VFS BUG.

CCOPT.C NOW USES A BACKWARD, CONTROL-FLOW-BOUNDARY-AWARE LOCAL
DEFINITION SCAN. IF THE ADDRESS REGISTER HAS AN UNSKIPPED IMMEDIATE
MOVE DEFINITION, WITH NO INTERVENING REGISTER CHANGE, CALL, JUMP OR
SKIP, FOLDPLUS EMBEDS THAT CONSTANT DIRECTLY INTO THE SYMBOLIC
18-BIT OFFSET AND USES NO RUNTIME INDEX REGISTER. ALL OTHER CASES
RETAIN THE ORIGINAL INDEXED FORM. NO NEW STATIC COMPILER TABLE OR
TARGET RESIDENT STATE IS ADDED. THIS IS NOT A BLANKET OPTIMIZER
DISABLE OR A CHANGE TO DAIMOS SOURCE.

AN OPTIMIZED HOST KCC BUILT WITH `-STD=C99 -FUNSIGNED-CHAR -O2`
HAS BEEN INSTALLED IN `$PDP10_PREFIX/BIN/KCC`. A FRESH RELEASE
BUILD PRODUCED AN IDENTICAL BINARY. ALL 21 FOCUSED DAIMOS
PURE-RAM/EXEC-IMAGE TESTS PASS ON HOST/PDP-6, INCLUDING THE V1391
CAPACITY-BOUNDED FULL RELOAD, MOUNT 18 AND V1392 CONSTANT SLOT
ASSEMBLY CHECK. FIVE TARGETED KCC ABI/RUNTIME/PARSER/FLOAT TESTS
PASS. THE OLD COMPILER WAS OBSERVED EMITTING THE WRONG INDEXED
STORE IN THE ORIGINAL DIAGNOSTIC LAYOUT; THE CURRENT SOURCE-LEVEL
V1392 REGRESSION ALSO CHECKS THE RESIDENT SLOT BUT NO LONGER
PROVOKES THAT EXACT FAILURE ON THE OLD COMPILER AFTER FIXTURE
CLEANUP. A MINIMAL, INDEPENDENT RED-OLD/GREEN-NEW PROGRAM REMAINS
DESIRABLE; NO FULL COMPILER MATRIX ACCEPTANCE IS CLAIMED.
THE OPTIONAL PDP10-TESTKIT BROAD VERIFY SWEEP WAS STARTED BUT
STOPPED AFTER AN INDEPENDENT AAP BATCH50 CPUSTATUS TIMEOUT.
THE TIMED-OUT AAP CHECK IS NOT COUNTED AS PASS AND IS NOT
ATTRIBUTED TO THIS SYMBOLIC ADDRESS FIX. THE RELEVANT FIVE
TARGETED KCC SCRIPTS COMPLETE SUCCESSFULLY.

## HOSTED 27-BIT TARGET FLOAT FOLDING AND KPCODE2 (2026-10-20)

THE HOST COMPILER NOW ROUNDS TS_FLOAT OPERANDS AND RESULTS AT THE
PDP-10 TARGET'S 27-BIT SIGNIFICAND INSTEAD OF C IEEE BINARY32'S 24 BITS.
COMPARISONS AND INTEGER/FLOAT CASTS PRESERVE THE SAME TARGET PRECISION.
UNSAFE FLOATING REASSOCIATION ACROSS VARIABLES IS DISABLED: SOURCE
ORDER CHANGES FINITE-PRECISION RESULTS. HOST LONG DOUBLE PROVIDES GUARD
AND STICKY BITS; ON HOSTS LACKING SUFFICIENT INTERMEDIATE PRECISION,
OPERATIONS ARE LEFT TO TARGET EXECUTION RATHER THAN INCORRECTLY FOLDED.

PDP-6 ROUNDED FADR/FSBR ARITHMETIC DOES NOT USE LITERAL/CAST TIES-TO-EVEN
ROUNDING. THE AAP PDP-6 MODEL ROUNDS POSITIVE HALFWAY ARITHMETIC UP AND
NEGATIVE HALFWAY ARITHMETIC TOWARD ZERO. THE SIMH PDP-6 NEGATIVE EXACT
HALFWAY ERROR HAS NOW BEEN CORRECTED WITH A PDP-6-ONLY FRACTIONAL
ROUND-UNIT FIX, DOCUMENTED AGAINST SAIL 10TO6.TED. THE ORIGINAL TEST
AND AN EIGHT-CASE CROSS-SIMULATOR SUITE PASS IN BOTH KCC MODES;
CORRECTED SIMH ALSO PASSES 24 THEORETICAL BOUNDARY CASES.

A SEPARATE ORIGINAL-HARDWARE QUESTION REMAINS: AAP RETURNS
0544000000003 FOR -134217728.0F + 1.0F, WHILE CORRECTED SIMH RETURNS
THE MATHEMATICALLY EXPECTED 0544000000001. SAIL 10TO6.TED ALSO
DESCRIBES PDP-6 LOSS OF LOW-WORD SIGNIFICANT BITS BEFORE NORMALIZATION.
AAP IS NOT DECLARED WRONG OR MODIFIED. THE EXPANDED AAP TEST REMAINS
MANUAL PENDING CORRELATION WITH DEC 166 CPU DRAWINGS.

FOR THE HOSTED COMPILER, PCODE FLOAT LITERALS NOW HOLD THE FINAL EXACT
36-BIT TARGET WORD IN THE EXISTING UNION FIELD, NOT HOST IEEE BINARY32.
KGEN/KOPT PHASE TRANSPORT THEREFORE USES THE VERSIONED KPCODE2 FORMAT,
REJECTING INCOMPATIBLE KPCODE1 FILES. HOST-ONLY NUMERIC HELPERS ARE
DEFINED ONCE IN CCOUTUTIL.C, SHARED BY KPARSE, KGEN, KOPT AND INTEGRATED
KCC, WITH NO TARGET RUNTIME MEMORY GROWTH.

SIMH AND INDEPENDENT AAP PDP-6 PASS THE SPECIALIZED TARGET-PRECISION
FOLDING REGRESSIONS IN BOTH KCC OPTIMIZATION MODES. THE KPCODE2
SERIALIZATION REGRESSION PRESERVES ITS LOWEST SIGNIFICAND BITS.
THE COMPLETE KCPP/KPARSE/KGEN/KOPT PIPELINE ALSO PASSES A TARGETED
EXACT-FLOAT-WORD AND LINKED-GUEST REGRESSION IN BOTH MODES. THE
FULL 27-TRANSLATION-UNIT BYTE-IDENTITY TEST NOW PASSES AT -N, AFTER
UNIFYING ALL DAIMOS BACKEND PEEPHOLE BUFFERS AT 64 PCODE ENTRIES.
OPTIMIZED KPARSE STILL RUNS ITS EXTRA BINDOPT PASS, SO OPTIMIZED
KIR1 OUTPUT IS VERIFIED BY EXECUTION/PRECISION TESTS BUT IS NOT
EXPECTED TO BE BYTE-IDENTICAL TO THE INTEGRATED COMPILER.

## DAIMOS PEEPHOLE RING CONSISTENCY (2026-10-20)

KGEN PREVIOUSLY USED A 64-ENTRY PCODE PEEPHOLE RING WHILE DAIMOS
KCC1 AND INTEGRATED KCC USED 256 ENTRIES. THE REGISTER ALLOCATOR
CONSULTS RECENT PSEUDO-INSTRUCTIONS WHEN SELECTING A FREE AC;
WHEN KGEN FLUSHED AT 64 ENTRIES IT CHOSE DIFFERENT REGISTERS EVEN
WITH AN IDENTICAL KIR1 EXPRESSION TREE. THE DISCREPANCY WAS FIRST
REPRODUCED IN CCCSE.C AT UNOPTIMIZED ALLOCATION EVENT 146.

CCPARM.H NOW CONFIGURES ALL DAIMOS COMPILER BACKENDS WITH THE SAME
64-ENTRY RING, SAVING 192 PCODE SLOTS IN BACKENDS WHICH FORMERLY
USED 256. NON-DAIMOS TARGETS RETAIN THE EXISTING 256-ENTRY SETTING.
AN ISOLATED 64-ENTRY KCC1 EXPERIMENT PRODUCED BYTE-IDENTICAL
CCCSE.C ASSEMBLY TO KGEN. THE COMPLETE 27-TRANSLATION-UNIT
FOUR-PHASE REGRESSION PASSED WITH STRICT -N BYTE IDENTITY AND
PRESERVED EXACT KPCODE2 27-BIT FLOAT VALUES; ALL 13 INDEPENDENT
TESTKIT ACCEPTANCE CHECKS, INCLUDING SIMH, AAP AND ABI, PASSED.

## SIGNED DIMODE AUTOMATIC LOAD AND PDP-6 D-FORMAT NEGATION (2026-10-19)

TWO INDEPENDENT CODE-GENERATION DEFECTS WERE CORRECTED. KCC NOW CLEARS
THE DUPLICATED SIGN BIT FROM A SIGNED 71-BIT INTEGER'S LOW CONTINUATION
WORD AFTER A DIRECT TWO-WORD AUTOMATIC VARIABLE LOAD. THIS PRESERVES
THE INTERNAL HIGH36:LOW35 REPRESENTATION FOR NEGATIVE COMPARISONS.

ON PDP-6, SYNTHESIZED D-FORMAT NEGATION NO LONGER TREATS THE TWO
WORDS AS INDEPENDENT 36-BIT INTEGERS. IT PROPAGATES THE LOW35 BORROW
TO THE HIGH WORD AND RESTORES THE CONTINUATION-WORD SIGN COPY. BOTH
CHANGES PASS PDP-6 SIMH REGRESSIONS UNDER OPTIMIZED AND -N KCC;
THE EXISTING P0 DIAGNOSTIC REGRESSION ALSO PASSES.

## PDP-6 SIGNED 71-BIT / SOFTWARE D-FORMAT CONVERSION (2026-10-20)

THE HISTORICAL GCC UPSTREAM `930622-2.c` NO LONGER TRIGGERS THE KCC
`vrwiden: reg already wide` FATAL ON `-x=pdp6`. THE TWO-WORD DImode
VALUE IS PASSED DIRECTLY TO THE INDEPENDENT INTEGER-ONLY ASSEMBLER
MEMBERS `__kcc_floatdidf` AND `__kcc_fixdfdi`. THESE IMPLEMENT THE
EXISTING PORTABLE TWO-WORD C D-FORMAT REPRESENTATION; THEY DO *NOT*
OPERATE THE PDP-6'S DISTINCT NATIVE FLOATING HARDWARE.

PDP10-TESTKIT EXECUTES THE UNMODIFIED UPSTREAM SOURCE UNDER BOTH KCC
OPTIMIZATION MODES. A SEPARATE BIT-PATTERN REGRESSION CHECKS 17 INTEGER
AND ROUNDING CASES, INCLUDING SIGNED MINIMUM AND PRECISION-LOSS TIES,
PLUS TEN FRACTIONAL D-FORMAT-TO-INTEGER TRUNCATION CASES. BOTH DIRECT
ASSEMBLER ABI CALLS AND NORMAL C CAST EXPRESSIONS ARE CHECKED. ALL TESTS
PASS ON SIMH PDP-6 WITH OPTIMIZED AND -N KCC. THE GCC PDP-6 COMPILER
ALSO PASSES THE ORIGINAL SOURCE AT -O0/-O1/-O2/-OS.

THE ASSEMBLER HELPERS REQUIRE NO ADDITIONAL STACK OR WRITABLE STORAGE;
KCC'S CALL SITE USES TWO STACK WORDS TEMPORARILY TO MARSHAL THE PAIR.
THE INSTALLED KCC AND GCC DISTRIBUTION ARCHIVES ARE BYTE-IDENTICAL.
ONLY PDP-6-NATIVE MATRIX CELLS ARE ENABLED. NATIVE PDP-6 FP AND OTHER
PDP-10 HARDWARE-SPECIFIC CONVERSIONS REMAIN DISTINCT AND UNVERIFIED.
INDEPENDENT AAP PDP-6 EXECUTION NOW PASSES THE ORIGINAL UPSTREAM SOURCE
AND ALL 27 BOUNDARY/ROUNDING CASES IN BOTH KCC OPTIMIZATION MODES,
USING FOUR REAL LINKED GUEST IMAGES (221/235/624/818 DEPOSIT WORDS).
THE NEW TESTKIT ORACLE CHECKS A NONZERO PRE-START EXIT SENTINEL AND THE
POST-EXECUTION `exit(0)` WRITE OF ZERO; AN IMMEDIATE-HALT NEGATIVE CONTROL
IS REJECTED. NO REMOVED AAP DEBUGGING COMMAND OR TIMING TRACE IS NEEDED.

THE EARLIER GENERIC LIBGCC EXPERIMENT WAS REJECTED AFTER NEGATIVE-VALUE
AND PERFORMANCE FAILURES; NO PART OF THAT EXPERIMENT IS REQUIRED BY THE
NEW CONVERSION ROUTINES.

## PDP-6 SIGNED DIMODE/NATIVE FLOAT AND TARGET FLOAT LITERALS (2026-10-20)

KCC NO LONGER CONVERTS A SIGNED 71-BIT DImode TO SINGLE FLOAT BY APPLYING
THE SCALAR FLTR EMULATION TO ONLY ITS HIGH WORD. PDP-6 CODE GENERATION
NOW CONVERTS THE WHOLE INTEGER PAIR THROUGH THE ALREADY VALIDATED INTEGER-
ONLY SOFTWARE D-FORMAT, NARROWS WITH CORRECT GUARD/STICKY/TIES-TO-EVEN
ROUNDING AND HANDLES NEGATIVE VALUES. THE REVERSE FLOAT-TO-DIMODE CAST
WIDENS THE SINGLE WORD BEFORE CONVERTING THE COMPLETE PAIR. THE PDP-6
DOUBLE-TO-SINGLE ROUNDING AND TWO-WORD NEGATION EXPANSION WAS CORRECTED
IN CCOUT.C; LATER PDP-10 HARDWARE PROFILES REMAIN UNCHANGED.

HOST KCC'S FLOAT LEXER AND OUTPUT STAGE ALSO STOP CONVERTING TARGET
27-SIGNIFICAND-BIT FLOAT LITERALS THROUGH HOST IEEE BINARY32 (24 BITS).
THE NEW ENCODER RETAINS HOST BINARY64 UNTIL DIRECT TARGET 36-BIT
ROUND-TO-NEAREST-EVEN PACKING, AND UNARY MINUS NO LONGER TRUNCATES
BEFORE NEGATION. OTHER TS_FLOAT COMPILE-TIME ARITHMETIC FOLDING PATHS
STILL USE HOST FLOAT AND REMAIN AN OPEN TARGET-PRECISION AUDIT ITEM.

PDP10-TESTKIT PASSES 21 SIGNED 71-BIT/NATIVE-FLOAT AND NINE FLOAT-LITERAL
BIT-PATTERN TESTS ON SIMH PDP-6 IN BOTH KCC OPTIMIZATION MODES. ALL
FOUR NEW GUEST IMAGES ALSO PASS ON INDEPENDENT AAP PDP-6, IN ADDITION
TO THE PREVIOUS D-FORMAT AND UPSTREAM TESTS; THE EARLY-HALT NEGATIVE
CONTROL REMAINS REJECTED. THE VALIDATED HOST COMPILER IS INSTALLED.
THIS DOES NOT VALIDATE NATIVE FP ON KA10/KI10/KS10/KL10.

## PDP-6 FREESTANDING STRING SEARCH ROUTINES (2026-10-19)

THE SHARED `libp10c-v2.a` NOW CONTAINS THREE INDEPENDENT PDP-6 ASSEMBLER
MODULES: `strstr`, `strpbrk`, AND `strspn`. EACH ACCEPTS NORMAL 9-BIT C BYTE
POINTERS USING THE AC1/AC2 CALLING CONVENTION, ALLOCATES NO WRITABLE DATA,
AND USES NO STACK. THE ROUTINES USE LDB/IBP ON RAW BYTE-POINTER DESCRIPTORS
AND PRESERVE OVERLAPPING SEARCH CANDIDATES AND CROSS-WORD BYTE POSITIONS.

THE FINAL ASSEMBLER SEARCH IMPLEMENTATIONS CONTAIN 28, 13, AND 14
INSTRUCTION WORDS RESPECTIVELY (55 TOTAL), VERSUS 38, 27, AND 29
(94 TOTAL) FROM A STRAIGHTFORWARD KCC-GENERATED C89 REFERENCE. THIS
SAVES 39 RESIDENT CODE WORDS WHEN ALL THREE ARE LINKED.
SIMH PDP-6 DETERMINISTIC EXECUTED-STEP BENCHMARKS WITH KCC -N SHOW
71,243 VERSUS 198,011 STEPS FOR STRSTR, 54,315 VERSUS 132,123 FOR
STRPBRK, AND 21,771 VERSUS 42,939 FOR STRSPN (ASSEMBLER VERSUS C).
WITH GCC -O2, THE PAIRS ARE 59,626/65,770, 42,538/42,618 AND
12,954/20,714. THESE ARE WORKLOAD-SPECIFIC INSTRUCTION COUNTS,
NOT PDP-6 CYCLE TIME OR AAP LOGICAL TICKS.
PRODUCTION DARC EXTRACTION WAS TESTED SEPARATELY FOR EACH SYMBOL:
LINKING ONE SEARCH FUNCTION DOES NOT PULL THE OTHER TWO.

THE FREESTANDING REGRESSION IN PDP10-TESTKIT PASSES REAL PDP-6 EXECUTION WITH
KCC OPTIMIZED AND UNOPTIMIZED OUTPUT AND GCC -O0/-O1/-O2/-OS.
THE GCC `put_addressof_into_stack` ICE IN 9-BIT STACK SLOTS WAS
REPAIRED AND VERIFIED IN PDP10-TESTKIT. THE INSTALLED
`$PDP10_PREFIX/lib/kcc/freestanding/libp10c-v2.a` MATCHES THE GCC ARCHIVE
BYTE-FOR-BYTE. THE INSTALLED KCC AND GCC TARGET STRING HEADERS EXPOSE THE
THREE ADDITIONAL C FUNCTIONS.

## SHARED FREESTANDING PDP-10 LIBC AND BYTE POINTER OPERATIONS (2026-10-14)

HOST KCC NOW STAGES `libp10c-v2.a` WITH REAL PDP-6 MEMORY/STRING
IMPLEMENTATIONS AND EXPLICIT RAW PDP-10 BYTE-POINTER ROUTINES.
`p10bcopy_v2`, `p10bfill_v2`, AND `p10bcmp_v2` USE BYTE POINTERS FOR
GENERAL SIZES AND SHARED WHOLE-WORD LOOPS FOR ALIGNED 6/9/18/36-BIT
LAYOUTS. KCC AND GCC STAGED ARCHIVES MATCH BYTE-FOR-BYTE. TESTKIT
REGRESSIONS PASS UNDER BOTH COMPILERS FOR THE 9-BIT C API AND RAW-POINTER
CALLING CONVENTION. NATIVE ASSEMBLY REGRESSION PASSES FOR 6/7/8/9/18/36.
PRODUCTION INSTALLATION, OTHER CPUS, PERFORMANCE MEASUREMENTS, AND
HOSTED LIBC FUNCTIONS REMAIN UNVERIFIED.

## KCC PREPROCESSOR INCLUDE_NEXT AND TARGET HEADER INSTALLATION (2026-10-14)

THE HOST KCC PREPROCESSOR NOW RECOGNIZES BOTH ANGLE-BRACKET AND QUOTED
`#include_next` DIRECTIVES. IT RECORDS THE INCLUDE-SEARCH DIRECTORY OF
EACH NESTED HEADER, AND RESUMES AFTER THAT DIRECTORY EVEN WHEN TOKEN
LOOKAHEAD HAS ALREADY POPPED THE HEADER AT END OF FILE. AN EXCLUDED
`#include_next` IS SKIPPED WITHOUT THE PREVIOUS UNKNOWN-DIRECTIVE WARNING.

THE HOST INSTALL TARGET NOW ALSO INSTALLS THE TARGET-SPECIFIC HEADER TREE
UNDER `$(KCCLIBDIR)/include`, INCLUDING ITS `sys` SUBDIRECTORY. BUILT KCC
AND A STAGED INSTALL PASSED THE PDP-6 `stdarg.h` COMPILE PROBE. THE
PDP10-TESTKIT THREE-DIRECTORY NESTED-INCLUDE REGRESSION PASSED KCC `-E`
AND `-S` AND TESTKIT PREPROCESSING. THESE CHECKS DO NOT PROVE THE VARARGS
CALLING CONVENTION OR ALL HEADER-DEPENDENT SEMANTIC TESTS PASS.

## KCC PARSER P0 DIAGNOSTIC RECOVERY (2026-10-14)

FOUR PDP10-TESTKIT GCC-DG-NONCOMPILE SOURCES NOW FAIL WITH NORMAL
DIAGNOSTICS ON PDP-6 KCC. INIT-2.C NO LONGER LEAVES A BASIC TYPE INSIDE
AN INCOMPLETE DERIVED-ARRAY CHAIN DURING RECOVERY. INIT-3.C REJECTS
UNDEFINED/ERROR ARRAY BOUND EXPRESSIONS BEFORE CONSTRUCTING VLA
METADATA. 920824-1.C DETECTS A REDEFINITION OF A TAG WHOSE STRUCT
MEMBERS ARE STILL BEING PARSED, WHILE PRESERVING LEGAL REFERENCES TO
THAT INCOMPLETE TAG. VOIDPARAM-1.C REJECTS QUALIFIED VOID AND
REGISTER VOID AS PARAMETER DECLARATIONS, WHILE KEEPING PLAIN (VOID)
LEGAL. HOST KCC REBUILT AND ALL FOUR REJECTION CASES PLUS A VALID
DECLARATION CONTROL PASSED. BROADER TARGET/OPTIMIZATION SWEEPS REMAIN
OUTSTANDING IN THE TESTKIT.

## NATIVE BINDING HELPER DEDUPLICATION (2026-10-10)

CCBIND.C (PARSER PHASE) AND CCGEN1.C (INTEGRATED COMPILER)
CONTAINED INDEPENDENT COPIES OF THE FIVE BOUNDED CONSTANT-BINDING
HELPERS CBTRACK, CBFIND, CBSET, CBSUBST, AND CBFOLD. BOTH NOW COMPILE
THE SINGLE IMPLEMENTATION IN CCBINDSHARED.H. THE PARSER-SIDE BINDOPT
WALK AND THE INTEGRATED GENERATOR PREPASS REMAIN DISTINCT BECAUSE
THEIR PHASE ENTRY POINTS AND WALK SCHEDULING DIFFER. THIS DOES NOT
CHANGE THE FOUR-PHASE ARCHITECTURE OR INTRODUCE A SHARED RUNTIME
OBJECT. HOST KCC REBUILT; BOTH AFFECTED UNITS COMPILED FOR PDP-6.
FULL NATIVE LINK AND RUNTIME EQUIVALENCE REMAIN UNVERIFIED IN THIS
ENVIRONMENT.

## NATIVE-SPLIT SOURCE DEDUPLICATION (2026-10-10)

THE OCTOBER 5-8 NATIVE PHASE EXPANSION INTRODUCED 18 C FILES, INCLUDING
PHASE DRIVERS, INPUT CONVERSION, AND THREE INTERPHASE STREAM FORMATS.
THE READ AND WRITE HALVES OF EACH STREAM ARE COMPLEMENTARY, NOT TWO
COMPETING COMPILER IMPLEMENTATIONS. CCOUTUTIL IS AN EXTRACTION OF
SHARED OUTPUT HELPERS. CCBIND DOES PARSER-SIDE BINDING AND FOLDING;
IT IS NOT AN ALTERNATE BACKEND.

CCEVALGEN PREVIOUSLY COPIED SIDEFFP, ISTRUE, VALUE, AND LOOKUP FROM
CCEVAL. THE SHARED IMPLEMENTATION NOW RESIDES IN CCEVALSHARED.H,
COMPILED IN THE EXISTING CCEVAL AND KGEN-SPECIFIC CCEVALGEN UNITS.
THIS KEEPS THE FOUR PROCESS PHASES AND DOES NOT LINK THE FULL CCEVAL
FOLDER INTO KGEN. BOTH UNITS COMPILE TO PDP-6 ASSEMBLY AND THE HOST
KCC BUILDS. A FULL NATIVE REBUILD COULD NOT BE VERIFIED IN THIS
ENVIRONMENT BECAUSE DAS AND A TARGET HEADER WERE UNAVAILABLE.

## HOST INSTALLATION AND TOOL DISCOVERY (2026-10-09)

HOST KCC USES ONE ABSOLUTE KCC PATH FOR NATIVE COMPILATION AND THE DAIMOS
LIBC SUBBUILD; KCC_ABS HAS BEEN REMOVED. THE HOST MAKEDEPEND UTILITY IS
FOUND ON PATH (MAKEDEPEND OVERRIDABLE), NOT COMPILED IN KCC'S BUILD TREE.
PREFIX/BINDIR/LIBDIR/KCCLIBDIR SELECT THE HOST INSTALLATION; PDP10_PREFIX
INDEPENDENTLY SELECTS CROSS-ASSEMBLER, LINKER AND TARGET HEADERS.
INSTALL, INSTALL-RUNTIME, AND UNINSTALL RECIPES HAVE BEEN RESTORED.
THE DEFAULT HOST RUNTIME SEARCH PATH IN CCSITE.H STILL MATCHES
/USR/LOCAL/LIB/KCC. GNU AND BSD NATIVE BUILDS MATCH BYTE-FOR-BYTE.

## NATIVE PHASE MODULE INVENTORY (2026-10-09)

NATIVE KCPP, CORE, KPARSE, KGEN, AND KOPT MODULE LISTS NOW DESCRIBE
LOGICAL .C BUILD VARIANTS; GNU/BSD PORTABLE .C=.DOBJ SUBSTITUTION
DERIVES EACH OBJECT LIST ONCE. PHASE-SPECIFIC SOURCE MAPPING AND
LINK ORDER ARE PRESERVED. SEPARATE RUNTIME OBJECTS KEEP THEIR OWN
DIRECTORY. PREFIX REPETITION IS RETAINED TO AVOID MAKE-IMPLEMENTATION-
SPECIFIC FUNCTIONS OR BUILD-TIME RULE GENERATORS. CLEAN GNU AND BSD
NATIVE BUILDS PRODUCE IDENTICAL FIVE DXRS.

## BUILD CONFIGURATION CLEANUP (2026-10-09)

KCC'S BUILD VARIABLES ARE GROUPED AND COMMENTED BY BUILD LAYOUT,
HOST TOOLS, PDP-10 TOOLS, NATIVE ABI, AND DAIMOS LIBC INPUTS. DAIMOS_REPO
DEFAULTS TO $(HOME)/git/DAIMOS AND REMAINS OVERRIDABLE, SO THE
BUILD NO LONGER ASSUMES A SIBLING CHECKOUT. CLEAN GNU MAKE AND BSD BMAKE
BUILDS GENERATE IDENTICAL FIVE NATIVE DXRS.

## HOST MAKEDEPEND INTEGRATION (2026-10-09)

THE KCC HOST BUILD NOW USES THE X.ORG MAKEDEPEND SCANNER IMPORTED INTO
DAIMOS/USERLAND/MAKEDEPEND. GNU MAKE AND BSD BMAKE BOTH PERFORM AN EXPLICIT
DEPENDENCY SCAN BEFORE THEIR NORMAL HOST OR NATIVE BUILD. THE GENERATED
BUILD/DEPEND.MK TRACKS INDIVIDUAL SOURCES, INCLUDED HEADERS, AND THE NATIVE
PHASE-SPECIFIC SOURCE VARIANTS; NO HANDWRITTEN PER-SOURCE PREREQUISITE
TABLES REMAIN. NATIVE SCANS USE THE KCC COMPILER DEFINES AND SELF/INCLUDE,
NOT HOST SYSTEM HEADERS. THE SCANNER ITSELF RUNS ON THE BUILD HOST;
THIS DOES NOT CLAIM THE DAIMOS-NATIVE MAKEDEPEND PORT IS COMPLETE.

CLEAN HOST AND NATIVE BUILDS PASS WITH GNU MAKE AND BSD BMAKE; THE FIVE
NATIVE DXRS ARE BYTE-IDENTICAL. THE SOURCE-DEPENDENCY REGENERATION TEST
RESIDES IN DAIMOS-TESTKIT. THE REMAINING VERBOSE DECLARATIONS DESCRIBE
PHASE LINK MEMBERSHIP AND DISTINCT COMPILATION VARIANTS, NOT HEADER
DEPENDENCIES.

## MAKEFILE CONSOLIDATION FOLLOW-UP (2026-10-09)

THE SINGLE MAKEFILE REUSES THE NATIVE ASSEMBLY INVENTORY FOR ORDINARY
SOURCES INSTEAD OF RE-ENUMERATING THEM FOR THE PLAIN PHASE. CLEAN GNU
MAKE AND BSD BMAKE NATIVE BUILDS PRODUCE BYTE-IDENTICAL FIVE DXRS.
THE REMAINING EXPLICIT PER-SOURCE DEPENDENCIES AND PHASE LINK CLOSURES
ARE INTENTIONAL: REMOVING THEM WITHOUT RELIABLE DEPENDENCY GENERATION
WOULD REGRESS INCREMENTAL REBUILD CORRECTNESS. THE DAIMOS MAKEDEPEND
PORT IS NOT YET NATIVE-CAPABLE, AND IS NOT A KCC BUILD PREREQUISITE.

## PORTABLE OUT-OF-TREE BUILDS (2026-10-09)

THE TOP-LEVEL MAKEFILE ACCEPTS GNU MAKE AND BSD BMAKE. HOST EXECUTABLES,
OBJECTS, AND SELF-COMPILE ASSEMBLY GO IN BUILD/. NATIVE PDP-10 ASSEMBLY,
OBJECTS, PHASE DXRS, MAPS, RUNTIME OBJECTS, AND THE STAGED DAIMOS LIBC
GO IN BUILD-NATIVE/. NO NATIVE BUILD OUTPUT RETAINS A -V1 FILENAME SUFFIX.
THE BUILD NOW USES A SINGLE SELF-CONTAINED MAKEFILE WITHOUT EXTERNAL
GENERATORS OR INCLUDED RULE FRAGMENTS. PER-SOURCE PREREQUISITES ARE
GROUPED BY SOURCE WHILE GNU AND BSD MAKE SHARE THE SAME RECIPES. THE NATIVE
DAIMOS LIBC SUBMAKE SUPPORTS BOTH GNU MAKE AND BSD MAKE USING $(MAKE).

CLEAN GNU AND BSD NATIVE BOOTSTRAP BUILDS PRODUCED BYTE-IDENTICAL KCC,
KCPP, KPARSE, KGEN, AND KOPT DXRS IN THE TESTED DEVELOPMENT ENVIRONMENT.
THE DAIMOS BOOT FILE-STAGING DEFAULT NOW READS BUILD-NATIVE/.

# KCC STATUS

THIS FILE IS THE SOLE CURRENT-STATE DOCUMENT FOR KCC.

## BUILD

THE HOST COMPILER BUILDS SUCCESSFULLY FROM THE CURRENT SOURCE WITH A C99 HOST
COMPILER.

THE HOST BUILD PRODUCES KCC FROM THE CC SOURCE MODULES IN THE PROJECT ROOT.

THE NATIVE BOOTSTRAP PROFILE USES HOST KCC TO COMPILE THE SAME SOURCE MODULES
FOR PDP-6/DAIMOS INTO VERSIONED ASSEMBLY AND DAS DOBJ FILES, THEN LINKS THE
FOUR NATIVE PHASE EXECUTABLES KCPP, KPARSE, KGEN, AND KOPT PLUS A SMALL KCC
DRIVER AGAINST THE DAIMOS CRT0, SYSCALL SHIMS, AND LIBC.

HOST_DAIMOS SELECTS DAIMOS PATH SYNTAX AND AVOIDS HISTORICAL TOPS-10/TOPS-20
UUO PROCESS/FILE SERVICES.  THE NATIVE DRIVER IS NOW A REAL DAIMOS DXR AND
THE DAIMOS BOOT BUILD STAGES IT UNDER /OPTION/BASE/EXEC WITH ITS PHASES UNDER
/OPTION/BASE/LIBEXEC/KCC.  A MINIMAL C SOURCE NOW PASSES THE COMPLETE NATIVE
KCPP/KPARSE/KGEN/KOPT COMPILE-ONLY CHAIN AT 96K SIMULATED CORE.  NATIVE
DAS/DLINK ORCHESTRATION AND A NATIVE REBUILD OF KCC REMAIN OPEN.

THE NATIVE PROFILE ALSO OMITS DAIMOS-INAPPLICABLE TOPS RPG/TMPCOR CHAINING,
.UNV SYMBOL LOOKUP, HISTORICAL SOURCE-DEBUGGER/BLISS-PROFILER SUPPORT, AND
DEC MACRO/FAIL ASSEMBLER-HEADER GENERATION.  NATIVE OUTPUT IS DAS/GAS STYLE.
THIS DEAD-CODE PASS REDUCED THE 24 KCC OBJECTS FROM 139357 TO 134080 PDP-10
WORDS (TEXT+DATA+BSS), A SAVING OF 5277 WORDS, BEFORE LIBC AND THE USER
STACK ARE ADDED.

THE NATIVE BOOTSTRAP PROFILE THEN REDUCES ONLY NON-CAPACITY HASH BUCKET
ARRAYS (512 SYMBOL BUCKETS AND 509 TYPE BUCKETS) AND USES A 4096-CHARACTER
STRING-LITERAL POOL.  A HOST SELF-COMPILE PROBE PASSES WITH 512/509 HASH
BUCKETS; THE STRING-POOL FAILURE THRESHOLD LIES BETWEEN 2048 AND 2560
CHARACTERS, SO 4096 RETAINS SUBSTANTIAL MARGIN.  WITH THESE SETTINGS THE 24
NATIVE KCC OBJECTS TOTAL 125472 PDP-10 WORDS, 13885 WORDS BELOW THE ORIGINAL
PROFILE AND 5600 WORDS BELOW A 128K-WORD SELF-HOSTING CORE BEFORE THE USER
STACK AND LIBC ARE ADDED.

NATIVE SELF-HOSTING NOW USES FOUR EXPLICIT COMPILER PHASES INSTEAD OF KEEPING
THE PREPROCESSOR, PARSER, BACKEND, AND FINAL OUTPUT LOGIC RESIDENT TOGETHER:

- KCPP READS C SOURCE AND WRITES THE VERSIONED KPT4 COOKED-TOKEN STREAM.
- KPARSE READS KPT4 AND WRITES THE VERSIONED, POINTER-FREE KIR1 TYPED-GRAPH
  STREAM ONE EXTERNAL DEFINITION AT A TIME.
- KGEN READS KIR1, RUNS THE EXISTING CODE GENERATOR/PEEPHOLE BACKEND, AND
  WRITES THE VERSIONED KPCODE2 MACHINE-ORIENTED STREAM.
- KOPT READS KPCODE2 AND RUNS THE EXISTING FINAL CCOUT ASSEMBLY EMITTER.

KPT4 PRESERVES COOKED TOKEN SPELLINGS AND SOURCE LOCATION/PAGE STATE; PROCESS
LOCAL SYMBOL POINTERS ARE RECREATED BY THE NEXT PHASE.  THE HISTORICAL RA_EXPR
USAGE-BEFORE-INITIALIZATION STATE WAS MOVED FROM THE RAW PREPROCESSOR INTO
CCLEX SO IT NO LONGER CROSSES THE PROCESS BOUNDARY.

KIR1 PRESERVES TYPE/NODE/SYMBOL IDENTITY WITHOUT SERIALIZING PROCESS POINTERS,
INCLUDING DISTINCT VLA TYPE IDENTITIES, VLA SIDE-TABLE METADATA, PARSER LABEL
SEQUENCES, REGISTER-VARIABLE STATE, AND MODULE-GLOBAL SYMBOL ORDER/REFERENCE
DELTAS.  KPCODE2 PRESERVES FULL HOST INT VALUES IN 18-BIT CHUNKS AND EXACT
36-BIT SINGLE-FLOAT WORDS SO THE HOSTED BOOTSTRAP AND NATIVE COMPILER
RETAIN TARGET-PRECISION CONSTANTS THROUGH THE PHASE BOUNDARY.

ALL 27 CURRENT KCC TRANSLATION UNITS PASS THE KPCODE2 FOUR-PHASE
REGRESSION: INTEGRATED KCC AND KCPP -> KPT4 -> KCC1 OUTPUT REMAIN
BYTE-IDENTICAL IN BOTH MODES; KCPP -> KPT4 -> KPARSE -> KIR1 ->
KGEN -> KPCODE2 -> KOPT OUTPUT IS STRICTLY BYTE-IDENTICAL AT -N
AFTER THE 64-ENTRY DAIMOS PEEPHOLE-RING FIX. THE OPTIMIZED
KPARSE BINDOPT PREPASS DELIBERATELY CHANGES THE OPTIMIZED TREE,
SO OPTIMIZED KIR1 BYTE IDENTITY IS NOT AN ACCEPTANCE REQUIREMENT.
KPCODE2 ROUNDTRIP, COMPLETE PHASE GUEST EXECUTION, AND ALL
RELEVANT PDP-6 SIMH/AAP VALIDATION SUITES ALSO PASS.

THE CURRENT PDP-6 NATIVE OBJECT CLOSURES, BEFORE LIBC/STACK/HEAP, ARE:

- KCPP: 20711 TEXT + 750 DATA + 2322 BSS = 23783 WORDS.
- KPARSE: 45978 TEXT + 1193 DATA + 5462 BSS = 52633 WORDS.
- KGEN: 75971 TEXT + 1266 DATA + 4537 BSS = 81774 WORDS.
- KOPT: 12431 TEXT + 930 DATA + 4464 BSS = 17825 WORDS.

THE FIRST KGEN/KOPT SPLIT LEFT KGEN AT 105349 WORDS.  MOVING THE FRONTEND TO
KPARSE REDUCED KGEN BY 23575 WORDS TO 81774.  THE CURRENT LINKED DAIMOS DXRS
MEASURE, IN OCTAL IMAGE+BSS WORDS: KCC 010105+001245, KCPP 062310+005671,
KPARSE 146531+010603, KGEN 213316+011755, AND KOPT 042055+011374.  KGEN IS
THE LARGEST LINKED PHASE AND REMAINS BELOW THE 0300000-WORD (96K) PROCESS
CEILING BEFORE LIVE HEAP/STACK PEAKS ARE MEASURED.  THE MINIMAL 96K TARGET
COMPILE PASSES, BUT PEAK HEAP AND STACK ON REAL COMPILER SOURCES REMAIN
UNMEASURED; FULL SELF-HOSTING AT 96K IS NOT YET PROVEN.

KOPT NOW KEEPS ITS 2048-WORD KPCODE2 RECORD BUFFER OUT OF THE PROCESS STACK.
THE PREVIOUS AUTOMATIC LOCAL BUFFER CAUSED THE LAST NATIVE PHASE TO FAIL
BEFORE REPLAY BEGAN, EVEN THOUGH ALL FOUR PHASES HAD STARTED SUCCESSFULLY.

KCPP NOW AUTO-DETECTS ORDINARY ASCII SOURCE, FIVE-7-BIT-CHARACTERS-PER-WORD
DAIMOS ASCII SOURCE, AND S6REC C-SIX SOURCE.  THE LOW 36TH BIT OF PACKED ASCII
WORDS IS SPARE AND IGNORED.  C-SIX STORES LOWERCASE AS RAW SIXBIT LETTERS,
USES @A..@Z FOR UPPERCASE, @@ FOR LITERAL @, AND @'/@</@!/@>/@- FOR
BACKTICK/{/|/}/~.  DECODING OCCURS BEFORE C TRANSLATION PHASE 1, SO NORMAL C
TRIGRAPHS, DIGRAPHS, STRING ESCAPES, COMMENTS, AND MACROS RETAIN THEIR NORMAL
SEMANTICS.  PRIMARY SOURCE AND #INCLUDE FILES USE THE SAME DECODER.

HOST_DAIMOS NO LONGER PRETENDS TO BE THE HISTORICAL COMPUSERVE SYS_CSI
ENVIRONMENT.  DAIMOS RUNS WITH NO LEGACY SYS_* HOST PERSONALITY AND
CCSITE.H SELECTS DAIMOS PATHS PLUS TGSYS_NULL.  GENERIC KCC STATE THAT HAD
ACCUMULATED UNDER SYS_CSI GUARDS (REGISTER FIELDS, VLA/PACKED-POINTER FLAGS,
ABI NODE METADATA, AND NULL-POINTER-DIAGNOSTIC STATE) IS NOW COMMON, WHILE
ACTUAL CSI-ONLY IMUUO AND FOREIGN FORTRAN/BLISS/INTERRUPT LINKAGE IS OMITTED
FROM THE DAIMOS COMPILER.  THE CSI MUUO PAYLOAD WAS ALSO REMOVED FROM EACH
DAIMOS PEEPHOLE-BUFFER ENTRY.  PRESERVED-REGISTER OPTIMIZER SAFETY CHECKS ARE
NOW ABI-GENERIC RATHER THAN CONDITIONAL ON SYS_CSI, SO THE DAIMOS REGISTER ABI
DOES NOT RE-ENABLE HISTORICAL UNSAFE PEEPHOLE TRANSFORMS.  THE DAIMOS NATIVE
OBJECT SET HAS NO GMUUO, CODE4M, CODE5M, OUTIPROLOG, OR OUTIEPILOG SYMBOL
REFERENCES; THE ORDINARY HOSTED BUILD STILL RETAINS ITS HISTORICAL SYS_CSI
PERSONALITY.

DAIMOS FNAMESIZE IS 103 CHARACTERS INCLUDING NUL, MATCHING THE KERNEL
SYS_RUN_PATH_MAX_CHARS LIMIT OF 102 RATHER THAN INHERITING EITHER THE
HISTORICAL CSI 48-CHARACTER LIMIT OR THE 170-CHARACTER TOPS-20 FALLBACK.

AN INTEGRATED HOST_DAIMOS/NO-CSI COMPILER AND BOTH SPLIT PIPELINES PRODUCE
BYTE-IDENTICAL PDP-6 ASSEMBLY FOR ALL 27 CURRENT KCC TRANSLATION UNITS IN
OPTIMIZED AND -N MODES.  THE PDP10-TESTKIT FAST SUITE PASSES THROUGH THE
FIRST SIX REGRESSIONS AND THEN STOPS AT THE PRE-EXISTING TESTKIT EXPECTATION
FOR THE OBSOLETE AGGREGATE LIB/KCC/PDP6RT.S RUNTIME FILE.

THE NATIVE TYPE-HASH OPTIMIZATION RETAINS MAXTYPE AS THE DYNAMIC TYPE
CAPACITY WHILE THASHSIZE IS ONLY THE HASH-BUCKET COUNT.  TYPEINIT CLEARS
THASHSIZE ENTRIES; USING MAXTYPE THERE OVERWROTE THE TRIMMED NATIVE TTABLE.

KCC'S HISTORICAL FNAMESIZE BUFFERS NOW REJECT UNREPRESENTABLE INPUT PATHS
BEFORE FNPARSE/ESTRCPY CAN OVERFLOW THEM.  THIS PRESERVES THE FIXED NATIVE
BUFFER SIZE INSTEAD OF GROWING RESIDENT STORAGE.

THE RUNTIME DIRECTORY CONTAINS PDP-6, KA10, AND KS10 HELPER ASSEMBLY FOR
ADJBP AND DOUBLE-WORD ARITHMETIC, PLUS COMMON ZEROING AND DIMODE DIVISION
HELPERS.

## TARGETS

THE CURRENT TARGET MODEL INCLUDES PDP-6, KA10, KI10, KL10, AND KS10.

THE PDP-6 TARGET PROVIDES THE EARLY-PROCESSOR-SAFE PORTABLE BASE.

THE KL10 SECTION-ZERO TARGET IS SUPPORTED BY THE NORMAL BUILD.  NON-ZERO
SECTION KL10 TARGETING REQUIRES MULTI_SECTION SUPPORT AT COMPILER BUILD TIME.

ITS TARGET VARIANTS ARE RESTRICTED TO SUPPORTED PROCESSOR COMBINATIONS.

## ABI

KCC USES THE CURRENT DAIMOS FOUR-ARGUMENT AND FOUR-RETURN-REGISTER PDP-10 C
ABI.

AC0 THROUGH AC7 ARE CALL-CLOBBERED.

THE FIRST FOUR ARGUMENT WORDS USE AC1 THROUGH AC4.  EXTRA ARGUMENT WORDS USE
THE STACK.

THE DAIMOS ENTRY CONTRACT PASSES ARGC IN AC1 AND ARGV IN AC2.

## CODE GENERATION

CURRENT CODE GENERATION INCLUDES TARGET-AWARE BYTE-POINTER STEPPING, PACKED
POINTER AND PACKED AGGREGATE STREAMING, DIMODE ASSIGNMENT AND ARITHMETIC
SUPPORT, AND EARLY-PROCESSOR FALLBACK HELPERS WHERE THE PDP-6 OR KA10 LACKS A
LATER INSTRUCTION.

PDP-6 AND KA10 FALLBACKS ARE USED WHERE LATER PROCESSORS CAN USE NATIVE
INSTRUCTIONS SUCH AS ADJBP OR DMOVEM.

GNU PACKED AGGREGATE VALUES OR EXPRESSIONS LARGER THAN TWO WORDS AT ARBITRARY
BIT OFFSETS ARE NOT YET SUPPORTED.  THESE CASES ARE REJECTED IN CCGEN2.C AND
ARE TRACKED IN TODO.MD.

## TESTING

COMPILER REGRESSION TESTS ARE MAINTAINED IN PDP10-TESTKIT.

KCC DOES NOT KEEP A DUPLICATE REGRESSION SUITE IN THIS SOURCE REPOSITORY.

ALL KCC TRANSLATION UNITS CURRENTLY SELF-COMPILE TO PDP-6 ASSEMBLY.  THE
NATIVE OBJECT GATES ASSEMBLE THE MONOLITHIC REGRESSION SET AND THE KCPP,
KCC1, KPARSE, KGEN, AND KOPT PHASE SETS WITH DAS BEFORE ANY NATIVE-RUNTIME
LINK IS ATTEMPTED.

## DOCUMENTATION

README.MD DESCRIBES THE PROJECT AND USAGE.

TODO.MD CONTAINS OPEN WORK ONLY.

STATUS.MD IS THIS CURRENT-STATE DOCUMENT.

## FREESTANDING BLT ACCELERATION (2026-10-14, v3)

ALIGNED COPIES AND FILLS OF FOUR OR MORE COMPLETE 36-BIT WORDS NOW USE
PDP-6 BLT IN THE 9-BIT C LIBC AND 6/9/18/36-BIT RAW BYTE-POINTER LIBRARY.
SHORT RUNS RETAIN THE ORIGINAL MOVE/MOVEM PATH; UNALIGNED AND PARTIAL-WORD
RUNS USE BYTE INSTRUCTIONS. MEMMOVE STILL USES REVERSE LOOPS WHERE OVERLAP
REQUIRES IT. THE PDP-6 TESTKIT PASSED EIGHT KCC/GCC C EXECUTIONS PLUS
THE NATIVE WIDTH AND BLT COPY/FILL REGRESSIONS. TIMING AND OTHER CPU
SWEEPS REMAIN OPEN.
