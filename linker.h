#ifndef CITU_LINKER_H
#define CITU_LINKER_H

/*
 * Turning generated code into a Windows executable. gcc does the work:
 *   assembling: a generated .s file becomes an object file (.o), one
 *               compiled part of a program;
 *   linking:    object files, the runtime and the C library are joined into
 *               one executable, and every name one part uses is connected to
 *               the part that defines it.
 * The gcc command can be changed with the environment variable CITU_GCC.
 */

#include <string>
#include <vector>

/* Assembles a .s file into the object file `object`. Returns 0 on success. */
int citu_assemble_object(const std::string& assembly, const std::string& object);

/* Links assembly (.s) or object (.o) files with the runtime into the
   executable `output`. Returns 0 on success. */
int citu_link_executable(const std::vector<std::string>& inputs, const std::string& output);

#endif
