# zuzu - top-level build.
#
#   make                     kernel + all user programs
#   make BOARD=virt run      boot under QEMU
#   make smoke / smoke-all   boot and check it came up
#   make -s print-BOARDS     list boards
#
# Layout:
#   scripts/Makefile.lib     host environment, build helpers, compile_commands
#   scripts/Makefile.user    user programs (tier-1 zcrt, tier-2 newlib)
#   scripts/Makefile.image   dtb, raw image, initrd, SD card
#   scripts/Makefile.run     QEMU, smoke, U-Boot
#   arch/$(ARCH)/arch.mk     toolchain prefix, board list
#   bsp/$(ARCH)/$(BOARD)/          per-board package (board.mk, defconfig, linker)

# Make 3.81 (Apple's /usr/bin/make) picks the first-defined matching pattern
# rule instead of the most specific one, and has no $(file).
ifneq ($(firstword $(sort 4.0 $(MAKE_VERSION))),4.0)
$(error zuzu needs GNU Make >= 4.0, this is $(MAKE_VERSION). On macOS: \
  brew install make, then build with `gmake`)
endif

ARCH  ?= arm
BOARD ?= vexpress-a15

# EXT points at an out-of-tree project (e.g. a product repo that carries zuzu
# as a submodule). It may add boards (EXT/bsp/<arch>/<board>/), drivers
# (EXT/drivers/{build.mk,Kconfig}), headers (EXT/include/) and user programs
# (EXT/user/<group>/<prog>/build.mk). Its objects build under $(O)/ext/ and
# $(O)/user/ext/. Empty (default) means a plain in-tree build.
EXT ?=
override EXT := $(patsubst %/,%,$(EXT))
ifneq ($(EXT),)
ifeq ($(wildcard $(EXT)/.),)
$(error EXT=$(EXT) is not a directory)
endif
endif
export EXT_KCONFIG := $(or $(and $(EXT),$(wildcard $(EXT)/Kconfig)),/dev/null)

# Otherwise make takes the first rule in the include chain as the default goal.
.DEFAULT_GOAL := all

include arch/$(ARCH)/arch.mk
include scripts/Makefile.lib

