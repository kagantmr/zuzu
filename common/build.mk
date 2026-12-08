obj-y += src/bsearch.o
obj-y += src/cpio.o
obj-y += src/mem.o
obj-y += src/snprintf.o
obj-y += src/string.o
obj-y += src/zxf.o

subdir-y += $(if $(wildcard common/arch/$(ARCH)/src/build.mk),arch/$(ARCH)/src)
