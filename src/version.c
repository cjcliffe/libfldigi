/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <fldigi/version.h>

#define FLDIGI_STR_(x) #x
#define FLDIGI_STR(x) FLDIGI_STR_(x)

const char *fldi_version_string(void)
{
    return FLDIGI_STR(FLDIGI_VERSION_MAJOR) "."
        FLDIGI_STR(FLDIGI_VERSION_MINOR) "."
        FLDIGI_STR(FLDIGI_VERSION_PATCH);
}
