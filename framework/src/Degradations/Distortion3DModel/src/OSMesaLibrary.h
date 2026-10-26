#ifndef OSMESALIBRARY_H
#define OSMESALIBRARY_H

/*
  The OSMesa library GLFW opens, cf. _GLFW_OSMESA_LIBRARY in
  glfw-<version>/src/osmesa_context.c: GLFW is compiled with
  _GLFW_OSMESA_LIBRARY=dcOSMesaLibrary(), and this header included in all
  its sources (cf. CMakeLists.txt). It is C: GLFW is.

  B: GLFW opened OSMesa by its name only (libOSMesa.so.8, libOSMesa.8.dylib),
  which the system searches for in its own directories, never in the one of
  the program: the copy that the python wheels bundle next to their module
  was never opened, and the 3D distortion failed on a machine without OSMesa
  installed.

  @return, in this order:
  - $DOCCREATOR_OSMESA_LIBRARY, when it is set and not empty;
  - the OSMesa library of the directory of the binary holding this code
  (the python module, a program), under the name GLFW looks for, when it
  is there;
  - the name GLFW looks for, for the system to find it.
*/

#ifdef __cplusplus
extern "C" {
#endif

const char *dcOSMesaLibrary(void);

#ifdef __cplusplus
}
#endif

#endif /* ! OSMESALIBRARY_H */
