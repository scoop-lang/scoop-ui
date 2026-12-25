#include <android/log.h>
#include <android/looper.h>
#include <limits.h>
#include <scoop_app.h>
#include <scoop_window_android.h>
#include <unistd.h>

typedef struct {
  ALooper *loop;
  void (*report_error)(const uint8_t *, int64_t);
} HostApi;
typedef struct {
  int32_t (*invoke)(int32_t, const ScoopAndroidInput *, void *);
  void *context;
} SceneApi;

// The JNI bridge and the native-app module both live for the process lifetime.
// Only the Android main thread enters the scene.
static SceneApi scene;

static void report_error(const uint8_t *text, int64_t length) {
  __android_log_print(ANDROID_LOG_ERROR, "ScoopGallery", "%.*s",
                      length > INT_MAX ? INT_MAX : (int)length,
                      (const char *)text);
}

static jint dispatch(JNIEnv *env, jobject view, jint op, jint a, jint b, jint c,
                     jint d, jdouble x, jdouble y, jdouble z, jdouble w,
                     jobject payload) {
  if (getpid() != gettid())
    return -1;
  if (!scene.invoke) {
    HostApi host = {ALooper_forThread(), report_error};
    ScoopAppError error = {0};
    if (!host.loop ||
        scoop_app_init(&host, &scene, &error) != SCOOP_APP_INIT_OK) {
      if (error.bytes)
        report_error(error.bytes, (int64_t)error.length);
      return -1;
    }
  }
  const ScoopAndroidInput input = {env, view, payload, op, a, b,
                                   c,   d,    x,       y,  z, w};
  return scene.invoke(op, &input, scene.context);
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) {
  (void)reserved;
  JNIEnv *env;
  if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK)
    return JNI_ERR;
  jclass type = (*env)->FindClass(env, "org/scooplang/window/ScoopView");
  if (!type)
    return JNI_ERR;
  const JNINativeMethod methods[] = {
      {"dispatch", "(IIIIIDDDDLjava/lang/Object;)I", (void *)dispatch}};
  int result = (*env)->RegisterNatives(env, type, methods, 1);
  (*env)->DeleteLocalRef(env, type);
  return result == JNI_OK ? JNI_VERSION_1_6 : JNI_ERR;
}
