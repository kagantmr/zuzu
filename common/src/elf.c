/**
 * @file elf.c
 * @brief ELF32 header validation and program header access.
 */

#include <elf.h>
#include <zuzu/arch/abi.h>
#include <string.h>

uint32_t ElfValidate(const void *data, size_t size)
{
    if (ARCH_ELF_MACHINE != ELF_MACHINE_ARM || size < sizeof(Elf32_Ehdr))
        return 0;
    const Elf32_Ehdr *ehdr = (const Elf32_Ehdr *)data;
    if (memcmp(ehdr->e_ident, ELF_MAGIC, 4) != 0 || ehdr->e_ident[4] != ELF_CLASS_32 ||
        ehdr->e_ident[5] != ELF_DATA_LITTLE || ehdr->e_machine != ELF_MACHINE_ARM ||
        ehdr->e_type != ET_EXEC) {
        return 0;
    }
    if (ehdr->e_phentsize != sizeof(Elf32_Phdr)) {
        return 0;
    }
    uint64_t ph_end = ehdr->e_phoff + ((uint64_t)ehdr->e_phnum * ehdr->e_phentsize);
    if (ph_end > size)
        return 0;
    return ehdr->e_entry;
}

int ElfPhdrCount(const void *data)
{
    const Elf32_Ehdr *ehdr = data;
    return ehdr->e_phnum;
}

const Elf32_Phdr *ElfPhdrGet(const void *data, int index)
{
    const Elf32_Ehdr *ehdr = data;
    return (const Elf32_Phdr *)(const void *)((const uint8_t *)data + ehdr->e_phoff) + index;
}
