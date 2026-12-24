#include "game/GameApp.hpp"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    bool smokeTest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") {
            smokeTest = true;
        }
    }

    apex::GameApp app;
    int w = smokeTest ? 640 : 1600;
    int h = smokeTest ? 360 : 900;
    if (!app.init(w, h, smokeTest)) {
        std::cerr << "Failed to initialize Apex Skate 3D.\n";
        return 1;
    }

    if (smokeTest) {
        std::cout << "[SmokeTest] Running 8 full PBR + Physics frames...\n";
        app.run(8);
        std::cout << "[SmokeTest] Success!\n";
    } else {
        app.run();
    }

    app.shutdown();
    return 0;
}
