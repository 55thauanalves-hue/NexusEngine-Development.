# Compilação Android (NDK + NativeActivity — sem Java no núcleo)

O núcleo da **NEXUS ENGINE 0.3** é escrito em **C++17** e usa `android.app.NativeActivity` (`android:hasCode="false"`).

## Pré-requisitos gratuitos
1. **Android Command Line Tools** + **Android SDK** (platform `android-34`).
2. **Android NDK** (`r26+`) instalado via `sdkmanager "ndk;26.3.11579264"`.
3. **CMake 3.22+** e **Ninja**.

## Compilando a biblioteca nativa (.so) para ARM64
```bash
export ANDROID_NDK=/caminho/para/android-sdk/ndk/26.3.11579264
cmake -S android -B build-android \
  -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-24
cmake --build build-android
```

## Status atual (0.3)
- `android/CMakeLists.android.txt`, `android/AndroidManifest.xml` e `android/src/android_main.cpp` estão prontos como base de integração.
- **Nenhum APK foi gerado neste ambiente** porque o Android SDK/NDK não está instalado no servidor de compilação.
- Próximo passo (0.4): adicionar `build.gradle`/script `aapt2`+`apksigner` para empacotar `libnexus_android.so` em um APK assinável de teste e validar swapchain Vulkan em aparelho real.
