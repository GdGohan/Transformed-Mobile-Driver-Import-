#!/usr/bin/env python3
"""Adiciona o front end Android (GdGohan Edition) ao clone. Uso: python3 patch.py <pasta_do_repo>"""
import pathlib, sys

root = pathlib.Path(sys.argv[1]).resolve()

def edit(rel, old, new):
    p = root / rel
    s = p.read_text()
    if new in s:
        return
    if old not in s:
        sys.exit(f"patch.py: trecho não encontrado em {rel}: {old!r} (o upstream mudou)")
    p.write_text(s.replace(old, new, 1))

def write(rel, text):
    p = root / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text)

MAIN = r'''// Front end Android (NativeActivity) - GdGohan Edition
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <adrenotools/driver.h>
#include <vulkan/vulkan.h>
#include <sys/resource.h>
#include <string>
#include <android/log.h>
#include <android/sensor.h>
#include <android_native_app_glue.h>
#include <dlfcn.h>
#include <initializer_list>
#include <jni.h>
#include <pthread.h>
#include <atomic>
#include <fstream>
#include <map>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include "android/android.h"
#include "audio_sink.h"
#include "game_app.h"
#include "gl_bridge.h"
#include "host_config.h"
#include "host_thread.h"
#include "zip_extract.h"
#include <dlfcn.h>
#include <initializer_list>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

namespace guest { void gl_replace_window(void* window); }

namespace A = guest::android;
extern "C" void (*guest_fatal_hook)(const char* msg);

// ---- registro de crash no log.txt (equivalente ao ios_crash.mm) ----
namespace {
struct Trace { int n; };
void print_pc(int i, uintptr_t pc) {
    Dl_info d{};
    if (dladdr((void*)pc, &d) && d.dli_fname)
        dprintf(2, "  #%02d %s +0x%lx %s\n", i, d.dli_fname, (unsigned long)(pc - (uintptr_t)d.dli_fbase),
                d.dli_sname ? d.dli_sname : "");
    else
        dprintf(2, "  #%02d %p\n", i, (void*)pc);
}
_Unwind_Reason_Code on_frame(_Unwind_Context* c, void* arg) {
    Trace* t = (Trace*)arg;
    const uintptr_t pc = _Unwind_GetIP(c);
    if (pc) print_pc(t->n++, pc);
    return t->n < 40 ? _URC_NO_REASON : _URC_END_OF_STACK;
}
void backtrace_log() { Trace t{0}; _Unwind_Backtrace(on_frame, &t); }
struct sigaction g_old[NSIG];
void on_signal(int sig, siginfo_t* si, void* uc) {
    dprintf(2, "*** CRASH sinal %d, endereco %p\n", sig, si ? si->si_addr : nullptr);
#if defined(__aarch64__)
    const auto& m = ((ucontext_t*)uc)->uc_mcontext;
    print_pc(90, m.pc);        // onde falhou
    print_pc(91, m.regs[30]);  // quem chamou
#endif
    backtrace_log();
    sigaction(sig, &g_old[sig], nullptr);  // devolve ao Android (tombstone)
    raise(sig);
}
void on_guest_fatal(const char* msg) {
    dprintf(2, "*** ERRO FATAL do jogo: %s\n", msg);
    backtrace_log();
}
void install_crash_log() {
    struct sigaction a{};
    a.sa_sigaction = on_signal;
    a.sa_flags = SA_SIGINFO;
    for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(sig, &a, &g_old[sig]);
    guest_fatal_hook = on_guest_fatal;
}
}  // namespace
namespace {
android_app* g_app;
bool g_booted = false;
int g_es = 2;
int g_rotation = 1, g_steer = -1;
ANativeWindow* g_window = nullptr;
std::string g_settings;

// ---- Java (metodos estaticos da LauncherActivity) ----
pthread_key_t g_env_key;
JNIEnv* env() {
    JNIEnv* e = nullptr;
    if (g_app->activity->vm->GetEnv((void**)&e, JNI_VERSION_1_6) == JNI_OK) return e;
    g_app->activity->vm->AttachCurrentThread(&e, nullptr);
    pthread_setspecific(g_env_key, e);  // solta a thread quando ela terminar
    return e;
}
jclass g_java;
jmethodID g_text, g_vibrate, g_rot;
void java_init() {
    pthread_key_create(&g_env_key, [](void*) { g_app->activity->vm->DetachCurrentThread(); });
    JNIEnv* e = env();
    jobject act = g_app->activity->clazz;
    jobject loader = e->CallObjectMethod(act, e->GetMethodID(e->GetObjectClass(act), "getClassLoader", "()Ljava/lang/ClassLoader;"));
    jclass cl = (jclass)e->CallObjectMethod(loader,
        e->GetMethodID(e->GetObjectClass(loader), "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"),
        e->NewStringUTF("gg.gdgohan.saart.LauncherActivity"));
    g_java = (jclass)e->NewGlobalRef(cl);
    g_text = e->GetStaticMethodID(g_java, "text", "([BF)[B");
    g_vibrate = e->GetStaticMethodID(g_java, "vibrate", "(Landroid/content/Context;I)V");
    g_rot = e->GetStaticMethodID(g_java, "rotation", "(Landroid/app/Activity;)I");
}
struct Sink : guest::AudioSink {
    jobject track = nullptr;
    jmethodID write_id = nullptr, release_id = nullptr, under_id = nullptr;
    uint64_t next_report = 0;
    int bytes_per_frame = 4;
    guest::AudioSinkStats st;
    ~Sink() override {
        if (!track) return;
        env()->CallVoidMethod(track, release_id);
        env()->DeleteGlobalRef(track);
    }
    bool write(const void* pcm, uint32_t frames) override {
        st.frames_written += frames;
        JNIEnv* e = env();
        const jsize n = (jsize)(frames * bytes_per_frame);
        jbyteArray a = e->NewByteArray(n);
        e->SetByteArrayRegion(a, 0, n, (const jbyte*)pcm);
        const int w = e->CallIntMethod(track, write_id, a, 0, n);
        e->DeleteLocalRef(a);
        if (under_id && st.frames_written >= next_report) {  // ~a cada 5 s de som
            next_report = st.frames_written + 240000;
            fprintf(stderr, "[audio] bloco de %u frames, underruns do aparelho: %d\n", frames, e->CallIntMethod(track, under_id));
        }
        return w >= 0;
    }
    guest::AudioSinkStats stats() const override { return st; }
};
std::unique_ptr<guest::AudioSink> make_sink(int rate, int ch, int bits, std::string* err) {
    setpriority(PRIO_PROCESS, 0, -16);  // thread de audio: prioridade de audio do Android
    JNIEnv* e = env();
    jobject t = bits == 16 ? e->CallStaticObjectMethod(g_java, e->GetStaticMethodID(g_java, "audio", "(II)Landroid/media/AudioTrack;"), rate, ch) : nullptr;
    if (e->ExceptionCheck() || !t) { e->ExceptionClear(); *err = "AudioTrack falhou"; return nullptr; }
    auto k = std::make_unique<Sink>();
    k->bytes_per_frame = ch * 2;
    k->track = e->NewGlobalRef(t);
    jclass c = e->GetObjectClass(t);
    k->write_id = e->GetMethodID(c, "write", "([BII)I");
    k->release_id = e->GetMethodID(c, "release", "()V");
    k->under_id = e->GetMethodID(c, "getUnderrunCount", "()I");  // Android 7+
    if (e->ExceptionCheck()) { e->ExceptionClear(); k->under_id = nullptr; }
    e->DeleteLocalRef(c);
    e->DeleteLocalRef(t);
    return k;
}
bool rasterize(const std::string& s, float size, int* w, int* h, std::vector<uint8_t>* mask) {
    *w = *h = 0;
    mask->clear();
    if (s.empty()) return true;
    JNIEnv* e = env();
    if (e->PushLocalFrame(8) != 0) return false;
    jbyteArray in = e->NewByteArray((jsize)s.size());
    e->SetByteArrayRegion(in, 0, (jsize)s.size(), (const jbyte*)s.data());
    jbyteArray out = (jbyteArray)e->CallStaticObjectMethod(g_java, g_text, in, size);
    bool ok = !e->ExceptionCheck() && out;
    if (!ok) e->ExceptionClear();
    else {
        std::vector<uint8_t> v((size_t)e->GetArrayLength(out));
        e->GetByteArrayRegion(out, 0, (jsize)v.size(), (jbyte*)v.data());
        *w = v[0] | v[1] << 8;
        *h = v[2] | v[3] << 8;
        mask->assign(v.begin() + 4, v.end());
    }
    e->PopLocalFrame(nullptr);
    return ok;
}
void rumble() {
    static int last = 0, tick = 0;
    float amp = 0, sharp = 0;
    bool engine = false;
    int v = g_booted && !app::paused() && guest::gl_rumble_mix(&amp, &sharp, &engine) ? (int)(amp * 255) : 0;
    if (v > 255) v = 255;
    if (v < 12) v = 0;
    if ((v == 0 && last == 0) || (v != 0 && ++tick < 3 && abs(v - last) < 40)) return;
    tick = 0;
    last = v;
    env()->CallStaticVoidMethod(g_java, g_vibrate, g_app->activity->clazz, v);
}
void poll_rotation() {
    static int n = 0;
    if (n++ % 30 == 0) g_rotation = env()->CallStaticIntMethod(g_java, g_rot, g_app->activity->clazz);
}

// ---- opcoes gravadas pelo menu EXTRA OPTIONS do jogo ----
std::map<std::string, double> g_saved;
void load_settings() {
    std::ifstream f(g_settings);
    std::string k;
    double v;
    while (f >> k >> v) g_saved[k] = v;
}
void save_value(const char* key, double v, bool) {
    g_saved[key] = v;
    std::ofstream f(g_settings, std::ios::trunc);
    for (auto& kv : g_saved) f << kv.first << ' ' << kv.second << '\n';
}
double saved(const char* k, double def) {
    auto it = g_saved.find(k);
    return it == g_saved.end() ? def : it->second;
}
void apply_config(guest::HostConfig& c) {
    // valores fixos iguais aos do front end iOS
    c.ui_fit = true;
    // bloco fixo do front end iOS (platform/ios/ios_app.mm)
    c.gpu_profile = 4;
    c.aniso = 16, c.aniso_force = 16;
    c.shadow_cache = true, c.slope_share = true;
    c.dbg_glint = true, c.dbg_vertex_alpha = true, c.dbg_live_lights = true, c.dbg_vita_tonemap = true;
    c.tonemap_bias = 1.3f, c.tonemap_vibrance = 0.0f, c.tone_saturation = 1.1f;
    c.highlight_strength = 0.25f, c.light_gain = 2.0f, c.shadow_strength = 0.7f, c.shadow_near = 45.0f;
    c.paint_reflect = 2.0f, c.fov_scale = (float)saved("fov_scale", 1.3);
    c.menu_light = 1.5f, c.menu_shine = 6.0f, c.object_light = 0.8f;
    c.pvs_sector_culling = true, c.dbg_track_specular = true, c.dbg_water13 = true;
    c.hud_park_cull = true, c.bridge_reveal = true, c.colour_grading = true, c.blue_shift = true, c.heat_response = true;
    c.shade_tint = 1.0f, c.normal_maps = true, c.sun_lit = true, c.normal_flip = false;
    c.haze = true, c.haze_level = 0.5f, c.haze_amount = 0.4f;
    c.shadow_far_trim = false, c.shadow_trim_dist = 250.0f, c.shadow_soft_mul = 1.6f;
    c.contact_shade = true, c.contact_strength = 0.9f;
    c.pc_water = true, c.water_swells = 1.0f, c.wave_size = 3.0f, c.wave_strength = 2.0f, c.water_sparkle = 0.5f;
    c.water_flow_rot = 0, c.water_waves = 2.0f, c.expert_speed = 1.25f;
    c.motion_blur = 0;
    c.bloom_strength = (float)saved("bloom_strength", 0.5);
    c.radial_blur_reach = 1.0f;
    c.fsr_sharpness = (float)saved("fsr_sharpness", 1.0);
    c.ssao_pc = true, c.ssao_scale = 2, c.ssao_radius = 2.0f, c.ssao_strength = 1.5f, c.ssao_strength_base = 0.749f;
    c.haze_strength = 1.0f, c.shadow_ambient = 0.25f, c.point_light_gain = 1.0f, c.kart_sun = 0.3f;
    c.normal_strength = 0.5f, c.tone_contrast = 1.0f;
    c.pc_falloff = true, c.auto_exposure = true, c.shadow_depth16 = false;
    // ajustaveis; sombras e AO comecam desligados (GPUs modestas)
    const int shadow = (int)saved("shadow_level", 0), ao = (int)saved("ao_level", 0);
    c.shadows = shadow > 0;
    c.sun_only = shadow <= 0;
    c.shadow_quality = (float)(shadow < 1 ? 1 : shadow);
    c.ssao = ao > 0;
    c.ao_quarter = ao == 1;
    c.hdr = saved("hdr", 0) != 0;
    c.edr_peak = c.edr_scene = 0.0f;  // sem tela HDR neste front end
    c.render_scale = (float)saved("render_scale", 0.7);
    c.render_mp_cap = (float)saved("render_mp_cap", 1.2);
    c.race_fps = (float)saved("fps", 60);
    c.aa_mode = (float)saved("aa_mode", 1);
    if (c.aa_mode > 5) c.aa_mode = 1;  // MetalFX nao existe no Android
    c.fsr = saved("fsr", 0) != 0;
    c.bloom = saved("bloom_pc", 1) != 0;
    c.bloom_pc = c.bloom != 0;
    c.radial_blur = saved("radial_blur", 1) != 0;
    c.show_fps = saved("show_fps", 0) != 0;
    c.rumble = saved("rumble", 1) != 0;
    c.foliage = saved("foliage", 1) > 0.5 ? 1.0f : 0.0f;
    c.button_alpha = (float)saved("button_alpha", 1);
    c.sdr_brightness = (float)saved("sdr_brightness", 1);
    c.ssao_timing = saved("perf_timing", 0) != 0;
    auto& m = c.settings;
    m.shadow_level = (float)shadow, m.ao_level = (float)ao;
    m.render_scale = (float)saved("render_scale", 0.7);
    m.hdr = c.hdr != 0;
    m.full_width = true;  // a tela inteira ja e usada
    c.save_value = save_value;
}

// O jogo pede contexto ES 2; tenta ES 3 (efeitos do port) e cai para ES 2.
// o driver aceita esta GPU? cria uma instancia Vulkan 1.1 e procura um dispositivo
bool driver_works(void* vk, uint32_t* version) {
    auto gipa = (PFN_vkGetInstanceProcAddr)dlsym(vk, "vkGetInstanceProcAddr");
    if (!gipa) return false;
    auto create = (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
    if (!create) return false;
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_MAKE_VERSION(1, 1, 0);
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance inst = VK_NULL_HANDLE;
    const VkResult r = create(&ci, nullptr, &inst);
    if (r != VK_SUCCESS) { fprintf(stderr, "[driver] vkCreateInstance = %d\n", (int)r); return false; }
    auto devices = (PFN_vkEnumeratePhysicalDevices)gipa(inst, "vkEnumeratePhysicalDevices");
    auto destroy = (PFN_vkDestroyInstance)gipa(inst, "vkDestroyInstance");
    uint32_t n = 0;
    bool ok = devices && devices(inst, &n, nullptr) == VK_SUCCESS && n > 0;
    if (ok) {
        std::vector<VkPhysicalDevice> list(n);
        auto props = (PFN_vkGetPhysicalDeviceProperties)gipa(inst, "vkGetPhysicalDeviceProperties");
        ok = props && devices(inst, &n, list.data()) == VK_SUCCESS;
        if (ok) {
            VkPhysicalDeviceProperties p{};
            props(list[0], &p);
            *version = p.apiVersion;
            fprintf(stderr, "[driver] %s: Vulkan %u.%u\n", p.deviceName, VK_VERSION_MAJOR(p.apiVersion),
                    VK_VERSION_MINOR(p.apiVersion));
        }
    }
    if (destroy) destroy(inst, nullptr);
    return ok;
}
// Driver Vulkan importado (Turnip / PanVK): o ANGLE recebe o libvulkan aberto pelo adrenotools
void load_custom_driver(const std::string& internal) {
    const std::string dir = internal + "/driver/";
    std::ifstream f(dir + "name.txt");
    std::string name;
    if (!std::getline(f, name) || name.empty()) return;
    Dl_info d{};
    if (!dladdr((void*)&load_custom_driver, &d) || !d.dli_fname) return;
    std::string hooks = d.dli_fname;
    hooks.erase(hooks.rfind('/') + 1);
    // o Turnip/Mesa escreve no log.txt o motivo de uma falha na inicializacao
    setenv("MESA_LOG", "file", 1);
    setenv("TU_DEBUG", "startup,noconform", 1);  // noconform: libera Vulkan 1.1+ na a610
    void* vk = adrenotools_open_libvulkan(RTLD_NOW, ADRENOTOOLS_DRIVER_CUSTOM, internal.c_str(), hooks.c_str(),
                                          dir.c_str(), name.c_str(), nullptr, nullptr);
    if (!vk) {
        fprintf(stderr, "[driver] %s nao abriu (exige Android 9+): usando o driver do aparelho\n", name.c_str());
        return;
    }
    uint32_t version = 0;
    if (!driver_works(vk, &version)) {
        fprintf(stderr, "[driver] %s nao inicializou neste aparelho: usando o driver do aparelho\n", name.c_str());
        return;
    }
    char h[32];
    snprintf(h, sizeof h, "%p", vk);
    setenv("SAART_LIBVULKAN_HANDLE", h, 1);
    fprintf(stderr, "[driver] pedido: %s (confira o GL_RENDERER abaixo)\n", name.c_str());
}
decltype(&eglCreateContext) g_create_context = nullptr;
EGLContext create_context(EGLDisplay d, EGLConfig c, EGLContext share, const EGLint*) {
    const EGLint a[] = {EGL_CONTEXT_CLIENT_VERSION, g_es, EGL_NONE};
    return g_create_context(d, c, share, a);
}
bool g_angle = false;  // ANGLE (GLES sobre Vulkan) em vez do driver do aparelho
void* get_proc(const char* name) {
    static void* libs[3];
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        if (g_angle) {
            libs[0] = dlopen("libEGL_angle.so", RTLD_NOW | RTLD_LOCAL);
            libs[1] = dlopen("libGLESv2_angle.so", RTLD_NOW | RTLD_LOCAL);
            if (!libs[0] || !libs[1]) {
                fprintf(stderr, "[angle] nao carregou (%s): usando o OpenGL ES do aparelho\n", dlerror());
                g_angle = false;
                libs[0] = libs[1] = nullptr;
            } else {
                // se o ANGLE nao inicializa, volta ao OpenGL ES do aparelho em vez de fechar
                auto display = (decltype(&eglGetDisplay))dlsym(libs[0], "eglGetDisplay");
                auto init = (decltype(&eglInitialize))dlsym(libs[0], "eglInitialize");
                if (display && init && init(display(EGL_DEFAULT_DISPLAY), nullptr, nullptr)) {
                    fprintf(stderr, "[angle] carregado\n");
                } else {
                    fprintf(stderr, "[angle] nao inicializou: usando o OpenGL ES do aparelho\n");
                    g_angle = false;
                    libs[0] = libs[1] = nullptr;
                }
            }
        }
        if (!g_angle) {
            libs[0] = dlopen("libEGL.so", RTLD_NOW);
            libs[1] = dlopen("libGLESv3.so", RTLD_NOW);
            libs[2] = dlopen("libGLESv2.so", RTLD_NOW);
        }
    }
    if (!std::strcmp(name, "eglCreateContext")) {
        g_create_context = (decltype(&eglCreateContext))dlsym(libs[0], name);
        return (void*)&create_context;
    }
    for (void* l : libs)
        if (l) if (void* p = dlsym(l, name)) return p;
    if (g_angle) {
        auto gpa = (void* (*)(const char*))dlsym(libs[0], "eglGetProcAddress");
        return gpa ? gpa(name) : nullptr;
    }
    return (void*)eglGetProcAddress(name);
}
int probe_es() {
    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(d, nullptr, nullptr);
    const EGLint ca[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_NONE};
    EGLConfig c; EGLint n = 0;
    if (!eglChooseConfig(d, ca, &c, 1, &n) || n < 1) return 2;
    const EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext x = eglCreateContext(d, c, EGL_NO_CONTEXT, xa);
    if (x == EGL_NO_CONTEXT) return 2;
    eglDestroyContext(d, x);
    return 3;
}

void on_cmd(android_app* a, int32_t cmd) {
    if (cmd == APP_CMD_INIT_WINDOW && a->window) {
        // a janela antiga morre ao minimizar: entrega a nova para a thread de desenho
        if (g_window) guest::gl_replace_window(a->window);
        g_window = a->window;
    }
    if (!g_booted) return;
    if (cmd == APP_CMD_PAUSE) app::request_pause();
    if (cmd == APP_CMD_RESUME) app::request_resume();
}
int32_t on_input(android_app*, AInputEvent* e) {
    if (!g_booted) return 0;
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
        int k = AKeyEvent_getKeyCode(e);
        if (k == AKEYCODE_VOLUME_UP || k == AKEYCODE_VOLUME_DOWN) return 0;
        if ((AInputEvent_getSource(e) & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD) guest::gl_set_gamepad_connected(true);
        A::push_key(AKeyEvent_getAction(e), k);
        return 1;
    }
    if ((AInputEvent_getSource(e) & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
        float ax[48];
        for (int i = 0; i < 48; ++i) ax[i] = AMotionEvent_getAxisValue(e, i, 0);
        guest::gl_set_gamepad_connected(true);
        A::push_joystick(ax);
        return 1;
    }
    int raw = AMotionEvent_getAction(e), act = raw & AMOTION_EVENT_ACTION_MASK;
    size_t idx = (raw & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    auto send = [&](int a, size_t i) {
        A::push_touch(a, AMotionEvent_getPointerId(e, i), AMotionEvent_getX(e, i), AMotionEvent_getY(e, i));
    };
    guest::gl_set_gamepad_connected(false);  // tocou na tela: botoes de toque voltam
    const float W = (float)guest::host_config().width, H = (float)guest::host_config().height;
    for (size_t i = 0; i < AMotionEvent_getPointerCount(e); ++i) {
        const int id = AMotionEvent_getPointerId(e, i);
        const float x = AMotionEvent_getX(e, i) / W, y = AMotionEvent_getY(e, i) / H;
        const bool down = (act == AMOTION_EVENT_ACTION_DOWN || act == AMOTION_EVENT_ACTION_POINTER_DOWN) && i == idx;
        const bool up = act == AMOTION_EVENT_ACTION_CANCEL ||
                        ((act == AMOTION_EVENT_ACTION_UP || act == AMOTION_EVENT_ACTION_POINTER_UP) && i == idx);
        if (down && g_steer < 0 && x < 0.5f) g_steer = id;
        if (id == g_steer) {
            guest::gl_set_steer_touch(x, y, !up);
            if (up) g_steer = -1;
        }
    }
    if (act == AMOTION_EVENT_ACTION_MOVE) for (size_t i = 0; i < AMotionEvent_getPointerCount(e); ++i) send(2, i);
    else if (act == AMOTION_EVENT_ACTION_DOWN || act == AMOTION_EVENT_ACTION_POINTER_DOWN) send(0, idx);
    else send(1, idx);
    return 1;
}
ASensorEventQueue* g_sensors;
void pump(int timeout) {
    int ev; android_poll_source* src;
    while (ALooper_pollOnce(timeout, nullptr, &ev, (void**)&src) >= 0) {
        if (src) src->process(g_app, src);
        if (ev == LOOPER_ID_USER) {
            ASensorEvent s;
            while (ASensorEventQueue_getEvents(g_sensors, &s, 1) > 0)
            {
                const float x = s.acceleration.x, y = s.acceleration.y;
                const float up[4] = {y, x, -y, -x}, right[4] = {x, -y, -x, y};
                A::set_accelerometer(up[g_rotation & 3], -right[g_rotation & 3], s.acceleration.z);
            }
        }
        if (g_app->destroyRequested) _exit(0);
        timeout = 0;
    }
}
}  // namespace

void android_main(android_app* state) {
    g_app = state;
    java_init();
    state->onAppCmd = on_cmd;
    state->onInputEvent = on_input;
    while (!state->window) pump(-1);
    std::string base = state->activity->externalDataPath;
    for (const char* d : {"/original", "/original/obb", "/original/lib", "/original/lib/armeabi-v7a", "/userdata"})
        mkdir((base + d).c_str(), 0770);
    chdir(base.c_str());
    freopen((base + "/log.txt").c_str(), "w", stderr);
    setvbuf(stderr, nullptr, _IOLBF, 0);
    install_crash_log();

    ASensorManager* sm = ASensorManager_getInstance();
    g_sensors = ASensorManager_createEventQueue(sm, state->looper, LOOPER_ID_USER, nullptr, nullptr);
    if (const ASensor* acc = ASensorManager_getDefaultSensor(sm, ASENSOR_TYPE_ACCELEROMETER)) {
        ASensorEventQueue_enableSensor(g_sensors, acc);
        ASensorEventQueue_setEventRate(g_sensors, acc, 16666);
    }

    // O boot roda numa thread com pilha grande (o codigo recompilado usa a pilha do host).
    // O looper continua nesta thread; o ciclo de vida e entregue pela thread do jogo.
    g_es = probe_es();
    auto& cfg = guest::host_config();
    cfg.original_dir = base + "/original";
    cfg.run_dir = base + "/userdata";
    cfg.addon_file = cfg.original_dir + "/SAARTplus.zip";  // opcional (SASRT+); sem o arquivo usa so o OBB
    cfg.gamepad = true;
    cfg.width = ANativeWindow_getWidth(state->window);
    cfg.height = ANativeWindow_getHeight(state->window);
    cfg.gl = guest::HostConfig::Gl::kHost;
    g_settings = cfg.run_dir + "/port_settings.txt";
    load_settings();
    apply_config(cfg);
    A::set_text_rasterizer(rasterize);
    const bool es2 = access((base + "/es2").c_str(), F_OK) == 0;
    if (es2) g_es = 2;
    if (es2 || access((base + "/compat").c_str(), F_OK) == 0) {
        // modo de teste: sem os efeitos do port, e todo erro GL vai para o log
        cfg.sun_lit = cfg.sun_only = cfg.pc_water = cfg.normal_maps = cfg.haze = cfg.contact_shade = false;
        cfg.fsr = cfg.blue_shift = cfg.colour_grading = cfg.radial_blur = cfg.dbg_vita_tonemap = false;
        cfg.dbg_live_lights = cfg.dbg_glint = cfg.dbg_track_specular = false;
        cfg.shadows = cfg.ssao = cfg.bloom = cfg.hdr = 0;
        cfg.bloom_pc = false;
        cfg.aa_mode = cfg.kart_sun = 0.0f;
        fprintf(stderr, "[teste] modo de compatibilidade\n");
    }
    if (access((base + "/noaddon").c_str(), F_OK) == 0) {
        cfg.addon_file.clear();
        fprintf(stderr, "[teste] sem SASRT+\n");
    }
    if (!cfg.addon_file.empty() && access(cfg.addon_file.c_str(), F_OK) != 0) cfg.addon_file.clear();
    if (access((base + "/lite").c_str(), F_OK) == 0) {
        // aparelhos fracos: sem os efeitos do port, resolucao menor, 30 FPS
        cfg.sun_lit = cfg.sun_only = cfg.pc_water = cfg.normal_maps = cfg.haze = cfg.contact_shade = false;
        cfg.colour_grading = cfg.radial_blur = cfg.port_shaders = cfg.bloom_pc = false;
        cfg.shadows = cfg.ssao = cfg.bloom = cfg.hdr = 0;
        cfg.render_scale = 0.5f, cfg.race_fps = 30.0f, cfg.aa_mode = 0.0f, cfg.fsr = false;
        cfg.foliage = cfg.kart_sun = 0.0f;
        cfg.paint_reflect = 1.0f, cfg.gpu_profile = 1;
        fprintf(stderr, "[teste] modo leve\n");
    }
    if (es2 || g_es == 2 || access((base + "/compat").c_str(), F_OK) == 0)
        cfg.port_shaders = false;  // sem os efeitos, os shaders com brilho por pixel nao ligam
    if (g_es == 2) { cfg.save_value = nullptr; cfg.aa_mode = 0.0f; cfg.fsr = false; cfg.sun_lit = false; cfg.pc_water = false; cfg.normal_maps = false;
                     cfg.ssao = cfg.shadows = cfg.bloom = cfg.motion_blur = 0; }
    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);

    g_angle = access((base + "/angle").c_str(), F_OK) == 0;
    if (g_angle) {
        setenv("ANGLE_DEFAULT_PLATFORM", "vulkan", 1);
        load_custom_driver(state->activity->internalDataPath);
    }
    static guest::GlPlatform gl;
    gl.get_proc = get_proc;
    gl.native_display = (void*)EGL_DEFAULT_DISPLAY;
    gl.native_window = state->window;
    guest::gl_set_platform(gl);
    guest::set_audio_sink_factory(make_sink);

    std::string lib = cfg.original_dir + "/lib/armeabi-v7a/libASN_App_Android_10_Unity.so", err;
    if (access(lib.c_str(), R_OK) != 0 &&
        !app::zip_extract(cfg.original_dir + "/game.apk", "lib/armeabi-v7a/libASN_App_Android_10_Unity.so", lib, &err)) {
        __android_log_print(ANDROID_LOG_ERROR, "saart", "coloque game.apk em %s (%s)", cfg.original_dir.c_str(), err.c_str());
        fprintf(stderr, "coloque game.apk em original/ e o .obb em original/obb/: %s\n", err.c_str());
        ANativeActivity_finish(state->activity);
        for (;;) pump(-1);
    }
    guest::HostThread game([lib] {
        app::BootOptions o; o.lib_path = lib;
        std::string e;
        if (!app::boot(o, &e)) { fprintf(stderr, "boot falhou: %s\n", e.c_str()); _exit(1); }
        g_booted = true;
        while (!A::finish_requested()) { app::process_lifecycle(); usleep(10000); }
        _exit(0);
    });
    for (;;) {
        pump(16);
        poll_rotation();
        rumble();
    }
}
'''

