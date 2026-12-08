# Makefile.user - user programs: tier-1 (zcrt libc) and tier-2 (newlib).

# ---- user (tier-1, zuzu libc) flags ----------------------------------------
USER_LIBGCC = $(shell $(USER_CC) $(CPUFLAGS) $(ARCH_USER_FP) -print-libgcc-file-name)

# ---- include paths -------------------------------------------------------------
# A user object sees the ABI, the common headers, libzuzu, its libc, and the
# include dirs of the libraries it links (OBJ_LIB_INC, set per object below) --
# nothing of the kernel's. User code never sees the kernel's autoconf.h: the few
# symbols it reads come from USER_CONFIG_H.
USER_CONFIG_SYMS = CONFIG_ZUZU_BENCH CONFIG_LOG_LEVEL
USER_CONFIG_H    = $(O)/user/include/zuzuos/config.h

lib-inc = $(foreach l,$(1),$(if $(filter lvgl,$(l)),-Ilib/liblvgl/include -Ivendor/lvgl,-Ilib/lib$(l)/include))

USER_BASE_INCLUDES = $(ABI_INCLUDES) $(COMMON_INCLUDES) $(EXT_INCLUDES)
ZLIBC_INCLUDES     = $(USER_BASE_INCLUDES) $(call lib-inc,zuzu c)
OBJ_LIB_INC        =

USER_CFLAGS  = -ffreestanding -nostdlib -O$(CONFIG_USER_CC_OPT_LEVEL) -Wall -Wextra -Wshadow \
               $(CPUFLAGS) $(ZLIBC_INCLUDES) $(OBJ_LIB_INC) -MMD -MP -g $(ARCH_USER_FP) \
               -include $(USER_CONFIG_H)
USER_LDFLAGS = -nostdlib -Wl,-T,user/user.ld

ifeq ($(CONFIG_DEBUG_BUILD),y)
    USER_CFLAGS += -DDEBUG
else
    USER_CFLAGS += -DNDEBUG
endif

# ---- tier-2 (newlib) flags --------------------------------------------------
NEWLIB_INC = build/newlib-include

NEWLIB_INCLUDES = -I$(NEWLIB_INC) $(USER_BASE_INCLUDES) $(call lib-inc,zuzu posix)

NEWLIB_USER_CFLAGS = -O$(CONFIG_USER_CC_OPT_LEVEL) -Wall -Wextra $(ARCH_USER_ISA) \
                     $(CPUFLAGS) $(NEWLIB_INCLUDES) $(OBJ_LIB_INC) \
                     -MD -MP -g $(ARCH_USER_FP) \
                     -include $(USER_CONFIG_H)

NEWLIB_USER_CFLAGS_C = $(NEWLIB_USER_CFLAGS) \
                        -include lib/libposix/include/newlib_compat.h -DSSIZE_MAX=0x7fffffff

NEWLIB_USER_LDFLAGS = -nostartfiles -Wl,-T,user/user.ld \
                      $(ARCH_USER_ISA) $(CPUFLAGS) $(ARCH_USER_FP)

# Fails only when a tier-2 recipe actually runs, so kernel/tier-1-only
# builds on a machine without a newlib toolchain are unaffected.
define check-newlib-toolchain
	@if [ -z "$(NEWLIB_CROSS)" ]; then \
		echo "  ERROR   no newlib-capable $(or $(ARCH_NEWLIB_TRIPLE),$(ARCH))-gcc found for tier-2 build."; \
		echo "          install one (e.g. Arm GNU Toolchain) or set NEWLIB_CROSS=/path/to/$(or $(ARCH_NEWLIB_TRIPLE),<triple>)-"; \
		exit 1; \
	fi
endef

# ---- user programs ----------------------------------------------------------
# A program is any user/<group>/<prog>/ with a build.mk declaring:
#   prog-y    := <name>        ELF/initrd name (defaults to the directory name)
#   prog-tier := zcrt|newlib   which libc it links against
#   prog-libs := <name> ...    libraries it uses: ztask net fs dev util, and
#                              lvgl (zcrt tier). libc and libzuzu are implied.
#                              EXT programs that declare none get every zuzu library.
# or, for a static archive:
#   lib-y     := <name>
#
# <group> is organisational only. What gets packaged where is the board's
# call, not the directory's -- see BOOT_PROGS/SD_PROGS below.
USER_PROG_DIRS := $(patsubst %/build.mk,%,$(wildcard user/*/*/build.mk) \
                  $(if $(EXT),$(wildcard $(EXT)/user/*/*/build.mk)))

