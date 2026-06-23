#include "KoWriter.hpp"

#include <fstream>
#include <cstring>
#include <algorithm>

// ELF file constants
namespace {
enum : uint16_t { ET_REL = 1 };
enum : uint32_t { EV_CURRENT = 1 };
enum : uint32_t {
  SHT_NULL = 0, SHT_PROGBITS = 1, SHT_SYMTAB = 2, SHT_STRTAB = 3,
  SHT_RELA = 4, SHT_NOTE = 7, SHT_NOBITS = 8, SHT_REL = 9
};
enum : uint32_t { NT_GNU_BUILD_ID = 3 };
enum : uint64_t { SHF_WRITE = 0x1, SHF_ALLOC = 0x2, SHF_EXECINSTR = 0x4, SHF_INFO_LINK = 0x40 };
enum : uint8_t { ELFCLASS32 = 1, ELFCLASS64 = 2 };
enum : uint8_t { ELFDATA2LSB = 1, ELFDATA2MSB = 2 };
enum : uint8_t { ELFOSABI_NONE = 0 };
}

// --- Helpers ---

static void write_bytes(std::vector<uint8_t>& buf, size_t offset,
                         const void* data, size_t size) {
  if (offset + size > buf.size()) buf.resize(offset + size);
  std::memcpy(buf.data() + offset, data, size);
}

static size_t append_bytes(std::vector<uint8_t>& buf,
                            const void* data, size_t size) {
  size_t offset = buf.size();
  buf.resize(offset + size);
  std::memcpy(buf.data() + offset, data, size);
  return offset;
}

static void pad_to(std::vector<uint8_t>& buf, size_t alignment) {
  size_t rem = buf.size() % alignment;
  if (rem != 0) buf.resize(buf.size() + alignment - rem, 0);
}

// Build .shstrtab from a list of section names
static std::string build_shstrtab(const std::vector<std::string>& names) {
  std::string sh;
  sh += '\0';
  for (const auto& n : names) {
    if (!n.empty() && sh.find(n + '\0') == std::string::npos) {
      sh += n + '\0';
    }
  }
  return sh;
}

static uint32_t shstrtab_lookup(const std::string& shstrtab,
                                 const std::string& name) {
  if (name.empty()) return 0;
  std::string pattern = name;
  pattern += '\0';
  size_t pos = shstrtab.find(pattern);
  return (pos != std::string::npos) ? static_cast<uint32_t>(pos) : 0;
}

uint32_t KoWriter::add_shstrtab_entry(std::string& tab, const std::string& name) {
  if (name.empty()) return 0;
  size_t pos = tab.find(name + '\0');
  if (pos != std::string::npos) return static_cast<uint32_t>(pos);
  uint32_t off = static_cast<uint32_t>(tab.size());
  tab += name + '\0';
  return off;
}

// --- Section descriptor ---
struct OutSec {
  std::string name;
  uint32_t type = 0;
  uint64_t flags = 0, addr = 0, size = 0;
  uint32_t link = 0, info = 0;
  uint64_t addralign = 1, entsize = 0;
  std::vector<uint8_t> data;
  size_t file_offset = 0;
  bool has_content = true;
};

