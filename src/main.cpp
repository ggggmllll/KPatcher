#include "KPatcher.hpp"

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include "getopt.h"

static void print_usage(const char* prog) {
  std::cout << "KPatcher v1.0 - Convert .o to loadable kernel module (.ko)\n\n"
            << "Usage: " << prog << " [options] <input.o> -o <output.ko>\n\n"
            << "Options:\n"
            << "  -o, --output <path>    Output .ko file path (required)\n"
            << "  -n, --name <name>      Module name (default: derived from input filename)\n"
            << "  -l, --license <lic>    Module license (default: GPL)\n"
            << "  -N, --import-ns <ns>   Add namespace import (repeatable)\n"
            << "  -w, --allowlist <file> Allowlist file (one symbol per line, # for comments)\n"
            << "  -v, --verbose          Verbose output\n"
            << "  -h, --help             Display this help message\n\n"
            << "Example:\n"
            << "  " << prog << " loader.o -o loader.ko -w allowed.txt -v\n\n"
            << "Allowlist file format:\n"
            << "  # This is a comment\n"
            << "  printk\n"
            << "  kfree\n"
            << "  kmalloc\n"
            << "  my_function\n"
            << std::endl;
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    print_usage(argv[0]);
    return 1;
  }

  std::string input_path;
  std::string output_ko;
  std::string module_name;
  std::string license = "GPL";
  std::string allowlist_path;
  std::vector<std::string> import_ns_list;
  bool verbose = false;

  static struct option long_options[] = {
    {"output",    required_argument, 0, 'o'},
    {"name",      required_argument, 0, 'n'},
    {"license",   required_argument, 0, 'l'},
    {"import-ns", required_argument, 0, 'N'},
    {"allowlist", required_argument, 0, 'w'},
    {"verbose",   no_argument,       0, 'v'},
    {"help",      no_argument,       0, 'h'},
    {0, 0, 0, 0}
  };

  int opt;
  int option_index = 0;
  while ((opt = getopt_long(argc, argv, "o:n:l:N:w:vh",
                             long_options, &option_index)) != -1) {
    switch (opt) {
      case 'o': output_ko = optarg; break;
      case 'n': module_name = optarg; break;
      case 'l': license = optarg; break;
      case 'N': import_ns_list.push_back(optarg); break;
      case 'w': allowlist_path = optarg; break;
      case 'v': verbose = true; break;
      case 'h': print_usage(argv[0]); return 0;
      default:
        print_usage(argv[0]);
        return 1;
    }
  }

  // Remaining positional argument is the input file
  if (optind < argc) {
    input_path = argv[optind];
  }

  if (input_path.empty()) {
    std::cerr << "Error: input .o file is required" << std::endl;
    print_usage(argv[0]);
    return 1;
  }

  if (output_ko.empty()) {
    std::cerr << "Error: output .ko file is required (-o)" << std::endl;
    print_usage(argv[0]);
    return 1;
  }

  KPatcher patcher;
  patcher.set_verbose(verbose);

  if (!module_name.empty()) {
    patcher.set_module_name(module_name);
  }
  if (!license.empty()) {
    patcher.set_license(license);
  }

  if (!allowlist_path.empty()) {
    if (!patcher.load_allowlist(allowlist_path)) {
      return 1;
    }
  }

  for (const auto& ns : import_ns_list) {
    patcher.add_import_ns(ns);
  }

  if (!patcher.convert(input_path, output_ko)) {
    std::cerr << "Conversion failed." << std::endl;
    return 1;
  }

  if (verbose) {
    std::cout << "Conversion completed successfully." << std::endl;
  }

  return 0;
}
