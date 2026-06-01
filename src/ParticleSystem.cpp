#include "ParticleSystem.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <chrono>
#include <iostream>

ParticleSystem::ParticleSystem(int numParticles, int width, int height)
    : m_numParticles(numParticles), m_width(width), m_height(height),
      m_externalForceX(0.0f), m_externalForceY(0.0f),
      m_rng(std::random_device{}()),
      m_recording(false), m_recordingTime(0.0f), m_recordingDt(0.05f),
      m_maxRecordingTime(10.0f)
{
    for (int i = 0; i < static_cast<int>(ParticleGroup::COUNT); i++) {
        m_groupForces[i] = {0.0f, 0.0f};
    }
    m_particles.resize(numParticles);
    resetParticles();
}

ParticleSystem::~ParticleSystem() {
    if (m_recording) {
        stopRecording();
    }
}

int ParticleSystem::getGroupStartIndex(ParticleGroup group) const {
    int groupSize = m_numParticles / static_cast<int>(ParticleGroup::COUNT);
    return static_cast<int>(group) * groupSize;
}

int ParticleSystem::getGroupSize(ParticleGroup group) const {
    int groupSize = m_numParticles / static_cast<int>(ParticleGroup::COUNT);
    if (group == ParticleGroup::BLUE) {
        int remainder = m_numParticles % static_cast<int>(ParticleGroup::COUNT);
        return groupSize + remainder;
    }
    return groupSize;
}

void ParticleSystem::resetParticles() {
    std::lock_guard<std::mutex> lock(m_rngMutex);
    std::uniform_real_distribution<float> distX(0.0f, static_cast<float>(m_width));
    std::uniform_real_distribution<float> distY(0.0f, static_cast<float>(m_height));
    std::uniform_real_distribution<float> distLife(50.0f, 200.0f);
    
    for (int g = 0; g < static_cast<int>(ParticleGroup::COUNT); g++) {
        int start = getGroupStartIndex(static_cast<ParticleGroup>(g));
        int size = getGroupSize(static_cast<ParticleGroup>(g));
        for (int i = start; i < start + size; i++) {
            m_particles[i].x = distX(m_rng);
            m_particles[i].y = distY(m_rng);
            m_particles[i].vx = 0.0f;
            m_particles[i].vy = 0.0f;
            m_particles[i].age = 0.0f;
            m_particles[i].life = distLife(m_rng);
            m_particles[i].group = static_cast<ParticleGroup>(g);
        }
    }
    
    std::atomic_thread_fence(std::memory_order_release);
}

void ParticleSystem::spawnParticle(Particle& p, std::mt19937& rng, ParticleGroup group) {
    std::uniform_real_distribution<float> distX(0.0f, static_cast<float>(m_width));
    std::uniform_real_distribution<float> distY(0.0f, static_cast<float>(m_height));
    std::uniform_real_distribution<float> distLife(50.0f, 200.0f);
    
    p.x = distX(rng);
    p.y = distY(rng);
    p.vx = 0.0f;
    p.vy = 0.0f;
    p.age = 0.0f;
    p.life = distLife(rng);
    p.group = group;
}

void ParticleSystem::spawnParticleLocked(Particle& p, ParticleGroup group) {
    std::lock_guard<std::mutex> lock(m_rngMutex);
    std::uniform_real_distribution<float> distX(0.0f, static_cast<float>(m_width));
    std::uniform_real_distribution<float> distY(0.0f, static_cast<float>(m_height));
    std::uniform_real_distribution<float> distLife(50.0f, 200.0f);
    
    p.x = distX(m_rng);
    p.y = distY(m_rng);
    p.vx = 0.0f;
    p.vy = 0.0f;
    p.age = 0.0f;
    p.life = distLife(m_rng);
    p.group = group;
}

void ParticleSystem::addExternalForce(float fx, float fy) {
    m_externalForceX.store(fx, std::memory_order_relaxed);
    m_externalForceY.store(fy, std::memory_order_relaxed);
}

void ParticleSystem::setGroupForce(ParticleGroup group, float fx, float fy) {
    int idx = static_cast<int>(group);
    if (idx >= 0 && idx < static_cast<int>(ParticleGroup::COUNT)) {
        m_groupForces[idx].fx = fx;
        m_groupForces[idx].fy = fy;
    }
}

