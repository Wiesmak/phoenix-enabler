plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "io.github.wiesmak.phoenixenabler"
    compileSdk {
        version = release(37)
    }

    defaultConfig {
        applicationId = "io.github.wiesmak.phoenixenabler"
        minSdk = 29
        targetSdk = 37
        versionCode = 1
        versionName = "1.0"

        ndk {
            //noinspection ChromeOsAbiSupport
            abiFilters += "arm64-v8a"
        }
    }

    buildTypes {
        release {
            optimization {
                enable = false
            }
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_21
        targetCompatibility = JavaVersion.VERSION_21
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
        }
    }
}

dependencies {
    compileOnly(libs.libxposed)
    implementation(libs.dexkit)
}