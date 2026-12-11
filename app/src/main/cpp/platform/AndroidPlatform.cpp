#include "platform/AndroidPlatform.h"
#include "core/Logger.h"
#include <ctime>
#include <cstring>
#include <cmath>

#ifndef EGL_CONTEXT_MINOR_VERSION_KHR
#define EGL_CONTEXT_MINOR_VERSION_KHR 0x30FB
#endif

namespace terra {
uint64_t AndroidPlatform::nowNs() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000000000ull + static_cast<uint64_t>(ts.tv_nsec);
}

void AndroidPlatform::cmdThunk(android_app* app, int32_t cmd) {
    auto* self = static_cast<AndroidPlatform*>(app->userData);
    if (self) self->handleCmd(cmd);
}

int32_t AndroidPlatform::inputThunk(android_app* app, AInputEvent* ev) {
    auto* self = static_cast<AndroidPlatform*>(app->userData);
    return self ? self->handleInput(ev) : 0;
}

TouchPoint* AndroidPlatform::findTouch(int32_t id) {
    for (auto& t : touches_) if (t.id == id) return &t;
    return nullptr;
}

TouchPoint* AndroidPlatform::allocTouch(int32_t id) {
    TouchPoint* t = findTouch(id);
    if (t) return t;
    for (auto& s : touches_) if (!s.down && s.id == -1) { s.id = id; return &s; }
    for (auto& s : touches_) if (!s.down) { s.id = id; return &s; }
    return &touches_[0];
}

bool AndroidPlatform::init(android_app* app) {
    app_ = app;
    app->userData = this;
    app->onAppCmd = &AndroidPlatform::cmdThunk;
    app->onInputEvent = &AndroidPlatform::inputThunk;
    sensorManager_ = ASensorManager_getInstanceForPackage(nullptr);
    if (sensorManager_) {
        accelSensor_ = ASensorManager_getDefaultSensor(sensorManager_, ASENSOR_TYPE_ACCELEROMETER);
        gyroSensor_ = ASensorManager_getDefaultSensor(sensorManager_, ASENSOR_TYPE_GYROSCOPE);
        sensorQueue_ = ASensorManager_createEventQueue(sensorManager_, ALooper_forThread(), LOOPER_ID_USER, nullptr, nullptr);
        if (sensorQueue_) {
            if (accelSensor_) {
                ASensorEventQueue_enableSensor(sensorQueue_, accelSensor_);
                ASensorEventQueue_setEventRate(sensorQueue_, accelSensor_, 16667);
            }
            if (gyroSensor_) {
                ASensorEventQueue_enableSensor(sensorQueue_, gyroSensor_);
                ASensorEventQueue_setEventRate(sensorQueue_, gyroSensor_, 16667);
            }
        }
        LOGI("Sensorlar: akselerometr=%s giroskop=%s", accelSensor_ ? "bor" : "yo'q", gyroSensor_ ? "bor" : "yo'q");
    }
    lastTime_ = nowNs();
    return true;
}

bool AndroidPlatform::initEGL() {
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY) { LOGE("eglGetDisplay xatosi"); return false; }
    EGLint major = 0, minor = 0;
    if (!eglInitialize(display_, &major, &minor)) { LOGE("eglInitialize xatosi"); return false; }
    const EGLint cfg[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };
    EGLint num = 0;
    if (!eglChooseConfig(display_, cfg, &config_, 1, &num) || num < 1) { LOGE("eglChooseConfig xatosi"); return false; }
    const EGLint ctx32[] = {EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 2, EGL_NONE};
    const EGLint ctx30[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, ctx32);
    if (context_ == EGL_NO_CONTEXT) context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, ctx30);
    if (context_ == EGL_NO_CONTEXT) { LOGE("GLES 3.x kontekst yaratilmadi: 0x%X", eglGetError()); return false; }
    LOGI("EGL %d.%d, GLES 3.2 kontekst tayyor", major, minor);
    eglReady_ = true;
    return true;
}