JAVA = r'''package gg.gdgohan.saart;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.content.Context;
import android.graphics.Bitmap;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.os.Build;
import android.widget.CheckBox;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.os.VibrationEffect;
import android.os.Vibrator;
import java.nio.ByteBuffer;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/** Tela inicial: importa APK, OBB e SASRT+.zip com o seletor do Android. */
public class LauncherActivity extends Activity {
    /** A NativeActivity do jogo em tela cheia imersiva: sem barras de status e de navegacao. */
    public static class Game extends android.app.NativeActivity {
        @Override
        protected void onCreate(android.os.Bundle state) {
            super.onCreate(state);
            if (Build.VERSION.SDK_INT >= 28) {  // usa a area do recorte (notch / camera)
                WindowManager.LayoutParams lp = getWindow().getAttributes();
                lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
                getWindow().setAttributes(lp);
            }
            immersive();  // antes de a janela existir, para o jogo ja nascer no tamanho final
        }

        @Override
        public void onWindowFocusChanged(boolean focus) {
            super.onWindowFocusChanged(focus);
            if (focus) immersive();  // volta a esconder depois de um dialogo ou de um deslize
        }

        private void immersive() {
            if (getActionBar() != null) getActionBar().hide();
            getWindow().getDecorView().setSystemUiVisibility(
                    android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | android.view.View.SYSTEM_UI_FLAG_FULLSCREEN
                    | android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    static final int OBB = 2, ADDON = 3, DRIVER = 5, EXPORT_SAVE = 6, IMPORT_SAVE = 7;
    static final String LIB = "lib/armeabi-v7a/libASN_App_Android_10_Unity.so";
    static volatile boolean busy;
    TextView status;
    final Button[] picks = new Button[3];
    Button play;

    /** Texto do jogo: 4 bytes (largura, altura) + mascara de cobertura. */
    static byte[] text(byte[] utf8, float size) throws Exception {
        String s = new String(utf8, "UTF-8");
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setTextSize(size);
        Paint.FontMetrics m = p.getFontMetrics();
        int w = (int) Math.ceil(p.measureText(s)), h = (int) Math.ceil(m.descent - m.ascent);
        if (w <= 0 || h <= 0 || w > 4096 || h > 1024) return new byte[4];
        Bitmap b = Bitmap.createBitmap(w, h, Bitmap.Config.ALPHA_8);
        new Canvas(b).drawText(s, 0, -m.ascent, p);
        int row = b.getRowBytes();
        ByteBuffer px = ByteBuffer.allocate(row * h);
        b.copyPixelsToBuffer(px);
        byte[] out = new byte[4 + w * h];
        out[0] = (byte) w; out[1] = (byte) (w >> 8); out[2] = (byte) h; out[3] = (byte) (h >> 8);
        for (int y = 0; y < h; y++) System.arraycopy(px.array(), y * row, out, 4 + y * w, w);
        b.recycle();
        return out;
    }

    static void vibrate(Context c, int amplitude) {
        Vibrator v = (Vibrator) c.getSystemService(Context.VIBRATOR_SERVICE);
        if (v == null || !v.hasVibrator()) return;
        if (amplitude <= 0) v.cancel();
        else if (Build.VERSION.SDK_INT >= 26) v.vibrate(VibrationEffect.createOneShot(100, amplitude));
        else v.vibrate(100);
    }

    static AudioTrack audio(int rate, int ch) {
        int mask = ch == 1 ? AudioFormat.CHANNEL_OUT_MONO : AudioFormat.CHANNEL_OUT_STEREO;
        int min = AudioTrack.getMinBufferSize(rate, mask, AudioFormat.ENCODING_PCM_16BIT);
        AudioTrack t = new AudioTrack(AudioManager.STREAM_MUSIC, rate, mask, AudioFormat.ENCODING_PCM_16BIT,
                Math.max(min * 3, 16384), AudioTrack.MODE_STREAM);  // folga contra estalos
        t.play();
        return t;
    }

    void toggle(LinearLayout box, String label, String file) {
        final File f = new File(getExternalFilesDir(null), file);
        CheckBox c = new CheckBox(this);
        c.setText(label);
        c.setChecked(f.exists());
        c.setOnCheckedChangeListener((v, on) -> {
            try {
                f.getParentFile().mkdirs();
                if (on) f.createNewFile(); else f.delete();
            } catch (IOException e) {
                status.setText(e.getMessage());
            }
        });
        box.addView(c);
    }

    static int rotation(Activity a) {
        return a.getWindowManager().getDefaultDisplay().getRotation();
    }

    static String t(String pt, String en) {
        return Locale.getDefault().getLanguage().equals("pt") ? pt : en;
    }

    File original() { return new File(getExternalFilesDir(null), "original"); }
    File apk() { return new File(original(), "game.apk"); }
    File addon() { return new File(original(), "SAARTplus.zip"); }
    File tune() { return new File(original(), "SAARTplus_tune.zip"); }
    boolean hasObb() {
        String[] l = new File(original(), "obb").list();
        if (l != null) for (String n : l) if (n.toLowerCase(Locale.ROOT).endsWith(".obb")) return true;
        return false;
    }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(48, 48, 48, 48);
        status = new TextView(this);
        status.setTextSize(16);
        box.addView(status);
        String[] names = {t("Selecionar OBB", "Pick OBB"),
                          t("Selecionar SASRT+.zip (opcional)", "Pick SASRT+.zip (optional)"),
                          t("Selecionar SASRT+_tune.zip (se tiver)", "Pick SASRT+_tune.zip (if any)")};
        for (int i = 0; i < names.length; i++) {
            final int code = i + 2;
            picks[i] = new Button(this);
            picks[i].setText(names[i]);
            picks[i].setOnClickListener(v -> {
                Intent in = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                in.addCategory(Intent.CATEGORY_OPENABLE);
                in.setType("*/*");
                startActivityForResult(in, code);
            });
            box.addView(picks[i]);
        }
        play = new Button(this);
        play.setText(t("JOGAR", "PLAY"));
        play.setOnClickListener(v -> startActivity(new Intent(this, Game.class)));
        box.addView(play);
        toggle(box, t("Sem efeitos gráficos (mais rápido)", "No graphics effects (faster)"), "compat");
        toggle(box, t("Teste: sem SASRT+", "Test: without SASRT+"), "noaddon");
        toggle(box, t("Modo leve (aparelhos fracos)", "Light mode (slow devices)"), "lite");
        toggle(box, t("Forçar OpenGL ES 2.0", "Force OpenGL ES 2.0"), "es2");
        toggle(box, t("Usar ANGLE (Vulkan)", "Use ANGLE (Vulkan)"), "angle");
        toggle(box, t("99999 estrelas e moedas", "99999 stars and rings"), "userdata/cheat_99999");
        toggle(box, t("Liberar tudo", "Unlock everything"), "userdata/cheat_unlock");
        Button drv = new Button(this);
        drv.setText(t("Importar driver Turnip/PanVK (.zip, modo ANGLE)", "Import Turnip/PanVK driver (.zip, ANGLE mode)"));
        drv.setOnClickListener(v -> {
            Intent in = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            in.addCategory(Intent.CATEGORY_OPENABLE);
            in.setType("*/*");
            startActivityForResult(in, DRIVER);
        });
        box.addView(drv);
        Button noDrv = new Button(this);
        noDrv.setText(t("Remover driver importado", "Remove imported driver"));
        noDrv.setOnClickListener(v -> {
            clearDriver();
            refresh(t("Usando o driver do aparelho.", "Using the system driver."));
        });
        box.addView(noDrv);
        Button exp = new Button(this);
        exp.setText(t("Exportar save", "Export save"));
        exp.setOnClickListener(v -> {
            Intent in = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            in.addCategory(Intent.CATEGORY_OPENABLE);
            in.setType("application/zip");
            in.putExtra(Intent.EXTRA_TITLE, "SASRT-save.zip");
            startActivityForResult(in, EXPORT_SAVE);
        });
        box.addView(exp);
        Button imp = new Button(this);
        imp.setText(t("Importar save", "Import save"));
        imp.setOnClickListener(v -> {
            Intent in = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            in.addCategory(Intent.CATEGORY_OPENABLE);
            in.setType("*/*");
            startActivityForResult(in, IMPORT_SAVE);
        });
        box.addView(imp);
        Button log = new Button(this);
        log.setText(t("Copiar log", "Copy log"));
        log.setOnClickListener(v -> copyLog());
        box.addView(log);
        ScrollView sv = new ScrollView(this);
        sv.addView(box);
        setContentView(sv);
        prepareGame();
        refresh(null);
    }

    /** Copia o jogo embutido (assets/game.pak) para original/game.apk na 1a vez e apos atualizar. */
    void prepareGame() {
        if (busy) return;
        busy = true;
        new Thread(() -> {
            String err = null;
            try {
                String id;
                try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.InputStreamReader(getAssets().open("game.id")))) {
                    id = r.readLine();
                }
                File dir = original(), mark = new File(dir, "game.id");
                if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("mkdir");
                String have = null;
                if (mark.isFile()) try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(mark))) {
                    have = r.readLine();
                }
                if (!apk().isFile() || !id.equals(have)) {
                    File tmp = new File(dir, "game.part");
                    try (InputStream in = getAssets().open("game.pak"); OutputStream out = new FileOutputStream(tmp)) {
                        byte[] buf = new byte[1 << 20];
                        for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                    }
                    if (!tmp.renameTo(apk())) throw new IOException("rename");
                    new File(dir, LIB).delete();  // o nativo extrai de novo
                    try (OutputStream o = new FileOutputStream(mark)) { o.write(id.getBytes("UTF-8")); }
                }
            } catch (Exception e) {
                err = t("Erro ao preparar o jogo: ", "Could not prepare the game: ") + e.getMessage();
            }
            final String m = err;
            busy = false;
            runOnUiThread(() -> refresh(m));
        }).start();
    }

    @Override protected void onResume() {
        super.onResume();
        refresh(null);
    }

    /** Ultimos 60 KB do log.txt na area de transferencia. */
    void copyLog() {
        try (java.io.RandomAccessFile f = new java.io.RandomAccessFile(new File(getExternalFilesDir(null), "log.txt"), "r")) {
            byte[] b = new byte[(int) Math.min(f.length(), 60000)];
            f.seek(f.length() - b.length);
            f.readFully(b);
            android.content.ClipboardManager cm = (android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
            cm.setPrimaryClip(android.content.ClipData.newPlainText("log", new String(b, "UTF-8")));
            refresh(t("Log copiado.", "Log copied."));
        } catch (Exception e) {
            refresh(t("Sem log: ", "No log: ") + e.getMessage());
        }
    }

    void refresh(String msg) {
        boolean a = apk().isFile(), o = hasObb(), z = addon().isFile();
        status.setText(t("Jogo: ", "Game: ") + (a && !busy ? "OK" : "...") + "\nOBB: " + (o ? "OK" : "-") + "\nSASRT+: " + (z ? "OK" : "-")
                + "\nDriver: " + (driverName() == null ? t("do aparelho", "system") : driverName())
                + (msg == null ? "" : "\n\n" + msg));
        for (Button p : picks) p.setEnabled(!busy);
        play.setEnabled(!busy && a && o);
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null || busy) return;
        Uri uri = data.getData();
        busy = true;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        refresh(t("Copiando... nao feche o app", "Copying... keep the app open"));
        new Thread(() -> {
            String msg;
            try {
                if (code == EXPORT_SAVE) {
                    exportSave(uri);
                    msg = t("Save exportado.", "Save exported.");
                } else if (code == IMPORT_SAVE) {
                    importSave(uri);
                    msg = t("Save importado.", "Save imported.");
                } else {
                    importFile(code, uri);
                    msg = t("Importado.", "Imported.");
                }
            } catch (Exception e) {
                msg = t("Erro: ", "Error: ") + e.getMessage();
            }
            final String m = msg;
            busy = false;
            runOnUiThread(() -> {
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                refresh(m);
            });
        }).start();
    }

    void importFile(int code, Uri uri) throws Exception {
        String name = "file";
        long size = 0;
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                name = c.getString(c.getColumnIndexOrThrow(OpenableColumns.DISPLAY_NAME));
                int s = c.getColumnIndex(OpenableColumns.SIZE);
                if (s >= 0) size = c.getLong(s);
            }
        }
        if (code == DRIVER) {
            if (!name.toLowerCase(Locale.ROOT).endsWith(".zip"))
                throw new IOException(t("escolha um arquivo .zip", "pick a .zip file"));
            importDriver(uri);
            return;
        }
        String ext = code == OBB ? ".obb" : ".zip";
        if (!name.toLowerCase(Locale.ROOT).endsWith(ext))
            throw new IOException(t("escolha um arquivo ", "pick a file ending in ") + ext);
        File obbDir = new File(original(), "obb");
        if (!obbDir.isDirectory() && !obbDir.mkdirs()) throw new IOException("mkdir");
        if (size > original().getUsableSpace()) throw new IOException(t("sem espaco livre", "not enough free space"));

        File tmp = new File(original(), "import.part");
        try {
            try (InputStream in = getContentResolver().openInputStream(uri);
                 OutputStream out = new FileOutputStream(tmp)) {
                byte[] buf = new byte[1 << 20];
                long done = 0, shown = 0;
                for (int n; (n = in.read(buf)) > 0; ) {
                    out.write(buf, 0, n);
                    done += n;
                    if (done - shown >= 32 << 20) {
                        shown = done;
                        final long mb = done >> 20;
                        runOnUiThread(() -> refresh(t("Copiando... ", "Copying... ") + mb + " MB"));
                    }
                }
            }
            new ZipFile(tmp).close();  // OBB e add-on sao zips

            File dest = addon();
            if (code == 4) dest = tune();
            // zip unico ja traz os ajustes: um tune antigo teria prioridade sobre ele
            if (code == ADDON) try (ZipFile z = new ZipFile(tmp)) {
                if (z.getEntry("data/hd/saartplus/tune_build.txt") != null) tune().delete();
            }
            if (code == OBB) {
                File[] old = obbDir.listFiles();
                if (old != null) for (File f : old) f.delete();
                dest = new File(obbDir, new File(name).getName());
            }
            if (!tmp.renameTo(dest)) throw new IOException("rename");
        } finally {
            tmp.delete();
        }
    }

    File saveDir() { return new File(getExternalFilesDir(null), "userdata"); }

    /** Fora do save: caches de shaders, opcoes de cheat e a copia parcial. */
    static boolean isSave(String name) {
        return !name.startsWith("saartplus_warm") && !name.startsWith("saartplus_cut") && !name.startsWith("cheat_");
    }

    void zipDir(File dir, String prefix, java.util.zip.ZipOutputStream z) throws IOException {
        File[] list = dir.listFiles();
        if (list == null) return;
        byte[] buf = new byte[1 << 16];
        for (File f : list) {
            if (!isSave(f.getName())) continue;
            if (f.isDirectory()) { zipDir(f, prefix + f.getName() + "/", z); continue; }
            z.putNextEntry(new ZipEntry(prefix + f.getName()));
            try (InputStream in = new java.io.FileInputStream(f)) {
                for (int n; (n = in.read(buf)) > 0; ) z.write(buf, 0, n);
            }
            z.closeEntry();
        }
    }

    void writeSave(OutputStream out) throws IOException {
        try (java.util.zip.ZipOutputStream z = new java.util.zip.ZipOutputStream(out)) {
            z.putNextEntry(new ZipEntry("sasrt_save.txt"));
            z.closeEntry();
            zipDir(saveDir(), "userdata/", z);
        }
    }

    void exportSave(Uri uri) throws IOException {
        writeSave(getContentResolver().openOutputStream(uri, "wt"));
    }

    void importSave(Uri uri) throws IOException {
        File tmp = new File(getExternalFilesDir(null), "save.part");
        byte[] buf = new byte[1 << 16];
        try {
            try (InputStream in = getContentResolver().openInputStream(uri); OutputStream out = new FileOutputStream(tmp)) {
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            }
            try (ZipFile z = new ZipFile(tmp)) {
                if (z.getEntry("sasrt_save.txt") == null)
                    throw new IOException(t("este zip nao e um save exportado", "this zip is not an exported save"));
                // copia do save atual, caso o importado seja o errado
                writeSave(new FileOutputStream(new File(getExternalFilesDir(null), "save_backup.zip")));
                String root = saveDir().getCanonicalPath() + File.separator;
                java.util.Enumeration<? extends ZipEntry> all = z.entries();
                while (all.hasMoreElements()) {
                    ZipEntry e = all.nextElement();
                    if (e.isDirectory() || !e.getName().startsWith("userdata/")) continue;
                    File f = new File(getExternalFilesDir(null), e.getName());
                    if (!f.getCanonicalPath().startsWith(root)) throw new IOException("zip");
                    f.getParentFile().mkdirs();
                    try (InputStream in = z.getInputStream(e); OutputStream out = new FileOutputStream(f)) {
                        for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                    }
                }
            }
        } finally {
            tmp.delete();
        }
    }

    File driverDir() { return new File(getFilesDir(), "driver"); }  // interno: o Android permite dlopen

    void clearDriver() {
        File[] old = driverDir().listFiles();
        if (old != null) for (File f : old) f.delete();
    }

    String driverName() {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(new File(driverDir(), "name.txt")))) {
            return r.readLine();
        } catch (IOException e) {
            return null;
        }
    }

    /** Pacote no formato AdrenoTools: .so (+ meta.json com "libraryName"). */
    void importDriver(Uri uri) throws Exception {
        File dir = driverDir();
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("mkdir");
        clearDriver();
        String lib = null, meta = null;
        java.util.List<String> libs = new java.util.ArrayList<>();
        try (java.util.zip.ZipInputStream z = new java.util.zip.ZipInputStream(getContentResolver().openInputStream(uri))) {
            byte[] buf = new byte[1 << 16];
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                if (e.isDirectory()) continue;
                String n = new File(e.getName()).getName();  // sem caminhos do zip
                if (!n.endsWith(".so") && !n.equals("meta.json")) continue;
                File out = new File(dir, n);
                try (OutputStream o = new FileOutputStream(out)) {
                    for (int k; (k = z.read(buf)) > 0; ) o.write(buf, 0, k);
                }
                if (n.endsWith(".so")) {
                    libs.add(n);
                    out.setReadOnly();
                } else {
                    try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(out, "r")) {
                        byte[] m = new byte[(int) r.length()];
                        r.readFully(m);
                        meta = new String(m, "UTF-8");
                    }
                }
            }
        }
        if (meta != null) lib = new org.json.JSONObject(meta).optString("libraryName", null);
        if (lib == null) for (String n : libs) if (n.startsWith("libvulkan") || n.startsWith("vulkan.")) lib = n;
        if (lib == null && libs.size() == 1) lib = libs.get(0);
        if (lib == null || !libs.contains(lib)) {
            clearDriver();
            throw new IOException(t("zip sem driver Vulkan (.so)", "no Vulkan driver (.so) in the zip"));
        }
        try (OutputStream o = new FileOutputStream(new File(dir, "name.txt"))) {
            o.write(lib.getBytes("UTF-8"));
        }
    }

}
'''

