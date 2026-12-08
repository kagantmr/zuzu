# Makefile.user - user programs: tier-1 (zcrt libc) and tier-2 (newlib).

# ---- user (tier-1, zuzu libc) flags ----------------------------------------
USER_LIBGCC = $(shell $(USER_CC) $(CPUFLAGS) $(ARCH_USER_FP) -print-libgcc-file-name)

USER_CFLAGS  = -ffreestanding -nostdlib -O$(CONFIG_USER_CC_OPT_LEVEL) -Wall -Wextra -Wshadow \
               $(CPUFLAGS) $(INCLUDES) -MMD -MP -g $(ARCH_USER_FP) \
               -include $(KCONFIG_AUTOCONF)
USER_LDFLAGS = -nostdlib -Wl,-T,user/user.ld

ifeq ($(CONFIG_DEBUG_BUILD),y)
    USER_CFLAGS += -DDEBUG
else
    USER_CFLAGS += -DNDEBUG
endif

# ---- tier-2 (newlib) flags --------------------------------------------------
NEWLIB_INC = build/newlib-include

NEWLIB_USER_CFLAGS = -O$(CONFIG_USER_CC_OPT_LEVEL) -Wall -Wextra $(ARCH_USER_ISA) \
                     $(CPUFLAGS) -I. -I$(NEWLIB_INC) $(ABI_INCLUDES) $(COMMON_INCLUDES) \
                     -Iarch/include -Iarch/$(ARCH)/include \
                     $(foreach l,libzuzu libztask libnet libfs libdev libutil libposix,-Ilib/$(l)/include) \
                     -idirafter lib/libc/include \
                     -MD -MP -g $(ARCH_USER_FP) \
                     -include $(KCONFIG_AUTOCONF)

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
#   prog-libs := <name> ...    third-party archives to link (zcrt tier): lvgl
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
USER_LIBS_$$(_prog) := $$(prog-libs)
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

BOARD_PROGS   := $(sort $(BOOT_PROGS) $(SD_PROGS) $(SVC_PROGS))
USER_APP_OBJS := $(foreach p,$(BOARD_PROGS),$(USER_$(p)_OBJS))
LIB_PROG_OBJS := $(foreach p,$(LIB_PROGS),$(USER_$(p)_OBJS))

