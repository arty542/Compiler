#include "linker/linker.h"

#include "linker/runtime.h"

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

/* Runs a command and reports it if it fails. */
bool run(const std::string& command, const char* what)
{
    if (std::system(command.c_str()) != 0) {
        std::cerr << what << " failed: " << command << '\n';
        return false;
    }
    return true;
}

}  // namespace

int citu_assemble_object(const std::string& assembly, const std::string& object)
{
    const std::string command = gcc_command() + " -c -o " + quoted(object) + " " + quoted(assembly);
    if (!run(command, "Assembling")) {
        return 1;
    }
    std::cout << "Object file written to " << object << '\n';
    return std::cout ? 0 : 1;
}

int citu_link_executable(const std::vector<std::string>& inputs, const std::string& output)
{
    const std::string runtime = output + ".runtime.c";
    if (!write_runtime(runtime)) {
        return 1;
    }
    std::string command = gcc_command() + " -o " + quoted(output);
    for (const std::string& input : inputs) {
        command += " " + quoted(input);
    }
    command += " " + quoted(runtime);
    const bool linked = run(command, "Linking");
    std::remove(runtime.c_str());
    if (!linked) {
        return 1;
    }
    std::cout << "Executable written to " << output << '\n';
    return std::cout ? 0 : 1;
}
