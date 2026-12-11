# TERRA Engine v1.2

Android (arm64-v8a) uchun 100% C++20 / OpenGL ES 3.2 dvigatel. Java/Kotlin yo'q:
faqat `android.app.NativeActivity` + `android_native_app_glue`.

## v1.2 — NDK kompilyatsiya tuzatishlari
1. `platform/AndroidPlatform.cpp` (frameBegin, ~242-qator)
   Xato: `'ALooper_pollAll' is unavailable: obsoleted in Android 1`
   Yechim: `ALooper_pollOnce` + drain-sikli. WAKE/CALLBACK kodlarida sikl davom
   etadi (timeout 0 ga o'tadi), TIMEOUT/ERROR da chiqadi. Eventlar yo'qolmaydi.
2. `renderer/ShadowMap.cpp` (init, ~36-qator)
   Xato: `use of undeclared identifier 'glDrawBuffer'`
   Yechim: `const GLenum drawBufs[1] = {GL_NONE}; glDrawBuffers(1, drawBufs);`
   `glDrawBuffer` desktop GL; ES 3.x da `glDrawBuffers` mavjud. `glReadBuffer` qoladi.
3. Gradle `ninja: Entering directory ...` xatosi — yuqoridagi ikkisining oqibati.

## v1.1 — CI tuzatishi
`android-actions/setup-android` olib tashlandi: Google eskirgan `tools` paketini
tarqatishni to'xtatdi -> `sdkmanager exit 1`. Endi runner'dagi sdkmanager to'g'ridan-
to'g'ri chaqiriladi, litsenziyalar qabul qilinadi, `local.properties` yoziladi.
Build logi Annotations'ga chiqadi (blob DNS bloklanganda ham o'qiladi).

## Qurish
GitHub: repoga push -> Actions -> "TERRA Engine APK" -> artifact `TERRA-Engine-arm64-v8a`.
Lokal: JDK 17 + Android SDK/NDK 27.2.12479018 + Gradle 8.9

    gradle assembleRelease --no-daemon --stacktrace
    adb install -r app/build/outputs/apk/release/app-release.apk
    adb logcat -s TERRA

## Modullar
core/    Logger, LinearAllocator, JobSystem (barcha yadrolar)
math/    NEON Vec3/Vec4/Mat3/Mat4/Quat
ecs/     sparse-set Data-Oriented ECS
physics/ AABB/Sphere/OBB, RigidBody, Raycast, parallel PhysicsWorld
assets/  PNG(ichki inflate)/TGA, glTF 2.0/GLB/OBJ, tangent, kesh
renderer/PBR(GGX), ShadowMap+PCF, HDR+Bloom+ACES+Gamma+FXAA
platform/EGL, multi-touch, akselerometr/giroskop, DeltaTime/FPS

## Boshqaruv
1 barmoq surish = kamera orbitasi; 2 barmoq = zoom; qisqa tegish = raycast impuls.

## Cheklovlar (halol)
Bitta soya kaskadi, box-box manifold approksimatsiyasi, kontakt yechimi ketma-ket
(generatsiya parallel), IBL/SSR/TAA yo'q, PNG 8-bit non-interlaced.
Bu ixcham, ishlaydigan poydevor - Unreal/Frostbite darajasi emas.
