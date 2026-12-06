/* bits_of — tiny test helper: print the raw binary64 bits of a numeric
 * literal (strtod semantics: accepts Infinity, NaN, -0.0, 5e-324). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int main(int argc, char **argv)
{
    if (argc < 2) { fputs("usage: bits_of <literal>\n", stderr); return 2; }
    double d = strtod(argv[1], NULL);
    uint64_t b; memcpy(&b, &d, 8);
    printf("%016llx\n", (unsigned long long)b);
    return 0;
}