ifneq ($(EXT),)
BOARDS += $(patsubst $(EXT)/bsp/$(ARCH)/%/board.mk,%,$(wildcard $(EXT)/bsp/$(ARCH)/*/board.mk))
endif

# ---- configuration -------------------------------------------------------------
ifeq ($(filter $(BOARD),$(BOARDS)),)
$(error unknown BOARD '$(BOARD)' for ARCH '$(ARCH)'; valid boards: $(BOARDS))
endif

# ---- build knobs ------------------------------------------------------------
# Everything configurable lives in Kconfig now; see the CONFIGURATION section
# further down. ANALYZE stays a plain make variable: it is a one-shot report
# mode for `make analyze`, not a property of the kernel being built.
ANALYZE ?= 0

# CONFIG_* may not be set on the command line. kbuild allows it and the result
# is a silent split-brain: the make variable wins in build logic while
# autoconf.h still carries the old value, so the makefiles and the compiled
# code disagree. Fail instead, and say where the knob actually lives.
$(foreach v,$(filter CONFIG_%,$(.VARIABLES)),\
  $(if $(filter command line environment,$(origin $(v))),\
    $(error $(v) cannot be set on the make command line or in the environment. \
      Edit the config instead: make BOARD=$(BOARD) menuconfig, or \
      scripts/config --set $(v)=<value>)))

# ---- derived paths ---------------------------------------------------------
ARCH_DIR       = arch/$(ARCH)
BSP_DIR        = bsp/$(ARCH)
# An EXT board of the same name shadows the in-tree one.
_EXT_BOARD_DIR = $(EXT)/$(BSP_DIR)/$(BOARD)
BOARD_DIR     := $(strip $(if $(and $(EXT),$(wildcard $(_EXT_BOARD_DIR)/board.mk)),$(_EXT_BOARD_DIR),$(BSP_DIR)/$(BOARD)))

# Board-specific metadata (CPUFLAGS_<board>, DTB_<board>, QEMU_*_<board>,
# UBOOT_<board>, ...) lives in the board's own directory — see
# bsp/$(ARCH)/<board>/board.mk's header comment for the variable list a board.mk
# may define. Not -include: a board without one is misconfigured and
# should fail loudly rather than silently fall back to arch-wide defaults.
include $(BOARD_DIR)/board.mk

BOARD_LAYOUT_H = $(BOARD_DIR)/layout.h
BOARD_BOOT_H   = $(BOARD_DIR)/boot.h
LINKER_SCRIPT  = $(BOARD_DIR)/linker.ld
DTB_FILE       = $(DTB_$(BOARD))

# Output tree. Per-board, so switching boards no longer forces a rebuild and
# two boards' objects can't contaminate each other.
O              = build/$(ARCH)-$(BOARD)

MAP            = $(O)/zuzu.map
TARGET         = $(O)/zuzu.elf
# Raw kernel image for real hardware / bootloaders (objcopy -O binary of
# TARGET). Defined here, not next to its build rule in dtb.mk, because it's
# referenced as a *prerequisite* by the U-Boot uImage rule in uboot.mk —
# prerequisite lists expand at parse time (unlike recipe bodies, which
# expand lazily at run time), so a forward reference here would silently
# expand to empty and drop from the dependency list.
IMG            = $(O)/zuzu.img

# Board may override the arch-default cpu flags via CPUFLAGS_<board>.
CPUFLAGS = $(if $(CPUFLAGS_$(BOARD)),$(CPUFLAGS_$(BOARD)),$(ARCH_CPUFLAGS))
ABI_INCLUDES    = -Iabi/include -Iabi/arch/$(ARCH)/include
COMMON_INCLUDES = -Icommon/include -Icommon/arch/$(ARCH)/include
USER_LIB_NAMES  = libzuzu libc libztask libnet libfs libdev libutil liblvgl
USER_LIB_INCLUDES = $(foreach l,$(USER_LIB_NAMES),-Ilib/$(l)/include)
EXT_INCLUDES = $(if $(and $(EXT),$(wildcard $(EXT)/include/.)),-I$(EXT)/include)
# The kernel sees klib's libc-shaped headers, never a user libc's.
INCLUDES = -I. -Iklib/include $(ABI_INCLUDES) $(COMMON_INCLUDES) \
           -Iarch/include -Iarch/$(ARCH)/include $(EXT_INCLUDES)
USER_INCLUDES = -I. $(ABI_INCLUDES) $(COMMON_INCLUDES) $(USER_LIB_INCLUDES) \
                -Iarch/include -Iarch/$(ARCH)/include $(EXT_INCLUDES)

LTO_FLAG = $(if $(filter y,$(CONFIG_LTO)),-flto=auto)

# ---- configuration (Kconfig) -------------------------------------------------
# .config is per board, under $(O) -- boards are switched constantly here and
# each keeps its own object tree, so a single root .config would just be a
# thing to clobber. Board defaults come from $(BOARD_DIR)/defconfig.
KCONFIG_CONFIG    = $(O)/.config
KCONFIG_DEFCONFIG = $(BOARD_DIR)/defconfig
KCONFIG_DIR       = $(O)/include/config
KCONFIG_AUTOCONF  = $(KCONFIG_DIR)/autoconf.h
KCONFIG_AUTOCONF_MK = $(KCONFIG_DIR)/auto.conf
KCONFIG_FILES     = $(shell find . -name Kconfig -not -path './build/*' 2>/dev/null) $(if $(EXT),$(wildcard $(EXT)/Kconfig)) \
                    $(if $(EXT),$(wildcard $(EXT)/drivers/Kconfig))
KCONF             = python3 scripts/kconf.py --kconfig Kconfig

# Goals that must not drag in config generation, or that would recurse.
no-config-goals := clean distclean help hal-check %config scripts/config rpi4-firmware

ifeq ($(filter $(no-config-goals),$(MAKECMDGOALS)),)
# Hard include, not -include: a generator that silently failed would
# otherwise leave every CONFIG_ empty and build a kernel with every feature
# off -- exactly the class of bug this whole mechanism exists to prevent.
# Make builds the file and re-execs itself when it is missing or stale.
include $(KCONFIG_AUTOCONF_MK)
# Only meaningful once the file exists: on the first pass make has not built
# it yet, keeps parsing, and re-execs afterwards. The check is here to catch a
# file that exists but is empty or truncated, not a missing one.
ifneq ($(wildcard $(KCONFIG_AUTOCONF_MK)),)
ifndef CONFIG_ZUZU_VALID
$(error $(KCONFIG_AUTOCONF_MK) exists but carries no configuration; \
  regenerate it with: make BOARD=$(BOARD) defconfig)
endif
endif
endif

$(KCONFIG_CONFIG):
	@$(KCONF) olddefconfig --config $@ --defconfig $(KCONFIG_DEFCONFIG) --out $(KCONFIG_DIR)

# One recipe, one target: autoconf.h is written by the same invocation but is
# not itself a target, because make before 4.3 has no grouped targets and a
# two-target rule can run twice under -j, racing on the temp files.
$(KCONFIG_AUTOCONF_MK): $(KCONFIG_CONFIG) $(KCONFIG_FILES)
	@$(KCONF) sync --config $(KCONFIG_CONFIG) --out $(KCONFIG_DIR)

$(KCONFIG_AUTOCONF): $(KCONFIG_AUTOCONF_MK) ;

.PHONY: menuconfig defconfig olddefconfig savedefconfig
menuconfig:
	@$(KCONF) menuconfig --config $(KCONFIG_CONFIG) \
	    --defconfig $(KCONFIG_DEFCONFIG) --out $(KCONFIG_DIR)

defconfig:
	@$(KCONF) defconfig --config $(KCONFIG_CONFIG) \
	    --defconfig $(KCONFIG_DEFCONFIG) --out $(KCONFIG_DIR)
	@echo "  CFG     $(BOARD) reset to $(KCONFIG_DEFCONFIG)"

olddefconfig:
	@$(KCONF) olddefconfig --config $(KCONFIG_CONFIG) \
	    --defconfig $(KCONFIG_DEFCONFIG) --out $(KCONFIG_DIR)

# Write the current config back as the board's checked-in default, minimised.
savedefconfig:
	@$(KCONF) savedefconfig --config $(KCONFIG_CONFIG) --defconfig $(KCONFIG_DEFCONFIG)

# Every object depends on this stamp, whose mtime moves only when the flags
# that went into it actually change -- so `make LOG_LEVEL=3` rebuilds, and a
# no-op re-run doesn't. Lazily expanded: CFLAGS et al. are assembled in
# the kernel/user sections below. Quotes are stripped because the
# signature gets embedded in a shell string and CFLAGS carries
# -DBOARD_LAYOUT_H='"..."'; it only has to change, not round-trip.
FLAGS_SIG = $(subst ",,$(subst ',,$(ARCH)|$(BOARD)|$(CROSS)|$(NEWLIB_CROSS)|\
  $(CFLAGS)|$(LDFLAGS)|$(USER_CFLAGS)|$(USER_LDFLAGS)|$(NEWLIB_USER_CFLAGS)|\
  $(NEWLIB_USER_LDFLAGS)))
FLAGS_STAMP = $(O)/.flags

.PHONY: flags-check
$(FLAGS_STAMP): flags-check
	@mkdir -p $(dir $@)
	@printf '%s' '$(FLAGS_SIG)' | cmp -s - $@ 2>/dev/null || \
	    printf '%s' '$(FLAGS_SIG)' > $@

# Record a compile command next to its object for scripts/ccjson.py. $(file)
# writes it without a shell, so CFLAGS' nested -DBOARD_LAYOUT_H='"..."' quoting
# survives verbatim and nothing has to re-derive the flags. Both functions run

# ---- toolchain -----------------------------------------------------------------
CROSS   ?= $(ARCH_CROSS)
CC      = $(CROSS)gcc
LD      = $(CC)
OBJDUMP = $(CROSS)objdump
OBJCOPY = $(CROSS)objcopy

USER_CC      = $(CROSS)gcc
USER_LD      = $(USER_CC)
USER_OBJCOPY = $(CROSS)objcopy
USER_AR      = $(CROSS)ar

# ---- tier-2 (newlib) toolchain discovery ---------------------------------
# Homebrew's bare-metal gccs ship no newlib at all (no libc.a for any
# multilib), so tier-2 needs a toolchain that bundles it. Only search if the
# caller hasn't already pinned NEWLIB_CROSS (env var or `make NEWLIB_CROSS=...`)
# and the arch names a newlib triple (ARCH_NEWLIB_TRIPLE in arch.mk).
_nt := $(ARCH_NEWLIB_TRIPLE)
ifeq ($(origin NEWLIB_CROSS)$(if $(_nt),,none),undefined)

# A plain $(_nt)-gcc on PATH that itself resolves libc.a (Linux's
# gcc-arm-none-eabi apt package bundles newlib this way; Homebrew's doesn't
# and echoes back the bare filename when nothing is found).
_plain_gcc        := $(shell command -v $(_nt)-gcc 2>/dev/null)
_plain_libc       := $(if $(_plain_gcc),$(shell $(_plain_gcc) -print-file-name=libc.a),)
_plain_has_newlib := $(filter-out libc.a,$(_plain_libc))

ifneq ($(_plain_has_newlib),)
NEWLIB_CROSS := $(_nt)-
else
# Fall back to known Arm GNU Toolchain install locations, newest first.
_agt_bins := $(sort $(wildcard /Applications/ArmGNUToolchain/*/$(_nt)/bin/$(_nt)-gcc) \
                    $(wildcard /usr/local/arm-gnu-toolchain*/bin/$(_nt)-gcc) \
                    $(wildcard /opt/arm-gnu-toolchain*/bin/$(_nt)-gcc) \
                    $(wildcard $(HOME)/arm-gnu-toolchain*/bin/$(_nt)-gcc))
