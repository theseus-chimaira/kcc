# Unix-hosted cross-compiler, host runtime, and host installation.
include common.mk
include native.mk
# Default host build is the Unix-hosted PDP-6/PDP-10 cross-compiler.
all: cross

cross: depend
	$(MAKE) $(KCC) runtime

$(HOST_BUILD_DIR):
	mkdir -p $@

.DELETE_ON_ERROR:

$(KCC): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

$(HOST_BUILD_DIR)/ccgen.o $(HOST_BUILD_DIR)/ccgen1.o $(HOST_BUILD_DIR)/ccgen2.o: cc.h ccgen.h

# Explicit dependencies with common GNU/BSD make recipes.

$(OBJS):
	@mkdir -p $(HOST_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.o}; \
	    $(CC) $(CFLAGS) -c "$$name.c" -o "$@"

$(ASMS): $(KCC)
	@mkdir -p $(HOST_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    $(KCC) $(KCC_SELF_FLAGS) -S "$$name.c" -o "$@"

runtime: $(RUNTIME)

# Host installation is independent of the cross-toolchain search prefix.
install: cross
	$(MAKE) freestanding-core freestanding-heap freestanding-stdio freestanding-stdio-v3 freestanding-math
	$(MAKE) install-built-v1

.PHONY: install-built-v1 install-host-built-v1 install-runtime-built-v1 install-freestanding-built-v1
install-built-v1: install-host-built-v1 install-freestanding-built-v1

install-host-built-v1:
	$(INSTALL) -d $(DESTDIR)$(BINDIR)
	$(INSTALL) -m 755 $(KCC) $(DESTDIR)$(BINDIR)/kcc
	$(MAKE) install-runtime-built-v1
	$(MAKE) install-headers

# Freestanding C library primitives use only the common PDP-6 instruction
# subset and the DAIMOS/KCC C ABI. No SYS calls or kernel state are needed.
# Keep these separately selectable so linkers do not pull unwanted routines
# into memory-constrained programs.
FREESTANDING_LIBC_DIR = $(KCCLIBDIR)/freestanding
PDP10_DARC ?= $(PDP10_PREFIX)/bin/darc
P10_CORE_GCC ?= $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
FREESTANDING_CORE_DIR = $(HOST_BUILD_DIR)
FREESTANDING_CTYPE_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-ctype-c-locale-v1.s
FREESTANDING_CTYPE_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10ctype-c-locale-v1.a
FREESTANDING_FP36_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-fp36-pdp6-v1.s
FREESTANDING_FP36_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10fp36-pdp6-v1.a
FREESTANDING_SIGNED_DF_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-fp36-signed-df-pdp6-v1.s
FREESTANDING_SIGNED_DF_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10fp36-signed-df-pdp6-v1.a
# Same portable source as GCC, separately compiled for KCC's va_list ABI.
FREESTANDING_STDIO_SOURCE = runtime/libc/p10stdio-format-v2.c
FREESTANDING_STDIO_ASM = $(HOST_BUILD_DIR)/p10stdio-format-v2.s
FREESTANDING_STDIO_ARCHIVE = $(HOST_BUILD_DIR)/libp10stdio-v2.a
FREESTANDING_STDIO_V3_SOURCE = runtime/libc/p10stdio-format-v3.c
FREESTANDING_STDIO_V3_ASM = $(HOST_BUILD_DIR)/p10stdio-format-v3.s
FREESTANDING_STDIO_V3_ARCHIVE = $(HOST_BUILD_DIR)/libp10stdio-v3.a
GCC_FREESTANDING_CTYPE_DIR = $(PDP10_PREFIX)/lib/gcc-lib/pdp10-dec-none/3.2/freestanding

# One canonical build for all common archive members, including heap.
# Rebuild on every requested installation to avoid stale compiler output.
.PHONY: freestanding-core freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df freestanding-heap
freestanding-core: $(KCC)
	PDP10_PREFIX="$(PDP10_PREFIX)" P10_CORE_KCC="$(KCC)" P10_CORE_GCC="$(P10_CORE_GCC)" PDP10_DAS="$(PDP10_DAS)" PDP10_DARC="$(PDP10_DARC)" \
	    sh runtime/libc/build-core-v3.sh "$(FREESTANDING_CORE_DIR)" core

freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df: freestanding-core

freestanding-heap:
	PDP10_PREFIX="$(PDP10_PREFIX)" P10_CORE_GCC="$(P10_CORE_GCC)" PDP10_DAS="$(PDP10_DAS)" PDP10_DARC="$(PDP10_DARC)" \
	    sh runtime/libc/build-core-v3.sh "$(FREESTANDING_CORE_DIR)" heap

$(FREESTANDING_STDIO_ASM): $(FREESTANDING_STDIO_SOURCE) $(KCC) self/include/stdarg.h self/include/stddef.h self/include/limits.h
	$(KCC) -S -v=nostats -x=pdp6 -m=gas -Iself/include/ -o $@ $<

$(FREESTANDING_STDIO_ARCHIVE): $(FREESTANDING_STDIO_ASM)
	$(PDP10_DAS) -F -C -O $(HOST_BUILD_DIR)/p10stdio-format-v2.dobj $(FREESTANDING_STDIO_ASM)
	$(PDP10_DARC) -o $@ $(HOST_BUILD_DIR)/p10stdio-format-v2.dobj

freestanding-stdio: $(FREESTANDING_STDIO_ARCHIVE)

$(FREESTANDING_STDIO_V3_ASM): $(FREESTANDING_STDIO_V3_SOURCE) $(FREESTANDING_STDIO_SOURCE) runtime/libc/p10stdio-float-v3.h $(KCC) self/include/stdarg.h self/include/stddef.h self/include/limits.h
	$(KCC) -S -v=nostats -x=pdp6 -m=gas -Iself/include/ -o $@ $<

$(FREESTANDING_STDIO_V3_ARCHIVE): $(FREESTANDING_STDIO_V3_ASM)
	$(PDP10_DAS) -F -C -O $(HOST_BUILD_DIR)/p10stdio-format-v3.dobj $(FREESTANDING_STDIO_V3_ASM)
	$(PDP10_DARC) -o $@ $(HOST_BUILD_DIR)/p10stdio-format-v3.dobj

freestanding-stdio-v3: $(FREESTANDING_STDIO_V3_ARCHIVE)

# Finite D-format math uses the portable GCC-side algorithms compiled
# with KCC's own ABI. Separate archive members avoid unused code/data.
FREESTANDING_MATH_ASM = $(HOST_BUILD_DIR)/p10math-floor-v1.s \
	$(HOST_BUILD_DIR)/p10math-pow-v1.s $(HOST_BUILD_DIR)/p10math-errno-v1.s
FREESTANDING_MATH_ARCHIVE = $(HOST_BUILD_DIR)/libp10math-v1.a

$(HOST_BUILD_DIR)/p10math-floor-v1.s: runtime/libc/p10math-floor-v1.c
$(HOST_BUILD_DIR)/p10math-pow-v1.s: runtime/libc/p10math-pow-v1.c
$(HOST_BUILD_DIR)/p10math-errno-v1.s: runtime/libc/p10math-errno-v1.c
$(FREESTANDING_MATH_ASM): runtime/libc/p10math-df-v1.h self/include/math.h self/include/float.h self/include/errno.h $(KCC)
	$(INSTALL) -d $(HOST_BUILD_DIR)
	@name="$@"; name=$${name##*/}; name=$${name%.s}; \
	    $(KCC) -Pgnu99 -S -v=nostats -x=pdp6 -m=gas -Iself/include/ -o "$@" "runtime/libc/$$name.c"

$(FREESTANDING_MATH_ARCHIVE): $(FREESTANDING_MATH_ASM)
	@set -e; set --; \
	for source in $(FREESTANDING_MATH_ASM); do \
	    obj=$${source%.s}.dobj; \
	    $(PDP10_DAS) -F -C -O "$$obj" "$$source"; \
	    set -- "$$@" "$$obj"; \
	done; \
	$(PDP10_DARC) -o "$@" "$$@"

freestanding-math: $(FREESTANDING_MATH_ARCHIVE)

# Common core and heap are installed in both existing compiler views.
# Math and formatters retain the relevant compiler helper/varargs ABI.
install-freestanding-libc: freestanding-core freestanding-heap freestanding-stdio freestanding-stdio-v3 freestanding-math
	$(MAKE) install-freestanding-built-v1

install-freestanding-built-v1:
	@set -e; set -- "$(DESTDIR)$(FREESTANDING_LIBC_DIR)"; \
	peer="$(DESTDIR)$(LIBDIR)/gcc-lib/pdp10-dec-none/3.2/freestanding"; \
	if [ -d "$$peer" ]; then set -- "$$@" "$$peer"; fi; \
	sh runtime/libc/install-core-v3.sh "$(FREESTANDING_CORE_DIR)" "$$@"

	$(INSTALL) -m 644 $(FREESTANDING_STDIO_ASM) $(FREESTANDING_STDIO_ARCHIVE) $(FREESTANDING_STDIO_V3_ASM) $(FREESTANDING_STDIO_V3_ARCHIVE) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/
	$(INSTALL) -m 644 $(FREESTANDING_MATH_ASM) $(FREESTANDING_MATH_ARCHIVE) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/

# GCC and KCC use the same PDP-10 C ABI for these two freestanding
# entry points.  Install the exact same assembly/objects for GCC, not
# a separate reimplementation or a test-local implementation.
install-gcc-freestanding-ctype: freestanding-ctype
	$(INSTALL) -d $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)
	$(INSTALL) -m 644 $(FREESTANDING_CTYPE_SOURCE) $(FREESTANDING_CTYPE_ARCHIVE) $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)/

