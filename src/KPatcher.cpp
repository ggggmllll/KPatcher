#include "ElfConverter.hpp"
#include "KoWriter.hpp"
#include "KPatcher.hpp"

#include <LIEF/ELF.hpp>
#include <LIEF/LIEF.hpp>

#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

bool KPatcher::load_allowlist(const std::string& path) {
  std::ifstream ifs(path);
  if (!ifs) {
    std::cerr << "Error: cannot open allowlist file: " << path << std::endl;
    return false;
  }

  std::string line;
  while (std::getline(ifs, line)) {
    // Trim whitespace
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' ||
                              line.back() == '\t'))
      line.pop_back();
    // Skip empty lines and comments
    if (line.empty() || line[0] == '#') continue;
    allowlist_.insert(line);
  }

  if (verbose_) {
    std::cout << "Loaded " << allowlist_.size() << " symbols from allowlist" << std::endl;
  }
  return true;
}

void KPatcher::add_allowed_symbol(const std::string& name) {
  allowlist_.insert(name);
}

bool KPatcher::is_allowed(const std::string& name) const {
  if (allowlist_.empty()) return true; // No allowlist = allow all
  return allowlist_.count(name) > 0;
}

bool KPatcher::convert(const std::string& input_path,
                        const std::string& output_ko) {
  // Parse input .o
  std::unique_ptr<LIEF::ELF::Binary> binary;
  try {
    binary = LIEF::ELF::Parser::parse(input_path);
  } catch (const std::exception& e) {
    std::cerr << "Error parsing " << input_path << ": " << e.what() << std::endl;
    return false;
  }

  if (!binary) {
    std::cerr << "Error: failed to parse " << input_path << std::endl;
    return false;
  }

  if (verbose_) {
    std::cout << "Parsed: " << input_path << std::endl;
    std::cout << "  Type: " << LIEF::ELF::to_string(binary->header().file_type()) << std::endl;
    std::cout << "  Arch: " << LIEF::ELF::to_string(binary->header().machine_type()) << std::endl;
    std::cout << "  Sections: " << binary->sections().size() << std::endl;
    std::cout << "  Dynamic symbols: " << binary->dynamic_symbols().size() << std::endl;
    std::cout << "  Symtab symbols: " << binary->symtab_symbols().size() << std::endl;
  }

  // Only accept ET_REL (.o) — .so and executables are rejected
  auto file_type = binary->header().file_type();
  if (file_type == LIEF::ELF::Header::FILE_TYPE::DYN) {
    std::cerr << "Error: input is a shared object (.so). "
              << "KPatcher only accepts .o (ET_REL) files. "
              << "Use NDK clang -c to compile to .o first." << std::endl;
    return false;
  }
  if (file_type == LIEF::ELF::Header::FILE_TYPE::EXEC) {
    std::cerr << "Error: input is an executable. "
              << "KPatcher only accepts .o (ET_REL) files." << std::endl;
    return false;
  }
  if (file_type != LIEF::ELF::Header::FILE_TYPE::REL) {
    std::cerr << "Error: unsupported ELF type "
              << LIEF::ELF::to_string(file_type) << std::endl;
    return false;
  }

  // Determine module name
  if (module_name_.empty()) {
    // Extract from filename
    size_t slash = input_path.find_last_of("/\\");
    size_t dot = input_path.find_last_of('.');
    if (slash == std::string::npos) slash = 0; else slash++;
    if (dot == std::string::npos || dot < slash) dot = input_path.size();
    module_name_ = input_path.substr(slash, dot - slash);
    // Replace special chars
    for (auto& c : module_name_) {
      if (c == '-') c = '_';
    }
  }

  if (verbose_) {
    std::cout << "Module name: " << module_name_ << std::endl;
    std::cout << "License: " << license_ << std::endl;
  }

  // Build conversion context
  ElfConversionContext ctx;
  ctx.module_name = module_name_;
  ctx.license = license_;
  ctx.import_ns = import_ns_;
  ctx.allowlist = allowlist_;
  ctx.has_allowlist = !allowlist_.empty();

  ElfConverter converter;
  if (!converter.build_context(*binary, ctx)) {
    std::cerr << "Error: failed to build conversion context" << std::endl;
    return false;
  }

  if (verbose_) {
    std::cout << "Output sections: " << ctx.sections.size() << std::endl;
    std::cout << "Output symbols: " << ctx.symbols.size() << std::endl;
    std::cout << "Relocation groups: " << ctx.relocations.size() << std::endl;
  }

  // Write .ko file
  KoWriter writer;
  if (!writer.write(ctx, output_ko)) {
    std::cerr << "Error: failed to write .ko file" << std::endl;
    return false;
  }

  if (verbose_) {
    std::cout << "Written: " << output_ko << std::endl;
  }

  return true;
}
