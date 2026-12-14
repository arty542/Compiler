#include "linker.h"

#include "runtime.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {

std::string gcc_command()
{
    const char* custom = std::getenv("CITU_GCC");
    return custom != nullptr && *custom != '\0' ? custom : "gcc";
}

std::string quoted(const std::string& path)
{
    return "\"" + path + "\"";
}

/* Writes the runtime's C source next to the output, so gcc can compile it. */
bool write_runtime(const std::string& path)
{
    std::ofstream file(path, std::ios::binary);
    file << citu_runtime_source;
    file.close();
    if (!file) {
        std::cerr << "Cannot write " << path << ".\n";
        return false;
    }
    return true;
}

}  // namespace

int citu_link_executable(const std::string& input, const std::string& output)
{
    const std::string runtime = output + ".runtime.c";
    if (!write_runtime(runtime)) {
        return 1;
    }
    const std::string command =
        gcc_command() + " -o " + quoted(output) + " " + quoted(input) + " " + quoted(runtime);
    const int status = std::system(command.c_str());
    std::remove(runtime.c_str());
    if (status != 0) {
        std::cerr << "Linking failed: " << command << '\n';
        return 1;
    }
    std::cout << "Executable written to " << output << '\n';
    return std::cout ? 0 : 1;
}
