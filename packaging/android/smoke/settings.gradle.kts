pluginManagement {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}

dependencyResolutionManagement {
    repositoriesMode = RepositoriesMode.FAIL_ON_PROJECT_REPOS
    repositories {
        google()
        mavenCentral()
        // the archive under test, in the layout of a Maven repository (check-app.sh makes it), which is how the packages of other projects reach an app
        maven {
            url = uri(providers.gradleProperty("moneroNativeRepository").get())
            content { includeGroup("io.github.libmonero") }
        }
    }
}

rootProject.name = "monero-native-smoke"
include(":app")
