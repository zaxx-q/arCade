/* Synthwave City - the GLSL 3.30 -> GLSL ES 3.00 text conversion (swc_glsl.c). */
#include <stdlib.h>
#include <string.h>

#include "arcade_test.h"
#include "swc_glsl.h"

static void test_the_version_line_becomes_es_300_with_precisions(void) {
    char *out = swc_glsl_es300("#version 330 core\nuniform float t;\nvoid main() {}\n");
    CHECK(out != NULL);
    CHECK(strncmp(out, "#version 300 es\n", 16) == 0); /* the version line must stay the very first line */
    CHECK(strstr(out, "precision highp float;") != NULL);
    CHECK(strstr(out, "precision highp int;") != NULL);
    CHECK(strstr(out, "precision highp sampler2D;") != NULL);
    CHECK(strstr(out, "#version 330") == NULL);
    free(out);
}

static void test_the_rest_of_the_shader_is_untouched_and_in_order(void) {
    const char *body = "// prelude\nlayout(location = 0) in vec3 position;\nvoid main() { gl_Position = "
                       "vec4(position, 1.0); }\n";
    char src[256];
    strcpy(src, "#version 330 core\n");
    strcat(src, body);
    char *out = swc_glsl_es300(src);
    CHECK(out != NULL);
    size_t bl = strlen(body);
    size_t ol = strlen(out);
    CHECK(ol > bl);
    CHECK(strcmp(out + ol - bl, body) == 0); /* the body is the tail, byte for byte */
    /* the precision lines come before the body, after the version line */
    CHECK(strstr(out, "precision highp sampler2D;") < strstr(out, "layout(location"));
    free(out);
}

static void test_text_without_the_desktop_version_line_is_copied_as_it_is(void) {
    const char *src = "void main() {}\n";
    char *out = swc_glsl_es300(src);
    CHECK(out != NULL);
    CHECK(out != src); /* a copy: the caller frees it in either case */
    CHECK(strcmp(out, src) == 0);
    free(out);
    out = swc_glsl_es300("#version 300 es\nvoid main() {}\n"); /* already ES: not converted twice */
    CHECK(out != NULL);
    CHECK(strcmp(out, "#version 300 es\nvoid main() {}\n") == 0);
    free(out);
}

static void test_only_the_first_line_is_converted(void) {
    /* a stray mention further down (a comment) is not a version line and stays as written */
    char *out = swc_glsl_es300("#version 330 core\n// was: #version 330 core\nvoid main() {}\n");
    CHECK(out != NULL);
    CHECK(strstr(out, "// was: #version 330 core\n") != NULL);
    free(out);
}

static void test_null_and_empty(void) {
    CHECK(swc_glsl_es300(NULL) == NULL);
    char *out = swc_glsl_es300("");
    CHECK(out != NULL);
    CHECK(out[0] == '\0');
    free(out);
}

int main(void) {
    RUN(test_the_version_line_becomes_es_300_with_precisions);
    RUN(test_the_rest_of_the_shader_is_untouched_and_in_order);
    RUN(test_text_without_the_desktop_version_line_is_copied_as_it_is);
    RUN(test_only_the_first_line_is_converted);
    RUN(test_null_and_empty);
    return TEST_SUMMARY();
}
