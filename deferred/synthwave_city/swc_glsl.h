/* Synthwave City - shader text for OpenGL ES 3.0. PURE C99, no raylib.
 *
 * The shaders are written once, as GLSL 3.30 core (`#version 330 core` on their first line). A phone has no
 * desktop OpenGL: its driver speaks OpenGL ES 3.0, whose shading language (GLSL ES 3.00) is the same language
 * with three differences that matter here: the first line is `#version 300 es`, a fragment shader must say
 * which precision floats have, and the same goes for samplers. Nothing else in these shaders needs changing
 * (tools/check_shaders.sh compiles every program both ways). */
#ifndef SWC_GLSL_H
#define SWC_GLSL_H

/* The shader text for an OpenGL ES 3.0 context: the "#version 330 core" line turned into "#version 300 es"
 * plus the precision lines. Returns a new string (free() it), or NULL when out of memory; text that does not
 * start with that version line is returned unchanged (as a copy). */
char *swc_glsl_es300(const char *source);

#endif /* SWC_GLSL_H */