GroupForce ParticleSystem::getGroupForce(ParticleGroup group) const {
    int idx = static_cast<int>(group);
    if (idx >= 0 && idx < static_cast<int>(ParticleGroup::COUNT)) {
        return m_groupForces[idx];
    }
    return {0.0f, 0.0f};
}

void ParticleSystem::updateParticleRange(int start, int end, const FluidSolver& solver, float dt, 
                                         std::mt19937& threadRng) {
    const float globalForceX = m_externalForceX.load(std::memory_order_relaxed);
    const float globalForceY = m_externalForceY.load(std::memory_order_relaxed);
    
    const float scaleX = static_cast<float>(solver.getWidth()) / static_cast<float>(m_width);
    const float scaleY = static_cast<float>(solver.getHeight()) / static_cast<float>(m_height);
    
    GroupForce localGroupForces[static_cast<int>(ParticleGroup::COUNT)];
    for (int g = 0; g < static_cast<int>(ParticleGroup::COUNT); g++) {
        localGroupForces[g] = m_groupForces[g];
    }
    
    for (int i = start; i < end; i++) {
        Particle& p = m_particles[i];
        
        int groupIdx = static_cast<int>(p.group);
        float forceX = globalForceX + localGroupForces[groupIdx].fx;
        float forceY = globalForceY + localGroupForces[groupIdx].fy;
        
        const float fluidVx = solver.getVelocityX(p.x * scaleX, p.y * scaleY);
        const float fluidVy = solver.getVelocityY(p.x * scaleX, p.y * scaleY);
        
        p.vx = fluidVx + forceX * dt;
        p.vy = fluidVy + forceY * dt;
        
        p.x += p.vx * dt * 50.0f;
        p.y += p.vy * dt * 50.0f;
        
        p.age += dt;
        
        if (p.x < 0.0f) p.x = static_cast<float>(m_width);
        if (p.x > static_cast<float>(m_width)) p.x = 0.0f;
        if (p.y < 0.0f) p.y = static_cast<float>(m_height);
        if (p.y > static_cast<float>(m_height)) p.y = 0.0f;
        
        if (p.age > p.life) {
            spawnParticle(p, threadRng, p.group);
        }
    }
}

void ParticleSystem::update(const FluidSolver& solver, float dt) {
    unsigned int numThreads = std::thread::hardware_concurrency();
    if (numThreads == 0) numThreads = 4;
    
    int particlesPerThread = m_numParticles / numThreads;
    std::vector<std::thread> threads;
    std::vector<std::mt19937> threadRngs;
    
    std::random_device rd;
    for (unsigned int t = 0; t < numThreads; t++) {
        threadRngs.emplace_back(rd());
    }
    
    for (unsigned int t = 0; t < numThreads; t++) {
        int start = t * particlesPerThread;
        int end = (t == numThreads - 1) ? m_numParticles : (t + 1) * particlesPerThread;
        threads.emplace_back(&ParticleSystem::updateParticleRange, this, start, end, 
                            std::cref(solver), dt, std::ref(threadRngs[t]));
    }
    
    for (auto& th : threads) {
        th.join();
    }
    
    std::atomic_thread_fence(std::memory_order_release);
    
    if (m_recording) {
        recordFrame();
    }
}

float ParticleSystem::getAverageSpeed() const {
    std::atomic_thread_fence(std::memory_order_acquire);
    
    std::atomic<double> totalSpeed(0.0);
    
    unsigned int numThreads = std::thread::hardware_concurrency();
    if (numThreads == 0) numThreads = 4;
    
    int particlesPerThread = m_numParticles / numThreads;
    std::vector<std::thread> threads;
    
    for (unsigned int t = 0; t < numThreads; t++) {
        int start = t * particlesPerThread;
        int end = (t == numThreads - 1) ? m_numParticles : (t + 1) * particlesPerThread;
        
        threads.emplace_back([this, start, end, &totalSpeed]() {
            double localSum = 0.0;
            for (int i = start; i < end; i++) {
                const Particle& p = m_particles[i];
                localSum += std::sqrt(static_cast<double>(p.vx) * p.vx + 
                                     static_cast<double>(p.vy) * p.vy);
            }
            totalSpeed.fetch_add(localSum, std::memory_order_relaxed);
        });
    }
    
    for (auto& th : threads) {
        th.join();
    }
    
    return static_cast<float>(totalSpeed.load(std::memory_order_relaxed) / 
                              static_cast<double>(m_numParticles));
}

