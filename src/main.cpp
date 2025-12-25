#include "Application.h"
#include <iostream>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    Application app;
    
    if (!app.init()) {
        std::cerr << "Failed to initialize application" << std::endl;
        return 1;
    }

    std::cout << "QC-33" << std::endl;

    std::cout << "==============" << std::endl;
    std::cout << "Keys 1-9,0,Q-T: Play sounds" << std::endl;
    std::cout << "A + key: Select sound" << std::endl;
    std::cout << "S + key: Select pattern" << std::endl;
    std::cout << "Z: Toggle write mode" << std::endl;
    std::cout << "X + key: Record to slot" << std::endl;
    std::cout << "Space: Play/Stop" << std::endl;
    std::cout << "F: Cycle FX page" << std::endl;
    std::cout << "D: Cycle BPM preset" << std::endl;
    std::cout << "Arrow keys: Knobs A/B" << std::endl;

    app.run();

    return 0;
}