ifneq ($(_agt_bins),)
NEWLIB_CROSS := $(dir $(lastword $(_agt_bins)))$(_nt)-
endif
endif
endif

# Left unset if nothing was found: only an error when a tier-2 target is
# actually requested (see the NEWLIB_CROSS guard in user.mk), so kernel-only
# builds on a machine without a newlib toolchain still work.
NEWLIB_CC = $(NEWLIB_CROSS)gcc
NEWLIB_LD = $(NEWLIB_CC)

# ---- kernel --------------------------------------------------------------------
CFLAGS   = -ffreestanding -O$(CONFIG_CC_OPT_LEVEL) $(LTO_FLAG) -fno-omit-frame-pointer \
           -Wall -Wextra -Werror \
           -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wcast-qual \
           -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef \
           -Wvla -Walloca \
           -Wnull-dereference -Wduplicated-cond -Wduplicated-branches -Wlogical-op \
           -fno-common \
           $(CPUFLAGS) $(ARCH_KERNEL_CFLAGS) $(INCLUDES) -I$(O)/include -Ivendor/libfdt -MMD -MP \
           -include $(KCONFIG_AUTOCONF) \
           -D__ZUZU__ -DBOARD_LAYOUT_H='"$(BOARD_LAYOUT_H)"' \
           -DBOARD_BOOT_H='"$(BOARD_BOOT_H)"' \
           -DZUZU_ELF_PATH='"$(TARGET)"'