install-gcc-freestanding-fp36: freestanding-fp36
	$(INSTALL) -d $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)
	$(INSTALL) -m 644 $(FREESTANDING_FP36_SOURCE) $(FREESTANDING_FP36_ARCHIVE) $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)/

install-gcc-freestanding-signed-df: freestanding-signed-df
	$(INSTALL) -d $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)
	$(INSTALL) -m 644 $(FREESTANDING_SIGNED_DF_SOURCE) $(FREESTANDING_SIGNED_DF_ARCHIVE) $(DESTDIR)$(GCC_FREESTANDING_CTYPE_DIR)/

install-kcc-freestanding-signed-df: freestanding-signed-df
	$(INSTALL) -d $(DESTDIR)$(FREESTANDING_LIBC_DIR)
	$(INSTALL) -m 644 $(FREESTANDING_SIGNED_DF_SOURCE) $(FREESTANDING_SIGNED_DF_ARCHIVE) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/

install-runtime: runtime
	$(MAKE) install-runtime-built-v1

install-runtime-built-v1:
	$(INSTALL) -d $(DESTDIR)$(KCCLIBDIR)
	$(INSTALL) -m 644 $(RUNTIME) $(DESTDIR)$(KCCLIBDIR)/

# KCC's target headers belong to the same installed toolchain as the
# compiler and runtime.  In particular, stdarg.h is ABI-specific; selecting
# an unrelated host compiler's headers would be incorrect.
install-headers:
	$(INSTALL) -d $(DESTDIR)$(KCCLIBDIR)/include/sys
	$(INSTALL) -m 644 self/include/*.h $(DESTDIR)$(KCCLIBDIR)/include/
	$(INSTALL) -m 644 self/include/sys/*.h $(DESTDIR)$(KCCLIBDIR)/include/sys/

uninstall:
	$(RM) $(DESTDIR)$(BINDIR)/kcc
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memcpy-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memmove-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memset-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strlen-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strcmp-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strncmp-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strstr-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strpbrk-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strspn-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-dimode-float-pdp6-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memcmp-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memcmp-v2.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10bytes-v2.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10stdio-format-v2.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10stdio-v2.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10stdio-format-v3.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10stdio-v3.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10heap-arena-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10heap-arena-v1.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-floor-v1.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-pow-v1.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-errno-v1.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10math-v1.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10c-v2.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-ctype-c-locale-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10ctype-c-locale-v1.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-fp36-pdp6-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10fp36-pdp6-v1.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-fp36-signed-df-pdp6-v1.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10fp36-signed-df-pdp6-v1.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-string-v1.s
	@for f in $(RUNTIME); do \
	    $(RM) "$(DESTDIR)$(KCCLIBDIR)/$${f##*/}"; \
	done
	@for f in self/include/*.h; do \
	    $(RM) "$(DESTDIR)$(KCCLIBDIR)/include/$${f##*/}"; \
	done
	@for f in self/include/sys/*.h; do \
	    $(RM) "$(DESTDIR)$(KCCLIBDIR)/include/sys/$${f##*/}"; \
	done

clean:
	$(RM) -r $(HOST_BUILD_DIR) $(NATIVE_BUILD_DIR)

.PHONY: all cross native depend runtime install install-native \
	install-runtime install-headers freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df freestanding-stdio freestanding-stdio-v3 freestanding-heap freestanding-math install-gcc-freestanding-ctype install-gcc-freestanding-fp36 install-gcc-freestanding-signed-df install-kcc-freestanding-signed-df \
	install-freestanding-libc uninstall clean