MANIFEST = '''<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="gg.gdgohan.saart"
    android:versionCode="1" android:versionName="0.1">
    <uses-sdk android:minSdkVersion="21" android:targetSdkVersion="34"/>
    <uses-permission android:name="android.permission.VIBRATE"/>
    <uses-feature android:glEsVersion="0x00020000" android:required="true"/>
    <application android:label="SASRT GdGohan Edition" android:hasCode="true" android:icon="@mipmap/ic_launcher" android:isGame="true"
        android:allowAudioPlaybackCapture="true" android:maxAspectRatio="4.0"
        android:extractNativeLibs="true">
        <meta-data android:name="android.max_aspect" android:value="4.0"/>
        <activity android:name=".LauncherActivity" android:exported="true"
            android:configChanges="orientation|screenSize|screenLayout|keyboard|keyboardHidden|navigation|uiMode"
            android:theme="@android:style/Theme.DeviceDefault.NoActionBar">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
        <activity android:name=".LauncherActivity$Game" android:exported="false" android:process=":game"
            android:screenOrientation="sensorLandscape"
            android:configChanges="orientation|screenSize|screenLayout|keyboard|keyboardHidden|navigation|uiMode"
            android:theme="@android:style/Theme.NoTitleBar.Fullscreen">
            <meta-data android:name="android.app.lib_name" android:value="saart"/>
        </activity>
    </application>
</manifest>
'''