void AndroidPlatform::createSurface() {
    if (!app_ || !app_->window) return;
    window_ = app_->window;
    if (!eglReady_ && !initEGL()) return;
    width_ = ANativeWindow_getWidth(window_);
    height_ = ANativeWindow_getHeight(window_);
    const EGLint fmt[] = {EGL_NONE};
    surface_ = eglCreateWindowSurface(display_, config_, window_, fmt);
    if (surface_ == EGL_NO_SURFACE) { LOGE("eglCreateWindowSurface xatosi: 0x%X", eglGetError()); return; }
    if (!eglMakeCurrent(display_, surface_, surface_, context_)) { LOGE("eglMakeCurrent xatosi"); return; }
    eglSwapInterval(display_, 1);
    surfaceValid_ = true;
    LOGI("Oyna: %dx%d, GLES: %s", width_, height_, glGetString(GL_VERSION));
}

void AndroidPlatform::destroySurface() {
    surfaceValid_ = false;
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (surface_ != EGL_NO_SURFACE) { eglDestroySurface(display_, surface_); surface_ = EGL_NO_SURFACE; }
    }
    window_ = nullptr;
}

void AndroidPlatform::termEGL() {
    destroySurface();
    if (display_ != EGL_NO_DISPLAY) {
        if (context_ != EGL_NO_CONTEXT) { eglDestroyContext(display_, context_); context_ = EGL_NO_CONTEXT; }
        eglTerminate(display_);
        display_ = EGL_NO_DISPLAY;
    }
    eglReady_ = false;
}

void AndroidPlatform::handleCmd(int32_t cmd) {
    switch (cmd) {
        case APP_CMD_INIT_WINDOW: createSurface(); break;
        case APP_CMD_TERM_WINDOW: destroySurface(); break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_WINDOW_REDRAW_NEEDED:
            if (window_) {
                width_ = ANativeWindow_getWidth(window_);
                height_ = ANativeWindow_getHeight(window_);
            }
            break;
        case APP_CMD_GAINED_FOCUS:
            hasFocus_ = true;
            if (sensorQueue_) {
                if (accelSensor_) ASensorEventQueue_enableSensor(sensorQueue_, accelSensor_);
                if (gyroSensor_) ASensorEventQueue_enableSensor(sensorQueue_, gyroSensor_);
            }
            break;
        case APP_CMD_LOST_FOCUS:
            hasFocus_ = false;
            if (sensorQueue_) {
                if (accelSensor_) ASensorEventQueue_disableSensor(sensorQueue_, accelSensor_);
                if (gyroSensor_) ASensorEventQueue_disableSensor(sensorQueue_, gyroSensor_);
            }
            break;
        case APP_CMD_DESTROY: quit_ = true; break;
        default: break;
    }
}

int32_t AndroidPlatform::handleInput(AInputEvent* ev) {
    int32_t type = AInputEvent_getType(ev);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        int32_t action = AMotionEvent_getAction(ev);
        int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
        int32_t index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        int32_t count = AMotionEvent_getPointerCount(ev);
        switch (masked) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN: {
                int32_t id = AMotionEvent_getPointerId(ev, index);
                TouchPoint* t = allocTouch(id);
                t->id = id;
                t->x = t->px = t->startX = AMotionEvent_getX(ev, index);
                t->y = t->py = t->startY = AMotionEvent_getY(ev, index);
                t->down = true;
                t->justPressed = true;
                t->justReleased = false;
                t->moved = 0.0f;
                t->startTime = time_;
                break;
            }
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP: {
                int32_t id = AMotionEvent_getPointerId(ev, index);
                TouchPoint* t = findTouch(id);
                if (t) {
                    t->x = AMotionEvent_getX(ev, index);
                    t->y = AMotionEvent_getY(ev, index);
                    t->down = false;
                    t->justReleased = true;
                }
                break;
            }
            case AMOTION_EVENT_ACTION_MOVE: {
                for (int32_t i = 0; i < count; ++i) {
                    int32_t id = AMotionEvent_getPointerId(ev, i);
                    TouchPoint* t = findTouch(id);
                    if (!t || !t->down) continue;
                    t->px = t->x; t->py = t->y;
                    t->x = AMotionEvent_getX(ev, i);
                    t->y = AMotionEvent_getY(ev, i);
                    t->moved += std::fabs(t->x - t->px) + std::fabs(t->y - t->py);
                }
                break;
            }
            case AMOTION_EVENT_ACTION_CANCEL: {
                for (auto& t : touches_) { t.down = false; t.id = -1; t.moved = 0.0f; }
                break;
            }
            default: break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t key = AKeyEvent_getKeyCode(ev);
        if (key == AKEYCODE_BACK && AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_UP) return 0;
        return 1;
    }
    return 0;
}

