// TERRA Engine - to'liq 3D demo: gravitatsiya, to'qnashuvlar, soyalar, HDR bloom, raycast
#include <android_native_app_glue.h>
#include <cstdlib>
#include <cmath>
#include "core/Logger.h"
#include "core/Memory.h"
#include "core/JobSystem.h"
#include "math/TerraMath.h"
#include "ecs/ECS.h"
#include "physics/PhysicsWorld.h"
#include "assets/AssetManager.h"
#include "renderer/Renderer.h"
#include "platform/AndroidPlatform.h"

using namespace terra;

namespace {
constexpr float kFixedDt = 1.0f / 60.0f;
constexpr int kObjectCount = 240;

struct Demo {
    AndroidPlatform plat;
    Registry reg;
    AssetManager assets;
    Renderer renderer;
    PhysicsWorld physics;
    LinearAllocator frameArena{8u * 1024u * 1024u};
    Model* cube = nullptr;
    Model* sphere = nullptr;
    Entity lightA = kInvalidEntity, lightB = kInvalidEntity;
    float yaw = 0.7f, pitch = 0.42f, dist = 26.0f;
    float accum = 0.0f, pinchPrev = 0.0f, elapsed = 0.0f;
};

Demo* g = nullptr;

Entity addStaticBox(Vec3 pos, Vec3 extents, Vec3 color, float rough) {
    Demo& d = *g;
    Entity e = d.reg.create();
    Transform t;
    t.position = pos;
    t.scale = extents;
    d.reg.add<Transform>(e, t);
    Renderable r;
    r.model = d.cube;
    r.baseColor = color;
    r.metallic = 0.05f;
    r.roughness = rough;
    d.reg.add<Renderable>(e, r);
    Collider c;
    c.type = ShapeType::Box;
    c.half = extents * 0.5f;
    c.radius = math::length(c.half);
    d.reg.add<Collider>(e, c);
    RigidBody rb;
    rb.setMass(0.0f);
    rb.isStatic = true;
    rb.useGravity = false;
    rb.restitution = 0.2f;
    rb.friction = 0.7f;
    d.reg.add<RigidBody>(e, rb);
    return e;
}

Entity addDynamic(Vec3 pos, float size, bool isSphere, Vec3 color, float metal, float rough, Vec3 emissive) {
    Demo& d = *g;
    Entity e = d.reg.create();
    Transform t;
    t.position = pos;
    t.scale = Vec3(size);
    t.rotation = Quat::axisAngle(normalize(Vec3(randf(-1, 1), randf(-1, 1), randf(-1, 1))), randf(0.0f, 6.283f));
    d.reg.add<Transform>(e, t);
    Renderable r;
    r.model = isSphere ? d.sphere : d.cube;
    r.baseColor = color;
    r.metallic = metal;
    r.roughness = rough;
    r.emissive = emissive;
    d.reg.add<Renderable>(e, r);
    Collider c;
    c.type = isSphere ? ShapeType::Sphere : ShapeType::Box;
    c.radius = size * 0.5f;
    c.half = Vec3(size * 0.5f);
    d.reg.add<Collider>(e, c);
    RigidBody rb;
    rb.setMass((isSphere ? 1.2f : 1.6f) * size * size * size);
    rb.restitution = isSphere ? 0.45f : 0.18f;
    rb.friction = 0.55f;
    rb.linearDamping = 0.02f;
    rb.angularDamping = 0.08f;
    rb.angularVelocity = Vec3(randf(-2, 2), randf(-2, 2), randf(-2, 2));
    d.reg.add<RigidBody>(e, rb);
    return e;
}

Entity addLightMarker(Vec3 color) {
    Demo& d = *g;
    Entity e = d.reg.create();
    Transform t;
    t.scale = Vec3(0.6f);
    d.reg.add<Transform>(e, t);
    Renderable r;
    r.model = d.sphere;
    r.baseColor = Vec3(0, 0, 0);
    r.metallic = 0.0f;
    r.roughness = 1.0f;
    r.emissive = color * 14.0f;
    d.reg.add<Renderable>(e, r);
    return e;
}

void buildScene() {
    Demo& d = *g;
    std::srand(20261210);
    addStaticBox(Vec3(0, -0.5f, 0), Vec3(40, 1, 40), Vec3(0.55f, 0.56f, 0.60f), 0.55f);
    addStaticBox(Vec3(0, 1.0f, -12.0f), Vec3(24, 3, 1), Vec3(0.35f, 0.38f, 0.45f), 0.7f);
    addStaticBox(Vec3(0, 1.0f, 12.0f), Vec3(24, 3, 1), Vec3(0.35f, 0.38f, 0.45f), 0.7f);
    addStaticBox(Vec3(-12.0f, 1.0f, 0), Vec3(1, 3, 24), Vec3(0.35f, 0.38f, 0.45f), 0.7f);
    addStaticBox(Vec3(12.0f, 1.0f, 0), Vec3(1, 3, 24), Vec3(0.35f, 0.38f, 0.45f), 0.7f);
    for (int i = 0; i < kObjectCount; ++i) {
        bool isSphere = (i % 3) != 0;
        float size = randf(0.55f, 1.15f);
        Vec3 pos(randf(-9.0f, 9.0f), 3.0f + i * 0.16f + randf(0.0f, 2.0f), randf(-9.0f, 9.0f));
        Vec3 color(randf(0.25f, 1.0f), randf(0.25f, 1.0f), randf(0.25f, 1.0f));
        float metal = (i % 5 == 0) ? 1.0f : randf(0.0f, 0.35f);
        float rough = randf(0.08f, 0.85f);
        Vec3 emissive(0, 0, 0);
        if (i % 17 == 0) emissive = color * randf(3.0f, 7.0f);
        addDynamic(pos, size, isSphere, color, metal, rough, emissive);
    }
    d.lightA = addLightMarker(Vec3(1.0f, 0.45f, 0.15f));
    d.lightB = addLightMarker(Vec3(0.2f, 0.55f, 1.0f));
    LOGI("Sahna qurildi: %zu entity, %d dinamik jism", d.reg.alive(), kObjectCount);
}

void handleInput() {
    Demo& d = *g;
    int active = d.plat.activeTouches();
    if (active >= 2) {
        const TouchPoint* a = nullptr;
        const TouchPoint* b = nullptr;
        for (int i = 0; i < d.plat.touchCount(); ++i) {
            const TouchPoint& t = d.plat.touch(i);
            if (!t.down) continue;
            if (!a) a = &t;
            else if (!b) b = &t;
        }
        if (a && b) {
            float dx = a->x - b->x, dy = a->y - b->y;
            float cur = std::sqrt(dx * dx + dy * dy);
            if (d.pinchPrev > 1.0f && cur > 1.0f) {
                d.dist *= d.pinchPrev / cur;
                d.dist = clampf(d.dist, 6.0f, 70.0f);
            }
            d.pinchPrev = cur;
        }
    } else {
        d.pinchPrev = 0.0f;
    }
    for (int i = 0; i < d.plat.touchCount(); ++i) {
        const TouchPoint& t = d.plat.touch(i);
        if (t.down && active == 1 && t.moved > 16.0f) {
            d.yaw -= (t.x - t.px) * 0.006f;
            d.pitch += (t.y - t.py) * 0.005f;
            d.pitch = clampf(d.pitch, -0.15f, 1.35f);
        }
        if (t.justReleased && t.moved < 18.0f && (d.plat.time() - t.startTime) < 0.4f) {
            Ray ray = screenRay(t.x, t.y, static_cast<float>(d.plat.width()), static_cast<float>(d.plat.height()),
                                d.renderer.camera.invVP);
            RaycastHit hit;
            if (d.physics.raycast(ray, hit, 400.0f)) {
                Vec3 impulse = ray.dir * 26.0f + Vec3(0, 9.0f, 0);
                d.physics.applyImpulse(hit.entity, impulse, hit.point);
                LOGI("Raycast: entity %u, masofa %.2f", hit.entity, hit.distance);
            }
        }
    }
}

void updateCameraAndLights(float dt) {
    Demo& d = *g;
    d.elapsed += dt;
    Vec3 gyro = d.plat.gyroscope();
    d.yaw += gyro.y * dt * 0.12f;
    d.pitch = clampf(d.pitch + gyro.x * dt * 0.08f, -0.15f, 1.35f);
    Vec3 target(0, 2.5f, 0);
    float cp = std::cos(d.pitch), sp = std::sin(d.pitch);
    Vec3 eye = target + Vec3(cp * std::sin(d.yaw), sp, cp * std::cos(d.yaw)) * d.dist;
    if (eye.y < 1.0f) eye.y = 1.0f;
    d.renderer.camera.position = eye;
    d.renderer.camera.target = target;
    Vec3 pa(std::sin(d.elapsed * 0.7f) * 8.0f, 5.0f + std::sin(d.elapsed * 1.3f) * 1.5f, std::cos(d.elapsed * 0.7f) * 8.0f);
    Vec3 pb(std::sin(d.elapsed * 0.5f + 3.14f) * 9.0f, 4.0f + std::cos(d.elapsed * 0.9f) * 1.5f, std::cos(d.elapsed * 0.5f + 3.14f) * 9.0f);
    d.renderer.points[0].position = pa;
    d.renderer.points[0].color = Vec3(1.0f, 0.45f, 0.15f);
    d.renderer.points[0].intensity = 26.0f;
    d.renderer.points[1].position = pb;
    d.renderer.points[1].color = Vec3(0.2f, 0.55f, 1.0f);
    d.renderer.points[1].intensity = 26.0f;
    if (Transform* ta = d.reg.get<Transform>(d.lightA)) ta->position = pa;
    if (Transform* tb = d.reg.get<Transform>(d.lightB)) tb->position = pb;
    float sunAngle = 0.6f + std::sin(d.elapsed * 0.05f) * 0.15f;
    d.renderer.sun.direction = normalize(Vec3(-0.45f, -sunAngle * 1.6f, -0.35f));
}

void respawnFallen() {
    Demo& d = *g;
    d.reg.view<Transform, RigidBody>([&](Entity, Transform& t, RigidBody& rb) {
        if (rb.isStatic) return;
        if (t.position.y < -25.0f || std::fabs(t.position.x) > 60.0f || std::fabs(t.position.z) > 60.0f) {
            t.position = Vec3(randf(-8.0f, 8.0f), randf(14.0f, 24.0f), randf(-8.0f, 8.0f));
            rb.velocity = Vec3(0, 0, 0);
            rb.angularVelocity = Vec3(randf(-2, 2), randf(-2, 2), randf(-2, 2));
        }
    });
}
}