ZCRT_LIB_DIRS := lib/libzuzu lib/libc lib/libztask lib/libnet lib/libfs lib/libdev lib/libutil
ZCRT_CSRCS := $(wildcard klib/*.c) $(wildcard klib/$(ARCH)/*.c) $(wildcard common/src/*.c) \
              $(shell find $(addsuffix /src,$(ZCRT_LIB_DIRS)) -name '*.c')
ZCRT_SSRCS := $(wildcard klib/$(ARCH)/*.S)
ZCRT_SRCS  := $(ZCRT_CSRCS) $(ZCRT_SSRCS)
ZCRT_OBJS  := $(patsubst %.c,$(O)/user/zcrt/%.o,$(ZCRT_CSRCS)) \
              $(patsubst %.S,$(O)/user/zcrt/%.o,$(ZCRT_SSRCS))

ZCRT_ARCHIVE = $(O)/user/libc.a

# Headers an on-device compiler sees: the ABI, common headers and every zlibc library.
SYSROOT_INCLUDE_DIRS := abi/include abi/arch/$(ARCH)/include common/include \
                        common/arch/$(ARCH)/include $(addsuffix /include,$(ZCRT_LIB_DIRS))
$(ZCRT_ARCHIVE): $(ZCRT_OBJS)
	@mkdir -p $(dir $@)
	@echo "  AR      $@"
	@rm -f $@
	@$(USER_AR) rcs $@ $(ZCRT_OBJS)

NEWLIB_ZCRT_SRCS := $(filter-out lib/libutil/src/spawn.c,$(shell find lib/libztask/src lib/libnet/src lib/libfs/src lib/libutil/src -name '*.c')) \
                     lib/libzuzu/src/service.c lib/libzuzu/src/shm_ring.c lib/libzuzu/src/sbrk.c
NEWLIB_ZCRT_OBJS := $(patsubst %.c,$(O)/user/zcrt/%.o,$(NEWLIB_ZCRT_SRCS))
NEWLIB_STUB_SRCS := $(wildcard lib/libposix/src/*.c)
NEWLIB_STUB_OBJS := $(patsubst lib/%.c,$(O)/lib/%.o,$(NEWLIB_STUB_SRCS))

CRT0_SRC              = lib/libzuzu/src/arch/$(ARCH)/crt0.S
USER_CRT0             = $(O)/user/crt0.o
NEWLIB_CRT0           = $(O)/user/crt0-newlib.o
BOOT_PROG_PACKED_ELFS = $(BOOT_PROGS:%=$(O)/user/%.stripped.elf)
SD_PROG_PACKED_ELFS   = $(SD_PROGS:%=$(O)/user/%.stripped.elf)
SD_LIBS               = $(LIB_PROGS)
SD_LIB_ARCHIVES       = $(SD_LIBS:%=$(O)/user/lib/%.a)

ALL_USER_ELFS = $(BOARD_PROGS:%=$(O)/user/%.elf)

USER_DEPS = $(USER_CRT0:.o=.d) $(NEWLIB_CRT0:.o=.d) $(USER_APP_OBJS:.o=.d) \
            $(LIB_PROG_OBJS:.o=.d) $(ZCRT_OBJS:.o=.d) $(NEWLIB_STUB_OBJS:.o=.d) \
            $(LVGL_OBJS:.o=.d)

.SECONDARY: $(USER_APP_OBJS) $(LIB_PROG_OBJS) $(ZCRT_OBJS)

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

$(O)/user/newlib_apps/%.o: user/newlib_apps/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

ifneq ($(EXT),)
$(O)/user/ext/newlib_apps/%.o: $(EXT)/user/newlib_apps/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

$(O)/user/ext/%.o: $(EXT)/user/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)
endif

$(O)/lib/libposix/src/%.o: lib/libposix/src/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) $(NEWLIB_INC_STAMPS)
	$(call check-newlib-toolchain)
	@mkdir -p $(dir $@)
	@echo "  CC[nl]  $<"
	@$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@
	@$(call record-cmd,$(NEWLIB_CC) $(NEWLIB_USER_CFLAGS_C) -c $< -o $@)

$(O)/user/%.o: user/%.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)

$(O)/user/zcrt/%.o: %.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  CC      $<"
	@$(USER_CC) $(USER_CFLAGS) -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -c $< -o $@)

$(O)/user/zcrt/%.o: %.S $(FLAGS_STAMP) $(KCONFIG_AUTOCONF)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@)

$(USER_CRT0): $(CRT0_SRC)
	@mkdir -p $(dir $@)
	@echo "  AS      $<"
	@$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@
	@$(call record-cmd,$(USER_CC) $(USER_CFLAGS) -x assembler-with-cpp -c $< -o $@)

$(NEWLIB_CRT0): $(CRT0_SRC)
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
LVGL_CFLAGS  := $(filter-out -Wall -Wextra -Wshadow,$(USER_CFLAGS)) -w \
                -I$(LVGL_DIR) -I$(LVGL_DIR)/src/osal -DLV_CONF_PATH='"lv_conf.h"'
LVGL_ARCHIVE := $(O)/user/liblvgl.a

$(LVGL_OBJS): $(O)/user/lvgl/%.o: %.c $(FLAGS_STAMP) $(KCONFIG_AUTOCONF) lib/liblvgl/include/lv_conf.h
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

USER_LIB_ARCHIVE_lvgl := $(LVGL_ARCHIVE)

# ---- user program link rules ------------------------------------------------
define LINK_USER_PROG
$(O)/user/$(1).elf: $$(USER_$(1)_OBJS) $(USER_CRT0) $$(foreach l,$$(USER_LIBS_$(1)),$$(USER_LIB_ARCHIVE_$$(l))) $(ZCRT_ARCHIVE) user/user.ld
	@mkdir -p $$(dir $$@)
	@echo "  LD      $$@"
	@$(USER_LD) $(USER_LDFLAGS) $(USER_CRT0) $$(USER_$(1)_OBJS) $$(foreach l,$$(USER_LIBS_$(1)),$$(USER_LIB_ARCHIVE_$$(l))) $(ZCRT_ARCHIVE) $(USER_LIBGCC) -o $$@
endef

$(foreach p,$(filter $(ZCRT_PROGS),$(BOARD_PROGS)),$(eval $(call LINK_USER_PROG,$(p))))

define LINK_NEWLIB_PROG
$(O)/user/$(1).elf: $$(USER_$(1)_OBJS) $(NEWLIB_CRT0) $(NEWLIB_STUB_OBJS) $(NEWLIB_ZCRT_OBJS) user/user.ld
	$$(call check-newlib-toolchain)
	@mkdir -p $$(dir $$@)
	@echo "  LD[nl]  $$@"
	@$(NEWLIB_LD) $(NEWLIB_USER_LDFLAGS) $(NEWLIB_CRT0) $$(USER_$(1)_OBJS) $(NEWLIB_STUB_OBJS) $(NEWLIB_ZCRT_OBJS) -o $$@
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