LDFLAGS  = -nostdlib -Wl,-T,$(LINKER_SCRIPT) -Wl,-Map=$(MAP) $(LTO_FLAG)

# DEBUG/NDEBUG keep their standard C spelling rather than moving into
# autoconf.h; CONFIG_DEBUG_BUILD is what selects between them.
ifeq ($(CONFIG_DEBUG_BUILD),y)
    CFLAGS += -DDEBUG -DZUZU_BANNER_SHOW_ADDR -g
else
    CFLAGS += -DNDEBUG
endif
ifeq ($(CONFIG_UBSAN),y)
    CFLAGS += -fsanitize=undefined
endif
# Set only by the `analyze` target below, never directly: swaps -Werror for
# -fanalyzer so a flagged bug is reported rather than fatal. Done here rather
# than by handing a sub-make a rendered CFLAGS string, because CFLAGS carries
# -DBOARD_LAYOUT_H='"..."' -- nested quotes that do not survive being embedded
# in a second shell string.
ifneq ($(ANALYZE), 0)
    CFLAGS := $(filter-out -Werror,$(CFLAGS)) -fanalyzer
endif

KERNEL_LIBGCC = $(shell $(CC) $(CPUFLAGS) -print-libgcc-file-name)

# ---- kernel sources --------------------------------------------------------
# Declared by per-directory build.mk manifests (see collect-objs in
# scripts/Makefile.lib), not discovered on disk -- that is what lets a driver
# or subsystem be selected rather than merely present.
#
# common/ holds the sources both sides need (string, snprintf, cpio, zxf, ...):
# built here with kernel CFLAGS against klib/include, and again into the user
# libc against its own headers (Makefile.user). klib/ is the kernel's headers.
# lib/ is userspace-only.
# Only the selected board's directory is read, so unselected boards never
# contribute objects.
KERNEL_MANIFEST_DIRS = core drivers kernel common $(ARCH_DIR) $(BOARD_DIR) vendor/libfdt \
                       $(if $(and $(EXT),$(wildcard $(EXT)/drivers/build.mk)),$(EXT)/drivers)

