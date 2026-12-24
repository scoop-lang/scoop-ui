#ifndef SCOOP_WINDOW_ANDROID_H
#define SCOOP_WINDOW_ANDROID_H
#include <jni.h>
#include <stdint.h>

// The host forwards one Java call at a time. Objects are borrowed JNI local
// references, except that the scene retains its View while bound.
typedef struct {
  JNIEnv *env;
  jobject view, payload;
  int32_t kind, a, b, c, d;
  double x, y, z, w;
} ScoopAndroidInput;
#endif