CMAKE = '''
# ---- Android (patch.py) ----
if(ANDROID)
  set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
  add_library(saart SHARED platform/android/android_main.cpp platform/common/game_app.cpp
    platform/common/zip_extract.cpp ${GLUE}/android_native_app_glue.c)
  target_include_directories(saart PRIVATE platform/common ${GLUE})
  add_subdirectory(${CMAKE_SOURCE_DIR}/libadrenotools adrenotools)
  target_link_libraries(saart PRIVATE runtime adrenotools android log EGL GLESv2 dl z)
  target_link_options(saart PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384)
  set_target_properties(runtime platform_desktop lifted PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_compile_options(lifted PRIVATE -g0)
endif()
'''

GL = "runtime/gles_host.cpp"
edit(GL, "std::vector<I> attribs(U p) {", r'''// Android: a superficie da janela e refeita quando o app volta do segundo plano
std::atomic<void*> g_next_window{nullptr};
P g_win_dpy = nullptr, g_win_cfg = nullptr, g_win_ctx = nullptr;
U g_win_handle = 0;
std::vector<I> g_win_attribs;
void swap_window() {  // chamada na thread de desenho
    void* w = g_next_window.exchange(nullptr);
    if (!w || !g_win_handle) return;
    std::lock_guard<std::mutex> lk(g_mu);
    g_platform.native_window = (decltype(g_platform.native_window))w;
    P old = g_handles[g_win_handle];
    gl.eglMakeCurrent(g_win_dpy, nullptr, nullptr, nullptr);
    gl.eglDestroySurface(g_win_dpy, old);
    P s = gl.eglCreateWindowSurface(g_win_dpy, g_win_cfg, g_platform.native_window,
                                    g_win_attribs.empty() ? nullptr : g_win_attribs.data());
    if (!s) { host_log("[gl] nova superficie falhou\\n"); g_next_window = w; return; }
    g_handle_of.erase(old);
    g_handles[g_win_handle] = s;
    g_handle_of[s] = g_win_handle;
    gl.eglMakeCurrent(g_win_dpy, s, s, g_win_ctx);
    gl.eglSwapInterval(g_win_dpy, host_config().vsync ? 1 : 0);
    host_log("[gl] superficie da janela refeita\\n");
}

std::vector<I> attribs(U p) {''')
edit(GL, "        c->r[0] = handle_of(s); } END,\n    F(eglCreateContext)", """        c->r[0] = handle_of(s);
        g_win_handle = c->r[0];
        g_win_dpy = g_handles[ld_dpy];
        g_win_cfg = g_handles[ld_cfg];
        g_win_attribs = a; } END,
    F(eglCreateContext)""")
edit(GL, "    F(eglCreateWindowSurface) {  // (dpy, config, ANativeWindow*, attribs)\n        std::lock_guard<std::mutex> lk(g_mu);\n",
     "    F(eglCreateWindowSurface) {  // (dpy, config, ANativeWindow*, attribs)\n        std::lock_guard<std::mutex> lk(g_mu);\n        const U ld_dpy = c->r[0], ld_cfg = c->r[1];\n")
edit(GL, "        if (ok) gl_context_current(x);\n", "        if (ok) gl_context_current(x);\n        if (ok && x && c->r[1] == g_win_handle) g_win_ctx = x;\n")
edit(GL, "        P d, s;\n        { std::lock_guard<std::mutex> lk(g_mu); d = host_of(c, c->r[0]); s = host_of(c, c->r[1]); }\n        uint64_t n",
         "        if (c->r[1] == g_win_handle) swap_window();\n        P d, s;\n        { std::lock_guard<std::mutex> lk(g_mu); d = host_of(c, c->r[0]); s = host_of(c, c->r[1]); }\n        uint64_t n")
edit(GL, "void gl_set_platform(const GlPlatform& p_in) {",
     "void gl_replace_window(void* window) { g_next_window = window; }\n\nvoid gl_set_platform(const GlPlatform& p_in) {")

# sem o SASRT+ nao existem as planilhas do Mobile Tour: rodar o setup so uma vez
edit("runtime/mobile_tour.cpp", "    const uint32_t lr = c->r[14];\n    fn_004e3e84_orig(c);\n",
     "    const uint32_t lr = c->r[14];\n    if (host_config().addon_file.empty()) { fn_004e3e84_orig(c); return; }\n    fn_004e3e84_orig(c);\n")

# rede de seguranca: se o programa nao ligar, TODOS os shaders dele voltam ao fonte do jogo
# (no modo leve o fragment shader pedia saart_wp e o vertex shader, sem o sol do port, nao entregava)
edit(GL, "NameMap<std::string> g_unpatched_src;",
     "NameMap<std::string> g_game_src;       // fonte do jogo de todo shader alterado\nNameMap<std::string> g_unpatched_src;")
edit(GL, "                g_unpatched_src[c->r[0]] = src;  // restored if the patched source fails to compile\n",
     "                g_unpatched_src[c->r[0]] = src;  // restored if the patched source fails to compile\n                g_game_src[c->r[0]] = src;\n")
edit(GL, "        } else {\n            gl.glShaderSource(c->r[0], n, strs.data(), lens);\n",
     "        } else {\n            { std::lock_guard<std::mutex> lk(g_mu); g_game_src.erase(c->r[0]); }\n            gl.glShaderSource(c->r[0], n, strs.data(), lens);\n")
edit(GL, "        log_link_failure(c->r[0]);\n        warm_program_linked(c->r[0]);",
     r"""        {
            I ok = 1;
            gl.glGetProgramiv(c->r[0], 0x8B82, &ok);
            if (!ok) {
                U ids[8] = {};
                I na = 0, back = 0;
                gl.glGetAttachedShaders(c->r[0], 8, &na, ids);
                for (I k = 0; k < na && k < 8; ++k) {
                    std::string game;
                    {
                        std::lock_guard<std::mutex> lk(g_mu);
                        auto it = g_game_src.find(ids[k]);
                        if (it != g_game_src.end()) game = it->second;
                    }
                    if (game.empty()) continue;
                    const char* one = game.c_str();
                    gl.glShaderSource(ids[k], 1, &one, nullptr);
                    gl.glCompileShader(ids[k]);
                    ++back;
                }
                if (back) {
                    gl.glLinkProgram(c->r[0]);
                    host_log("[fallback] program " + std::to_string(c->r[0]) + " religado com os shaders do jogo\n");
                }
            }
        }
        log_link_failure(c->r[0]);
        warm_program_linked(c->r[0]);""")

# audio: o aviso "bloco tocado" sai no ritmo do som, como no OpenSL real. Em rajadas, o mixer do
# jogo nao enchia o bloco a tempo e o anterior tocava de novo (voz robotica)
edit("runtime/opensl.cpp", "        {\n            std::lock_guard<std::mutex> lk(g_report_mu);\n            ++g_report.buffers_played;",
     """        if (sink && frame_bytes) {
            const auto period = std::chrono::microseconds((uint64_t)bytes * 1000000000ull / ((uint64_t)frame_bytes * p->rate_mhz));
            const auto late = std::chrono::steady_clock::now() - 2 * period;  // ate 2 blocos de folga
            next += period;
            if (next < late) next = late;
            std::this_thread::sleep_until(next);
        }
        {
            std::lock_guard<std::mutex> lk(g_report_mu);
            ++g_report.buffers_played;""")

# opcao para deixar os shaders de brilho e reflexo como sao no jogo
edit("runtime/host_config.h", "    bool sun_only = false;", "    bool port_shaders = true;\n    bool sun_only = false;")
edit("runtime/gles_host.cpp", "            if (!sp.empty()) {\n                std::lock_guard<std::mutex> lk(g_mu);\n                g_spec_orig[c->r[0]] = cur;",
     "            if (!sp.empty() && host_config().port_shaders) {\n                std::lock_guard<std::mutex> lk(g_mu);\n                g_spec_orig[c->r[0]] = cur;")
edit("runtime/gles_host.cpp", "std::string pr = patch_paint_reflect_fs(patched.empty() ? src : patched);",
     "std::string pr = host_config().port_shaders ? patch_paint_reflect_fs(patched.empty() ? src : patched) : std::string();")

# ---- 99999 estrelas/moedas e liberar tudo (aplicado quando o save carrega) ----
MT = "runtime/mobile_tour.cpp"
write("tools/cheat_syms.py", r'''import sys
from elftools.elf.elffile import ELFFile

with open(sys.argv[1], "rb") as f:
    syms = [(s.name, s["st_value"]) for s in ELFFile(f).get_section_by_name(".dynsym").iter_symbols() if s["st_value"]]
out = []
for tag, want in (("STARS", "GetStarsAvailable"), ("RINGS", "GetRingsAvailable")):
    found = [x for x in syms if want in x[0]]
    if len(found) != 1:
        print("candidatos:", [n for n, _ in syms if ("Star" in n or "Ring" in n) and ("Profile" in n or "Progress" in n)])
        sys.exit(f"cheat_syms: {want}: {len(found)} simbolos")
    name, addr = found[0]
    print(name, hex(addr))
    out.append(f"constexpr uint32_t kGet{tag} = {hex((addr & ~1) + 0x10000)};")
    out.append(f"constexpr uint32_t kThis{tag} = {'0x654' if 'OtherProgress' in name else '0'};")
open("runtime/cheat_syms.h", "w").write("#pragma once\n#include <cstdint>\n" + "\n".join(out) + "\n")
''')
edit(MT, '#include "host_config.h"', '#include <unistd.h>\n#include "cheat_syms.h"\n#include "host_config.h"')
edit(MT, "void profile_load(CPUState* c) {", r'''bool cheat_on(const char* name) { return access((host_config().run_dir + "/" + name).c_str(), F_OK) == 0; }
// leva o valor que o jogo mostra ate 99999: mede o efeito do campo no getter do proprio jogo (nao assume o formato)
void set_currency(CPUState* c, uint32_t getter, uint32_t self, uint32_t field, const char* what) {
    constexpr int32_t kWant = 99999, kStep = 2000;
    const uint32_t raw = ld32(field);
    const int32_t v0 = (int32_t)guest_invoke(c, getter, {self});
    st32(field, raw + kStep);
    const int32_t v1 = (int32_t)guest_invoke(c, getter, {self});
    if (v1 == v0) {
        st32(field, raw);
        host_log(std::string("[cheat] ") + what + ": campo nao afeta o valor, nada mudado\n");
        return;
    }
    st32(field, raw + (uint32_t)(int32_t)((int64_t)(kWant - v0) * kStep / (v1 - v0)));
    host_log(std::string("[cheat] ") + what + " = " + std::to_string((int32_t)guest_invoke(c, getter, {self})) + "\n");
}
void apply_cheats(CPUState* c) {
    const uint32_t prof = ld32(kProfile);
    if (prof && cheat_on("cheat_99999")) {
        set_currency(c, kGetSTARS, prof + kThisSTARS, prof + 0x654, "estrelas");
        set_currency(c, kGetRINGS, prof + kThisRINGS, prof + 0x670, "moedas");
    }
    if (!cheat_on("cheat_unlock")) return;
    static const char* const kRacers[] = {"tails", "knuckles", "amy", "aiai", "meemee", "beat", "bdjoe", "ulala", "alexkidd", "segabot",
        "rou", "cre", "jet", "wav", "sto", "vec", "sil", "bla", "esp", "gum", "dragon", "pudding", "amigo", "nights", "reala",
        "joemusashi", "vyse", "gilius", "wreckitralph", "shadow", "metalsonic", "eggman"};
    for (const char* n : kRacers) {
        const uint32_t h = sumohash(n), eco = guest_invoke(c, 0x00492c2c, {h});  // GetCharactersEconomyInfo
        if (eco && ld32(eco + 4) == h) st8(eco + 9, 1), st8(eco + 0xc, 0);
    }
    for (uint32_t i = 0, n = ld32(kNumGPs); i < n && i < 10; ++i)
        if (const uint32_t gp = ld32(kGPs + 4 * i)) st8(gp + 8, 1);
    for (uint32_t i = 0, n = ld32(kNumEvents); i < n && i < kMaxEvents; ++i)
        if (const uint32_t e = ld32(kEvents + 4 * i)) st8(e + 0x11c, 1);
    for (const std::vector<uint32_t>* set : {&g_console.chapters, &g_mobile.chapters})
        for (uint32_t ch : *set)
            if (ch) st8(ch + 9, 1), st8(ch + 0xa, 1);
    host_log("[cheat] tudo liberado\n");
}
void profile_load(CPUState* c) {''')
edit(MT, "    set_rings_request(c);\n", "    set_rings_request(c);\n    apply_cheats(c);\n")
edit(MT, "if (kTestUnlocked) return true;", 'if (kTestUnlocked || cheat_on("cheat_unlock")) return true;')
write("platform/android/android_main.cpp", MAIN)
write("platform/android/AndroidManifest.xml", MANIFEST)
write("platform/android/java/gg/gdgohan/saart/LauncherActivity.java", JAVA)
edit("CMakeLists.txt", "elseif(NOT SAART_IOS)", "elseif(NOT SAART_IOS AND NOT ANDROID)")
if "# ---- Android (patch.py)" not in (root / "CMakeLists.txt").read_text():
    with open(root / "CMakeLists.txt", "a") as f:
        f.write(CMAKE)
print("patch.py: ok")

# ---- contador de FPS: canto superior esquerdo, amarelo inclinado com contorno, como o HUD ----
FPS = "runtime/gl_fps.cpp"
_t = (root / FPS).read_text()
_a, _b = _t.index("// Rasterizes `text` at one texel"), _t.index("struct Saved {")
edit(FPS, _t[_a:_b], r"""// 4 texels por ponto da fonte, inclinado, degrade amarelo -> laranja e contorno escuro
void upload_text(const std::string& text) {
    const int k4 = 4, edge = 3, pad = edge + 1, adv = 6 * k4, gh = 7 * k4, lean = gh / 4;
    const size_t heat_at = text.find("  ");
    const int th = g_thermal.load();
    g_tex_w = pad * 2 + (int)text.size() * adv + lean;
    g_tex_h = pad * 2 + gh;
    std::vector<int> ink((size_t)g_tex_w * g_tex_h, 0);  // 0 vazio, 1 numero, 2 palavra de calor
    for (size_t k = 0; k < text.size(); ++k) {
        const uint8_t* rows = glyph(text[k]);
        if (!rows) continue;
        for (int y = 0; y < gh; ++y)
            for (int x = 0; x < 5 * k4; ++x)
                if (rows[y / k4] & (0x10 >> (x / k4)))
                    ink[(size_t)(pad + y) * g_tex_w + pad + (int)k * adv + x + (gh - 1 - y) / 4] =
                        heat_at != std::string::npos && k > heat_at ? 2 : 1;
    }
    std::vector<uint8_t> px((size_t)g_tex_w * g_tex_h * 4, 0);
    for (int y = 0; y < g_tex_h; ++y)
        for (int x = 0; x < g_tex_w; ++x) {
            uint8_t* p = &px[((size_t)y * g_tex_w + x) * 4];
            const int v = ink[(size_t)y * g_tex_w + x];
            if (v == 2 && th >= 0 && th <= 3) {
                p[0] = kHeatRgb[th][0], p[1] = kHeatRgb[th][1], p[2] = kHeatRgb[th][2], p[3] = 255;
            } else if (v) {
                p[0] = 255, p[1] = (uint8_t)std::clamp(240 - (y - pad) * 130 / gh, 110, 240), p[2] = 20, p[3] = 255;
            } else {
                for (int dy = -edge; dy <= edge && !p[3]; ++dy)
                    for (int dx = -edge; dx <= edge; ++dx) {
                        const int xx = x + dx, yy = y + dy;
                        if (dx * dx + dy * dy <= edge * edge + 1 && xx >= 0 && yy >= 0 && xx < g_tex_w && yy < g_tex_h &&
                            ink[(size_t)yy * g_tex_w + xx]) {
                            p[0] = 20, p[1] = 12, p[2] = 50, p[3] = 255;
                            break;
                        }
                    }
            }
        }
    gl.glBindTexture(0x0DE1, g_tex);
    gl.glPixelStorei(0x0CF5, 1);  // UNPACK_ALIGNMENT
    gl.glTexImage2D(0x0DE1, 0, 0x1908, g_tex_w, g_tex_h, 0, 0x1908, 0x1401, px.data());
    gl.glTexParameteri(0x0DE1, 0x2801, 0x2601);  // LINEAR
    gl.glTexParameteri(0x0DE1, 0x2800, 0x2601);
    gl.glTexParameteri(0x0DE1, 0x2802, 0x812F);  // CLAMP_TO_EDGE
    gl.glTexParameteri(0x0DE1, 0x2803, 0x812F);
    g_text = text;
}

""")
edit(FPS, "int bw = g_tex_w * dot, bh = g_tex_h * dot;", "int bh = dot * 13, bw = g_tex_w * bh / g_tex_h;")
edit(FPS, "int x1 = w - margin - cfg.safe_right, x0 = x1 - bw;", "int x0 = margin + cfg.safe_right, x1 = x0 + bw;")
edit(FPS, "x1 = (float)hc.width - 3.0f * dot - (float)hc.safe_right,", "x1 = 3.0f * dot + (float)hc.safe_right + 73.0f * dot,")
edit("platform/android/android_main.cpp", '    A::set_text_rasterizer(rasterize);\n',
     '    A::set_text_rasterizer(rasterize);\n    if (access((base + "/showfps").c_str(), F_OK) == 0) cfg.show_fps = true;\n')