define read-prog
prog-y :=
prog-tier :=
prog-libs :=
lib-y :=
include $(1)/build.mk
ifneq ($$(lib-y),)
LIB_PROGS += $$(lib-y)
USER_DIR_$$(lib-y) := $(1)
else
_prog := $$(if $$(prog-y),$$(prog-y),$$(notdir $(1)))
USER_PROGS += $$(_prog)
USER_DIR_$$(_prog) := $(1)
USER_TIER_$$(_prog) := $$(if $$(prog-tier),$$(prog-tier),zcrt)
USER_LIBS_$$(_prog) := $$(or $$(prog-libs),$$(if $$(filter $(EXT)/%,$(1)),$$(ZUZU_LIBS)))
endif
endef

USER_PROGS :=
LIB_PROGS  :=
$(foreach d,$(USER_PROG_DIRS),$(eval $(call read-prog,$(d))))

NEWLIB_PROGS := $(foreach p,$(USER_PROGS),$(if $(filter newlib,$(USER_TIER_$(p))),$(p)))
ZCRT_PROGS   := $(filter-out $(NEWLIB_PROGS),$(USER_PROGS))

# ---- packaging is per board --------------------------------------------------
# The board's boot.manifest doubles as the initrd packing list and the runtime
# spawn list; sd.manifest lists what goes on the SD card. A program appears
# because a board asked for it, not because of where its source lives.
# CONSOLE=serial boots a board's boot.serial.manifest instead (UART shell, no display stack);
# `make smoke` selects it by default where the board has one, since the smoke test reads the UART.
ifneq ($(filter smoke smoke-all,$(MAKECMDGOALS)),)
CONSOLE ?= $(if $(wildcard $(BOARD_DIR)/boot.serial.manifest),serial)
endif
CONSOLE ?=
BOOT_MANIFEST := $(BOARD_DIR)/boot$(if $(CONSOLE),.$(CONSOLE)).manifest
$(if $(wildcard $(BOOT_MANIFEST)),,$(error $(BOOT_MANIFEST) not found: BOARD=$(BOARD) has no CONSOLE=$(CONSOLE) variant))
SD_MANIFEST   := $(BOARD_DIR)/sd.manifest
# Optional: services rootsvc spawns from the SD card after fsd is up. Staged
# as /etc/services.manifest, programs into /sbin.
SVC_MANIFEST  := $(wildcard $(BOARD_DIR)/services.manifest)

# First |-field of each non-comment, non-blank line, basename only:
# "bin/zzsh|tty:late|/env/zzsh" -> zzsh
manifest-progs = $(sort $(notdir $(shell awk -F'|' \
  '/^[[:space:]]*#/ || /^[[:space:]]*$$/ { next } \
   { gsub(/[[:space:]]/, "", $$1); if ($$1 != "") print $$1 }' $(1) 2>/dev/null)))

BOOT_PROGS := $(call manifest-progs,$(BOOT_MANIFEST))
SD_PROGS   := $(call manifest-progs,$(SD_MANIFEST))
SVC_PROGS  := $(if $(SVC_MANIFEST),$(call manifest-progs,$(SVC_MANIFEST)))

