#include "linker/runtime.h"

const char* const citu_runtime_source = R"RUNTIME(/* Citu runtime: linked with every program that citu compiles. */
#define __USE_MINGW_ANSI_STDIO 1  /* Standard printf formatting on Windows (MinGW). */
#include <stdio.h>
#include <string.h>

/* The generated assembly defines these: one entry per declared variable. */
struct citu_variable {
    const char *name;     /* Such as "x_1". */
    const char *type;     /* Such as "int16". */
    const void *address;  /* Where its value is stored. */
};

extern const struct citu_variable citu_variables[];
extern const int citu_variable_count;
void citu_main(void);

/* Prints one variable in the same form as "citu --run-tac": x_1 : int16 = 5 */
static void print_variable(const struct citu_variable *variable)
{
    const char *type = variable->type;
    const void *value = variable->address;
    printf("%s : %s = ", variable->name, type);
    if (strcmp(type, "int16") == 0) {
        printf("%d", *(const short *)value);
    } else if (strcmp(type, "uint16") == 0) {
        printf("%u", (unsigned)*(const unsigned short *)value);
    } else if (strcmp(type, "int32") == 0) {
        printf("%d", *(const int *)value);
    } else if (strcmp(type, "uint32") == 0) {
        printf("%u", *(const unsigned *)value);
    } else if (strcmp(type, "char") == 0) {
        printf("%u", (unsigned)*(const unsigned char *)value);
    } else {
        printf("%.17g", *(const double *)value);
    }
    putchar('\n');
}

int main(void)
{
    citu_main();
    for (int i = 0; i < citu_variable_count; ++i) {
        print_variable(&citu_variables[i]);
    }
    return 0;
}
)RUNTIME";