# EXT sources are mapped to $(O)/ext/ so objects never land outside $(O),
# whatever EXT's path (it is usually ../).
OBJS := $(patsubst $(EXT)/%,ext/%,$(call collect-objs,$(KERNEL_MANIFEST_DIRS)))
OBJS := $(addprefix $(O)/,$(OBJS))
DEPS := $(OBJS:.o=.d)

# Vendored third-party source: its type/const-correctness is upstream's
# concern, so an upstream refresh stays a re-download rather than a
# warning-fixing merge. The second pair are zuzu TUs that include libfdt.h,
# whose inline helpers trip the same warnings; per-object overrides key off
# the object being compiled, not the headers it pulls in.
CFLAGS_NOVENDOR = $(filter-out -Wconversion -Wsign-conversion -Wcast-qual -Wcast-align,$(CFLAGS))
$(O)/vendor/libfdt/%.o: CFLAGS := $(CFLAGS_NOVENDOR)
$(O)/kernel/boot_info.o: CFLAGS := $(CFLAGS_NOVENDOR)
$(O)/kernel/dev/fdt_wrappers.o: CFLAGS := $(CFLAGS_NOVENDOR)

# ---- asm offsets ------------------------------------------------------------
# Struct offsets for assembly, computed by the C compiler: asm-offsets.c is
# compiled to assembly only (never linked) and its "->SYM value" markers are
# turned into #defines. LTO is filtered out because -flto makes -S emit
# bytecode instead of assembly.
ASM_OFFSETS = $(O)/include/generated/asm-offsets.h

$(O)/asm-offsets.s: $(ARCH_DIR)/asm-offsets.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(CC) $(filter-out $(LTO_FLAG),$(CFLAGS)) -S $< -o $@

$(ASM_OFFSETS): $(O)/asm-offsets.s
	@mkdir -p $(dir $@)
	@echo "  GEN     $@"
	@{ echo '#ifndef ASM_OFFSETS_H'; echo '#define ASM_OFFSETS_H'; \
	   sed -n 's/^.*->\([A-Za-z_][A-Za-z0-9_]*\) \(-\{0,1\}[0-9][0-9]*\).*$$/#define \1 \2/p' $<; \
	   echo '#endif'; } > $@.tmp && mv $@.tmp $@

-include $(O)/asm-offsets.d

# ---- compilation rules ------------------------------------------------------
$(O)/%.o: %.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(CC) $(CFLAGS) -c $< -o $@
	@$(call record-cmd,$(CC) $(CFLAGS) -c $< -o $@)

$(O)/%.o: %.S $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) $(ASM_OFFSETS)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@)