// --- Templated ELF writer ---
template<typename EHDR, typename SHDR, typename SYM, typename RELA>
static bool write_elf(const ElfConversionContext& ctx,
                       std::vector<uint8_t>& output) {
  output.clear();

  bool is64 = ctx.is_64bit;
  size_t ehdr_sz = sizeof(EHDR);
  size_t shdr_sz = sizeof(SHDR);
  size_t sym_sz  = sizeof(SYM);
  size_t rela_sz = sizeof(RELA);

  // --- Build .strtab ---
  std::string strtab;
  strtab += '\0';
  std::vector<uint32_t> sym_name_off(ctx.symbols.size(), 0);
  for (size_t i = 0; i < ctx.symbols.size(); ++i)
    sym_name_off[i] = KoWriter::add_shstrtab_entry(strtab, ctx.symbols[i].name);

  // --- Build .symtab ---
  std::vector<uint8_t> symtab_data(ctx.symbols.size() * sym_sz, 0);
  uint32_t first_global = 1;
  for (size_t i = 0; i < ctx.symbols.size(); ++i) {
    const auto& s = ctx.symbols[i];
    auto* e = reinterpret_cast<SYM*>(symtab_data.data() + i * sym_sz);
    e->st_name  = sym_name_off[i];
    e->st_info  = s.info;
    e->st_other = s.other;
    e->st_shndx = s.shndx;
    e->st_value = s.value;
    e->st_size  = s.size;
    if (i > 0 && first_global == 1 && (s.info >> 4) != 0)
      first_global = static_cast<uint32_t>(i);
  }

  // --- Build relocation groups ---
  struct RGroup {
    std::string secname;
    uint32_t target;
    std::vector<uint8_t> data;
  };
  std::vector<RGroup> rgroups;
  for (const auto& kv : ctx.relocations) {
    if (kv.first >= ctx.sections.size() || kv.second.empty()) continue;
    const auto& tname = ctx.sections[kv.first].name;
    RGroup rg;
    rg.secname = (tname[0] == '.') ? (".rela" + tname) : (".rela." + tname);
    rg.target = kv.first;
    rg.data.resize(kv.second.size() * rela_sz, 0);
    for (size_t r = 0; r < kv.second.size(); ++r) {
      const auto& rel = kv.second[r];
      auto* e = reinterpret_cast<RELA*>(rg.data.data() + r * rela_sz);
      e->r_offset = rel.offset;
      e->r_info   = rel.info;
      e->r_addend = rel.addend;
    }
    rgroups.push_back(std::move(rg));
  }

  // --- Assemble output section list ---
  std::vector<OutSec> out;

  // 0: null
  out.push_back({"", SHT_NULL, 0, 0, 0, 0, 0, 1, 0, {}, 0, true});

  // 1..N: preserved sections
  for (size_t i = 1; i < ctx.sections.size(); ++i) {
    const auto& sec = ctx.sections[i];
    OutSec o;
    o.name      = sec.name;
    o.type      = sec.type;
    o.flags     = sec.flags;
    o.addr      = 0;
    o.size      = sec.size;
    o.link      = sec.link;
    o.info      = sec.info;
    o.addralign = sec.addralign ? sec.addralign : 1;
    o.entsize   = sec.entsize;
    o.data      = sec.content;
    o.has_content = (sec.type != SHT_NOBITS);
    out.push_back(std::move(o));
  }

  // .note.gnu.build-id — SHF_ALLOC SHT_NOTE.
  // KPatcher-produced .ko otherwise has no allocated NOTE section. On
  // MediaTek kernels, mrdump walks .note.gnu.build-id at module load and
  // null-derefs when it is absent → hang/crash on insmod. Emit a standard
  // GNU build-id note (namesz=4, descsz=20, type=NT_GNU_BUILD_ID) so the
  // section exists and is loaded into module core memory.
  {
    static const uint8_t bid[20] = {
        'k','p','m','_','l','o','a','d','e','r','_','t','p','l','_',
        'b','i','d','\0','\0'
    };
    std::vector<uint8_t> note(36, 0);
    uint32_t hdr32[3] = { 4u, 20u, NT_GNU_BUILD_ID };
    std::memcpy(note.data(), hdr32, 12);
    std::memcpy(note.data() + 12, "GNU\0", 4);
    std::memcpy(note.data() + 16, bid, 20);
    OutSec n;
    n.name      = ".note.gnu.build-id";
    n.type      = SHT_NOTE;
    n.flags     = SHF_ALLOC;
    n.size      = note.size();
    n.addralign = 4;
    n.data      = std::move(note);
    n.has_content = true;
    out.push_back(std::move(n));
  }

  // symtab — do NOT set SHF_ALLOC: it is only needed during loading,
  // not at runtime.  Marking it ALLOC forces the kernel to lay it out
  // in module core memory, which can create sub-page RWX conflicts with
  // adjacent sections under CONFIG_STRICT_MODULE_RWX (GKI 6.1 + Gunyah).
  uint32_t symtab_idx = static_cast<uint32_t>(out.size());
  out.push_back({".symtab", SHT_SYMTAB, 0, 0, symtab_data.size(),
                 0, first_global, is64 ? 8u : 4u, sym_sz, symtab_data, 0, true});

  // strtab — same: no SHF_ALLOC for the same reason.
  uint32_t strtab_idx = static_cast<uint32_t>(out.size());
  out.push_back({".strtab", SHT_STRTAB, 0, 0, strtab.size(),
                 0, 0, 1, 0,
                 std::vector<uint8_t>(strtab.begin(), strtab.end()), 0, true});
  out[symtab_idx].link = strtab_idx;

  // relocation sections
  for (auto& rg : rgroups) {
    uint32_t idx = static_cast<uint32_t>(out.size());
    out.push_back({rg.secname, SHT_RELA, SHF_INFO_LINK, 0, rg.data.size(),
                   symtab_idx, rg.target,
                   is64 ? 8u : 4u, rela_sz, std::move(rg.data), 0, true});
  }

  // .shstrtab (last) — include its own name in the string table
  uint32_t shstrtab_idx = static_cast<uint32_t>(out.size());
  std::vector<std::string> sec_names;
  for (const auto& o : out) sec_names.push_back(o.name);
  sec_names.push_back(".shstrtab");  // include self-reference
  std::string shstrtab = build_shstrtab(sec_names);

  out.push_back({".shstrtab", SHT_STRTAB, 0, 0, shstrtab.size(),
                 0, 0, 1, 0,
                 std::vector<uint8_t>(shstrtab.begin(), shstrtab.end()), 0, true});

  // --- Layout data ---
  output.resize(ehdr_sz, 0);
  for (size_t i = 1; i < out.size(); ++i) {
    auto& o = out[i];
    if (!o.has_content || o.data.empty()) { o.file_offset = 0; continue; }
    size_t al = o.addralign;
    if (al > 16) al = 16;
    if (al < 1) al = 1;
    pad_to(output, al);
    o.file_offset = output.size();
    o.size = o.data.size();
    append_bytes(output, o.data.data(), o.data.size());
  }

  // --- Write section headers ---
  size_t shoff = output.size();
  for (size_t i = 0; i < out.size(); ++i) {
    const auto& o = out[i];
    size_t off = shoff + i * shdr_sz;
    output.resize(off + shdr_sz, 0);

    SHDR hdr;
    std::memset(&hdr, 0, sizeof(hdr));
    hdr.sh_name      = shstrtab_lookup(shstrtab, o.name);
    hdr.sh_type      = o.type;
    hdr.sh_flags     = o.flags;
    hdr.sh_addr      = o.addr;
    hdr.sh_offset    = o.file_offset;
    hdr.sh_size      = o.size;
    hdr.sh_link      = o.link;
    hdr.sh_info      = o.info;
    hdr.sh_addralign = o.addralign;
    hdr.sh_entsize   = o.entsize;
    write_bytes(output, off, &hdr, sizeof(hdr));
  }

  // --- Write ELF header ---
  EHDR ehdr;
  std::memset(&ehdr, 0, sizeof(ehdr));
  ehdr.e_ident[0]  = 0x7F;
  ehdr.e_ident[1]  = 'E';
  ehdr.e_ident[2]  = 'L';
  ehdr.e_ident[3]  = 'F';
  ehdr.e_ident[4]  = is64 ? ELFCLASS64 : ELFCLASS32;
  ehdr.e_ident[5]  = ctx.is_little_endian ? ELFDATA2LSB : ELFDATA2MSB;
  ehdr.e_ident[6]  = EV_CURRENT;
  ehdr.e_ident[7]  = ELFOSABI_NONE;
  ehdr.e_type      = ET_REL;
  ehdr.e_machine   = ctx.machine;
  ehdr.e_version   = EV_CURRENT;
  ehdr.e_entry     = 0;
  ehdr.e_phoff     = 0;
  ehdr.e_shoff     = shoff;
  ehdr.e_flags     = 0;
  ehdr.e_ehsize    = ehdr_sz;
  ehdr.e_phentsize = 0;
  ehdr.e_phnum     = 0;
  ehdr.e_shentsize = shdr_sz;
  ehdr.e_shnum     = static_cast<uint16_t>(out.size());
  ehdr.e_shstrndx  = shstrtab_idx;
  std::memcpy(output.data(), &ehdr, sizeof(ehdr));

  return true;
}

// --- Public API ---

bool KoWriter::write(const ElfConversionContext& ctx, const std::string& path) {
  std::vector<uint8_t> output;
  if (!write(ctx, output)) return false;
  std::ofstream ofs(path, std::ios::binary);
  if (!ofs) return false;
  ofs.write(reinterpret_cast<const char*>(output.data()), output.size());
  return ofs.good();
}

bool KoWriter::write(const ElfConversionContext& ctx,
                      std::vector<uint8_t>& output) {
  if (ctx.is_64bit)
    return write_elf<Elf64_Ehdr, Elf64_Shdr, Elf64_Sym, Elf64_Rela>(ctx, output);
  else
    return write_elf<Elf32_Ehdr, Elf32_Shdr, Elf32_Sym, Elf32_Rela>(ctx, output);
}
