// SPDX-License-Identifier: GPL-3.0-or-later
plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

android {
    // PLACEHOLDER: the namespace and application ID must change before any release.
    // The JNI function name in src/main/cpp/engine_bridge.cpp contains the package name,
    // so change it at the same time.
    namespace = "com.example.padsketch"

    // The current stable Compose libraries need compileSdk 37.1 or later.
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.example.padsketch" // PLACEHOLDER, see above.
        minSdk = 29
        targetSdk = 36
        versionCode = 2
        versionName = "0.2.0"

        ndk {
            abiFilters += listOf("arm64-v8a", "x86_64")
        }
    }

    buildFeatures {
        compose = true
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.31.5"
        }
    }
}

dependencies {
    implementation(platform("androidx.compose:compose-bom:2026.12.00"))
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.activity:activity-compose:1.13.1")

    testImplementation("junit:junit:4.13.2")
}

// Gradle prints only failed tests by default. The log must show which tests ran.
tasks.withType<Test>().configureEach {
    testLogging {
        events("passed", "skipped", "failed")
    }
}