_J = "platform/android/java/gg/gdgohan/saart/LauncherActivity.java"
edit(_J, '        toggle(box, t("Forçar OpenGL ES 2.0"', '        toggle(box, t("Mostrar FPS", "Show FPS"), "showfps");\n        toggle(box, t("Forçar OpenGL ES 2.0"')

# ---- "sem efeitos": corta so o que pesa; a iluminacao do port fica (a pista do SASRT+ depende dela) ----
_M = "platform/android/android_main.cpp"
_t = (root / _M).read_text()
_a = _t.index("    if (es2 || access((base + \"/compat\").c_str(), F_OK) == 0) {")
_b = _t.index("    if (access((base + \"/noaddon\")")
edit(_M, _t[_a:_b], r"""    if (es2) {
        cfg.sun_lit = cfg.sun_only = cfg.pc_water = cfg.normal_maps = cfg.haze = cfg.contact_shade = false;
        cfg.fsr = cfg.blue_shift = cfg.colour_grading = cfg.radial_blur = cfg.dbg_vita_tonemap = false;
        cfg.dbg_live_lights = cfg.dbg_glint = cfg.dbg_track_specular = false;
        cfg.shadows = cfg.ssao = cfg.bloom = cfg.hdr = 0;
        cfg.bloom_pc = false;
        cfg.aa_mode = cfg.kart_sun = 0.0f;
    } else if (access((base + "/compat").c_str(), F_OK) == 0) {
        // como SOMBRAS DESLIGADAS no menu do jogo (sun_only), e sem os efeitos de tela
        cfg.sun_only = true;
        cfg.shadows = cfg.ssao = cfg.bloom = cfg.hdr = cfg.motion_blur = 0;
        cfg.bloom_pc = cfg.radial_blur = cfg.contact_shade = cfg.pc_water = false;
        cfg.aa_mode = 0.0f;
        fprintf(stderr, "[teste] sem efeitos pesados\n");
    }
""")
edit(_M, 'if (es2 || g_es == 2 || access((base + "/compat").c_str(), F_OK) == 0)', 'if (es2 || g_es == 2)')

# ---- regra unica para as 3 opcoes: com SASRT+ a iluminacao do port fica; sem ele, a original do jogo ----
edit(_M, r'    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);', r'''    if (g_es == 2 || access((base + "/compat").c_str(), F_OK) == 0 || access((base + "/lite").c_str(), F_OK) == 0) {
        const bool sasrt = !cfg.addon_file.empty();
        cfg.sun_lit = cfg.sun_only = cfg.port_shaders = sasrt;
        if (sasrt) cfg.dbg_track_specular = true;
        else cfg.normal_maps = cfg.haze = cfg.dbg_live_lights = cfg.dbg_glint = false, cfg.kart_sun = 0.0f;
        fprintf(stderr, "[teste] iluminacao: %s\n", sasrt ? "port (SASRT+)" : "original do jogo");
    }
    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);''')

# ---- sem SASRT+: tira os espacos do fim da selecao que so repetem personagens ----
edit("runtime/overrides.cpp", "        uint32_t n = std::min(ld32(c->r[0] + kMenuHelperTileCount), kCharSelectSlots);\n",
     r'''        uint32_t n = std::min(ld32(c->r[0] + kMenuHelperTileCount), kCharSelectSlots);
        if (host_config().addon_file.empty()) {
            const uint32_t all = n;
            auto repeated = [&](uint32_t i) {
                for (uint32_t k = 0; k < i; ++k)
                    if (ld32(images + 4 * k) == ld32(images + 4 * i)) return true;
                return false;
            };
            while (n > 1 && repeated(n - 1)) --n;
            if (n != all) st32(c->r[0] + kMenuHelperTileCount, n);
            host_log("[charselect] sem SASRT+: " + std::to_string(all) + " espacos, " + std::to_string(n) + " mantidos\n");
        }
''')

# ---- teste de shaders e resolucao dentro do jogo ----
_JV = _J  # LauncherActivity.java
edit(_M, "void android_main(android_app* state) {", r'''namespace guest { void gl_set_frame_hook(void (*hook)(uint64_t)); void gl_set_ssao(int mode); }

std::string g_live_file;

// boot = true: aplica tudo; durante o jogo so o que muda sem recompilar shader
void live_apply(bool boot) {
    std::map<std::string, float> v;
    { std::ifstream f(g_live_file); std::string k; float x; while (f >> k >> x) v[k] = x; }
    auto g = [&](const char* k, float d) { auto i = v.find(k); return i == v.end() ? d : i->second; };
    auto& c = guest::host_config();
    c.radial_blur = g("blur", 0) != 0;
    c.colour_grading = g("grading", 0) != 0;
    c.foliage = g("foliage", 0);
    c.light_debug = g("luz", 0);
    guest::gl_set_ssao((int)g("ssao", 0));
    if (!boot) return;
    c.ssao = (int)g("ssao", 0);
    c.render_scale = g("escala", 0.5f);
    c.aa_mode = g("aa", 0);
    c.fsr = g("fsr", 0) != 0;
    c.bloom = c.bloom_pc = g("bloom", 0) != 0;
    c.shadows = g("sombras", 0) != 0;
    c.sun_only = !c.shadows;
    c.sun_lit = c.port_shaders = g("luzport", 1) != 0;
    c.normal_maps = g("relevo", 0) != 0;
    c.haze = g("neblina", 0) != 0;
    c.pc_water = g("agua", 0) != 0;
}

void live_frame(uint64_t n) {
    static std::string last;
    if (n % 30) return;
    std::ifstream f(g_live_file);
    std::string now((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (now == last) return;
    last = now;
    live_apply(false);
    fprintf(stderr, "[teste-vivo] frame %llu:\n%s", (unsigned long long)n, now.c_str());
}

void android_main(android_app* state) {''')
edit(_M, r'    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);', r'''    if (g_es != 2 && access((base + "/livetest").c_str(), F_OK) == 0) {
        g_live_file = base + "/livetest.txt";
        live_apply(true);
        cfg.save_value = nullptr;  // o teste nao grava por cima das suas opcoes
        guest::gl_set_frame_hook(live_frame);
    }
    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);''')
_t = (root / _M).read_text()
(root / _M).write_text("#include <map>\n#include <fstream>\n#include <iterator>\n" + _t)

edit(_JV, "if (focus) immersive();  // volta a esconder depois de um dialogo ou de um deslize\n        }\n", r'''if (focus) immersive();  // volta a esconder depois de um dialogo ou de um deslize
            if (focus && panel == null && new java.io.File(getExternalFilesDir(null), "livetest").exists()) testPanel();
        }

        private android.widget.PopupWindow panel;
        // {chave, nome, precisa reabrir, valores...}; o primeiro valor e o minimo
        private static final String[][] TESTS = {
            {"blur", "Borrão", "0", "0", "1"}, {"grading", "Correção de cor", "0", "0", "1"},
            {"foliage", "Vegetação", "0", "0", "1"}, {"luz", "Luz: 0 normal, 23 sem sol, 11 sem neblina", "0", "0", "23", "11"},
            {"ssao", "Oclusão (AO)", "0", "0", "1"}, {"escala", "Resolução", "1", "0.5", "0.6", "0.7", "0.9", "0.3", "0.4"},
            {"aa", "Anti-aliasing (1 FXAA, 5 TAA)", "1", "0", "1", "5"}, {"fsr", "FSR", "1", "0", "1"},
            {"bloom", "Bloom", "1", "0", "1"}, {"sombras", "Sombras", "1", "0", "1"},
            {"luzport", "Luz do port", "1", "1", "0"}, {"relevo", "Relevo", "1", "0", "1"},
            {"neblina", "Neblina", "1", "0", "1"}, {"agua", "Água PC", "1", "0", "1"},
        };

        private void testPanel() {
            final java.io.File file = new java.io.File(getExternalFilesDir(null), "livetest.txt");
            final java.util.Properties p = new java.util.Properties();
            try (java.io.FileReader r = new java.io.FileReader(file)) { p.load(r); } catch (Exception e) { /* primeira vez */ }
            final android.widget.LinearLayout list = new android.widget.LinearLayout(this);
            list.setOrientation(android.widget.LinearLayout.VERTICAL);
            for (final String[] t : TESTS) {
                final android.widget.Button b = new android.widget.Button(this);
                final String name = t[1] + (t[2].equals("1") ? " (reabrir)" : "") + ": ";
                b.setAllCaps(false);
                b.setText(name + p.getProperty(t[0], t[3]));
                b.setOnClickListener(x -> {
                    String cur = p.getProperty(t[0], t[3]);
                    int i = 3;
                    while (i < t.length && !t[i].equals(cur)) i++;
                    String next = t[i + 1 >= t.length ? 3 : i + 1];
                    p.setProperty(t[0], next);
                    b.setText(name + next);
                    try (java.io.FileWriter w = new java.io.FileWriter(file)) {
                        for (String k : p.stringPropertyNames()) w.write(k + " " + p.getProperty(k) + "\n");
                    } catch (Exception e) { android.util.Log.e("saart", "livetest", e); }
                });
                list.addView(b);
            }
            final android.widget.ScrollView scroll = new android.widget.ScrollView(this);
            scroll.addView(list);
            scroll.setBackgroundColor(0xC0000000);
            scroll.setVisibility(android.view.View.GONE);
            android.widget.Button open = new android.widget.Button(this);
            open.setText("TESTE");
            android.widget.LinearLayout root = new android.widget.LinearLayout(this);
            root.setOrientation(android.widget.LinearLayout.VERTICAL);
            root.addView(open);
            root.addView(scroll);
            panel = new android.widget.PopupWindow(root, -2, -2, false);
            open.setOnClickListener(x -> {
                boolean show = scroll.getVisibility() != android.view.View.VISIBLE;
                scroll.setVisibility(show ? android.view.View.VISIBLE : android.view.View.GONE);
                panel.update(-2, show ? getWindow().getDecorView().getHeight() * 4 / 5 : -2);
            });
            panel.showAtLocation(getWindow().getDecorView(), android.view.Gravity.TOP | android.view.Gravity.RIGHT, 0, 0);
        }
''')
edit(_JV, 'toggle(box, t("Mostrar FPS", "Show FPS"), "showfps");', 'toggle(box, t("Mostrar FPS", "Show FPS"), "showfps");\n        toggle(box, t("Testar shaders e resolução no jogo", "In-game shader and resolution test"), "livetest");')

# ---- luz leve (modos de otimizacao) + pagina de graficos no launcher ----
edit("runtime/host_config.h", "    bool port_shaders = true;\n", "    bool port_shaders = true;\n    bool lite_light = false;  // sol + ceu + GI por vertice, sem lampadas nem normal map\n    float lite_gain = 1.0f;  // intensidade da luz leve\n")

_LITE = r'''varying mediump vec3 saart_vs;
varying mediump float saart_vg;
varying mediump float saart_zv;
lowp vec4 saart_lmf(lowp vec4 v) {
  saart_lm = v.xyz;
  if (saart_sun.w < 0.5) return v;
  if (saart_sun.w > 2.5) { saart_sf = 0.0; return v; }
  if (saart_sun.w > 1.5) { saart_sf = saart_sun.x * smoothstep(0.2, 0.45, max(v.r, max(v.g, v.b))); return v; }
  mediump float m = max(v.r, max(v.g, v.b));
  mediump vec3 s = saart_vs * smoothstep(0.1, 0.45, m);
  mediump vec3 sky = saart_sky * saart_vg;
  if (saart_aoc > 0.0) { mediump float ref = max(max(saart_sky.r, max(saart_sky.g, saart_sky.b)), 0.15); sky *= mix(1.0, clamp((m - 0.098) / (ref - 0.098), 0.0, 1.0), saart_aoc); }
  mediump vec3 l = sky + s;
  if (saart_lit.r + saart_lit.g + saart_lit.b > 0.0) l = min(l, saart_lit) + max(l - saart_lit, vec3(0.0)) * 0.3;
  mediump float top = max(saart_lit.r, max(saart_lit.g, saart_lit.b));
  if (top > 0.6) { mediump float k = 0.6 / top; l *= k; s *= k; }
  if (saart_sun.w > 1.001) { mediump float ow = smoothstep(saart_sun.w - 1.0, saart_sun.w - 0.85, m); l = mix(v.rgb * (saart_bake > 0.0 ? saart_bake : 1.0), l, ow); s *= ow; }
  if (saart_zv > 0.01) { l = v.rgb * saart_zv; s = vec3(0.0); }
  saart_sf = dot(s, vec3(0.3, 0.59, 0.11)) / max(dot(l, vec3(0.3, 0.59, 0.11)), 0.001);
  return vec4(min(l * SAART_GANHO, vec3(1.9)), v.a);
}
'''
_A = '    if (out.find("GL_OES_standard_derivatives") == std::string::npos) {\n        size_t ver'
edit(GL, _A, '''    if (host_config().lite_light) {
        const std::string tail = "  return vec4(min(l, vec3(1.9)), v.a);\\n}\\n";
        const size_t a = out.find("lowp vec4 saart_lmf(lowp vec4 v) {\\n"), b = out.find(tail);
        if (a != std::string::npos && b != std::string::npos && a < b)
            out.replace(a, b + tail.size() - a, R"LITE(''' + _LITE + ''')LITE");
        const size_t gn = out.find("SAART_GANHO");
        if (gn != std::string::npos) out.replace(gn, 11, std::to_string(host_config().lite_gain));
    }
''' + _A)
edit(GL, "std::string patch_kart_lights_fs(const std::string& src) {\n",
     "std::string patch_kart_lights_fs(const std::string& src) {\n    if (std::smatch a; host_config().lite_light && !rx_search(src, a, kAmbientLit) && !rx_search(src, a, kAmbientFirst) && !rx_search(src, a, kAmbientOnly)) return \"\";\n")

# luz por vertice
edit(GL, "                      (facecam && out.find(\"uniform mediump float saart_sfx;\") == std::string::npos ? \"uniform mediump float saart_sfx;\\n\" : \"\"));\n",
     "                      (facecam && out.find(\"uniform mediump float saart_sfx;\") == std::string::npos ? \"uniform mediump float saart_sfx;\\n\" : \"\"));\n" + r'''    if (host_config().lite_light) {
        const bool gi = out.find("saart_gion") == std::string::npos;
        std::string body = "mediump float saart_n2 = dot(saart_wn, saart_wn);\n  highp vec3 saart_nn = saart_n2 > 1e-4 ? saart_wn * inversesqrt(saart_n2) : vec3(0.0, 1.0, 0.0);\n"
            "  saart_vs = saart_sun.xyz * (saart_n2 > 1e-4 ? max(dot(saart_nn, saart_sund), 0.0) : 0.7);\n  saart_vg = 1.0;\n";
        if (gi) body += "  if (saart_gion > 0.5 && saart_gidim.w != 0.0) saart_vg = saart_gie(saart_wp, saart_nn);\n";
        body += "  saart_zv = 0.0;\n  for (int i = 0; i < 6; i++) {\n    if (float(i) >= saart_zn) break;\n"
            "    if (all(greaterThanEqual(saart_wp, saart_zmin[i].xyz)) && all(lessThanEqual(saart_wp, saart_zmax[i].xyz))) { saart_zv = max(saart_zmin[i].w, 0.0); break; }\n  }\n  ";
        out.insert(out.rfind("gl_Position ="), body);
        out.insert(out.rfind("void main ()"), std::string(gi ? kGiDecl : "") +
            "uniform mediump vec4 saart_sun;\nuniform highp vec3 saart_sund;\nuniform highp vec4 saart_zmin[6];\nuniform highp vec4 saart_zmax[6];\nuniform mediump float saart_zn;\n"
            "varying mediump vec3 saart_vs;\nvarying mediump float saart_vg;\nvarying mediump float saart_zv;\n");
    }
''')
# brilho: o do jogo, por vertice, so com a forca reduzida (uma multiplicacao)
edit(GL, "std::string patch_specular_vs(const std::string& src) {\n    if (!host_config().dbg_glint) return \"\";\n",
     "std::string patch_specular_vs(const std::string& src) {\n    if (!host_config().dbg_glint || host_config().lite_light) return \"\";\n")
edit(GL, "    if (src.find(\"varying mediump vec3 \" + m[1].str() + \";\") == std::string::npos) return \"\";\n",
     "    if (src.find(\"varying mediump vec3 \" + m[1].str() + \";\") == std::string::npos) return \"\";\n" + r'''    if (host_config().lite_light)
        return src.substr(0, (size_t)m.position(0)) + m[1].str() + " * 0.25 * " + factor + ")" + src.substr((size_t)(m.position(0) + m.length(0)));
''')
# reflexo: o do jogo, sem patch
edit(GL, "std::string patch_paint_reflect_fs(const std::string& src) {\n",
     "std::string patch_paint_reflect_fs(const std::string& src) {\n    if (host_config().lite_light) return \"\";\n")

