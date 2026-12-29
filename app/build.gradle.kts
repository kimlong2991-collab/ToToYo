import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

// Release signing comes only from environment variables, so no key is ever in the repo.
val releaseKeystore: String? = System.getenv("TOTOYO_KEYSTORE_FILE")?.takeIf { it.isNotBlank() }

// GitHub gives every run a higher number, so a newer build can always replace an older one.
val buildNumber: Int = System.getenv("GITHUB_RUN_NUMBER")?.toIntOrNull() ?: 1

val appVersion = "0.23.0"

android {
    namespace = "com.totoyo.game"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    ndkVersion = "28.2.13676358"

    defaultConfig {
        applicationId = "com.totoyo.game"
        minSdk = 26
        targetSdk = 36
        versionCode = buildNumber
        versionName = appVersion

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }
        externalNativeBuild {
            cmake {
                // The prebuilt GameActivity library needs the shared C++ runtime.
                arguments += listOf("-DANDROID_STL=c++_shared", "-DTOTOYO_VERSION=$appVersion")
            }
        }
    }

    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = System.getenv("TOTOYO_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("TOTOYO_KEY_ALIAS")
                keyPassword = System.getenv("TOTOYO_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        debug {
            // Lets the debug and release apps sit side by side on one phone.
            applicationIdSuffix = ".debug"
            versionNameSuffix = "-debug"
            // Without optimization the game would run several times slower.
            externalNativeBuild {
                cmake {
                    arguments += "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
                }
            }
        }
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.findByName("release")
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    buildFeatures {
        prefab = true
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

kotlin {
    compilerOptions {
        jvmTarget.set(JvmTarget.JVM_17)
    }
}

dependencies {
    implementation(libs.androidx.appcompat)
    implementation(libs.androidx.core)
    implementation(libs.androidx.games.activity)
}
