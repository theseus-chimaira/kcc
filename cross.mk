# Unix-hosted cross-compiler, host runtime, and host installation.
# Default host build is the Unix-hosted PDP-6/PDP-10 cross-compiler.
all: cross

include common.mk
include native.mk

cross: depend
	$(MAKE) $(KCC) runtime

$(HOST_BUILD_DIR):
	mkdir -p $@

.DELETE_ON_ERROR:

$(KCC): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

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
	$(MAKE) freestanding-core freestanding-heap freestanding-stdio freestanding-stdio-float freestanding-math
	$(MAKE) install-built

.PHONY: install-built install-host-built install-runtime-built install-freestanding-built
install-built: install-host-built install-freestanding-built

install-host-built:
	$(INSTALL) -d $(DESTDIR)$(BINDIR)
	$(INSTALL) -m 755 $(KCC) $(DESTDIR)$(BINDIR)/kcc
	$(MAKE) install-runtime-built
	$(MAKE) install-headers

# Freestanding C library primitives use only the common PDP-6 instruction
# subset and the DAIMOS/KCC C ABI. No SYS calls or kernel state are needed.
# Keep these separately selectable so linkers do not pull unwanted routines
# into memory-constrained programs.
FREESTANDING_LIBC_DIR = $(KCCLIBDIR)/freestanding
PDP10_DARC ?= $(PDP10_PREFIX)/bin/darc
P10_CORE_GCC ?= $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
FREESTANDING_CORE_DIR = $(HOST_BUILD_DIR)
FREESTANDING_CTYPE_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-ctype-c-locale.s
FREESTANDING_CTYPE_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10ctype-c-locale.a
FREESTANDING_FP36_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-fp36-pdp6.s
FREESTANDING_FP36_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10fp36-pdp6.a
FREESTANDING_SIGNED_DF_SOURCE = $(FREESTANDING_CORE_DIR)/kcc-libc-fp36-signed-df-pdp6.s
FREESTANDING_SIGNED_DF_ARCHIVE = $(FREESTANDING_CORE_DIR)/libp10fp36-signed-df-pdp6.a
# Same portable source as GCC, separately compiled for KCC's va_list ABI.
FREESTANDING_STDIO_SOURCE = runtime/libc/p10stdio-format-integer.c
FREESTANDING_STDIO_ASM = $(HOST_BUILD_DIR)/p10stdio-format-integer.s
FREESTANDING_STDIO_ARCHIVE = $(HOST_BUILD_DIR)/libp10stdio-integer.a
FREESTANDING_STDIO_FLOAT_SOURCE = runtime/libc/p10stdio-format-float.c
FREESTANDING_STDIO_FLOAT_ASM = $(HOST_BUILD_DIR)/p10stdio-format-float.s
FREESTANDING_STDIO_FLOAT_ARCHIVE = $(HOST_BUILD_DIR)/libp10stdio-float.a
GCC_FREESTANDING_CTYPE_DIR = $(PDP10_PREFIX)/lib/gcc-lib/pdp10-dec-none/3.2/freestanding

# One canonical build for all common archive members, including heap.
# Rebuild on every requested installation to avoid stale compiler output.
.PHONY: freestanding-core freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df freestanding-heap
freestanding-core: $(KCC)
	PDP10_PREFIX="$(PDP10_PREFIX)" P10_CORE_KCC="$(KCC)" P10_CORE_GCC="$(P10_CORE_GCC)" PDP10_DAS="$(PDP10_DAS)" PDP10_DARC="$(PDP10_DARC)" \
	    sh runtime/libc/build-core.sh "$(FREESTANDING_CORE_DIR)" core

freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df: freestanding-core

freestanding-heap:
	PDP10_PREFIX="$(PDP10_PREFIX)" P10_CORE_GCC="$(P10_CORE_GCC)" PDP10_DAS="$(PDP10_DAS)" PDP10_DARC="$(PDP10_DARC)" \
	    sh runtime/libc/build-core.sh "$(FREESTANDING_CORE_DIR)" heap

$(FREESTANDING_STDIO_ASM): $(FREESTANDING_STDIO_SOURCE) $(KCC) self/include/stdarg.h self/include/stddef.h self/include/limits.h
	$(KCC) -S -v=nostats -x=pdp6 -m=gas -Iself/include/ -o $@ $(FREESTANDING_STDIO_SOURCE)

$(FREESTANDING_STDIO_ARCHIVE): $(FREESTANDING_STDIO_ASM)
	$(PDP10_DAS) -F -C -O $(HOST_BUILD_DIR)/p10stdio-format-integer.dobj $(FREESTANDING_STDIO_ASM)
	$(PDP10_DARC) -o $@ $(HOST_BUILD_DIR)/p10stdio-format-integer.dobj

freestanding-stdio: $(FREESTANDING_STDIO_ARCHIVE)

$(FREESTANDING_STDIO_FLOAT_ASM): $(FREESTANDING_STDIO_FLOAT_SOURCE) $(FREESTANDING_STDIO_SOURCE) runtime/libc/p10stdio-float.h $(KCC) self/include/stdarg.h self/include/stddef.h self/include/limits.h
	$(KCC) -S -v=nostats -x=pdp6 -m=gas -Iself/include/ -o $@ $(FREESTANDING_STDIO_FLOAT_SOURCE)