# modos de otimizacao: com SASRT+ usam a luz leve
edit(_M, "        cfg.sun_lit = cfg.sun_only = cfg.port_shaders = sasrt;\n        if (sasrt) cfg.dbg_track_specular = true;\n",
     "        cfg.sun_lit = cfg.sun_only = cfg.port_shaders = cfg.lite_light = sasrt;\n        if (sasrt) cfg.normal_maps = cfg.haze = cfg.dbg_live_lights = cfg.dbg_track_specular = false, cfg.kart_sun = 0.0f, cfg.dbg_glint = true, cfg.paint_reflect = 1.0f;\n")

# graphics.txt (pagina Graficos) vale por cima de tudo
_P = r'    fprintf(stderr, "OpenGL ES %d, %dx%d\n", g_es, cfg.width, cfg.height);'
edit(_M, _P, r'''    if (std::ifstream gf{base + "/graphics.txt"}; gf && g_live_file.empty()) {
        std::map<std::string, float> v;
        { std::string k; float x; while (gf >> k >> x) v[k] = x; }
        auto g = [&](const char* k, float d) { auto i = v.find(k); return i == v.end() ? d : i->second; };
        const bool es3 = g_es != 2, sasrt = !cfg.addon_file.empty();
        const int luz = sasrt && (int)g("luz", 1) < 1 ? 1 : (int)g("luz", 1), sombra = es3 ? (int)g("sombras", 0) : 0, ao = es3 ? (int)g("ao", 0) : 0;
        cfg.render_scale = g("escala", 0.7f);
        cfg.race_fps = g("fps", 60);
        cfg.sun_lit = cfg.port_shaders = sasrt && luz > 0;
        cfg.lite_light = luz == 1;
        cfg.lite_gain = g("forca", 1.0f);
        cfg.shadows = sasrt && luz == 2 && sombra > 0;
        cfg.sun_only = cfg.sun_lit && !cfg.shadows;
        cfg.shadow_quality = (float)(sombra > 0 ? sombra : 1);
        cfg.ssao = ao > 0; cfg.ao_quarter = ao == 1;
        cfg.aa_mode = es3 ? g("aa", 1) : 0.0f;
        cfg.fsr = es3 && g("fsr", 0) != 0;
        cfg.render_mp_cap = g("mp", cfg.render_mp_cap);
        cfg.fov_scale = g("fov", cfg.fov_scale);
        cfg.gpu_profile = (int)g("perfil", (float)cfg.gpu_profile);
        const int aniso = (int)g("aniso", (float)cfg.aniso_force);
        cfg.aniso = aniso, cfg.aniso_force = aniso > 1 ? aniso : 0;
        cfg.colour_grading = es3 && g("grading", cfg.colour_grading ? 1.0f : 0.0f) != 0;
        cfg.bloom = es3 && g("bloom", 0) != 0; cfg.bloom_pc = cfg.bloom != 0;
        cfg.radial_blur = es3 && g("blur", 0) != 0;
        const bool full = es3 && sasrt && luz == 2;
        cfg.normal_maps = full && g("relevo", 0) != 0;
        cfg.haze = full && g("neblina", 0) != 0;
        cfg.pc_water = es3 && g("agua", 0) != 0;
        cfg.contact_shade = cfg.dbg_live_lights = cfg.dbg_track_specular = full;
        cfg.dbg_glint = cfg.sun_lit;
        cfg.paint_reflect = cfg.lite_light ? 1.0f : 2.0f;
        cfg.kart_sun = full ? 0.3f : 0.0f;
        cfg.foliage = g("vegetacao", 1);
        cfg.hdr = full ? 1 : 0;  // a luz PC passa de 1: precisa do alvo HDR (como no iOS)
        cfg.save_value = nullptr;  // quem manda e a pagina do launcher
        fprintf(stderr, "[graficos] graphics.txt aplicado (luz %d, escala %.2f)\n", luz, cfg.render_scale);
    }
''' + _P)

edit(_J, '        toggle(box, t("Sem efeitos gráficos',
     '        Button gfx = new Button(this);\n        gfx.setText(t("Gráficos", "Graphics"));\n        gfx.setOnClickListener(v -> graphics());\n        box.addView(gfx);\n        toggle(box, t("Sem efeitos gráficos')

edit(_J, '    static int rotation(Activity a) {', r'''    // {chave, nome pt, nome en, "valor:rotulo|..."}
    static final String[][] GFX = {
        {"escala", "Resolução", "Resolution", "0.3:30%|0.4:40%|0.5:50%|0.6:60%|0.7:70%|0.85:85%|1:100%"},
        {"mp", "Limite de pixels", "Pixel cap", "0.4:0.4 MP|0.65:0.65 MP|0.9:0.9 MP|1.2:1.2 MP|1.8:1.8 MP|2.2:2.2 MP|0:Off"},
        {"fps", "FPS", "FPS", "30:30|40:40|60:60"},
        {"fov", "Campo de visão", "Field of view", "1:1.0x|1.1:1.1x|1.2:1.2x|1.3:1.3x"},
        {"perfil", "Perfil de GPU do jogo", "Game GPU profile", "0:0|1:1|2:2|3:3|4:4"},
        {"aniso", "Filtro anisotrópico", "Anisotropic filtering", "1:Off|2:2x|4:4x|8:8x|16:16x"},
        {"vegetacao", "Vegetação", "Foliage", "0:Off|1:On"},
        {"luz", "Iluminação (SASRT+)", "Lighting (SASRT+)", "1:Leve / Light|2:PC"},
        {"forca", "Intensidade da luz leve", "Light strength", "0.55:55%|0.7:70%|0.85:85%|1:100%"},
        {"sombras", "Sombras (só luz PC)", "Shadows (PC light only)", "0:Off|1:1|2:2|3:3"},
        {"ao", "Oclusão (AO)", "Ambient occlusion", "0:Off|1:1|2:2"},
        {"relevo", "Relevo (só luz PC)", "Normal maps (PC light only)", "0:Off|1:On"},
        {"neblina", "Neblina (só luz PC)", "Haze (PC light only)", "0:Off|1:On"},
        {"aa", "Anti-aliasing", "Anti-aliasing", "0:Off|1:FXAA|5:TAA"},
        {"fsr", "FSR (ampliação)", "FSR upscaling", "0:Off|1:On"},
        {"bloom", "Brilho (bloom)", "Bloom", "0:Off|1:On"},
        {"blur", "Borrão de velocidade", "Radial blur", "0:Off|1:On"},
        {"grading", "Correção de cor", "Color grading", "0:Off|1:On"},
        {"agua", "Água do PC", "PC water", "0:Off|1:On"},
    };
    // {nome pt, nome en, valores na ordem de GFX}; os 5 primeiros sao niveis, o resto aparelhos
    static final String[][] PRESETS = {
        {"Mínimo", "Minimum", "1 0.4 30 1 1 1 0 1 1 0 0 0 0 0 0 0 0 0 0"},
        {"Baixo", "Low", "1 0.65 30 1.1 1 1 0 1 1 0 0 0 0 0 0 0 0 1 0"},
        {"Médio", "Medium", "1 0.9 60 1.1 2 2 1 1 1 0 0 0 0 1 0 0 0 1 0"},
        {"Alto", "High", "1 1.8 60 1.3 3 4 1 2 1 1 1 1 0 1 0 1 0 1 1"},
        {"Máximo", "Maximum", "1 0 60 1.3 4 16 1 2 1 3 2 1 1 5 0 1 1 1 1"},
        {"Adreno forte: SD 8 Gen 2 (740)", "Adreno high-end: SD 8 Gen 2 (740)", "1 2.2 60 1.3 4 8 1 2 1 2 1 1 1 5 0 1 0 1 1"},
        {"Adreno médio: SD 778G (642L)", "Adreno mid-range: SD 778G (642L)", "1 0.9 60 1.1 2 4 1 1 1 0 0 0 0 1 0 0 0 1 0"},
        {"Adreno fraco: SD 680 / A05s (610)", "Adreno low-end: SD 680 / A05s (610)", "1 0.9 30 1.1 1 2 1 1 1 0 0 0 0 0 0 0 0 1 0"},
        {"Mali forte: Dimensity 9300 (G720 MC12)", "Mali high-end: Dimensity 9300 (G720 MC12)", "1 2.2 60 1.3 4 8 1 2 1 3 2 1 1 5 0 1 0 1 1"},
        {"Mali médio: Dimensity 1080 (G68 MC4)", "Mali mid-range: Dimensity 1080 (G68 MC4)", "1 0.9 60 1.1 2 2 1 1 1 0 0 0 0 0 0 0 0 1 0"},
        {"Mali fraco: Helio G85 (G52 MC2)", "Mali low-end: Helio G85 (G52 MC2)", "1 0.4 30 1 0 1 0 1 1 0 0 0 0 0 0 0 0 0 0"},
        {"PowerVR forte: Tensor G5 (DXT-48-1536)", "PowerVR high-end: Tensor G5 (DXT-48-1536)", "1 1.8 60 1.2 4 8 1 2 1 1 1 1 0 1 0 1 0 1 1"},
        {"PowerVR médio: Dimensity 930 (BXM-8-256)", "PowerVR mid-range: Dimensity 930 (BXM-8-256)", "1 0.65 30 1.1 1 2 0 1 1 0 0 0 0 0 0 0 0 1 0"},
        {"PowerVR fraco: Helio G35 (GE8320)", "PowerVR low-end: Helio G35 (GE8320)", "1 0.4 30 1 0 1 0 1 0.85 0 0 0 0 0 0 0 0 0 0"},
    };
    // {primeira chave da secao, nome pt, nome en}
    static final String[][] SECTIONS = {
        {"escala", "Tela e desempenho", "Screen and performance"}, {"perfil", "Geometria e texturas", "Geometry and textures"},
        {"luz", "Iluminação e sombras", "Lighting and shadows"}, {"aa", "Efeitos", "Effects"},
    };

    void header(LinearLayout list, String text) {
        TextView h = new TextView(this);
        h.setText(text);
        h.setTextSize(20);
        h.setTypeface(null, android.graphics.Typeface.BOLD);
        h.setPadding(0, 32, 0, 8);
        list.addView(h);
    }

    void graphics() {
        final File f = new File(getExternalFilesDir(null), "graphics.txt");
        final java.util.Properties p = new java.util.Properties();
        try (java.io.FileReader r = new java.io.FileReader(f)) { p.load(r); } catch (IOException e) { /* primeira vez */ }
        final android.app.Dialog d = new android.app.Dialog(this, android.R.style.Theme_DeviceDefault_NoActionBar);
        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(48, 48, 48, 48);
        final android.widget.Spinner[] rows = new android.widget.Spinner[GFX.length];
        for (int k = 0; k < PRESETS.length; k++) {
            if (k == 0) header(list, t("Níveis", "Levels"));
            if (k == 5) header(list, t("Perfis de aparelho (ponto de partida)", "Device profiles (starting point)"));
            final String[] values = PRESETS[k][2].split(" ");
            Button b = new Button(this);
            b.setText(t(PRESETS[k][0], PRESETS[k][1]));
            b.setOnClickListener(v -> { for (int i = 0; i < rows.length; i++) pick(rows[i], GFX[i][3], values[i]); });
            list.addView(b);
        }
        for (int i = 0; i < GFX.length; i++) {
            for (String[] sec : SECTIONS) if (sec[0].equals(GFX[i][0])) header(list, t(sec[1], sec[2]));
            TextView label = new TextView(this);
            label.setText(t(GFX[i][1], GFX[i][2]));
            list.addView(label);
            String[] opts = GFX[i][3].split("\\|");
            String[] shown = new String[opts.length];
            for (int j = 0; j < opts.length; j++) shown[j] = opts[j].substring(opts[j].indexOf(':') + 1);
            rows[i] = new android.widget.Spinner(this);
            rows[i].setAdapter(new android.widget.ArrayAdapter<String>(this, android.R.layout.simple_spinner_dropdown_item, shown));
            pick(rows[i], GFX[i][3], p.getProperty(GFX[i][0], PRESETS[2][2].split(" ")[i]));
            list.addView(rows[i]);
        }
        Button save = new Button(this);
        save.setText(t("Salvar", "Save"));
        save.setOnClickListener(v -> {
            try (java.io.FileWriter w = new java.io.FileWriter(f)) {
                for (int i = 0; i < GFX.length; i++)
                    w.write(GFX[i][0] + " " + GFX[i][3].split("\\|")[rows[i].getSelectedItemPosition()].split(":")[0] + "\n");
                d.dismiss();
            } catch (IOException e) {
                status.setText(e.getMessage());
            }
        });
        list.addView(save);
        Button auto = new Button(this);
        auto.setText(t("Automático (usar menu do jogo)", "Automatic (use in-game menu)"));
        auto.setOnClickListener(v -> { f.delete(); d.dismiss(); });
        list.addView(auto);
        android.widget.ScrollView scroll = new android.widget.ScrollView(this);
        scroll.addView(list);
        d.setContentView(scroll);
        d.show();
    }

    static void pick(android.widget.Spinner s, String options, String value) {
        String[] o = options.split("\\|");
        for (int j = 0; j < o.length; j++)
            if (Float.parseFloat(o[j].split(":")[0]) == Float.parseFloat(value)) s.setSelection(j);
    }

    static int rotation(Activity a) {''')

# ---- proporcao da tela: cheia, 16:9 ou 4:3 ----
edit(_J, "immersive();  // antes de a janela existir, para o jogo ja nascer no tamanho final\n",
     "immersive();  // antes de a janela existir, para o jogo ja nascer no tamanho final\n            aspect();\n")
edit(_J, "        private void immersive() {", r'''        private void aspect() {
            int mode = readAspect(this);
            if (mode == 0) return;
            android.graphics.Point p = new android.graphics.Point();
            getWindowManager().getDefaultDisplay().getRealSize(p);
            int sw = Math.max(p.x, p.y), sh = Math.min(p.x, p.y);
            float r = mode == 1 ? 16f / 9f : 4f / 3f;
            int h = sh, w = Math.round(h * r);
            if (w > sw) { w = sw; h = Math.round(w / r); }
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.dimAmount = 1f;  // barras pretas
            lp.gravity = android.view.Gravity.CENTER;
            lp.width = w;
            lp.height = h;
            getWindow().setAttributes(lp);
        }

        private void immersive() {''')
edit(_J, '        box.addView(gfx);\n', '''        box.addView(gfx);
        final Button asp = new Button(this);
        final String[] shapes = {t("Tela: cheia", "Screen: fullscreen"), t("Tela: 16:9", "Screen: 16:9"), t("Tela: 4:3", "Screen: 4:3")};
        asp.setText(shapes[readAspect(this)]);
        asp.setOnClickListener(v -> {
            int next = (readAspect(this) + 1) % 3;
            try (java.io.FileWriter w = new java.io.FileWriter(new File(getExternalFilesDir(null), "aspect"))) {
                w.write(Integer.toString(next));
                asp.setText(shapes[next]);
            } catch (IOException e) {
                status.setText(e.getMessage());
            }
        });
        box.addView(asp);
''')
edit(_J, '    static int rotation(Activity a) {', '''    static int readAspect(Context c) {
        try (java.io.FileReader r = new java.io.FileReader(new File(c.getExternalFilesDir(null), "aspect"))) {
            int v = r.read() - '0';
            return v == 1 || v == 2 ? v : 0;
        } catch (IOException e) {
            return 0;
        }
    }

    static int rotation(Activity a) {''')

