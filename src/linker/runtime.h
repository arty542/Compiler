#ifndef CITU_RUNTIME_H
#define CITU_RUNTIME_H

/* The C source of the Citu runtime. It is linked with every generated
   program: it provides main, which calls citu_main and then prints the
   final value of every variable from the citu_variables table. */
extern const char* const citu_runtime_source;

#endif
