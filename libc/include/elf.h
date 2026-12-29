#ifndef _ELF_H
#define _ELF_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
typedef uint32_t Elf32_Addr;
typedef uint32_t Elf32_Off;
typedef uint16_t Elf32_Half;
typedef uint32_t Elf32_Word;
typedef int32_t Elf32_Sword;
typedef uint32_t Elf32_Xword;
typedef int32_t Elf32_Sxword;
typedef struct {
    Elf32_Word st_name;
    Elf32_Word st_value;
    Elf32_Word st_size;
    unsigned char st_info;
    unsigned char st_other;
    Elf32_Half st_shndx;
} Elf32_Sym;
typedef struct {
    unsigned char e_ident[16];
    Elf32_Half e_type; Elf32_Half e_machine;
    Elf32_Word e_version; Elf32_Addr e_entry;
    Elf32_Off e_phoff; Elf32_Off e_shoff;
    Elf32_Word e_flags; Elf32_Half e_ehsize;
    Elf32_Half e_phentsize; Elf32_Half e_phnum;
    Elf32_Half e_shentsize; Elf32_Half e_shnum;
    Elf32_Half e_shstrndx;
} Elf32_Ehdr;
typedef uint64_t Elf64_Addr;
typedef uint64_t Elf64_Off;
typedef uint16_t Elf64_Half;
typedef uint32_t Elf64_Word;
typedef int32_t Elf64_Sword;
typedef uint64_t Elf64_Xword;
typedef int64_t Elf64_Sxword;

#define STT_NOTYPE 0
#define STT_OBJECT 1
#define STT_FUNC   2
#define STT_SECTION 3
#define STT_FILE   4
#define STT_COMMON 5
#define STT_TLS    6
#define STT_GNU_IFUNC 10
#define STT_LOPROC 13
#define STT_HIPROC 15
#define STB_LOCAL  0
#define STB_GLOBAL 1
#define STB_WEAK   2
#define STB_LOPROC 13
#define STB_HIPROC 15
#define STV_DEFAULT 0
#define STV_PROTECTED 3
#define SHF_WRITE   0x1
#define SHF_ALLOC   0x2
#define SHF_EXECINSTR 0x4
#define SHF_MERGE  0x10
#define SHF_STRINGS 0x20
#define SHF_XLINK  0x40
#define SHF_INFO_LINK 0x80
#define SHF_EXCLUDE 0x200
#define SHF_INIT   0x2000
#define SHF_LAST   0x4000
#define SHN_UNDEF 0
#define SHN_ABS   0xfff1
#define SHN_EXTABS 0xfff1
#define SHN_COMMON 0xfff2
#define SHN_XINDEX 0xffff
#define SHT_NULL 0
#define SHT_PROGBITS 1
#define SHT_SYMTAB 2
#define SHT_STRTAB 3
#define SHT_RELA 4
#define SHT_HASH 5
#define SHT_DYNAMIC 6
#define SHT_DYNSYM 11
#define SHT_REL 9
#define SHT_SHNDX 18
#define ET_NONE 0
#define ET_REL 1
#define ET_EXEC 2
#define ET_DYN 3
#define ET_CORE 4
#define EM_RISCV 243
#define PT_NULL 0
#define PT_LOAD 1
#define PT_DYNAMIC 2
#define PT_PHDR 3
#define PT_NOTE 4
#define PF_X 1
#define PF_W 2
#define PF_R 4
#define PF_MASKPROC 0x0f000000

#define ELF32_ST_TYPE(info)   ((info) & 0xf)
#define ELF32_ST_BIND(info)   ((info) >> 4)
#define ELF32_ST_VISIBILITY(other) ((other) & 0x3)
#define ELF32_ST_OTHER(info)  ((info) & 0xff)
#define ELF64_ST_TYPE(info)   ((info) & 0xf)
#define ELF64_ST_BIND(info)   ((info) >> 4)
#define ELF64_ST_VISIBILITY(other) ((other) & 0x3)
#define ELF64_ST_OTHER(info)  ((info) & 0xff)
#define ELF32_R_TYPE(rel)     ((rel) & 0xffffffff)
#define ELF32_R_SYM(rel)      ((rel) >> 32)
#define ELF64_R_TYPE(rel)     ((rel) & 0xffffffff)
#define ELF64_R_SYM(rel)      ((rel) >> 32)

typedef struct {
    Elf64_Word st_name;
    Elf64_Addr st_value;
    Elf64_Xword st_size;
    unsigned char st_info;
    unsigned char st_other;
    Elf64_Half st_shndx;
} Elf64_Sym;
typedef struct {
    unsigned char e_ident[16];
    Elf64_Half e_type; Elf64_Half e_machine;
    Elf64_Word e_version; Elf64_Addr e_entry;
    Elf64_Off e_phoff; Elf64_Off e_shoff;
    Elf64_Word e_flags; Elf64_Half e_ehsize;
    Elf64_Half e_phentsize; Elf64_Half e_phnum;
    Elf64_Half e_shentsize; Elf64_Half e_shnum;
    Elf64_Half e_shstrndx;
} Elf64_Ehdr;
#ifdef __cplusplus
}
#endif
#endif