# ---- apagar o save (com confirmacao e copia) e restaurar ----
edit(_J, '        box.addView(imp);\n', r'''        box.addView(imp);
        Button del = new Button(this);
        del.setText(t("Apagar save", "Delete save"));
        del.setOnClickListener(v -> new android.app.AlertDialog.Builder(this)
                .setTitle(t("Apagar save?", "Delete save?"))
                .setMessage(t("Feche o jogo antes. O progresso será apagado; uma cópia fica guardada para restaurar.",
                              "Close the game first. Progress will be deleted; a copy is kept so you can restore it."))
                .setNegativeButton(t("Cancelar", "Cancel"), null)
                .setPositiveButton(t("Apagar", "Delete"), (d, w) -> deleteSave())
                .show());
        box.addView(del);
        Button undo = new Button(this);
        undo.setText(t("Restaurar save apagado", "Restore deleted save"));
        undo.setOnClickListener(v -> {
            File copy = new File(getExternalFilesDir(null), "save_deleted.zip");
            if (busy) return;
            if (!copy.isFile()) { refresh(t("Não há save apagado.", "No deleted save.")); return; }
            try {
                importSave(Uri.fromFile(copy));
                refresh(t("Save restaurado.", "Save restored."));
            } catch (IOException e) {
                refresh(t("Erro: ", "Error: ") + e.getMessage());
            }
        });
        box.addView(undo);
''')
edit(_J, '    File saveDir() {', r'''    /** Ha progresso no save? (as opcoes do port nao contam) */
    static boolean hasProgress(File dir) {
        File[] list = dir.listFiles();
        if (list != null) for (File f : list) {
            if (!isSave(f.getName()) || f.getName().equals("port_settings.txt")) continue;
            if (f.isFile() || hasProgress(f)) return true;
        }
        return false;
    }

    static void deleteProgress(File dir) throws IOException {
        File[] list = dir.listFiles();
        if (list != null) for (File f : list) {
            if (!isSave(f.getName()) || f.getName().equals("port_settings.txt")) continue;
            if (f.isDirectory()) { deleteProgress(f); f.delete(); }
            else if (!f.delete()) throw new IOException(f.getName());
        }
    }

    void deleteSave() {
        if (busy) return;
        if (!hasProgress(saveDir())) { refresh(t("Não há save para apagar.", "No save to delete.")); return; }
        try {
            // so apaga depois de a copia ter sido gravada
            writeSave(new FileOutputStream(new File(getExternalFilesDir(null), "save_deleted.zip")));
            deleteProgress(saveDir());
            refresh(t("Save apagado.", "Save deleted."));
        } catch (IOException e) {
            refresh(t("Erro: ", "Error: ") + e.getMessage());
        }
    }

    File saveDir() {''')

# ---- modo leve sem lampadas no chao (opcional): o laco some do shader na compilacao ----
edit("runtime/host_config.h", "    bool port_shaders = true;\n", "    bool port_shaders = true;\n    bool lite_lamps = true;\n")
edit(GL, "                sl = patch_kart_lights_fs(cur);\n", r'''                sl = patch_kart_lights_fs(cur);
                if (host_config().lite_light && !host_config().lite_lamps)
                    if (const size_t at = sl.find("a + saart_fl() + s;"); at != std::string::npos) sl.replace(at, 19, "a + s;");
''')

# ---- registro de FPS (opcional): acumula na memoria e grava uma linha a cada ~10 s ----
edit(_M, "void android_main(android_app* state) {", r'''std::string g_fps_file;

void frame_hook(uint64_t n) {
    using clock = std::chrono::steady_clock;
    static clock::time_point last;
    static std::vector<float> ms;
    static double total = 0, elapsed = 0;
    const auto now = clock::now();
    const float d = std::chrono::duration<float, std::milli>(now - last).count();
    last = now;
    if (d < 2000.0f) ms.push_back(d), total += d;  // pausas ficam de fora
    if (total >= 10000.0 && !ms.empty()) {
        elapsed += total / 1000.0;
        const size_t k = ms.size() * 99 / 100;
        std::nth_element(ms.begin(), ms.begin() + k, ms.end());
        const float worst = *std::max_element(ms.begin(), ms.end());
        if (FILE* f = fopen(g_fps_file.c_str(), "a")) {
            fprintf(f, "%.0f,%.1f,%.1f,%.0f\n", elapsed, ms.size() * 1000.0 / total, 1000.0f / ms[k], worst);
            fclose(f);
        }
        ms.clear(), total = 0;
    }
    if (!g_live_file.empty()) live_frame(n);
}

void android_main(android_app* state) {''')
edit(_M, _P, r'''    if (access((base + "/nolamps").c_str(), F_OK) == 0) cfg.lite_lamps = false;
    if (access((base + "/fpslog").c_str(), F_OK) == 0) {
        g_fps_file = base + "/fps.csv";
        struct stat st{};  // guarda as sessoes anteriores para comparar; recomeca acima de 256 KB
        const bool fresh = stat(g_fps_file.c_str(), &st) != 0 || st.st_size > 256 * 1024;
        if (FILE* f = fopen(g_fps_file.c_str(), fresh ? "w" : "a")) {
            fprintf(f, "# escala=%.2f limite_mp=%.2f fps=%.0f luz=%s aa=%.0f fsr=%d gles=%d angle=%d sem_lampadas=%d\n",
                    cfg.render_scale, cfg.render_mp_cap, cfg.race_fps,
                    !cfg.sun_lit ? "original" : cfg.lite_light ? "leve" : "pc", cfg.aa_mode, (int)(cfg.fsr != 0), g_es,
                    (int)(access((base + "/angle").c_str(), F_OK) == 0), (int)!cfg.lite_lamps);
            fputs("segundos,fps_medio,fps_1_baixo,pior_quadro_ms\n", f);
            fclose(f);
        }
        guest::gl_set_frame_hook(frame_hook);
    }
''' + _P)
_t = (root / _M).read_text()
if "#include <chrono>" not in _t:
    (root / _M).write_text("#include <algorithm>\n#include <chrono>\n#include <cstdio>\n#include <vector>\n" + _t)

# ---- as opcoes globais antigas viraram os niveis da pagina Graficos; deteccao de GPU ----
edit(_J, '        toggle(box, t("Sem efeitos gráficos (mais rápido)", "No graphics effects (faster)"), "compat");\n',
     r'''        migrateOldModes();
        toggle(box, t("Iluminação leve: sem lâmpadas no chão (teste)", "Light lighting: no floor lamps (test)"), "nolamps");
        toggle(box, t("Gravar FPS em arquivo", "Record FPS to file"), "fpslog");
        Button fps = new Button(this);
        fps.setText(t("Copiar registro de FPS", "Copy FPS record"));
        fps.setOnClickListener(v -> copyFile("fps.csv"));
        box.addView(fps);
''')
edit(_J, '        toggle(box, t("Modo leve (aparelhos fracos)", "Light mode (slow devices)"), "lite");\n', '')
edit(_J, 'log.setOnClickListener(v -> copyLog());', 'log.setOnClickListener(v -> copyFile("log.txt"));')
edit(_J, 'void copyLog() {', 'void copyFile(String name) {')
edit(_J, 'new File(getExternalFilesDir(null), "log.txt"), "r"', 'new File(getExternalFilesDir(null), name), "r"')
edit(_J, 't("Log copiado.", "Log copied.")', 't("Copiado.", "Copied.")')
edit(_J, '        prepareGame();\n        refresh(null);\n', '        prepareGame();\n        refresh(null);\n        offerProfile();\n')
edit(_J, '        list.addView(save);\n', r'''        list.addView(save);
        final int found = profileFor(gpuName());
        Button detect = new Button(this);
        detect.setText(t("Usar perfil da minha GPU: ", "Use my GPU's profile: ") + t(PRESETS[found][0], PRESETS[found][1]));
        detect.setOnClickListener(v -> {
            String[] values = PRESETS[found][2].split(" ");
            for (int i = 0; i < rows.length; i++) pick(rows[i], GFX[i][3], values[i]);
        });
        list.addView(detect, 0);
''')
edit(_J, '    void graphics() {', r'''    /** GL_RENDERER do driver do aparelho, num contexto fora da tela. */
    static String gpuName() {
        android.opengl.EGLDisplay d = android.opengl.EGL14.eglGetDisplay(android.opengl.EGL14.EGL_DEFAULT_DISPLAY);
        int[] version = new int[2], n = new int[1];
        if (!android.opengl.EGL14.eglInitialize(d, version, 0, version, 1)) return "";
        android.opengl.EGLConfig[] c = new android.opengl.EGLConfig[1];
        int[] want = {android.opengl.EGL14.EGL_RENDERABLE_TYPE, android.opengl.EGL14.EGL_OPENGL_ES2_BIT,
                android.opengl.EGL14.EGL_SURFACE_TYPE, android.opengl.EGL14.EGL_PBUFFER_BIT, android.opengl.EGL14.EGL_NONE};
        if (!android.opengl.EGL14.eglChooseConfig(d, want, 0, c, 0, 1, n, 0) || n[0] == 0) return "";
        android.opengl.EGLContext ctx = android.opengl.EGL14.eglCreateContext(d, c[0], android.opengl.EGL14.EGL_NO_CONTEXT,
                new int[]{android.opengl.EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, android.opengl.EGL14.EGL_NONE}, 0);
        android.opengl.EGLSurface s = android.opengl.EGL14.eglCreatePbufferSurface(d, c[0],
                new int[]{android.opengl.EGL14.EGL_WIDTH, 1, android.opengl.EGL14.EGL_HEIGHT, 1, android.opengl.EGL14.EGL_NONE}, 0);
        String name = null;
        if (android.opengl.EGL14.eglMakeCurrent(d, s, s, ctx))
            name = android.opengl.GLES20.glGetString(android.opengl.GLES20.GL_RENDERER);
        android.opengl.EGL14.eglMakeCurrent(d, android.opengl.EGL14.EGL_NO_SURFACE, android.opengl.EGL14.EGL_NO_SURFACE, android.opengl.EGL14.EGL_NO_CONTEXT);
        android.opengl.EGL14.eglDestroySurface(d, s);
        android.opengl.EGL14.eglDestroyContext(d, ctx);
        return name == null ? "" : name;
    }

    /** Indice em PRESETS; GPU desconhecida = Medio. */
    static int profileFor(String gpu) {
        java.util.regex.Matcher m = java.util.regex.Pattern.compile("Adreno\\D*(\\d{3})").matcher(gpu);
        if (m.find()) {
            int n = Integer.parseInt(m.group(1));
            return n >= 730 ? 5 : n >= 640 ? 6 : 7;
        }
        if (gpu.contains("Mali") || gpu.contains("Immortalis"))
            return gpu.matches(".*(Immortalis|G7[1-9]\\d|G9\\d\\d|G1-).*") ? 8 : gpu.matches(".*(G57|G68|G6\\d\\d|G7[6-8]).*") ? 9 : 10;
        if (gpu.contains("PowerVR") || gpu.contains("IMG"))
            return gpu.matches(".*(DXT|CXT).*") ? 11 : gpu.matches(".*(BXM|BXE).*") ? 12 : 13;
        return 2;
    }

    void writePreset(int k) {
        String[] values = PRESETS[k][2].split(" ");
        try (java.io.FileWriter w = new java.io.FileWriter(new File(getExternalFilesDir(null), "graphics.txt"))) {
            for (int i = 0; i < GFX.length; i++) w.write(GFX[i][0] + " " + values[i] + "\n");
        } catch (IOException e) {
            status.setText(e.getMessage());
        }
    }

    /** "Modo leve" e "Sem efeitos" marcados antes viram Minimo e Baixo. */
    void migrateOldModes() {
        File dir = getExternalFilesDir(null), lite = new File(dir, "lite"), compat = new File(dir, "compat");
        if ((lite.exists() || compat.exists()) && !new File(dir, "graphics.txt").exists()) writePreset(lite.exists() ? 0 : 1);
        lite.delete();
        compat.delete();
    }

    /** Uma vez so, e nunca por cima de uma configuracao salva. */
    void offerProfile() {
        File dir = getExternalFilesDir(null), asked = new File(dir, "gpu_asked");
        if (asked.exists() || new File(dir, "graphics.txt").exists()) return;
        String gpu = gpuName();
        final int k = profileFor(gpu);
        try { asked.createNewFile(); } catch (IOException e) { return; }
        new android.app.AlertDialog.Builder(this)
                .setTitle("GPU: " + gpu)
                .setMessage(t("Aplicar o perfil ", "Apply the profile ") + t(PRESETS[k][0], PRESETS[k][1]) + "?")
                .setNegativeButton(t("Agora não", "Not now"), null)
                .setPositiveButton(t("Aplicar", "Apply"), (d, w) -> writePreset(k))
                .show();
    }

    void graphics() {''')

# ---- foto de perfil: escolher no launcher, com recorte quadrado (grava avatar.png 256x256) ----
edit(_J, '        box.addView(status);\n', r'''        box.addView(status);
        final android.widget.ImageView face = new android.widget.ImageView(this);
        photo = face;
        int side = (int) (96 * getResources().getDisplayMetrics().density);
        box.addView(face, new LinearLayout.LayoutParams(side, side));
        showPhoto();
        Button pickFace = new Button(this);
        pickFace.setText(t("Foto de perfil", "Profile photo"));
        pickFace.setOnClickListener(v -> {
            Intent in = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            in.addCategory(Intent.CATEGORY_OPENABLE);
            in.setType("image/*");
            startActivityForResult(in, PHOTO);
        });
        box.addView(pickFace);
        Button noFace = new Button(this);
        noFace.setText(t("Remover foto", "Remove photo"));
        noFace.setOnClickListener(v -> { avatar().delete(); showPhoto(); });
        box.addView(noFace);
''')
edit(_J, '    @Override protected void onActivityResult(int code, int result, Intent data) {\n',
     r'''    @Override protected void onActivityResult(int code, int result, Intent data) {
        if (code == PHOTO) {
            if (result == RESULT_OK && data != null && data.getData() != null) loadPhoto(data.getData());
            return;
        }
''')
edit(_J, '    static int rotation(Activity a) {', r'''    static final int PHOTO = 8, PHOTO_SIZE = 256;
    android.widget.ImageView photo;

    File avatar() { return new File(getExternalFilesDir(null), "avatar.png"); }

    void showPhoto() {
        photo.setImageBitmap(android.graphics.BitmapFactory.decodeFile(avatar().getPath()));
        photo.setVisibility(avatar().isFile() ? android.view.View.VISIBLE : android.view.View.GONE);
    }

    static Bitmap turn(Bitmap b, int degrees) {
        if (degrees == 0) return b;
        android.graphics.Matrix m = new android.graphics.Matrix();
        m.postRotate(degrees);
        return Bitmap.createBitmap(b, 0, 0, b.getWidth(), b.getHeight(), m, true);
    }

    /** Le a imagem reduzida (ate 1024 px) e ja na orientacao da camera. */
    Bitmap readImage(Uri uri) throws IOException {
        android.graphics.BitmapFactory.Options o = new android.graphics.BitmapFactory.Options();
        o.inJustDecodeBounds = true;
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            android.graphics.BitmapFactory.decodeStream(in, null, o);
        }
        o.inSampleSize = 1;
        while (Math.max(o.outWidth, o.outHeight) / o.inSampleSize > 1024) o.inSampleSize *= 2;
        o.inJustDecodeBounds = false;
        Bitmap b;
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            b = android.graphics.BitmapFactory.decodeStream(in, null, o);
        }
        if (b == null) throw new IOException(t("imagem não reconhecida", "unknown image format"));
        if (Build.VERSION.SDK_INT >= 24) try (InputStream in = getContentResolver().openInputStream(uri)) {
            int e = new android.media.ExifInterface(in).getAttributeInt(android.media.ExifInterface.TAG_ORIENTATION, 1);
            b = turn(b, e == 3 ? 180 : e == 6 ? 90 : e == 8 ? 270 : 0);
        } catch (IOException e) { /* sem EXIF */ }
        return b;
    }

    void loadPhoto(Uri uri) {
        new Thread(() -> {
            try {
                final Bitmap b = readImage(uri);
                runOnUiThread(() -> {
                    if (isFinishing()) return;
                    if (b.getWidth() == b.getHeight()) savePhoto(Bitmap.createScaledBitmap(b, PHOTO_SIZE, PHOTO_SIZE, true));
                    else cropPhoto(b);
                });
            } catch (Exception | OutOfMemoryError e) {
                runOnUiThread(() -> refresh(t("Erro: ", "Error: ") + e.getMessage()));
            }
        }).start();
    }

    void savePhoto(Bitmap b) {
        try (OutputStream o = new FileOutputStream(avatar())) {
            b.compress(Bitmap.CompressFormat.PNG, 100, o);
        } catch (IOException e) {
            refresh(t("Erro: ", "Error: ") + e.getMessage());
        }
        showPhoto();
    }

    /** Arraste para mover e use dois dedos para aproximar; o quadrado e o que fica. */
    static final class Crop extends android.view.View {
        Bitmap image;
        float scale, x, y, side, left, top, lastX, lastY, lastSpan;
        final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);

        Crop(Context c, Bitmap b) { super(c); image = b; }

        float minScale() { return side / Math.min(image.getWidth(), image.getHeight()); }

        void reset() {
            side = Math.min(getWidth(), getHeight()) * 0.9f;
            left = (getWidth() - side) / 2;
            top = (getHeight() - side) / 2;
            scale = minScale();
            x = (getWidth() - image.getWidth() * scale) / 2;
            y = (getHeight() - image.getHeight() * scale) / 2;
            invalidate();
        }

        /** A imagem sempre cobre o quadrado inteiro. */
        void clamp() {
            x = Math.min(left, Math.max(left + side - image.getWidth() * scale, x));
            y = Math.min(top, Math.max(top + side - image.getHeight() * scale, y));
        }

        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) { reset(); }

        void draw(Canvas c, float dx, float dy, float k) {
            android.graphics.Matrix m = new android.graphics.Matrix();
            m.setScale(scale * k, scale * k);
            m.postTranslate(dx, dy);
            c.drawBitmap(image, m, paint);
        }

        @Override protected void onDraw(Canvas c) {
            draw(c, x, y, 1);
            Paint shade = new Paint();
            shade.setColor(0xB0000000);
            c.drawRect(0, 0, getWidth(), top, shade);
            c.drawRect(0, top + side, getWidth(), getHeight(), shade);
            c.drawRect(0, top, left, top + side, shade);
            c.drawRect(left + side, top, getWidth(), top + side, shade);
            shade.setColor(0xFFFFFFFF);
            shade.setStyle(Paint.Style.STROKE);
            shade.setStrokeWidth(4);
            c.drawRect(left, top, left + side, top + side, shade);
        }

        @Override public boolean onTouchEvent(android.view.MotionEvent e) {
            int act = e.getActionMasked(), n = e.getPointerCount();
            float cx = 0, cy = 0, span = 0;
            for (int i = 0; i < n; i++) { cx += e.getX(i) / n; cy += e.getY(i) / n; }
            for (int i = 0; i < n; i++) span += (float) Math.hypot(e.getX(i) - cx, e.getY(i) - cy) / n;
            if (act == android.view.MotionEvent.ACTION_MOVE) {
                if (n > 1 && lastSpan > 10) {
                    float next = Math.max(minScale(), Math.min(minScale() * 8, scale * span / lastSpan));
                    x = cx - (cx - x) * next / scale;
                    y = cy - (cy - y) * next / scale;
                    scale = next;
                }
                x += cx - lastX;
                y += cy - lastY;
                clamp();
                invalidate();
            } else if (act == android.view.MotionEvent.ACTION_POINTER_UP) {
                // o dedo que saiu nao conta no proximo movimento
                cx = 0; cy = 0; span = 0;
                for (int i = 0; i < n; i++) if (i != e.getActionIndex()) { cx += e.getX(i) / (n - 1); cy += e.getY(i) / (n - 1); }
                for (int i = 0; i < n; i++) if (i != e.getActionIndex()) span += (float) Math.hypot(e.getX(i) - cx, e.getY(i) - cy) / (n - 1);
            }
            lastX = cx; lastY = cy; lastSpan = span;
            return true;
        }

        Bitmap result() {
            Bitmap out = Bitmap.createBitmap(PHOTO_SIZE, PHOTO_SIZE, Bitmap.Config.ARGB_8888);
            float k = PHOTO_SIZE / side;
            draw(new Canvas(out), (x - left) * k, (y - top) * k, k);
            return out;
        }
    }

    void cropPhoto(Bitmap b) {
        final android.app.Dialog d = new android.app.Dialog(this, android.R.style.Theme_DeviceDefault_NoActionBar);
        final Crop crop = new Crop(this, b);
        LinearLayout all = new LinearLayout(this), row = new LinearLayout(this);
        all.setOrientation(LinearLayout.VERTICAL);
        all.addView(crop, new LinearLayout.LayoutParams(-1, 0, 1));
        String[] names = {t("Cancelar", "Cancel"), t("Girar", "Rotate"), t("Salvar", "Save")};
        for (int i = 0; i < names.length; i++) {
            final int what = i;
            Button button = new Button(this);
            button.setText(names[i]);
            button.setOnClickListener(v -> {
                if (what == 1) { crop.image = turn(crop.image, 90); crop.reset(); return; }
                if (what == 2) savePhoto(crop.result());
                d.dismiss();
            });
            row.addView(button, new LinearLayout.LayoutParams(0, -2, 1));
        }
        all.addView(row);
        d.setContentView(all);
        d.show();
    }

    static int rotation(Activity a) {''')

