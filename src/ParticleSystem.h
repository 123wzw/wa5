#ifndef PARTICLE_SYSTEM_H
#define PARTICLE_SYSTEM_H

#include <vector>
#include <random>
#include <thread>
#include <atomic>
#include <mutex>
#include <fstream>
#include <string>
#include "FluidSolver.h"

enum class ParticleGroup : int {
    RED = 0,
    GREEN = 1,
    BLUE = 2,
    COUNT = 3
};

struct Particle {
    float x, y;
    float vx, vy;
    float age;
    float life;
    ParticleGroup group;
};

struct GroupForce {
    float fx, fy;
};

struct TrajectoryHeader {
    char magic[4];
    int numParticles;
    int numFrames;
    float dt;
    int windowWidth;
    int windowHeight;
};

struct FrameData {
    std::vector<float> positionsX;
    std::vector<float> positionsY;
    std::vector<int> groups;
};

class ParticleSystem {
public:
    ParticleSystem(int numParticles, int width, int height);
    ~ParticleSystem();

    void update(const FluidSolver& solver, float dt);
    void addExternalForce(float fx, float fy);
    void setGroupForce(ParticleGroup group, float fx, float fy);
    GroupForce getGroupForce(ParticleGroup group) const;
    void resetParticles();
    
    const std::vector<Particle>& getParticles() const { 
        std::atomic_thread_fence(std::memory_order_acquire);
        return m_particles; 
    }
    int getNumParticles() const { return m_numParticles; }
    int getGroupStartIndex(ParticleGroup group) const;
    int getGroupSize(ParticleGroup group) const;
    
    float getAverageSpeed() const;
    float getTotalEnergy() const;
    float getGroupAverageSpeed(ParticleGroup group) const;
    float getGroupTotalEnergy(ParticleGroup group) const;

    bool startRecording(const std::string& filename, float dt);
    void stopRecording();
    bool isRecording() const { return m_recording; }
    float getRecordingTime() const { return m_recordingTime; }
    void recordFrame();

    static bool playback(const std::string& filename, int windowWidth, int windowHeight);
    static void getGroupColor(ParticleGroup group, float& r, float& g, float& b);

private:
    int m_numParticles;
    int m_width;
    int m_height;
    std::atomic<float> m_externalForceX;
    std::atomic<float> m_externalForceY;
    GroupForce m_groupForces[static_cast<int>(ParticleGroup::COUNT)];
    
    std::vector<Particle> m_particles;
    mutable std::mutex m_particlesMutex;
    std::mt19937 m_rng;
    std::mutex m_rngMutex;
    
    bool m_recording;
    float m_recordingTime;
    float m_recordingDt;
    float m_maxRecordingTime;
    std::string m_recordingFilename;
    std::vector<FrameData> m_recordedFrames;
    
    void updateParticleRange(int start, int end, const FluidSolver& solver, float dt, 
                             std::mt19937& threadRng);
    void spawnParticle(Particle& p, std::mt19937& rng, ParticleGroup group);
    void spawnParticleLocked(Particle& p, ParticleGroup group);
    bool saveRecording();
};

#endif
