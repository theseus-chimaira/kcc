# DAIMOS-target bootstrap, native phase objects, runtime, and linking.
# Complete host-side bootstrap for DAIMOS: four native compiler phases,
# driver, startup/runtime objects and native libc archive.  These files
# are consumed by DAIMOS's boot-image staging at NATIVE_BUILD_DIR.  This
# requires DAIMOS_REPO's libc to provide malloc/free and the native heap ABI;
# an older DAIMOS checkout will fail at link time instead of shipping broken
# executables.
# Keep the individual targets for iterative development; "make native"
# must never leave an apparently prepared but incomplete bootstrap tree.
native: depend
	$(MAKE) $(KCC) $(NATIVE_PHASE_DXRS) $(NATIVE_DRIVER_DXR) \
		$(NATIVE_LINK_RUNTIME) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)

# Bootstrap DXRs are installed separately from the Unix-hosted compiler.
# DAIMOS reads these stable paths instead of private build-tree artifacts.
install-native: native
	$(INSTALL) -d $(NATIVE_BOOTSTRAP_DIR)
	$(INSTALL) -m 555 $(NATIVE_DRIVER_DXR) $(NATIVE_BOOTSTRAP_DIR)/KCC.dxr
	$(INSTALL) -m 555 $(NATIVE_KCPP_DXR) $(NATIVE_BOOTSTRAP_DIR)/KCPP.dxr
	$(INSTALL) -m 555 $(NATIVE_KPARSE_DXR) $(NATIVE_BOOTSTRAP_DIR)/KPARSE.dxr
	$(INSTALL) -m 555 $(NATIVE_KGEN_DXR) $(NATIVE_BOOTSTRAP_DIR)/KGEN.dxr
	$(INSTALL) -m 555 $(NATIVE_KOPT_DXR) $(NATIVE_BOOTSTRAP_DIR)/KOPT.dxr
	$(INSTALL) -d $(NATIVE_BOOTSTRAP_DIR)/runtime $(NATIVE_BOOTSTRAP_DIR)/daimos-libc/libc
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/crt0.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/crt0.dobj
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/daimos-bootstrap.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/daimos-bootstrap.dobj
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-parse.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/daimos-bootstrap-parse.dobj
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-backend.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/daimos-bootstrap-backend.dobj
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-gen.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/daimos-bootstrap-gen.dobj
	$(INSTALL) -m 444 $(NATIVE_RUNTIME_DIR)/syscall-helpers.dobj $(NATIVE_BOOTSTRAP_DIR)/runtime/syscall-helpers.dobj
	$(INSTALL) -m 444 $(NATIVE_FP36_ARCHIVE) $(NATIVE_BOOTSTRAP_DIR)/runtime/fp36-conversions.a
	$(INSTALL) -m 444 $(NATIVE_DAIMOS_SYSCALL_OBJ) $(NATIVE_BOOTSTRAP_DIR)/daimos-libc/libc/syscall.dobj
	$(INSTALL) -m 444 $(NATIVE_DAIMOS_LIBC) $(NATIVE_BOOTSTRAP_DIR)/daimos-libc/libc/libc.a

$(NATIVE_BUILD_DIR):
	mkdir -p $@

$(NATIVE_RUNTIME_DIR):
	mkdir -p $@

$(NATIVE_DAIMOS_LIBC): $(KCC) $(DAIMOS_LIBC_SRCS)
	$(MAKE) -C $(DAIMOS_REPO)/userland/libc build \
		PDP10_PREFIX='$(PDP10_PREFIX)' BUILD_ROOT='$(NATIVE_DAIMOS_LIBC_ROOT)' \
		CC='$(KCC)' P10_COMMON_LIBC_DIR='$(KCC_ROOT)/runtime/libc'

$(NATIVE_DAIMOS_SYSCALL_OBJ): $(DAIMOS_REPO)/userland/libc/syscall.s $(NATIVE_DAIMOS_LIBC)
	$(PDP10_DAS) -F -C -O $@ $(DAIMOS_REPO)/userland/libc/syscall.s

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap.s: runtime/daimos-bootstrap.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-bootstrap.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap.dobj: $(NATIVE_RUNTIME_DIR)/daimos-bootstrap.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-bootstrap.s

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-parse.s: runtime/daimos-bootstrap.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) -DKCC_BOOT_PARSE=1 \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-bootstrap.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-parse.dobj: $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-parse.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-parse.s

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-backend.s: runtime/daimos-bootstrap.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) -DKCC_BOOT_BACKEND=1 \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-bootstrap.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-backend.dobj: $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-backend.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-backend.s

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-gen.s: runtime/daimos-bootstrap.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) -DKCC_BOOT_BACKEND=1 -DKCC_BOOT_GEN=1 \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-bootstrap.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-bootstrap-gen.dobj: $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-gen.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-bootstrap-gen.s

