#ifndef KO_WRITER_HPP
#define KO_WRITER_HPP

#include "ElfConverter.hpp"

#include <string>
#include <vector>
#include <cstdint>

/// Writes a valid .ko (ET_REL) ELF file from the conversion context.
///
/// This builds the ELF file manually to ensure full compliance with
/// kernel module loading requirements, since LIEF's write support is
/// primarily designed for ET_EXEC and ET_DYN files.
class KoWriter {
public:
  KoWriter() = default;
  ~KoWriter() = default;

  /// Write the .ko file from the conversion context
  /// @param ctx       The conversion context with all sections/symbols/relocs
  /// @param path      Output file path
  /// @returns true on success
  bool write(const ElfConversionContext& ctx, const std::string& path);

  /// Write the .ko file to a byte vector
  /// @param ctx       The conversion context
  /// @param output    Output byte vector
  /// @returns true on success
  bool write(const ElfConversionContext& ctx, std::vector<uint8_t>& output);

  // ELF structures (public for template access)
  struct Elf64_Ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
  };

  struct Elf64_Shdr {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
  };

  struct Elf64_Sym {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
  };

  struct Elf64_Rela {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
  };

  // ELF32 equivalents
  struct Elf32_Ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
  };

  struct Elf32_Shdr {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
  };

  struct Elf32_Sym {
    uint32_t st_name;
    uint32_t st_value;
    uint32_t st_size;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
  };

  struct Elf32_Rela {
    uint32_t r_offset;
    uint32_t r_info;
    int32_t  r_addend;
  };

  static uint32_t add_shstrtab_entry(std::string& shstrtab, const std::string& name);
};

#endif // KO_WRITER_HPP
