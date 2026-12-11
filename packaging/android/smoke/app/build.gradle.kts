plugins {
    id("com.android.application")
}

android {
    namespace = "io.github.libmonero.smoke"
    compileSdk = 35
    // the NDK that built the libraries (NDK_VERSION in build-android.yml). The plugin asks the SDK for it, and for CMake
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "io.github.libmonero.smoke"
        // the archive sets minSdkVersion 28, and the manifest merger refuses a lower one
        minSdk = 28
        targetSdk = 35
        versionCode = 1
        versionName = "1"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        // the archive has the 64-bit ABIs only. Without this, the native build of the app asks Prefab for the 32-bit ones too, which it does not have
        ndk { abiFilters += listOf("arm64-v8a", "x86_64") }
    }

    buildFeatures { prefab = true }

    externalNativeBuild {
        cmake { path = file("src/main/cpp/CMakeLists.txt") }
    }
}

dependencies {
    implementation("io.github.libmonero:monero-native-android:${providers.gradleProperty("moneroNativeVersion").get()}")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("androidx.test:runner:1.7.0")
}