ifneq ($(EXT),)
$(O)/ext/%.o: $(EXT)/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(CC) $(CFLAGS) -c $< -o $@
	@$(call record-cmd,$(CC) $(CFLAGS) -c $< -o $@)

$(O)/ext/%.o: $(EXT)/%.S $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) $(ASM_OFFSETS)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@)
endif

# Two-pass link: pass 1 exists only to give symbol.py a symbol table to read,
# which pass 2 links in. Safe because ksymtab.c is pure data (no .text), so the
# addresses captured in pass 1 still hold in pass 2.
$(TARGET): $(OBJS) $(LINKER_SCRIPT)
	@mkdir -p $(dir $@)
	@echo "  LD      (pass1) $@"
	@$(LD) $(LDFLAGS) $(OBJS) $(KERNEL_LIBGCC) -o $@
	@echo "  PY      $(O)/ksymtab.c"
	@rm -f $(O)/ksymtab.c
	@python3 scripts/symbol.py --nm $(CROSS)nm $@ $(O)/ksymtab.c
	@echo "  CC      $(O)/ksymtab.o"
	@$(CC) $(CFLAGS) -c $(O)/ksymtab.c -o $(O)/ksymtab.o
	@echo "  LD      (final) $@"
	@$(LD) $(LDFLAGS) $(O)/ksymtab.o $(OBJS) $(KERNEL_LIBGCC) -o $@
	@if [ "$(CONFIG_DEBUG_BUILD)" != "y" ]; then \
		echo "  STRIP   $@"; \
		$(OBJCOPY) --strip-debug $@ $@; \
	fi

# ---- static analysis ------------------------------------------------------
# `make analyze` rebuilds the kernel from scratch with GCC's -fanalyzer
# symbolic-execution pass and captures the full output in $(O)/analyzer.log.
# -Werror is filtered out so analyzer diagnostics (which are noisier and
# more speculative than the normal warning set) never fail the build; this
# target is a report generator, not a gate. Kept separate from the real
# build because -fanalyzer roughly triples compile time. See the ANALYZE
# knob above CFLAGS for why this passes ANALYZE=1 rather than a rendered
# CFLAGS string.
.PHONY: analyze
analyze:
	@$(MAKE) clean
	@mkdir -p $(O)
	@$(MAKE) ANALYZE=1 kernel 2>&1 | tee $(O)/analyzer.log

# Fails if architecture code leaks into the neutral directories: inline asm,
# arch_impl/ or arch/$(ARCH)/ includes, coprocessor access. Device names are
# fine (drivers/ is where they belong); per-arch subdirectories such as
# klib/$(ARCH)/ are skipped.
HAL_NEUTRAL_DIRS = kernel core klib drivers abi/include common/include common/src
HAL_LEAK_RE      = __asm__|asm[[:space:]]+volatile|<arch_impl/|arch/$(ARCH)/|p15,|mrc |mcr

.PHONY: hal-check
hal-check:
	@hits=$$(grep -rnE '$(HAL_LEAK_RE)' $(HAL_NEUTRAL_DIRS) \
	    --include='*.c' --include='*.h' --include='*.S' --exclude-dir=$(ARCH)); \
	if [ -n "$$hits" ]; then \
	    echo "  HAL     arch code in neutral dirs:"; echo "$$hits"; exit 1; \
	fi; \
	echo "  HAL     clean"

# Fails on includes that cross the kernel/user boundary. The kernel sees abi/,
# common/, klib/ and its own trees; userspace sees abi/, common/ and lib/. abi/
# and common/ are seen by both, so they may name neither side's headers (the
# libc-shaped names they use, such as string.h, are provided by each side).
# The include paths themselves are checked too, so a stray -I cannot hide a leak.
SEP_KERNEL_DIRS = core drivers kernel klib arch bsp
SEP_USER_DIRS   = lib user
SEP_SHARED_DIRS = abi common
SEP_USER_NS     = \#include [<"](ztask|net|fs|dev|util|zgfx)/|\#include <zuzu/(zuzu|msg|service|shm_ring|pipe|stdio_core|stdio_redir|tty|sbrk|uptime)\.h>
SEP_LIBC_NS     = \#include <(lv_conf|malloc|stdio|ctype|math|inttypes|dirent|termios|syslog|newlib_compat)\.h>
SEP_KERNEL_NS   = \#include [<"](core|kernel|drivers|klib|generated|config|arch|arch_impl)/
SEP_SCAN        = grep -rnE --include='*.c' --include='*.h' --include='*.S'