$(foreach p,$(BOOT_PROGS) $(SD_PROGS) $(SVC_PROGS),$(if $(USER_DIR_$(p)),,\
  $(error $(p) is listed in a manifest for BOARD=$(BOARD) but no \
    user/*/$(p)/build.mk declares it)))

$(foreach p,$(USER_PROGS) $(LIB_PROGS),\
  $(eval USER_$(p)_SRCS := $(shell find $(USER_DIR_$(p)) -name '*.c')))
$(foreach p,$(USER_PROGS) $(LIB_PROGS),\
  $(eval USER_$(p)_OBJS := $(patsubst user/%.c,$(O)/user/%.o,\
    $(if $(EXT),$(patsubst $(EXT)/user/%.c,$(O)/user/ext/%.o,$(USER_$(p)_SRCS)),\
      $(USER_$(p)_SRCS)))))

$(foreach p,$(USER_PROGS),$(if $(USER_$(p)_OBJS),\
  $(eval $(USER_$(p)_OBJS): OBJ_LIB_INC = $$(call lib-inc,$$(call lib-closure,$(USER_LIBS_$(p)))))))

BOARD_PROGS   := $(sort $(BOOT_PROGS) $(SD_PROGS) $(SVC_PROGS))
USER_APP_OBJS := $(foreach p,$(BOARD_PROGS),$(USER_$(p)_OBJS))
LIB_PROG_OBJS := $(foreach p,$(LIB_PROGS),$(USER_$(p)_OBJS))

# ---- libraries ----------------------------------------------------------------
# One archive per lib/lib<name>/. libzuzu and libc are under every zlibc program;
# libzuzu and libposix are under every newlib one. The zuzu libraries (ZUZU_LIBS)
# are built once per libc, so an archive is always compiled against the libc
# headers of the programs that link it. A program lists the zuzu libraries it
# uses in prog-libs; LIB_DEPS_<name> pulls in what those need in turn.
ZUZU_LIBS := ztask net fs dev util
LIB_DEPS_util  := dev
LIB_DEPS_lvgl  := ztask
LIB_DEPS_posix := fs util

lib-closure = $(sort $(1) $(foreach l,$(1),$(call lib-closure,$(LIB_DEPS_$(l)))))

LIB_SRCS_zuzu  := $(wildcard lib/libzuzu/src/*.c)
LIB_SRCS_c     := $(wildcard lib/libc/src/*.c) $(wildcard common/src/*.c) \
                  $(wildcard common/arch/$(ARCH)/src/*.S)
LIB_SRCS_posix := $(wildcard lib/libposix/src/*.c)
$(foreach l,$(ZUZU_LIBS),$(eval LIB_SRCS_$(l) := $(shell find lib/lib$(l)/src -name '*.c' 2>/dev/null)))

# spawn.c loads ZXF images through the zlibc allocator and is not built for newlib.
LIB_FILTER_newlib := lib/libutil/src/spawn.c

ZLIBC_LIBS  := zuzu c $(ZUZU_LIBS)
NEWLIB_LIBS := zuzu posix $(ZUZU_LIBS)

lib-archive = $(O)/user/$(1)/lib$(2).a
lib-objs    = $(patsubst %,$(O)/user/$(1)/%.o,$(basename $(filter-out $(LIB_FILTER_$(1)),$(LIB_SRCS_$(2)))))

define LIB_ARCHIVE
$(call lib-archive,$(1),$(2)): $(call lib-objs,$(1),$(2))
	@mkdir -p $$(dir $$@)
	@echo "  AR      $$@"
	@rm -f $$@
	@$(USER_AR) rcs $$@ $$^
endef
$(foreach l,$(ZLIBC_LIBS),$(eval $(call LIB_ARCHIVE,zlibc,$(l))))
$(foreach l,$(NEWLIB_LIBS),$(eval $(call LIB_ARCHIVE,newlib,$(l))))

$(foreach v,zlibc newlib,$(foreach l,$(if $(filter zlibc,$(v)),$(ZLIBC_LIBS),$(NEWLIB_LIBS)),\
  $(eval $(call lib-objs,$(v),$(l)): OBJ_LIB_INC := $(call lib-inc,$(call lib-closure,$(l))))))

ZLIBC_LIB_OBJS  := $(foreach l,$(ZLIBC_LIBS),$(call lib-objs,zlibc,$(l)))
NEWLIB_LIB_OBJS := $(foreach l,$(NEWLIB_LIBS),$(call lib-objs,newlib,$(l)))

ZCRT_ARCHIVE = $(call lib-archive,zlibc,c)

# Libraries an on-device compiler links against, and the headers it sees.
SYSROOT_LIB_ARCHIVES := $(foreach l,$(ZLIBC_LIBS),$(call lib-archive,zlibc,$(l)))
SYSROOT_INCLUDE_DIRS := abi/include abi/arch/$(ARCH)/include common/include \
                        common/arch/$(ARCH)/include \
                        $(foreach l,$(ZLIBC_LIBS),lib/lib$(l)/include)

CRT0_SRC              = lib/libzuzu/src/arch/$(ARCH)/crt0.S
USER_CRT0             = $(O)/user/crt0.o
NEWLIB_CRT0           = $(O)/user/crt0-newlib.o
BOOT_PROG_PACKED_ELFS = $(BOOT_PROGS:%=$(O)/user/%.stripped.elf)
SD_PROG_PACKED_ELFS   = $(SD_PROGS:%=$(O)/user/%.stripped.elf)
SD_LIBS               = $(LIB_PROGS)
SD_LIB_ARCHIVES       = $(SD_LIBS:%=$(O)/user/lib/%.a)

ALL_USER_ELFS = $(BOARD_PROGS:%=$(O)/user/%.elf)

# The user config header: the kernel config's values for USER_CONFIG_SYMS only.
# Rewritten only when its content changes, so a kernel-only config edit does not
# rebuild userspace.
.PHONY: user-config-check
$(USER_CONFIG_H): user-config-check $(KCONFIG_AUTOCONF_MK)
	@mkdir -p $(dir $@)
	@printf '%s\n' '/* Generated from the kernel config; do not edit. */' \
	    $(foreach v,$(USER_CONFIG_SYMS),$(if $($(v)),'#define $(v) $(if $(filter y,$($(v))),1,$($(v)))')) \
	    > $@.tmp
	@cmp -s $@.tmp $@ 2>/dev/null && rm -f $@.tmp || mv $@.tmp $@

USER_DEPS = $(USER_CRT0:.o=.d) $(NEWLIB_CRT0:.o=.d) $(USER_APP_OBJS:.o=.d) \
            $(LIB_PROG_OBJS:.o=.d) $(ZLIBC_LIB_OBJS:.o=.d) $(NEWLIB_LIB_OBJS:.o=.d) \
            $(LVGL_OBJS:.o=.d)

.SECONDARY: $(USER_APP_OBJS) $(LIB_PROG_OBJS) $(ZLIBC_LIB_OBJS) $(NEWLIB_LIB_OBJS)

# ---- compilation rules ------------------------------------------------------
# This newlib build's own <dirent.h> hard #errors on this target (no host
# directory backend), so shadow it with our own (see lib/libposix/src/dirent.c).
$(NEWLIB_INC)/dirent.h:
	@mkdir -p $(NEWLIB_INC)
	@ln -sfn ../../lib/libposix/include/dirent.h $(NEWLIB_INC)/dirent.h

$(NEWLIB_INC)/termios.h:
	@mkdir -p $(NEWLIB_INC)
	@ln -sfn ../../lib/libposix/include/termios.h $(NEWLIB_INC)/termios.h

$(NEWLIB_INC)/syslog.h:
	@mkdir -p $(NEWLIB_INC)
	@ln -sfn ../../lib/libposix/include/syslog.h $(NEWLIB_INC)/syslog.h

NEWLIB_INC_STAMPS = $(NEWLIB_INC)/dirent.h $(NEWLIB_INC)/termios.h \
                    $(NEWLIB_INC)/syslog.h

$(O)/user/newlib_apps/%.o: user/newlib_apps/%.c $(FLAGS_STAMP) $(USER_CONFIG_H) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

ifneq ($(EXT),)
$(O)/user/ext/newlib_apps/%.o: $(EXT)/user/newlib_apps/%.c $(FLAGS_STAMP) $(USER_CONFIG_H) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

$(O)/user/ext/%.o: $(EXT)/user/%.c $(FLAGS_STAMP) $(USER_CONFIG_H)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)
endif

$(O)/user/%.o: user/%.c $(FLAGS_STAMP) $(USER_CONFIG_H)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)

$(O)/user/newlib/%.o: %.c $(FLAGS_STAMP) $(USER_CONFIG_H) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

$(O)/user/zlibc/%.o: %.c $(FLAGS_STAMP) $(USER_CONFIG_H)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)