void AndroidPlatform::pollSensors() {
    if (!sensorQueue_) return;
    ASensorEvent ev;
    while (ASensorEventQueue_getEvents(sensorQueue_, &ev, 1) > 0) {
        if (ev.type == ASENSOR_TYPE_ACCELEROMETER) accel_ = Vec3(ev.acceleration.x, ev.acceleration.y, ev.acceleration.z);
        else if (ev.type == ASENSOR_TYPE_GYROSCOPE) gyro_ = Vec3(ev.vector.x, ev.vector.y, ev.vector.z);
    }
}

int AndroidPlatform::activeTouches() const {
    int n = 0;
    for (const auto& t : touches_) if (t.down) ++n;
    return n;
}

bool AndroidPlatform::frameBegin() {
    for (auto& t : touches_) {
        t.justPressed = false;
        t.justReleased = false;
        if (!t.down) { t.px = t.x; t.py = t.y; }
    }
    int events = 0;
    android_poll_source* source = nullptr;
    int timeout = canRender() ? 0 : -1;
    // NDK r27+: ALooper_pollAll obsoleted. pollOnce bitta event qaytaradi,
    // shuning uchun navbatni sikl bilan bo'shatamiz (WAKE/CALLBACK -> davom).
    for (;;) {
        int ident = ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source));
        if (ident == ALOOPER_POLL_TIMEOUT || ident == ALOOPER_POLL_ERROR) break;
        if (ident >= 0 && source != nullptr) source->process(app_, source);
        if (app_->destroyRequested) { quit_ = true; return false; }
        timeout = 0;
    }
    if (quit_) return false;
    pollSensors();
    uint64_t now = nowNs();
    float dt = static_cast<float>(static_cast<double>(now - lastTime_) * 1e-9);
    lastTime_ = now;
    if (dt > 0.1f) dt = 0.1f;
    if (dt < 0.0f) dt = 0.0f;
    dt_ = dt;
    time_ += dt;
    return true;
}

void AndroidPlatform::frameEnd() {
    if (surfaceValid_ && display_ != EGL_NO_DISPLAY && surface_ != EGL_NO_SURFACE)
        eglSwapBuffers(display_, surface_);
    fpsAcc_ += dt_;
    ++fpsFrames_;
    if (fpsAcc_ >= 0.5f) {
        fps_ = static_cast<float>(fpsFrames_) / fpsAcc_;
        fpsAcc_ = 0.0f;
        fpsFrames_ = 0;
    }
}

void AndroidPlatform::shutdown() {
    if (sensorQueue_ && sensorManager_) {
        if (accelSensor_) ASensorEventQueue_disableSensor(sensorQueue_, accelSensor_);
        if (gyroSensor_) ASensorEventQueue_disableSensor(sensorQueue_, gyroSensor_);
        ASensorManager_destroyEventQueue(sensorManager_, sensorQueue_);
        sensorQueue_ = nullptr;
    }
    termEGL();
}
}
