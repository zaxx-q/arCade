/* Synthwave City - shader text for OpenGL ES 3.0 (see swc_glsl.h). */
#include "swc_glsl.h"

#include <stdlib.h>
#include <string.h>

static const char DESKTOP_VERSION[] = "#version 330 core\n";
/* highp everywhere: ES 3.0 guarantees it in fragment shaders, and the HDR colour maths needs the range */
static const char ES_VERSION[] =
    "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";

char *swc_glsl_es300(const char *source) {
    if (source == NULL)
        return NULL;
    size_t n = strlen(source);
    size_t old_len = sizeof(DESKTOP_VERSION) - 1;
    int convert = strncmp(source, DESKTOP_VERSION, old_len) == 0;
    size_t head = convert ? sizeof(ES_VERSION) - 1 : 0;
    char *out = (char *)malloc(head + n - (convert ? old_len : 0) + 1);
    if (out == NULL)
        return NULL;
    if (convert) {
        memcpy(out, ES_VERSION, head);
        memcpy(out + head, source + old_len, n - old_len + 1);
    } else {
        memcpy(out, source, n + 1);
    }
    return out;
}
