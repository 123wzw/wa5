#include <iostream>
#include <chrono>
#include <string>
#include <cstdlib>
#include <algorithm>

#include "FluidSolver.h"
#include "ParticleSystem.h"
#include "Renderer.h"
#include "ConsoleUI.h"

struct SimulationParams {
    int windowWidth = 1024;
    int windowHeight = 768;
    int numParticles = 100000;
    float viscosity = 0.0001f;
    int gridSize = 128;
    float dt = 0.05f;
    bool showHelp = false;
    std::string playbackFile;
};

void parseArguments(int argc, char* argv[], SimulationParams& params) {
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "--help" || arg == "-h") {
            params.showHelp = true;
        } else if (arg == "--width" && i + 1 < argc) {
            params.windowWidth = std::atoi(argv[++i]);
        } else if (arg == "--height" && i + 1 < argc) {
            params.windowHeight = std::atoi(argv[++i]);
        } else if (arg == "--particles" && i + 1 < argc) {
            params.numParticles = std::atoi(argv[++i]);
        } else if (arg == "--viscosity" && i + 1 < argc) {
            params.viscosity = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--grid-size" && i + 1 < argc) {
            params.gridSize = std::atoi(argv[++i]);
        } else if (arg == "--dt" && i + 1 < argc) {
            params.dt = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--playback" && i + 1 < argc) {
            params.playbackFile = argv[++i];
        }
    }
}

int main(int argc, char* argv[]) {
    SimulationParams params;
    parseArguments(argc, argv, params);
    
    if (params.showHelp) {
        ConsoleUI tempUI;
        tempUI.showHelp();
        return 0;
    }
    
    if (!params.playbackFile.empty()) {
        std::cout << "=== Playback Mode ===" << std::endl;
        std::cout << "File: " << params.playbackFile << std::endl;
        return ParticleSystem::playback(params.playbackFile, params.windowWidth, params.windowHeight) ? 0 : 1;
    }
    
    std::cout << "=== Fluid Particle Simulation (3-Group Mixing) ===" << std::endl;
    std::cout << "Window: " << params.windowWidth << "x" << params.windowHeight << std::endl;
    std::cout << "Particles: " << params.numParticles 
              << " (" << (params.numParticles / 3) << " per group)" << std::endl;
    std::cout << "Grid size: " << params.gridSize << "x" << params.gridSize << std::endl;
    std::cout << "Viscosity: " << params.viscosity << std::endl;
    std::cout << std::endl;
    
    int gridWidth = params.gridSize;
    int gridHeight = static_cast<int>(static_cast<float>(params.gridSize) * 
                          static_cast<float>(params.windowHeight) / 
                          static_cast<float>(params.windowWidth));
    
    FluidSolver solver(gridWidth, gridHeight, params.dt, params.viscosity);
    
    ParticleSystem particles(params.numParticles, params.windowWidth, params.windowHeight);
    
    Renderer renderer(params.windowWidth, params.windowHeight);
    if (!renderer.init()) {
        std::cerr << "Failed to initialize renderer!" << std::endl;
        return 1;
    }
    
    ConsoleUI consoleUI;
    if (!consoleUI.init()) {
        std::cerr << "Failed to initialize console UI!" << std::endl;
        return 1;
    }
    
    double lastMouseX = 0.0, lastMouseY = 0.0;
    bool mouseDragging = false;
    
    float externalForceX = 0.0f;
    float externalForceY = 0.0f;
    
    float redForceX = 0.0f, redForceY = 0.0f;
    float greenForceX = 0.0f, greenForceY = 0.0f;
    float blueForceX = 0.0f, blueForceY = 0.0f;
    
    auto lastTime = std::chrono::high_resolution_clock::now();
    int frameCount = 0;
    float fps = 0.0f;
    
    std::cout << "Simulation started. Check the console window for controls." << std::endl;
    
    while (!renderer.shouldClose() && !consoleUI.shouldExit()) {
        auto currentTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> elapsed = currentTime - lastTime;
        frameCount++;
        
        if (elapsed.count() >= 0.5f) {
            fps = static_cast<float>(frameCount) / elapsed.count();
            frameCount = 0;
            lastTime = currentTime;
        }
        
        float viscDelta = consoleUI.getViscosityDelta();
        if (viscDelta != 0.0f) {
            float newVisc = solver.getViscosity() + viscDelta;
            newVisc = std::max(0.0f, std::min(0.01f, newVisc));
            solver.setViscosity(newVisc);
        }
        
        externalForceX += consoleUI.getForceXDelta();
        externalForceY += consoleUI.getForceYDelta();
        particles.addExternalForce(externalForceX, externalForceY);
        
        float redDelta = consoleUI.getRedForceDelta();
        if (redDelta != 0.0f) {
            redForceX += redDelta;
            particles.setGroupForce(ParticleGroup::RED, redForceX, redForceY);
        }
        
        float greenDelta = consoleUI.getGreenForceDelta();
        if (greenDelta != 0.0f) {
            greenForceX += greenDelta;
            particles.setGroupForce(ParticleGroup::GREEN, greenForceX, greenForceY);
        }
        
        float blueDelta = consoleUI.getBlueForceDelta();
        if (blueDelta != 0.0f) {
            blueForceX += blueDelta;
            particles.setGroupForce(ParticleGroup::BLUE, blueForceX, blueForceY);
        }
        
        if (consoleUI.getToggleRecording()) {
            if (particles.isRecording()) {
                particles.stopRecording();
            } else {
                particles.startRecording("trajectory.bin", params.dt);
            }
        }
        
        if (consoleUI.getResetRequested()) {
            particles.resetParticles();
        }
        
        double mouseX, mouseY;
        renderer.getMousePosition(mouseX, mouseY);
        
        if (renderer.isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
            if (mouseDragging) {
                float dx = static_cast<float>(mouseX - lastMouseX);
                float dy = static_cast<float>(mouseY - lastMouseY);
                
                float scaleX = static_cast<float>(gridWidth) / static_cast<float>(params.windowWidth);
                float scaleY = static_cast<float>(gridHeight) / static_cast<float>(params.windowHeight);
                
                int gridX = static_cast<int>(mouseX * scaleX);
                int gridY = static_cast<int>(mouseY * scaleY);
                
                solver.addVelocity(gridX, gridY, dx * 0.5f, dy * 0.5f, 8.0f);
            }
            mouseDragging = true;
            lastMouseX = mouseX;
            lastMouseY = mouseY;
        } else {
            mouseDragging = false;
        }
        
        solver.step();
        particles.update(solver, params.dt);
        
        renderer.render(particles);
        renderer.swapBuffers();
        renderer.pollEvents();
        
        float avgSpeed = particles.getAverageSpeed();
        float totalEnergy = particles.getTotalEnergy();
        consoleUI.updateStats(avgSpeed, totalEnergy, fps, solver.getViscosity(), 
                              externalForceX, externalForceY,
                              redForceX, redForceY, greenForceX, greenForceY, blueForceX, blueForceY,
                              particles.isRecording(), particles.getRecordingTime());
    }
    
    if (particles.isRecording()) {
        particles.stopRecording();
    }
    
    consoleUI.shutdown();
    
    std::cout << "\nSimulation ended." << std::endl;
    
    return 0;
}
