#ifndef CONSOLE_UI_H
#define CONSOLE_UI_H

#include <ncurses.h>
#include <string>
#include <atomic>
#include <thread>
#include <mutex>

class ConsoleUI {
public:
    ConsoleUI();
    ~ConsoleUI();

    bool init();
    void shutdown();
    
    void updateStats(float avgSpeed, float totalEnergy, float fps, float viscosity, 
                     float forceX, float forceY,
                     float redFx, float redFy, float greenFx, float greenFy, float blueFx, float blueFy,
                     bool recording, float recTime);
    void showHelp();
    
    bool shouldExit() const { return m_shouldExit.load(std::memory_order_acquire); }
    float getViscosityDelta() { return m_viscosityDelta.exchange(0.0f, std::memory_order_acq_rel); }
    float getForceXDelta() { return m_forceXDelta.exchange(0.0f, std::memory_order_acq_rel); }
    float getForceYDelta() { return m_forceYDelta.exchange(0.0f, std::memory_order_acq_rel); }
    bool getResetRequested() { return m_resetRequested.exchange(false, std::memory_order_acq_rel); }
    bool getToggleRecording() { return m_toggleRecording.exchange(false, std::memory_order_acq_rel); }
    
    float getRedForceDelta() { return m_redForceDelta.exchange(0.0f, std::memory_order_acq_rel); }
    float getGreenForceDelta() { return m_greenForceDelta.exchange(0.0f, std::memory_order_acq_rel); }
    float getBlueForceDelta() { return m_blueForceDelta.exchange(0.0f, std::memory_order_acq_rel); }

private:
    std::atomic<bool> m_shouldExit;
    std::atomic<bool> m_initialized;
    std::atomic<float> m_viscosityDelta;
    std::atomic<float> m_forceXDelta;
    std::atomic<float> m_forceYDelta;
    std::atomic<bool> m_resetRequested;
    std::atomic<bool> m_toggleRecording;
    std::atomic<float> m_redForceDelta;
    std::atomic<float> m_greenForceDelta;
    std::atomic<float> m_blueForceDelta;
    
    std::mutex m_statsMutex;
    float m_avgSpeed;
    float m_totalEnergy;
    float m_fps;
    float m_viscosity;
    float m_forceX;
    float m_forceY;
    float m_redFx, m_redFy;
    float m_greenFx, m_greenFy;
    float m_blueFx, m_blueFy;
    bool m_recording;
    float m_recTime;
    
    std::thread m_inputThread;
    std::atomic<bool> m_running;
    
    void inputLoop();
    void draw();
};

#endif
