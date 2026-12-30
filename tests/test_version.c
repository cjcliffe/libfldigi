/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>
#include <fldigi/version.h>

int main(void)
{
    char expect[32];
    const char *got = fldi_version_string();

    snprintf(expect, sizeof(expect), "%d.%d.%d",
        FLDIGI_VERSION_MAJOR, FLDIGI_VERSION_MINOR, FLDIGI_VERSION_PATCH);
    printf("libfldigi version: %s\n", got);
    if (strcmp(got, expect) != 0) {
        fprintf(stderr, "mismatch: header says %s, library says %s\n",
            expect, got);
        return 1;
    }
    return 0;
}