$(O)/user/zlibc/%.o: %.S $(FLAGS_STAMP) $(USER_CONFIG_H)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@)

$(USER_CRT0): $(CRT0_SRC) $(USER_CONFIG_H)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@)

$(NEWLIB_CRT0): $(CRT0_SRC) $(USER_CONFIG_H)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  AS[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS) -DZUZU_NEWLIB -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS) -DZUZU_NEWLIB -x assembler-with-cpp -c $< -o $@)

# ---- LVGL (vendor/lvgl) -------------------------------------------------------
# Built on demand: only programs that list `lvgl` in prog-libs depend on the
# archive. lv_conf.h and the OS glue are ours, in lib/liblvgl/.
LVGL_DIR     := vendor/lvgl
LVGL_SRCS    := $(shell find $(LVGL_DIR)/src -name '*.c' \
                  -not -path '$(LVGL_DIR)/src/drivers/*' \
                  -not -path '$(LVGL_DIR)/src/libs/*' 2>/dev/null) \
                lib/liblvgl/src/lv_os_zuzu.c
LVGL_OBJS    := $(patsubst %.c,$(O)/user/lvgl/%.o,$(LVGL_SRCS))
LVGL_CFLAGS   = $(filter-out -Wall -Wextra -Wshadow,$(USER_CFLAGS)) -w \
                -I$(LVGL_DIR) -I$(LVGL_DIR)/src/osal -DLV_CONF_PATH='"lv_conf.h"'