void android_main(android_app* app) {
    static Demo demo;
    g = &demo;
    LOGI("TERRA Engine v1.2 | C++20 | OpenGL ES 3.2 | arm64-v8a | NativeActivity");
    if (!demo.plat.init(app)) { LOGE("Platforma ishga tushmadi"); return; }
    while (!demo.plat.canRender()) {
        if (!demo.plat.frameBegin()) { demo.plat.shutdown(); return; }
    }
    JobSystem::get().init();
    demo.assets.init(demo.plat.assetManager());
    if (!demo.renderer.init(demo.plat.width(), demo.plat.height())) {
        LOGE("Renderer ishga tushmadi");
        demo.plat.shutdown();
        return;
    }
    demo.renderer.assets = &demo.assets;
    demo.physics.init(&demo.reg, &JobSystem::get());
    demo.physics.setGravity(Vec3(0, -9.81f, 0));
    demo.cube = demo.assets.proceduralCube();
    demo.sphere = demo.assets.proceduralSphere(32, 48);
    buildScene();

    while (demo.plat.frameBegin()) {
        if (!demo.plat.canRender()) { demo.accum = 0.0f; continue; }
        FrameScope scope(demo.frameArena);
        if (demo.plat.width() != demo.renderer.width() || demo.plat.height() != demo.renderer.height())
            demo.renderer.resize(demo.plat.width(), demo.plat.height());
        handleInput();
        float dt = demo.plat.deltaTime();
        demo.accum += dt;
        int steps = 0;
        while (demo.accum >= kFixedDt && steps < 4) {
            demo.physics.step(kFixedDt);
            demo.accum -= kFixedDt;
            ++steps;
        }
        if (steps == 4) demo.accum = 0.0f;
        updateCameraAndLights(dt);
        respawnFallen();
        demo.renderer.render(demo.reg, demo.frameArena);
        demo.plat.frameEnd();
        Logger::fps(dt, static_cast<int>(demo.physics.bodyCount()), static_cast<int>(demo.physics.contactCount()),
                    demo.renderer.drawCalls());
    }

    demo.renderer.destroy();
    demo.assets.clear();
    JobSystem::get().shutdown();
    demo.plat.shutdown();
    LOGI("TERRA Engine to'xtatildi");
}
