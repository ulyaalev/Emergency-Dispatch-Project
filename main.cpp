#include <SFML/Graphics.hpp>
#include <cstdio>
#include "SimulationEngine.h"
#include "GuiRenderer.h"

int main() {
    // Initialize simulation engine with city map and patient triage data
    SimulationEngine engine;
    if (!engine.initialize("data/city_map.txt", "data/patients.txt")) {
        std::printf("Error: Could not load data/city_map.txt or data/patients.txt\n");
        return 1;
    }

    // Create fixed 1280x760 SFML 3 window matching the reference layout
    sf::RenderWindow window(
        sf::VideoMode({1280u, 760u}),
        "C++ SFML Intelligent Healthcare Decision Support and Emergency Dispatch System",
        sf::Style::Titlebar | sf::Style::Close
    );
    window.setFramerateLimit(60);

    // Initialize GUI renderer, font, safe audio, and status log
    GuiRenderer renderer;
    renderer.initialize();

    char initMsg[96];
    std::snprintf(initMsg, sizeof(initMsg), "Loaded %d map nodes & %d queued patients.",
                  engine.getGraph().getNodeCount(), engine.getTriageQueue().getSize());
    renderer.addLog(initMsg);

    sf::Clock frameClock;

    // Main simulation and rendering loop
    while (window.isOpen()) {
        float dt = frameClock.restart().asSeconds();

        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            } else if (const auto* kp = event->getIf<sf::Event::KeyPressed>()) {
                if (kp->code == sf::Keyboard::Key::Escape) {
                    window.close();
                }
            }
            renderer.handleEvent(*event, engine);
        }

        renderer.update(dt, engine);

        window.clear(sf::Color(243, 241, 237));
        renderer.render(window, engine);
        window.display();
    }

    return 0;
}