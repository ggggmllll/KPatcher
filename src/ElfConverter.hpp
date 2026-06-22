#ifndef ELF_CONVERTER_HPP
#define ELF_CONVERTER_HPP

#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <map>
#include <set>

namespace LIEF {
namespace ELF {
class Binary;
class Section;
class Symbol;
class Relocation;
}
}

/// Data extracted from an ELF section
struct SectionData {
  std::string name;
  uint32_t type;
  uint64_t flags;
  uint64_t addr;
  uint64_t offset;
  uint64_t size;
  uint64_t addralign;
  uint64_t entsize;
  uint32_t link;
  uint32_t info;
  std::vector<uint8_t> content;
  // Original section pointer (for tracking)
  size_t original_index;
};

/// Data extracted from an ELF symbol
struct SymbolData {
  std::string name;
  uint8_t info;      // st_info (bind << 4 | type)
  uint8_t other;     // st_other (visibility)
  uint16_t shndx;    // st_shndx
  uint64_t value;    // st_value
  uint64_t size;     // st_size
};

/// Data extracted from an ELF relocation
struct RelocationData {
  uint64_t offset;
  uint64_t info;       // st_type | (st_sym << 32)
  int64_t addend;
  uint32_t target_section_idx;
  bool is_rela;
};

/// Context for the ELF conversion process
struct ElfConversionContext {
  // Source binary info (from LIEF)
  bool is_64bit;
  bool is_little_endian;
  uint16_t machine;  // e_machine

  // Sections (index 0 = null, then kept sections, then ko-specific sections)
  std::vector<SectionData> sections;

  // Static symbol table
  std::vector<SymbolData> symbols;

  // String tables (built by KoWriter)
  std::string shstrtab;
  std::string strtab;

  // Relocations (grouped by target section index)
  std::map<uint32_t, std::vector<RelocationData>> relocations;

  // Index tracking for ko-specific sections (set during build_context)
  uint32_t this_module_idx = 0;  // .gnu.linkonce.this_module
  uint32_t modinfo_idx = 0;      // .modinfo
  uint32_t versions_idx = 0;     // __versions
  uint32_t plt_idx = 0;          // .plt (arm64)
  uint32_t init_plt_idx = 0;     // .init.plt (arm64)
  uint32_t tramp_idx = 0;        // .text.ftrace_trampoline (arm64)

  // Module parameters
  std::string module_name;
  std::string license;
  std::vector<std::string> import_ns;

  // Architecture helpers
  bool is_arm64 = false;

  // Allowlist
  std::set<std::string> allowlist;
  bool has_allowlist = false;
};

/// Converts a parsed .o (ET_REL) LIEF Binary into the data structures needed
/// to write a valid .ko file.
class ElfConverter {
public:
  ElfConverter() = default;
  ~ElfConverter() = default;

  /// Build the conversion context from a LIEF-parsed relocatable object (.o).
  /// @param binary   The parsed .o binary
  /// @param ctx      Output conversion context
  /// @returns true on success
  bool build_context(const LIEF::ELF::Binary& binary,
                     ElfConversionContext& ctx);

  /// Generate the .modinfo section content
  static std::vector<uint8_t> generate_modinfo(const std::string& name,
                                                const std::string& license,
                                                const std::vector<std::string>& import_ns = {});

  /// Generate the .gnu.linkonce.this_module section content
  static std::vector<uint8_t> generate_this_module(const std::string& name,
                                                    bool is_64bit);

  /// Determine if a section name should be kept in the .ko
  static bool should_keep_section(const std::string& name, uint32_t type);

  /// Determine if a section name is a dynamic section to be removed
  static bool is_dynamic_section(const std::string& name, uint32_t type);
};

#endif // ELF_CONVERTER_HPP
