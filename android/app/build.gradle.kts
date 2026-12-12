// The Tumon phone app: sends the phone's camera to Tumon on a laptop (docs/phone-protocol.md, ADR 0008).
// Only the Android framework and the Kotlin standard library: no other libraries are shipped.
plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.skillshub.tumon"
    compileSdk = 36

    defaultConfig {
        applicationId = "com.skillshub.tumon"
        minSdk = 26
        targetSdk = 36
        versionCode = 2
        versionName = "0.10.0"
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    lint {
        warningsAsErrors = false
        abortOnError = true
    }
}

kotlin {
    jvmToolchain(17)
}

dependencies {
    testImplementation("junit:junit:4.13.2")
}