.PHONY: sep-check
sep-check:
	@fail=0; \
	hits=$$($(SEP_SCAN) '$(SEP_USER_NS)|$(SEP_LIBC_NS)' $(SEP_KERNEL_DIRS)); \
	if [ -n "$$hits" ]; then echo "  SEP     kernel includes userspace headers:"; echo "$$hits"; fail=1; fi; \
	hits=$$($(SEP_SCAN) '$(SEP_KERNEL_NS)' $(SEP_USER_DIRS)); \
	if [ -n "$$hits" ]; then echo "  SEP     userspace includes kernel headers:"; echo "$$hits"; fail=1; fi; \
	hits=$$($(SEP_SCAN) '$(SEP_USER_NS)|$(SEP_KERNEL_NS)' $(SEP_SHARED_DIRS)); \
	if [ -n "$$hits" ]; then echo "  SEP     abi/ or common/ includes one side's headers:"; echo "$$hits"; fail=1; fi; \
	for f in $(filter -I%,$(INCLUDES)); do case "$$f" in -Ilib/*) \
	    echo "  SEP     kernel include path has $$f"; fail=1;; esac; done; \
	for f in $(filter -I%,$(USER_CFLAGS) $(NEWLIB_USER_CFLAGS)); do case "$$f" in -I.|-Iklib/*|-Iarch/*|-Ikernel*|-Icore*) \
	    echo "  SEP     user include path has $$f"; fail=1;; esac; done; \
	if printf '%s\n' $(USER_CFLAGS) $(NEWLIB_USER_CFLAGS) | grep -q autoconf.h; then \
	    echo "  SEP     user flags include the kernel's autoconf.h"; fail=1; fi; \
	[ $$fail -eq 0 ] && echo "  SEP     clean"; exit $$fail

# Strict documentation gate (see docs/Doxyfile, docs/doc-scope). doc-check
# holds every path listed in docs/doc-scope to the rules; doc-report shows what
# is left for one path without it being in scope yet.
DOC_SCOPE      = $(shell grep -vE '^[[:space:]]*(\#|$$)' docs/doc-scope 2>/dev/null)
DOC_GCC_ONLY   = -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer -MMD -MP -MD \
                 $(LTO_FLAG)
DOC_KFLAGS     = $(filter-out $(DOC_GCC_ONLY),$(CFLAGS))
DOC_UFLAGS     = -ffreestanding $(USER_INCLUDES) -include $(KCONFIG_AUTOCONF) -DBOARD_LAYOUT_H='"$(BOARD_LAYOUT_H)"'

.PHONY: doc-check doc-report
doc-check doc-report: $(KCONFIG_AUTOCONF)
	@mkdir -p $(O)
	$(file >$(O)/doc-kflags,$(DOC_KFLAGS))
	$(file >$(O)/doc-uflags,$(DOC_UFLAGS))
	@ARCH=$(ARCH) sh scripts/doc_check.sh $(O)/doc-kflags $(O)/doc-uflags \
	    $(if $(filter doc-report,$@),$(or $(DIR),$(error doc-report needs DIR=<path>)),$(DOC_SCOPE))

# Generated zuzu-docs pages (scripts/gen_docs.py) from the headers in docs/doc-publish.
DOC_PUBLIC = $(wildcard $(shell grep -vE '^[[:space:]]*(\#|$$)' docs/doc-publish))
DOCS_OUT  ?= ../zuzu-docs

.PHONY: docs-site
docs-site:
	@rm -rf docs/doxygen && mkdir -p docs/doxygen
	@{ cat docs/Doxyfile; echo 'WARN_AS_ERROR = NO'; } | \
	    ZUZU_DOC_INPUT="docs/groups.dox $(DOC_PUBLIC)" doxygen - >/dev/null
	@python3 scripts/gen_docs.py --xml docs/doxygen/xml --out $(DOCS_OUT) --clean

.PHONY: kernel dump
kernel: $(TARGET) links

dump: $(TARGET)
	@echo "  OBJDUMP $@"
	@$(OBJDUMP) -D $(TARGET) > $(O)/zuzu.dump

include scripts/Makefile.user
include scripts/Makefile.image
include scripts/Makefile.run

# Builds the kernel and every user program across all three flag tiers.
# `make kernel` is the kernel-only fast iteration loop.
.PHONY: all deploy clean distclean
all: $(TARGET) $(ALL_USER_ELFS) $(SD_LIB_ARCHIVES) $(INITRD) links

deploy: all sdimg-recreate run

.PHONY: help
help:
	@echo 'Usage: $(MAKE) [BOARD=<board>] <target>'
	@echo ''
	@echo 'Boards:        $(BOARDS)   (default: $(BOARD))'
	@echo ''
	@echo 'Build:'
	@echo '  all                 kernel + user programs + initrd (default)'
	@echo '  kernel              kernel ELF only'
	@echo '  img                 raw zuzu.img for real hardware'
	@echo '  clean               remove build/ and compile_commands.json'
	@echo '  distclean           also remove .baseline/ and .cache/'
	@echo ''
	@echo 'Run:'
	@echo '  run                 boot under QEMU (NET=user|bridged|pcap, GRAPHIC=1 for a window)'
	@echo '  debug               boot stopped, gdb on tcp::1234'
	@echo '  smoke               boot headless and check it came up'
	@echo '  smoke-all           smoke every board'
	@echo '  run-bridged         same as run NET=bridged (needs sudo)'
	@echo '  run-pcap            same as run NET=pcap (capture traffic to a pcap)'
	@echo ''
	@echo 'Configure (per board, in $(O)/.config):'
	@echo '  menuconfig          interactive configuration'
	@echo '  defconfig           reset to $(BOARD)'"'"'s defconfig'
	@echo '  olddefconfig        fill in new symbols non-interactively'
	@echo '  savedefconfig       save current config as the board default'
	@echo '  (single symbols: scripts/config --set CONFIG_X=Y, --enable, --get, --list)'
	@echo '  (CONFIG_* cannot be set on the command line -- edit the config)'
	@echo ''
	@echo 'Media:'
	@echo '  sdimg               build the SD card image'
	@echo '  sdimg-recreate      rebuild it from scratch'
	@echo '  bootfs              stage a FAT32 boot partition'
	@echo '  bootimg             wrap that into a partitioned image'
	@echo '  deploy              all + sdimg-recreate + run'
	@echo '  rpi4-firmware       download the Pi firmware into firmware/'
	@echo ''
	@echo 'Tools:'
	@echo '  compile_commands.json   clangd database'
	@echo '  dump                objdump -D to $(O)/zuzu.dump'
	@echo '  analyze             clean rebuild under -fanalyzer'
	@echo '  hal-check           fail if arch code leaks into kernel/ core/ klib/ drivers/'
	@echo '  sep-check           fail on includes that cross the kernel/user boundary'
	@echo '  doc-check           strict docs over docs/doc-scope (@file, doxygen, clang)'
	@echo '  doc-report DIR=p    the same checks for one path, not yet in scope'
	@echo '  docs-site           regenerate zuzu-docs pages into DOCS_OUT (../zuzu-docs)'
	@echo '  print-<VAR>         print a make variable, e.g. -s print-CFLAGS'

# ZUZUSD/ was the pre-$(O) SD staging dir; drop it so old checkouts tidy up.
clean:
	@rm -rf build compile_commands.json ZUZUSD
	@echo "  CLEAN   build compile_commands.json"

distclean: clean
	@rm -rf .baseline .cache
	@echo "  CLEAN   .baseline .cache"

-include $(DEPS) $(USER_DEPS)