$(NATIVE_RUNTIME_DIR)/daimos-driver.s: runtime/daimos-driver.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-driver.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-driver.dobj: $(NATIVE_RUNTIME_DIR)/daimos-driver.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-driver.s

$(NATIVE_RUNTIME_DIR)/daimos-chain.s: runtime/daimos-chain.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-chain.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-chain.dobj: $(NATIVE_RUNTIME_DIR)/daimos-chain.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-chain.s

$(NATIVE_RUNTIME_DIR)/daimos-chain-gen.s: runtime/daimos-chain.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) -DKCC_CHAIN_GEN=1 \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-chain.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-chain-gen.dobj: $(NATIVE_RUNTIME_DIR)/daimos-chain-gen.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-chain-gen.s

$(NATIVE_RUNTIME_DIR)/daimos-chain-parse.s: runtime/daimos-chain.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) -DKCC_CHAIN_PARSE=1 \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-chain.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-chain-parse.dobj: $(NATIVE_RUNTIME_DIR)/daimos-chain-parse.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-chain-parse.s

$(NATIVE_RUNTIME_DIR)/daimos-path.s: runtime/daimos-path.c $(KCC)
	mkdir -p $(NATIVE_RUNTIME_DIR) && \
	$(COMPILE_NATIVE) \
		$(DAIMOS_CPP_INCLUDES) -S runtime/daimos-path.c -o $@

$(NATIVE_RUNTIME_DIR)/daimos-path.dobj: $(NATIVE_RUNTIME_DIR)/daimos-path.s
	$(PDP10_DAS) -F -C -O $@ $(NATIVE_RUNTIME_DIR)/daimos-path.s

# KCPP is a compatibility name for the same merged executable.
$(NATIVE_KCPP_DXR): $(NATIVE_DRIVER_DXR)
	cp $(NATIVE_DRIVER_DXR) $@


$(NATIVE_RUNTIME_DIR)/crt0.dobj: runtime/daimos-crt0.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/daimos-crt0.s

$(NATIVE_RUNTIME_DIR)/syscall-helpers.dobj: $(DAIMOS_REPO)/userland/libc/syscall_helpers.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ $(DAIMOS_REPO)/userland/libc/syscall_helpers.s

# Native compiler phases may require exact D-format conversion helpers.
# Keep these in a separate archive so only referenced compiler ABI
# routines are linked; signed conversion calls the unsigned helper.
NATIVE_FP36_ARCHIVE = $(NATIVE_RUNTIME_DIR)/fp36-conversions.a
$(NATIVE_RUNTIME_DIR)/fp36-signed-df.dobj: runtime/libc/kcc-libc-fp36-signed-df-pdp6.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/libc/kcc-libc-fp36-signed-df-pdp6.s

$(NATIVE_RUNTIME_DIR)/fp36-unsigned.dobj: runtime/libc/kcc-libc-fp36-pdp6.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/libc/kcc-libc-fp36-pdp6.s

$(NATIVE_RUNTIME_DIR)/kccrt-dfcore.dobj: runtime/kccrt-dfcore.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/kccrt-dfcore.s

$(NATIVE_RUNTIME_DIR)/kccrt-dfadd.dobj: runtime/kccrt-dfadd.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/kccrt-dfadd.s

$(NATIVE_RUNTIME_DIR)/kccrt-dfmul.dobj: runtime/kccrt-dfmul.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/kccrt-dfmul.s

$(NATIVE_RUNTIME_DIR)/kccrt-dfdiv.dobj: runtime/kccrt-dfdiv.s
	mkdir -p $(NATIVE_RUNTIME_DIR) && $(PDP10_DAS) -F -C -O $@ runtime/kccrt-dfdiv.s

