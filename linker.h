#ifndef CITU_LINKER_H
#define CITU_LINKER_H

/*
 * Turning generated code into a Windows executable. gcc does the work:
 * it assembles the .s file, compiles the runtime and links them, together
 * with the C library, into one program. The gcc command can be changed
 * with the environment variable CITU_GCC.
 */

#include <string>

/* Links an assembly (.s) or object (.o) file with the runtime into the
   executable `output`. Returns 0 on success. */
int citu_link_executable(const std::string& input, const std::string& output);

#endif