LVGL_ARCHIVE := $(O)/user/liblvgl.a

$(LVGL_OBJS): OBJ_LIB_INC := $(call lib-inc,$(call lib-closure,lvgl))

$(LVGL_OBJS): $(O)/user/lvgl/%.o: %.c $(FLAGS_STAMP) $(USER_CONFIG_H) lib/liblvgl/include/lv_conf.h
	@test -d $(LVGL_DIR)/src || { echo "  ERROR   $(LVGL_DIR) is empty: git submodule update --init $(LVGL_DIR)"; exit 1; }
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(LVGL_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(LVGL_CFLAGS) -c $< -o $@)

$(LVGL_ARCHIVE): $(LVGL_OBJS)
	@mkdir -p $(dir $@)
	@echo "  AR      $@"
	@rm -f $@
	@$(USER_AR) rcs $@ $(LVGL_OBJS)

LIB_ARCHIVE_zlibc_lvgl := $(LVGL_ARCHIVE)

# ---- user program link rules ------------------------------------------------
# zlibc: the program's libraries (and their dependencies), then libc and libzuzu.
# newlib: the same zuzu libraries, all of libposix (whole-archive, as its
# syscall stubs were linked as objects before), then newlib's own libc. Each
# set is one link group, since libc and the libraries below it call each other.
lib-path = $(or $(LIB_ARCHIVE_$(1)_$(2)),$(call lib-archive,$(1),$(2)))
zlibc-prog-archives  = $(foreach l,$(call lib-closure,$(USER_LIBS_$(1))) c zuzu,$(call lib-path,zlibc,$(l)))
newlib-prog-archives = $(foreach l,$(filter-out posix,$(call lib-closure,$(USER_LIBS_$(1)) posix)) zuzu,$(call lib-path,newlib,$(l)))

define LINK_USER_PROG
$(O)/user/$(1).elf: $$(USER_$(1)_OBJS) $(USER_CRT0) $(call zlibc-prog-archives,$(1)) user/user.ld
	@mkdir -p $$(dir $$@)
	@echo "  LD      $$@"
	@$(USER_LD) $(USER_LDFLAGS) $(USER_CRT0) $$(USER_$(1)_OBJS) -Wl,--start-group $(call zlibc-prog-archives,$(1)) -Wl,--end-group $(USER_LIBGCC) -o $$@
endef

$(foreach p,$(filter $(ZCRT_PROGS),$(BOARD_PROGS)),$(eval $(call LINK_USER_PROG,$(p))))

define LINK_NEWLIB_PROG
$(O)/user/$(1).elf: $$(USER_$(1)_OBJS) $(NEWLIB_CRT0) $(call lib-archive,newlib,posix) $(call newlib-prog-archives,$(1)) user/user.ld
	$$(call check-newlib-toolchain)
	@mkdir -p $$(dir $$@)
	@echo "  LD[nl]  $$@"
	@$(NEWLIB_LD) $(NEWLIB_USER_LDFLAGS) $(NEWLIB_CRT0) $$(USER_$(1)_OBJS) -Wl,--whole-archive $(call lib-archive,newlib,posix) -Wl,--no-whole-archive -Wl,--start-group $(call newlib-prog-archives,$(1)) -lc -Wl,--end-group -o $$@
endef

$(foreach p,$(filter $(NEWLIB_PROGS),$(BOARD_PROGS)),$(eval $(call LINK_NEWLIB_PROG,$(p))))

define LINK_USER_LIB
$(O)/user/lib/$(1).a: $$(USER_$(1)_OBJS)
	@mkdir -p $$(dir $$@)
	@echo "  AR      $$@"
	@rm -f $$@
	@$(USER_AR) rcs $$@ $$(USER_$(1)_OBJS)
endef

$(foreach p,$(LIB_PROGS),$(eval $(call LINK_USER_LIB,$(p))))

$(O)/user/%.stripped.elf: $(O)/user/%.elf
	@echo "  STRIP   $@"
	@$(USER_OBJCOPY) --strip-debug $< $@

# ---- ZXF conversion ----------------------------------------------------------
ZXF_PROGS = $(BOOT_PROGS)
ZXF_PROG_FILES = $(ZXF_PROGS:%=$(O)/user/%.zxf)

$(O)/user/%.zxf: $(O)/user/%.stripped.elf scripts/elf2zxf.py
	$(call check-tool,python3,install Python 3.)
	@echo "  ZXF     $@"
	@python3 scripts/elf2zxf.py $< -o $@ > /dev/null
