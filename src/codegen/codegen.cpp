#include "codegen/codegen.h"

#include "codegen/machine.h"
#include "optimizer/optimizer.h"
#include "codegen/tac.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool write_text_file(const std::string& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "Cannot open generated output files.\n";
        return false;
    }
    file << text;
    file.close();
    if (!file) {
        std::cerr << "Cannot write generated output files.\n";
        return false;
    }
    return true;
}

}  // namespace

bool citu_build_tac(const Program& program, const SymbolTable& symbols, const CodegenOptions& options,
                    TacProgram& tac)
{
    if (!citu_generate_tac(program, symbols, options, tac)) {
        return false;
    }
    if (options.optimization_level >= 2) {
        citu_optimize(tac);
    }
    return true;
}

int citu_generate(const Program& program, const SymbolTable& symbols, const std::string& source_path,
                  const CodegenOptions& options)
{
    TacProgram tac;
    if (!citu_build_tac(program, symbols, options, tac)) {
        return 1;
    }
    std::ostringstream tac_text;
    std::ostringstream assembly;
    citu_print_tac(tac, tac_text);
    citu_print_assembly(citu_select_instructions(tac, options), assembly);

    const std::string tac_path = source_path + ".tac";
    const std::string assembly_path = source_path + ".s";
    if (!write_text_file(tac_path, tac_text.str()) || !write_text_file(assembly_path, assembly.str())) {
        return 1;
    }
    std::cout << "TAC written to " << tac_path << '\n'
              << "Assembly written to " << assembly_path << '\n';
    return std::cout ? 0 : 1;
}
