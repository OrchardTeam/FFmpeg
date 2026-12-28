plugins {
    `java-library`
    `maven-publish`
}

group = "ffmpeg.single"
version = "9.1"

repositories {
    mavenCentral()
}

java {
    sourceCompatibility = JavaVersion.VERSION_11
    targetCompatibility = JavaVersion.VERSION_11
    withSourcesJar()
}

dependencies {
    compileOnly("org.teavm:teavm-jso:0.17.1")
    compileOnly("org.teavm:teavm-interop:0.17.1")
}

publishing {
    publications {
        create<MavenPublication>("library") {
            from(components["java"])
        }
    }
}