float ParticleSystem::getTotalEnergy() const {
    std::atomic_thread_fence(std::memory_order_acquire);
    
    std::atomic<double> totalEnergy(0.0);
    
    unsigned int numThreads = std::thread::hardware_concurrency();
    if (numThreads == 0) numThreads = 4;
    
    int particlesPerThread = m_numParticles / numThreads;
    std::vector<std::thread> threads;
    
    for (unsigned int t = 0; t < numThreads; t++) {
        int start = t * particlesPerThread;
        int end = (t == numThreads - 1) ? m_numParticles : (t + 1) * particlesPerThread;
        
        threads.emplace_back([this, start, end, &totalEnergy]() {
            double localSum = 0.0;
            for (int i = start; i < end; i++) {
                const Particle& p = m_particles[i];
                double vx = static_cast<double>(p.vx);
                double vy = static_cast<double>(p.vy);
                localSum += 0.5 * (vx * vx + vy * vy);
            }
            totalEnergy.fetch_add(localSum, std::memory_order_relaxed);
        });
    }
    
    for (auto& th : threads) {
        th.join();
    }
    
    return static_cast<float>(totalEnergy.load(std::memory_order_relaxed));
}

float ParticleSystem::getGroupAverageSpeed(ParticleGroup group) const {
    std::atomic_thread_fence(std::memory_order_acquire);
    int start = getGroupStartIndex(group);
    int size = getGroupSize(group);
    
    double totalSpeed = 0.0;
    for (int i = start; i < start + size; i++) {
        const Particle& p = m_particles[i];
        totalSpeed += std::sqrt(static_cast<double>(p.vx) * p.vx + 
                               static_cast<double>(p.vy) * p.vy);
    }
    return static_cast<float>(totalSpeed / static_cast<double>(size));
}

float ParticleSystem::getGroupTotalEnergy(ParticleGroup group) const {
    std::atomic_thread_fence(std::memory_order_acquire);
    int start = getGroupStartIndex(group);
    int size = getGroupSize(group);
    
    double totalEnergy = 0.0;
    for (int i = start; i < start + size; i++) {
        const Particle& p = m_particles[i];
        double vx = static_cast<double>(p.vx);
        double vy = static_cast<double>(p.vy);
        totalEnergy += 0.5 * (vx * vx + vy * vy);
    }
    return static_cast<float>(totalEnergy);
}

bool ParticleSystem::startRecording(const std::string& filename, float dt) {
    if (m_recording) {
        stopRecording();
    }
    m_recordingFilename = filename;
    m_recordingDt = dt;
    m_recordingTime = 0.0f;
    m_recordedFrames.clear();
    m_recording = true;
    std::cout << "Recording started: " << filename << std::endl;
    return true;
}

void ParticleSystem::stopRecording() {
    if (!m_recording) return;
    m_recording = false;
    
    if (saveRecording()) {
        std::cout << "Recording saved: " << m_recordingFilename 
                  << " (" << m_recordedFrames.size() << " frames)" << std::endl;
    } else {
        std::cerr << "Failed to save recording!" << std::endl;
    }
    m_recordedFrames.clear();
}

void ParticleSystem::recordFrame() {
    if (!m_recording) return;
    
    m_recordingTime += m_recordingDt;
    if (m_recordingTime > m_maxRecordingTime) {
        stopRecording();
        return;
    }
    
    FrameData frame;
    frame.positionsX.resize(m_numParticles);
    frame.positionsY.resize(m_numParticles);
    frame.groups.resize(m_numParticles);
    
    std::atomic_thread_fence(std::memory_order_acquire);
    
    for (int i = 0; i < m_numParticles; i++) {
        frame.positionsX[i] = m_particles[i].x;
        frame.positionsY[i] = m_particles[i].y;
        frame.groups[i] = static_cast<int>(m_particles[i].group);
    }
    
    m_recordedFrames.push_back(std::move(frame));
}

