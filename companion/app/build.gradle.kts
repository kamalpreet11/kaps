plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

android {
    namespace = "dev.kaps.companion"
    compileSdk = 37

    defaultConfig {
        applicationId = "dev.kaps.companion"
        minSdk = 30
        targetSdk = 37
        versionCode = 1
        versionName = "0.1.0"
    }

    buildFeatures { compose = true }

    // The broker logs; on the Mac those calls do nothing.
    testOptions { unitTests.isReturnDefaultValues = true }

    // Install for the phone's own user only. Without this adb installs for every
    // user, and a phone with a work profile, Secure Folder or dual apps shows the
    // app twice.
    installation { installOptions += listOf("--user", "current") }

    packaging {
        resources {
            excludes += setOf(
                "META-INF/INDEX.LIST",
                "META-INF/io.netty.versions.properties",
                "META-INF/DEPENDENCIES",
                "META-INF/LICENSE*",
                "META-INF/NOTICE*",
            )
        }
    }
}

dependencies {
    implementation(libs.core.ktx)
    implementation(libs.activity.compose)
    implementation(libs.lifecycle.runtime.compose)
    implementation(libs.lifecycle.service)
    implementation(platform(libs.compose.bom))
    implementation(libs.compose.ui)
    implementation(libs.compose.material3)
    implementation(libs.hivemq.client)
    implementation(platform(libs.hivemq.websocket))
    implementation(libs.security.crypto)
    implementation(libs.coroutines.jdk8)

    testImplementation(libs.junit)
    testImplementation(libs.json)
}