# o "Modo leve" virou o nivel Minimo em Graficos: tira a caixa antiga do menu
_s = open(_J, encoding="utf-8").read()
_old = '        toggle(box, t("Modo leve (aparelhos fracos)", "Light mode (slow devices)"), "lite");\n'
assert _s.count(_old) == 1, "caixa do modo leve"
open(_J, "w", encoding="utf-8").write(_s.replace(_old, ""))

# ---- foto no cartao de licenca: o jogo ja pede a foto ao Java (SumoUser_Platform::CreateProfilePicture) ----
# Responde GetProfilePictureInformation / GetProfilePicture com o avatar.rgba (256x256) gravado pelo launcher.
_JNI = "runtime/android/jni.cpp"
edit(_JNI, '    if (n == "getOwnerName") return new_string("Player");\n',
     r'''    if (n == "getOwnerName") return new_string("Player");
    if (n == "GetProfilePictureInformation" || n == "GetProfilePicture") {
        static uint32_t bmp = 0;  // um so bitmap, relido do arquivo a cada pedido
        const char* path = std::getenv("SAART_AVATAR");
        std::vector<char> raw(256 * 256 * 4);
        FILE* f = path ? std::fopen(path, "rb") : nullptr;
        const bool ok = f && std::fread(raw.data(), 1, raw.size(), f) == raw.size();
        if (f) std::fclose(f);
        if (!ok) return 0;  // sem foto: o quadrado fica vazio, como antes
        if (n == "GetProfilePictureInformation") {
            uint32_t point = new_object("android/graphics/Point");
            Obj* p = obj(c, point);
            p->fields[field_id("android/graphics/Point", "x", "I")] = 256;
            p->fields[field_id("android/graphics/Point", "y", "I")] = 256;
            return point;
        }
        if (!bmp) {
            const uint32_t pixels = guest_malloc((uint32_t)raw.size());
            if (!pixels) return 0;
            bmp = new_object("android/graphics/Bitmap");
            pin(bmp);
            g_bitmaps[bmp] = Bitmap{256, 256, pixels};
        }
        std::memcpy(g_guest_mem + g_bitmaps[bmp].pixels, raw.data(), raw.size());
        return bmp;
    }
''')
_s = (root / _JNI).read_text()
if "#include <cstdlib>" not in _s:
    (root / _JNI).write_text(_s.replace("#include <", "#include <cstdlib>\n#include <", 1))
edit(_M, '    A::set_text_rasterizer(rasterize);\n',
     '    A::set_text_rasterizer(rasterize);\n    setenv("SAART_AVATAR", (base + "/avatar.rgba").c_str(), 1);\n')

# o launcher grava tambem os pixels crus, que o jogo le
_s = (root / _J).read_text(encoding="utf-8")
def _java(old, new):
    global _s
    assert _s.count(old) == 1, old
    _s = _s.replace(old, new)
_java('    void showPhoto() {\n', r'''    File avatarRaw() { return new File(getExternalFilesDir(null), "avatar.rgba"); }

    void writeRaw(Bitmap b) throws IOException {
        Bitmap c = b.copy(Bitmap.Config.ARGB_8888, false);
        java.nio.ByteBuffer pixels = java.nio.ByteBuffer.allocate(PHOTO_SIZE * PHOTO_SIZE * 4);
        c.copyPixelsToBuffer(pixels);
        try (OutputStream o = new FileOutputStream(avatarRaw())) {
            o.write(pixels.array());
        }
    }

    void showPhoto() {
        if (avatar().isFile() && !avatarRaw().isFile()) {  // foto salva pela versao anterior
            Bitmap old = android.graphics.BitmapFactory.decodeFile(avatar().getPath());
            if (old != null) try { writeRaw(old); } catch (IOException e) { avatarRaw().delete(); }
        }
''')
_java('            b.compress(Bitmap.CompressFormat.PNG, 100, o);\n',
      '            b.compress(Bitmap.CompressFormat.PNG, 100, o);\n            writeRaw(b);\n')
_java('v -> { avatar().delete(); showPhoto(); }', 'v -> { avatar().delete(); avatarRaw().delete(); showPhoto(); }')
(root / _J).write_text(_s, encoding="utf-8")

# ---- multiplayer LAN (teste): sockets UDP reais, IP da VPN e IP do amigo; so com o arquivo "lan" ----
_IO = "runtime/guest_io.cpp"
_LAN = r'''// LAN: so UDP/IPv4, e so quando SAART_LAN existe. Sem isso os sockets continuam desligados.
#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace lan {
struct Iface { std::string name; uint32_t ip, bcast; };
inline bool on() { return std::getenv("SAART_LAN") != nullptr; }
std::mutex mu;
std::set<int> socks;  // descritores do host, entregues ao jogo somados a kBase
constexpr int kBase = 0x40000000;
int host_fd(int guest) {
    std::lock_guard<std::mutex> lk(mu);
    return socks.count(guest - kBase) ? guest - kBase : -1;
}
std::vector<Iface> ifaces() {
    std::vector<Iface> out;
    const int s = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return out;
    ifreq list[32];
    ifconf conf{};
    conf.ifc_len = sizeof list;
    conf.ifc_req = list;
    if (::ioctl(s, SIOCGIFCONF, &conf) == 0)
        for (int i = 0; i < conf.ifc_len / (int)sizeof(ifreq); i++) {
            ifreq q = list[i];
            const uint32_t ip = ((sockaddr_in*)&q.ifr_addr)->sin_addr.s_addr;
            if (::ioctl(s, SIOCGIFFLAGS, &q) != 0 || !(q.ifr_flags & IFF_UP) || (q.ifr_flags & IFF_LOOPBACK)) continue;
            if (::ioctl(s, SIOCGIFNETMASK, &q) != 0) continue;
            const uint32_t mask = ((sockaddr_in*)&q.ifr_netmask)->sin_addr.s_addr;
            out.push_back({list[i].ifr_name, ip, mask == 0xFFFFFFFFu ? 0u : (ip | ~mask)});
        }
    ::close(s);
    return out;
}
// VPN (ZeroTier usa tun) antes do Wi-Fi/ponto de acesso, e estes antes da rede movel
int rank(const std::string& n) {
    if (n.rfind("tun", 0) == 0 || n.rfind("zt", 0) == 0) return 0;
    if (n.rfind("wlan", 0) == 0 || n.rfind("ap", 0) == 0 || n.rfind("swlan", 0) == 0 || n.rfind("eth", 0) == 0) return 1;
    return 2;
}
ssize_t send(int s, const void* data, size_t n, int flags, const sockaddr_in& to) {
    if (to.sin_addr.s_addr != INADDR_BROADCAST)
        return ::sendto(s, data, n, flags, (const sockaddr*)&to, sizeof to);
    // 255.255.255.255 so sai por uma rede: repete no broadcast de cada uma e no IP do amigo
    std::vector<uint32_t> targets{INADDR_BROADCAST};
    for (const Iface& i : ifaces())
        if (i.bcast) targets.push_back(i.bcast);
    const char* peer = std::getenv("SAART_PEER");
    in_addr a{};
    if (peer && ::inet_pton(AF_INET, peer, &a) == 1) targets.push_back(a.s_addr);
    bool sent = false;
    for (uint32_t ip : targets) {
        sockaddr_in t = to;
        t.sin_addr.s_addr = ip;
        sent |= ::sendto(s, data, n, flags, (const sockaddr*)&t, sizeof t) == (ssize_t)n;
    }
    return sent ? (ssize_t)n : -1;
}
}  // namespace lan

extern "C" uint32_t saart_lan_ip() {
    if (!lan::on()) return 0;
    uint32_t ip = 0;
    int best = 9;
    for (const lan::Iface& i : lan::ifaces())
        if (lan::rank(i.name) < best) best = lan::rank(i.name), ip = i.ip;
    return ip;
}

'''
_s = (root / _IO).read_text()
_i = _s.index("#include \"lifted_rt.h\"\n") + len("#include \"lifted_rt.h\"\n")
_s = _s[:_i] + _LAN + _s[_i:]

def _stub(name, code):
    global _s
    head = "    F(%s) { " % name
    assert _s.count(head) == 1, name
    _s = _s.replace(head, "    F(%s) {\n        %s\n        " % (name, code))

_stub("socket", r'''if (lan::on() && c->r[0] == AF_INET && (c->r[1] & 0xF) == SOCK_DGRAM) {
            const int s = ::socket(AF_INET, SOCK_DGRAM, 0);
            if (s < 0) { set_guest_errno(errno); c->r[0] = 0xFFFFFFFFu; return; }
            std::lock_guard<std::mutex> lk(lan::mu);
            lan::socks.insert(s);
            c->r[0] = (uint32_t)(lan::kBase + s); return; }''')
_stub("bind", r'''if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            sockaddr_in a{};
            std::memcpy(&a, g_guest_mem + c->r[1], sizeof a);
            const int one = 1;
            ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
            const int r = ::bind(s, (const sockaddr*)&a, sizeof a);
            if (r) set_guest_errno(errno);
            c->r[0] = (uint32_t)r; return; }''')
_stub("setsockopt", r'''if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            uint32_t len;
            std::memcpy(&len, g_guest_mem + c->r[13], 4);
            const int r = ::setsockopt(s, (int)c->r[1], (int)c->r[2], g_guest_mem + c->r[3], len);
            if (r) set_guest_errno(errno);
            c->r[0] = (uint32_t)r; return; }''')
_stub("sendto", r'''if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            uint32_t at;
            std::memcpy(&at, g_guest_mem + c->r[13], 4);
            sockaddr_in a{};
            std::memcpy(&a, g_guest_mem + at, sizeof a);
            const ssize_t r = lan::send(s, g_guest_mem + c->r[1], c->r[2], (int)c->r[3], a);
            if (r < 0) set_guest_errno(errno);
            c->r[0] = (uint32_t)r; return; }''')
_stub("recvfrom", r'''if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            uint32_t at, lenp;
            std::memcpy(&at, g_guest_mem + c->r[13], 4);
            std::memcpy(&lenp, g_guest_mem + c->r[13] + 4, 4);
            sockaddr_in a{};
            socklen_t al = sizeof a;
            const ssize_t r = ::recvfrom(s, g_guest_mem + c->r[1], c->r[2], (int)c->r[3], (sockaddr*)&a, &al);
            if (r < 0) set_guest_errno(errno);
            else if (at && lenp) {
                const uint32_t n = sizeof a;
                std::memcpy(g_guest_mem + at, &a, sizeof a);
                std::memcpy(g_guest_mem + lenp, &n, 4);
            }
            c->r[0] = (uint32_t)r; return; }''')
_stub("fcntl", r'''if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            const int r = c->r[1] == F_SETFL ? ::fcntl(s, F_SETFL, (c->r[2] & 0x800) ? O_NONBLOCK : 0) : 0;
            c->r[0] = (uint32_t)r; return; }''')
_head = "    F(close) {\n"
assert _s.count(_head) == 1
_s = _s.replace(_head, _head + r'''        if (const int s = lan::host_fd((int)c->r[0]); s >= 0) {
            std::lock_guard<std::mutex> lk(lan::mu);
            lan::socks.erase(s);
            ::close(s);
            c->r[0] = 0; return;
        }
''')
(root / _IO).write_text(_s)

# o jogo pergunta o proprio IP ao Java (NetUtils.GetWifiIpAddress)
edit(_JNI, '    if (n == "getOwnerName") return new_string("Player");\n',
     '    if (n == "getOwnerName") return new_string("Player");\n    if (n == "GetWifiIpAddress") return saart_lan_ip();\n')
_s = (root / _JNI).read_text()
_s = _s.replace('#include "android.h"\n', '#include "android.h"\nextern "C" uint32_t saart_lan_ip();\n', 1)
assert "extern \"C\" uint32_t saart_lan_ip();" in _s
(root / _JNI).write_text(_s)

edit(_M, '    A::set_text_rasterizer(rasterize);\n', r'''    A::set_text_rasterizer(rasterize);
    if (access((base + "/lan").c_str(), F_OK) == 0) {
        setenv("SAART_LAN", "1", 1);
        char peer[64] = {0};
        if (FILE* f = fopen((base + "/lanpeer.txt").c_str(), "r")) {
            if (fscanf(f, "%63s", peer) == 1) setenv("SAART_PEER", peer, 1);
            fclose(f);
        }
    }
''')

# permissao de rede e opcoes no launcher
_MAN = "platform/android/AndroidManifest.xml"
edit(_MAN, '    <uses-permission android:name="android.permission.VIBRATE"/>\n',
     '    <uses-permission android:name="android.permission.VIBRATE"/>\n    <uses-permission android:name="android.permission.INTERNET"/>\n')
edit(_J, '        box.addView(noFace);\n', r'''        box.addView(noFace);
        toggle(box, t("Multiplayer LAN/VPN (teste)", "LAN/VPN multiplayer (test)"), "lan");
        final android.widget.EditText peer = new android.widget.EditText(this);
        peer.setSingleLine(true);
        peer.setHint(t("IP do amigo na VPN (opcional)", "Friend's VPN IP (optional)"));
        final File peerFile = new File(getExternalFilesDir(null), "lanpeer.txt");
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(peerFile))) {
            peer.setText(r.readLine());
        } catch (IOException e) { /* ainda nao salvo */ }
        peer.addTextChangedListener(new android.text.TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) { }
            public void onTextChanged(CharSequence s, int a, int b, int c) { }
            public void afterTextChanged(android.text.Editable s) {
                try (java.io.FileWriter w = new java.io.FileWriter(peerFile)) {
                    w.write(s.toString().trim());
                } catch (IOException e) { /* sem armazenamento */ }
            }
        });
        box.addView(peer);
        box.setFocusableInTouchMode(true);  // o teclado nao abre sozinho
''')
