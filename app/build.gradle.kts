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

        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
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
}

dependencies {
    compileOnly(libs.libxposed)
    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.junit)
}