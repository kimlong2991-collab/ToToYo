import java.util.Properties
import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

// Release signing comes only from environment variables, so no key is ever in the repo.
val releaseKeystore: String? = System.getenv("TOTOYO_KEYSTORE_FILE")?.takeIf { it.isNotBlank() }

// GitHub gives every run a higher number, so a newer build can always replace an older one.
val buildNumber: Int = System.getenv("GITHUB_RUN_NUMBER")?.toIntOrNull() ?: 1

val appVersion = "0.13.0"

// The app downloads its game data from the public repo "ToToYo-data" of the same GitHub account.
val gameData = Properties().apply {
    rootProject.file("data/gamedata.properties").inputStream().use { load(it) }
}
val dataOwner: String = System.getenv("GITHUB_REPOSITORY_OWNER")?.takeIf { it.isNotBlank() }
    ?: providers.gradleProperty("totoyo.dataOwner").get()
val dataVersion: String = gameData.getProperty("version")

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

        buildConfigField(
            "String",
            "DATA_URL",
            "\"https://github.com/$dataOwner/ToToYo-data/releases/download/" +
                "data-$dataVersion/totoyo-data-$dataVersion.pak\"",
        )
        buildConfigField("long", "DATA_SIZE", "${gameData.getProperty("size")}L")
        buildConfigField("String", "DATA_SHA256", "\"${gameData.getProperty("sha256")}\"")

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
        buildConfig = true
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
