#ifndef KPATCHER_HPP
#define KPATCHER_HPP

#include <string>
#include <vector>
#include <set>
#include <memory>

namespace LIEF {
namespace ELF {
class Binary;
class Section;
class Symbol;
}
}

/// Main KPatcher orchestrator class
///
/// Reads a .o (relocatable object), validates symbols against an allowlist,
/// patches it into a .ko (loadable kernel module template), and writes the
/// output.
class KPatcher {
public:
  KPatcher() = default;
  ~KPatcher() = default;

  /// Load the allowlist from a file (one symbol name per line, # for comments)
  bool load_allowlist(const std::string& path);
  /// Add individual symbols to the allowlist
  void add_allowed_symbol(const std::string& name);
  /// Check if a symbol is in the allowlist
  bool is_allowed(const std::string& name) const;
  /// Check if the allowlist is non-empty
  bool has_allowlist() const { return !allowlist_.empty(); }

  /// Set the module name for .modinfo
  void set_module_name(const std::string& name) { module_name_ = name; }
  /// Set the module license for .modinfo
  void set_license(const std::string& lic) { license_ = lic; }
  /// Add a namespace to import (generates import_ns= in .modinfo)
  void add_import_ns(const std::string& ns) { import_ns_.push_back(ns); }

  /// Run the conversion: input .o → output .ko
  /// @param input_path   Path to the source .o (ET_REL) file
  /// @param output_ko    Path to the output .ko file
  /// @returns true on success
  bool convert(const std::string& input_path,
               const std::string& output_ko);

  /// Set verbosity
  void set_verbose(bool v) { verbose_ = v; }

private:
  std::set<std::string> allowlist_;
  std::string module_name_;
  std::string license_ = "GPL";
  std::vector<std::string> import_ns_;
  bool verbose_ = false;
};

#endif // KPATCHER_HPP