$(FREESTANDING_STDIO_FLOAT_ARCHIVE): $(FREESTANDING_STDIO_FLOAT_ASM)
	$(PDP10_DAS) -F -C -O $(HOST_BUILD_DIR)/p10stdio-format-float.dobj $(FREESTANDING_STDIO_FLOAT_ASM)
	$(PDP10_DARC) -o $@ $(HOST_BUILD_DIR)/p10stdio-format-float.dobj

freestanding-stdio-float: $(FREESTANDING_STDIO_FLOAT_ARCHIVE)

# Finite D-format math uses the portable GCC-side algorithms compiled
# with KCC's own ABI. Separate archive members avoid unused code/data.
FREESTANDING_MATH_ASM = $(HOST_BUILD_DIR)/p10math-floor.s \
	$(HOST_BUILD_DIR)/p10math-pow.s $(HOST_BUILD_DIR)/p10math-errno.s
FREESTANDING_MATH_ARCHIVE = $(HOST_BUILD_DIR)/libp10math.a

$(HOST_BUILD_DIR)/p10math-floor.s: runtime/libc/p10math-floor.c
$(HOST_BUILD_DIR)/p10math-pow.s: runtime/libc/p10math-pow.c
$(HOST_BUILD_DIR)/p10math-errno.s: runtime/libc/p10math-errno.c
$(FREESTANDING_MATH_ASM): runtime/libc/p10math-df.h self/include/math.h self/include/float.h self/include/errno.h $(KCC)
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
install-freestanding-libc: freestanding-core freestanding-heap freestanding-stdio freestanding-stdio-float freestanding-math
	$(MAKE) install-freestanding-built

install-freestanding-built:
	@set -e; set -- "$(DESTDIR)$(FREESTANDING_LIBC_DIR)"; \
	peer="$(DESTDIR)$(LIBDIR)/gcc-lib/pdp10-dec-none/3.2/freestanding"; \
	if [ -d "$$peer" ]; then set -- "$$@" "$$peer"; fi; \
	sh runtime/libc/install-core.sh "$(FREESTANDING_CORE_DIR)" "$$@"

	$(INSTALL) -m 644 $(FREESTANDING_STDIO_ASM) $(FREESTANDING_STDIO_ARCHIVE) $(FREESTANDING_STDIO_FLOAT_ASM) $(FREESTANDING_STDIO_FLOAT_ARCHIVE) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/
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
	$(MAKE) install-runtime-built

install-runtime-built:
	$(INSTALL) -d $(DESTDIR)$(KCCLIBDIR)
	$(INSTALL) -m 644 $(RUNTIME) $(DESTDIR)$(KCCLIBDIR)/
	$(RM) $(DESTDIR)$(KCCLIBDIR)/pdp6rt-adjbp.s $(DESTDIR)$(KCCLIBDIR)/ka10rt-adjbp.s

# KCC's target headers belong to the same installed toolchain as the
# compiler and runtime.  In particular, stdarg.h is ABI-specific; selecting
# an unrelated host compiler's headers would be incorrect.
install-headers:
	$(INSTALL) -d $(DESTDIR)$(KCCLIBDIR)/include/sys
	$(INSTALL) -m 644 self/include/*.h $(DESTDIR)$(KCCLIBDIR)/include/
	$(INSTALL) -m 644 self/include/sys/*.h $(DESTDIR)$(KCCLIBDIR)/include/sys/

uninstall:
	$(RM) $(DESTDIR)$(KCCLIBDIR)/pdp6rt-adjbp.s $(DESTDIR)$(KCCLIBDIR)/ka10rt-adjbp.s
	$(RM) $(DESTDIR)$(BINDIR)/kcc
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memcpy.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memmove.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memset.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strlen.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strcmp.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strncmp.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strstr.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strpbrk.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strspn.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-dimode-float-pdp6.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-memcmp.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10bytes.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10stdio-format-integer.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10stdio-integer.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10stdio-format-float.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10stdio-float.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10heap-arena.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10heap-arena.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-floor.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-pow.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/p10math-errno.s \
	    $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10math.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10c.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-ctype-c-locale.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10ctype-c-locale.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-fp36-pdp6.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10fp36-pdp6.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-fp36-signed-df-pdp6.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/libp10fp36-signed-df-pdp6.a
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-string.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strcpy.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strncpy.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strcat.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strncat.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strchr.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strrchr.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strcspn.s
	$(RM) $(DESTDIR)$(FREESTANDING_LIBC_DIR)/kcc-libc-strtok.s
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
	install-runtime install-headers freestanding-libc freestanding-ctype freestanding-fp36 freestanding-signed-df freestanding-stdio freestanding-stdio-float freestanding-heap freestanding-math install-gcc-freestanding-ctype install-gcc-freestanding-fp36 install-gcc-freestanding-signed-df install-kcc-freestanding-signed-df \
	install-freestanding-libc uninstall clean