bool ParticleSystem::saveRecording() {
    std::ofstream file(m_recordingFilename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Cannot open file for writing: " << m_recordingFilename << std::endl;
        return false;
    }
    
    TrajectoryHeader header;
    std::memcpy(header.magic, "FPTJ", 4);
    header.numParticles = m_numParticles;
    header.numFrames = static_cast<int>(m_recordedFrames.size());
    header.dt = m_recordingDt;
    header.windowWidth = m_width;
    header.windowHeight = m_height;
    
    file.write(reinterpret_cast<const char*>(&header), sizeof(TrajectoryHeader));
    
    for (const auto& frame : m_recordedFrames) {
        file.write(reinterpret_cast<const char*>(frame.positionsX.data()), 
                   m_numParticles * sizeof(float));
        file.write(reinterpret_cast<const char*>(frame.positionsY.data()), 
                   m_numParticles * sizeof(float));
        file.write(reinterpret_cast<const char*>(frame.groups.data()), 
                   m_numParticles * sizeof(int));
    }
    
    file.close();
    return true;
}

void ParticleSystem::getGroupColor(ParticleGroup group, float& r, float& g, float& b) {
    switch (group) {
        case ParticleGroup::RED:   r = 1.0f; g = 0.25f; b = 0.25f; break;
        case ParticleGroup::GREEN: r = 0.25f; g = 1.0f;  b = 0.25f; break;
        case ParticleGroup::BLUE:  r = 0.35f; g = 0.45f; b = 1.0f;  break;
        default: r = 1.0f; g = 1.0f; b = 1.0f; break;
    }
}

bool ParticleSystem::playback(const std::string& filename, int windowWidth, int windowHeight) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Cannot open file for reading: " << filename << std::endl;
        return false;
    }
    
    TrajectoryHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(TrajectoryHeader));
    
    if (std::memcmp(header.magic, "FPTJ", 4) != 0) {
        std::cerr << "Invalid trajectory file format!" << std::endl;
        file.close();
        return false;
    }
    
    std::cout << "Playback: " << header.numParticles << " particles, " 
              << header.numFrames << " frames" << std::endl;
    
    int numParticles = header.numParticles;
    int numFrames = header.numFrames;
    
    std::vector<FrameData> frames;
    frames.reserve(numFrames);
    
    for (int f = 0; f < numFrames; f++) {
        FrameData frame;
        frame.positionsX.resize(numParticles);
        frame.positionsY.resize(numParticles);
        frame.groups.resize(numParticles);
        
        file.read(reinterpret_cast<char*>(frame.positionsX.data()), numParticles * sizeof(float));
        file.read(reinterpret_cast<char*>(frame.positionsY.data()), numParticles * sizeof(float));
        file.read(reinterpret_cast<char*>(frame.groups.data()), numParticles * sizeof(int));
        
        if (file.gcount() == 0) break;
        frames.push_back(std::move(frame));
    }
    file.close();
    
    numFrames = static_cast<int>(frames.size());
    
    Renderer renderer(windowWidth, windowHeight);
    if (!renderer.init()) {
        std::cerr << "Failed to initialize renderer for playback!" << std::endl;
        return false;
    }
    
    std::cout << "Playing back " << numFrames << " frames... Close window to stop." << std::endl;
    
    auto frameDuration = std::chrono::duration<float>(header.dt);
    int currentFrame = 0;
    
    std::vector<Particle> playbackParticles(numParticles);
    
    while (!renderer.shouldClose() && currentFrame < numFrames) {
        auto frameStart = std::chrono::high_resolution_clock::now();
        
        const FrameData& frame = frames[currentFrame];
        
        for (int i = 0; i < numParticles; i++) {
            playbackParticles[i].x = frame.positionsX[i];
            playbackParticles[i].y = frame.positionsY[i];
            playbackParticles[i].vx = 0.0f;
            playbackParticles[i].vy = 0.0f;
            playbackParticles[i].age = 0.0f;
            playbackParticles[i].life = 1.0f;
            playbackParticles[i].group = static_cast<ParticleGroup>(frame.groups[i]);
        }
        
        renderer.renderPlayback(playbackParticles);
        renderer.swapBuffers();
        renderer.pollEvents();
        
        currentFrame++;
        
        auto frameEnd = std::chrono::high_resolution_clock::now();
        auto elapsed = frameEnd - frameStart;
        if (elapsed < frameDuration) {
            std::this_thread::sleep_for(frameDuration - elapsed);
        }
    }
    
    std::cout << "Playback finished." << std::endl;
    return true;
}
