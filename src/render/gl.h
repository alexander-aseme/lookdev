#pragma once
// One place that decides where OpenGL comes from on each platform.
//
// All rendering code sticks to the subset shared by desktop OpenGL 3.3 core and
// OpenGL ES 3.0 (= WebGL 2), so the same code runs natively and in the browser.

#if defined(__EMSCRIPTEN__)
    #include <GLES3/gl3.h>
    #define LOOKDEV_GLSL_VERSION "#version 300 es"
    #define LOOKDEV_GLSL_HEADER  "#version 300 es\nprecision highp float;\nprecision highp int;\n"
#else
    #include <glad/gl.h>
    #define LOOKDEV_GLSL_VERSION "#version 330 core"
    #define LOOKDEV_GLSL_HEADER  "#version 330 core\n"
#endif

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
