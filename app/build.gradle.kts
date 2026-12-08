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
        versionCode = providers
            .gradleProperty("releaseVersionCode")
            .map(String::toInt)
            .orElse(1)
            .get()
        versionName = providers
            .gradleProperty("releaseVersion")
            .orElse("0.1.0")
            .get()

        ndk {
            //noinspection ChromeOsAbiSupport
            abiFilters += "arm64-v8a"
        }

        signingConfigs {
            create("release") {
                System.getenv("ANDROID_KEYSTORE_PATH")?.let {
                    storeFile = file(it)
                    storeType = "JKS"
                    storePassword = System.getenv("ANDROID_KEYSTORE_PASSWORD")
                    keyAlias = System.getenv("ANDROID_KEY_ALIAS")
                    keyPassword = System.getenv("ANDROID_KEY_PASSWORD")
                }
            }
        }

        buildTypes {
            getByName("release") {
                isMinifyEnabled = false
                isShrinkResources = false

                if (System.getenv("ANDROID_KEYSTORE_PATH") != null) {
                    signingConfig = signingConfigs.getByName("release")
                }
            }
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