$(NATIVE_FP36_ARCHIVE): $(NATIVE_RUNTIME_DIR)/fp36-signed-df.dobj $(NATIVE_RUNTIME_DIR)/fp36-unsigned.dobj \
    $(NATIVE_RUNTIME_DIR)/kccrt-dfcore.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfadd.dobj \
    $(NATIVE_RUNTIME_DIR)/kccrt-dfmul.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfdiv.dobj
	$(PDP10_DARC) -o $@ $(NATIVE_RUNTIME_DIR)/fp36-signed-df.dobj $(NATIVE_RUNTIME_DIR)/fp36-unsigned.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfcore.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfadd.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfmul.dobj $(NATIVE_RUNTIME_DIR)/kccrt-dfdiv.dobj

$(NATIVE_DRIVER_DXR): $(NATIVE_LINK_RUNTIME) $(NATIVE_RUNTIME_DIR)/daimos-driver.dobj $(NATIVE_KCPP_OBJS) $(NATIVE_DAIMOS_LIBC)
	@echo "LINK $@"
	@$(PDP10_DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(NATIVE_BUILD_DIR)/KCC.map \
		$(NATIVE_LINK_RUNTIME) $(NATIVE_RUNTIME_DIR)/daimos-driver.dobj $(NATIVE_KCPP_OBJS) $(NATIVE_DAIMOS_LIBC)

$(NATIVE_KPARSE_DXR): $(NATIVE_PARSE_RUNTIME) $(NATIVE_KPARSE_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)
	@echo "LINK $@"
	@$(PDP10_DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(NATIVE_BUILD_DIR)/KPARSE.map \
		$(NATIVE_PARSE_RUNTIME) $(NATIVE_KPARSE_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)

$(NATIVE_KGEN_DXR): $(NATIVE_GEN_RUNTIME) $(NATIVE_KGEN_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)
	@echo "LINK $@"
	@$(PDP10_DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(NATIVE_BUILD_DIR)/KGEN.map \
		$(NATIVE_GEN_RUNTIME) $(NATIVE_KGEN_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)

$(NATIVE_KOPT_DXR): $(NATIVE_BACKEND_RUNTIME) $(NATIVE_KOPT_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)
	@echo "LINK $@"
	@$(PDP10_DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(NATIVE_BUILD_DIR)/KOPT.map \
		$(NATIVE_BACKEND_RUNTIME) $(NATIVE_KOPT_OBJS) $(NATIVE_FP36_ARCHIVE) $(NATIVE_DAIMOS_LIBC)


# Native source dependencies; shared recipes vary only by phase.

# Ordinary native sources share their suffixes with the host source inventory.
# The KIR reader and writer are native-only in the split bootstrap.
NATIVE_PLAIN_ASMS != for src in $(HOST_SOURCE_FILES) cckirread.c cckirwrite.c; do \
    case "$$src" in ccpp.c) continue;; esac; printf '%s/%s.s ' '$(NATIVE_BUILD_DIR)' "$${src%.c}"; done

$(NATIVE_PLAIN_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    $(COMPILE_NATIVE) -S "$$name.c" -o "$@"

# CPP assembly variant.
NATIVE_CPP_ASMS = \
	$(NATIVE_BUILD_DIR)/ccpp.s $(NATIVE_BUILD_DIR)/ccppout.s $(NATIVE_BUILD_DIR)/cc-cpp.s $(NATIVE_BUILD_DIR)/ccout-cpp.s $(NATIVE_BUILD_DIR)/ccerr-cpp.s $(NATIVE_BUILD_DIR)/ccsym-cpp.s \
	$(NATIVE_BUILD_DIR)/ccdata-cpp.s

$(NATIVE_CPP_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    name=$${name%-cpp}; \
	    $(COMPILE_NATIVE) -DKCC_PHASE_CPP=1 -DKCC_NATIVE_MERGED=1 -S "$$name.c" -o "$@"

# CORE assembly variant.
NATIVE_CORE_ASMS = \
	$(NATIVE_BUILD_DIR)/ccppin.s $(NATIVE_BUILD_DIR)/ccdata-core.s $(NATIVE_BUILD_DIR)/ccerr-core.s $(NATIVE_BUILD_DIR)/ccout-core.s $(NATIVE_BUILD_DIR)/ccgen-core.s \
	$(NATIVE_BUILD_DIR)/cc-core.s

$(NATIVE_CORE_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    name=$${name%-core}; \
	    $(COMPILE_NATIVE) -DKCC_PHASE_CORE=1 -S "$$name.c" -o "$@"

# GEN assembly variant.
NATIVE_GEN_ASMS = \
	$(NATIVE_BUILD_DIR)/cckgen-gen.s $(NATIVE_BUILD_DIR)/ccdata-gen.s $(NATIVE_BUILD_DIR)/cccode-gen.s $(NATIVE_BUILD_DIR)/ccnode-gen.s $(NATIVE_BUILD_DIR)/ccsym-gen.s $(NATIVE_BUILD_DIR)/cckirread-gen.s \
	$(NATIVE_BUILD_DIR)/ccerr-gen.s $(NATIVE_BUILD_DIR)/ccevalgen.s $(NATIVE_BUILD_DIR)/ccgen1-gen.s $(NATIVE_BUILD_DIR)/ccgen2-gen.s $(NATIVE_BUILD_DIR)/ccgswi-gen.s $(NATIVE_BUILD_DIR)/ccgen-gen.s \
	$(NATIVE_BUILD_DIR)/ccppin-gen.s $(NATIVE_BUILD_DIR)/cckpout-gen.s $(NATIVE_BUILD_DIR)/cckpwrite-gen.s $(NATIVE_BUILD_DIR)/ccoututil-gen.s $(NATIVE_BUILD_DIR)/ccvla-gen.s \
	$(NATIVE_BUILD_DIR)/cccreg-gen.s $(NATIVE_BUILD_DIR)/cccse-gen.s $(NATIVE_BUILD_DIR)/ccjskp-gen.s $(NATIVE_BUILD_DIR)/ccreg-gen.s $(NATIVE_BUILD_DIR)/ccopt-gen.s

$(NATIVE_GEN_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    name=$${name%-gen}; \
	    $(COMPILE_NATIVE) -DKCC_PHASE_GEN=1 -DKCC_GEN_HELPERS=1 -S "$$name.c" -o "$@"

# PARSE assembly variant.
NATIVE_PARSE_ASMS = \
	$(NATIVE_BUILD_DIR)/cc-parse.s $(NATIVE_BUILD_DIR)/ccsym-parse.s $(NATIVE_BUILD_DIR)/ccerr-parse.s $(NATIVE_BUILD_DIR)/ccdata-parse.s $(NATIVE_BUILD_DIR)/ccbind-parse.s $(NATIVE_BUILD_DIR)/cclex-parse.s $(NATIVE_BUILD_DIR)/cceval-parse.s $(NATIVE_BUILD_DIR)/ccnode-parse.s $(NATIVE_BUILD_DIR)/ccasmb-parse.s $(NATIVE_BUILD_DIR)/ccoututil-parse.s

NATIVE_PARSE_ASMS += $(NATIVE_BUILD_DIR)/ccdbug-parse.s \
	$(NATIVE_BUILD_DIR)/ccdecl-parse.s \
	$(NATIVE_BUILD_DIR)/ccppin-parse.s \
	$(NATIVE_BUILD_DIR)/ccstmt-parse.s \
	$(NATIVE_BUILD_DIR)/cctype-parse.s \
	$(NATIVE_BUILD_DIR)/cckirwrite-parse.s \
	$(NATIVE_BUILD_DIR)/ccvla-parse.s

$(NATIVE_PARSE_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    name=$${name%-parse}; \
	    $(COMPILE_NATIVE) -DKCC_PHASE_PARSE=1 -S "$$name.c" -o "$@"

# OPT assembly variant.
NATIVE_OPT_ASMS = \
	$(NATIVE_BUILD_DIR)/cckopt-opt.s $(NATIVE_BUILD_DIR)/ccdata-opt.s $(NATIVE_BUILD_DIR)/ccout-opt.s $(NATIVE_BUILD_DIR)/ccerr-opt.s $(NATIVE_BUILD_DIR)/cckpread-opt.s $(NATIVE_BUILD_DIR)/ccoututil-opt.s

$(NATIVE_OPT_ASMS): $(KCC)
	@mkdir -p $(NATIVE_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    name=$${name%-opt}; \
	    $(COMPILE_NATIVE) -DKCC_PHASE_OPT=1 -S "$$name.c" -o "$@"
