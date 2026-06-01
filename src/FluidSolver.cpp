#include "FluidSolver.h"
#include <algorithm>
#include <iostream>

FluidSolver::FluidSolver(int width, int height, float dt, float viscosity, int numThreads)
    : m_width(width), m_height(height), m_dt(dt), m_viscosity(viscosity)
{
    int size = (width + 2) * (height + 2);
    
    u.resize(size, 0.0f);
    v.resize(size, 0.0f);
    u_prev.resize(size, 0.0f);
    v_prev.resize(size, 0.0f);
    dens.resize(size, 0.0f);
    dens_prev.resize(size, 0.0f);

    if (numThreads == 0) {
        m_numThreads = std::thread::hardware_concurrency();
        if (m_numThreads == 0) m_numThreads = 4;
    } else {
        m_numThreads = numThreads;
    }
    std::cout << "Fluid solver using " << m_numThreads << " threads" << std::endl;
}

FluidSolver::~FluidSolver() {}

void FluidSolver::addVelocity(int x, int y, float vx, float vy, float radius) {
    for (int j = -radius; j <= radius; j++) {
        for (int i = -radius; i <= radius; i++) {
            float dist = std::sqrt(static_cast<float>(i*i + j*j));
            if (dist <= radius) {
                int cx = x + i;
                int cy = y + j;
                if (cx >= 1 && cx <= m_width && cy >= 1 && cy <= m_height) {
                    float factor = 1.0f - dist / radius;
                    u_prev[IX(cx, cy)] += vx * factor;
                    v_prev[IX(cx, cy)] += vy * factor;
                }
            }
        }
    }
}

void FluidSolver::addDensity(int x, int y, float amount, float radius) {
    for (int j = -radius; j <= radius; j++) {
        for (int i = -radius; i <= radius; i++) {
            float dist = std::sqrt(static_cast<float>(i*i + j*j));
            if (dist <= radius) {
                int cx = x + i;
                int cy = y + j;
                if (cx >= 1 && cx <= m_width && cy >= 1 && cy <= m_height) {
                    float factor = 1.0f - dist / radius;
                    dens_prev[IX(cx, cy)] += amount * factor;
                }
            }
        }
    }
}

float FluidSolver::getVelocityX(float x, float y) const {
    std::atomic_thread_fence(std::memory_order_acquire);
    int i = static_cast<int>(x);
    int j = static_cast<int>(y);
    i = std::max(1, std::min(m_width, i));
    j = std::max(1, std::min(m_height, j));
    return u[IX(i, j)];
}

float FluidSolver::getVelocityY(float x, float y) const {
    std::atomic_thread_fence(std::memory_order_acquire);
    int i = static_cast<int>(x);
    int j = static_cast<int>(y);
    i = std::max(1, std::min(m_width, i));
    j = std::max(1, std::min(m_height, j));
    return v[IX(i, j)];
}

float FluidSolver::getAverageSpeed() const {
    std::atomic_thread_fence(std::memory_order_acquire);
    
    std::atomic<double> totalSpeed(0.0);
    
    int numThreads = m_numThreads;
    if (numThreads <= 1) numThreads = 1;
    
    int rowsPerThread = m_height / numThreads;
    std::vector<std::thread> threads;
    
    for (int t = 0; t < numThreads; t++) {
        int startJ = t * rowsPerThread + 1;
        int endJ = (t == numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
        
        threads.emplace_back([this, startJ, endJ, &totalSpeed]() {
            double localSum = 0.0;
            for (int j = startJ; j <= endJ; j++) {
                for (int i = 1; i <= m_width; i++) {
                    float vx = u[IX(i, j)];
                    float vy = v[IX(i, j)];
                    localSum += std::sqrt(static_cast<double>(vx)*vx + static_cast<double>(vy)*vy);
                }
            }
            totalSpeed.fetch_add(localSum, std::memory_order_relaxed);
        });
    }
    
    for (auto& th : threads) th.join();
    
    int count = m_width * m_height;
    return static_cast<float>(totalSpeed.load(std::memory_order_relaxed) / static_cast<double>(count));
}

float FluidSolver::getTotalEnergy() const {
    std::atomic_thread_fence(std::memory_order_acquire);
    
    std::atomic<double> totalEnergy(0.0);
    
    int numThreads = m_numThreads;
    if (numThreads <= 1) numThreads = 1;
    
    int rowsPerThread = m_height / numThreads;
    std::vector<std::thread> threads;
    
    for (int t = 0; t < numThreads; t++) {
        int startJ = t * rowsPerThread + 1;
        int endJ = (t == numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
        
        threads.emplace_back([this, startJ, endJ, &totalEnergy]() {
            double localSum = 0.0;
            for (int j = startJ; j <= endJ; j++) {
                for (int i = 1; i <= m_width; i++) {
                    float vx = u[IX(i, j)];
                    float vy = v[IX(i, j)];
                    double vxd = static_cast<double>(vx);
                    double vyd = static_cast<double>(vy);
                    localSum += 0.5 * (vxd*vxd + vyd*vyd);
                }
            }
            totalEnergy.fetch_add(localSum, std::memory_order_relaxed);
        });
    }
    
    for (auto& th : threads) th.join();
    
    return static_cast<float>(totalEnergy.load(std::memory_order_relaxed));
}

void FluidSolver::setBoundary(int b, std::vector<float>& x) {
    for (int i = 1; i <= m_width; i++) {
        x[IX(i, 0)] = b == 2 ? -x[IX(i, 1)] : x[IX(i, 1)];
        x[IX(i, m_height+1)] = b == 2 ? -x[IX(i, m_height)] : x[IX(i, m_height)];
    }
    for (int j = 1; j <= m_height; j++) {
        x[IX(0, j)] = b == 1 ? -x[IX(1, j)] : x[IX(1, j)];
        x[IX(m_width+1, j)] = b == 1 ? -x[IX(m_width, j)] : x[IX(m_width, j)];
    }

    x[IX(0, 0)] = 0.5f * (x[IX(1, 0)] + x[IX(0, 1)]);
    x[IX(0, m_height+1)] = 0.5f * (x[IX(1, m_height+1)] + x[IX(0, m_height)]);
    x[IX(m_width+1, 0)] = 0.5f * (x[IX(m_width, 0)] + x[IX(m_width+1, 1)]);
    x[IX(m_width+1, m_height+1)] = 0.5f * (x[IX(m_width, m_height+1)] + x[IX(m_width+1, m_height)]);
}

void FluidSolver::diffuse(int b, std::vector<float>& x, const std::vector<float>& x0, float diff) {
    float a = m_dt * diff * static_cast<float>(m_width * m_height);
    for (int k = 0; k < 20; k++) {
        for (int j = 1; j <= m_height; j++) {
            for (int i = 1; i <= m_width; i++) {
                x[IX(i, j)] = (x0[IX(i, j)] + a * (
                    x[IX(i-1, j)] + x[IX(i+1, j)] +
                    x[IX(i, j-1)] + x[IX(i, j+1)])) / (1 + 4 * a);
            }
        }
        setBoundary(b, x);
    }
}

void FluidSolver::diffuseParallel(int b, std::vector<float>& x, const std::vector<float>& x0, float diff) {
    float a = m_dt * diff * static_cast<float>(m_width * m_height);
    for (int k = 0; k < 20; k++) {
        std::vector<std::thread> threads;
        int rowsPerThread = m_height / m_numThreads;
        
        for (int t = 0; t < m_numThreads; t++) {
            int startJ = t * rowsPerThread + 1;
            int endJ = (t == m_numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
            
            threads.emplace_back([this, b, &x, &x0, a, startJ, endJ]() {
                for (int j = startJ; j <= endJ; j++) {
                    for (int i = 1; i <= m_width; i++) {
                        x[IX(i, j)] = (x0[IX(i, j)] + a * (
                            x[IX(i-1, j)] + x[IX(i+1, j)] +
                            x[IX(i, j-1)] + x[IX(i, j+1)])) / (1 + 4 * a);
                    }
                }
            });
        }
        
        for (auto& th : threads) th.join();
        setBoundary(b, x);
    }
}

void FluidSolver::advect(int b, std::vector<float>& d, const std::vector<float>& d0, 
                         const std::vector<float>& u, const std::vector<float>& v) {
    float dt0 = m_dt * static_cast<float>(m_width);
    for (int j = 1; j <= m_height; j++) {
        for (int i = 1; i <= m_width; i++) {
            float x = static_cast<float>(i) - dt0 * u[IX(i, j)];
            float y = static_cast<float>(j) - dt0 * v[IX(i, j)];
            
            x = clamp(x, 0.5f, m_width + 0.5f);
            y = clamp(y, 0.5f, m_height + 0.5f);
            
            int i0 = static_cast<int>(x);
            int i1 = i0 + 1;
            int j0 = static_cast<int>(y);
            int j1 = j0 + 1;
            
            float s1 = x - static_cast<float>(i0);
            float s0 = 1.0f - s1;
            float t1 = y - static_cast<float>(j0);
            float t0 = 1.0f - t1;
            
            i0 = std::max(1, std::min(m_width, i0));
            i1 = std::max(1, std::min(m_width, i1));
            j0 = std::max(1, std::min(m_height, j0));
            j1 = std::max(1, std::min(m_height, j1));
            
            d[IX(i, j)] = s0 * (t0 * d0[IX(i0, j0)] + t1 * d0[IX(i0, j1)]) +
                          s1 * (t0 * d0[IX(i1, j0)] + t1 * d0[IX(i1, j1)]);
        }
    }
    setBoundary(b, d);
}

void FluidSolver::advectParallel(std::vector<float>& d, const std::vector<float>& d0, 
                                 const std::vector<float>& u, const std::vector<float>& v) {
    float dt0 = m_dt * static_cast<float>(m_width);
    
    std::vector<std::thread> threads;
    int rowsPerThread = m_height / m_numThreads;
    
    for (int t = 0; t < m_numThreads; t++) {
        int startJ = t * rowsPerThread + 1;
        int endJ = (t == m_numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
        
        threads.emplace_back([this, &d, &d0, &u, &v, dt0, startJ, endJ]() {
            for (int j = startJ; j <= endJ; j++) {
                for (int i = 1; i <= m_width; i++) {
                    float x = static_cast<float>(i) - dt0 * u[IX(i, j)];
                    float y = static_cast<float>(j) - dt0 * v[IX(i, j)];
                    
                    x = clamp(x, 0.5f, m_width + 0.5f);
                    y = clamp(y, 0.5f, m_height + 0.5f);
                    
                    int i0 = static_cast<int>(x);
                    int i1 = i0 + 1;
                    int j0 = static_cast<int>(y);
                    int j1 = j0 + 1;
                    
                    float s1 = x - static_cast<float>(i0);
                    float s0 = 1.0f - s1;
                    float t1 = y - static_cast<float>(j0);
                    float t0 = 1.0f - t1;
                    
                    i0 = std::max(1, std::min(m_width, i0));
                    i1 = std::max(1, std::min(m_width, i1));
                    j0 = std::max(1, std::min(m_height, j0));
                    j1 = std::max(1, std::min(m_height, j1));
                    
                    d[IX(i, j)] = s0 * (t0 * d0[IX(i0, j0)] + t1 * d0[IX(i0, j1)]) +
                                  s1 * (t0 * d0[IX(i1, j0)] + t1 * d0[IX(i1, j1)]);
                }
            }
        });
    }
    
    for (auto& th : threads) th.join();
    setBoundary(0, d);
}

void FluidSolver::project(std::vector<float>& u, std::vector<float>& v, 
                          std::vector<float>& p, std::vector<float>& div) {
    for (int j = 1; j <= m_height; j++) {
        for (int i = 1; i <= m_width; i++) {
            div[IX(i, j)] = -0.5f * (
                u[IX(i+1, j)] - u[IX(i-1, j)] +
                v[IX(i, j+1)] - v[IX(i, j-1)]) / static_cast<float>(m_width);
            p[IX(i, j)] = 0.0f;
        }
    }
    setBoundary(0, div);
    setBoundary(0, p);

    for (int k = 0; k < 20; k++) {
        for (int j = 1; j <= m_height; j++) {
            for (int i = 1; i <= m_width; i++) {
                p[IX(i, j)] = (div[IX(i, j)] + 
                    p[IX(i-1, j)] + p[IX(i+1, j)] +
                    p[IX(i, j-1)] + p[IX(i, j+1)]) / 4.0f;
            }
        }
        setBoundary(0, p);
    }

    for (int j = 1; j <= m_height; j++) {
        for (int i = 1; i <= m_width; i++) {
            u[IX(i, j)] -= 0.5f * (p[IX(i+1, j)] - p[IX(i-1, j)]) * static_cast<float>(m_width);
            v[IX(i, j)] -= 0.5f * (p[IX(i, j+1)] - p[IX(i, j-1)]) * static_cast<float>(m_height);
        }
    }
    setBoundary(1, u);
    setBoundary(2, v);
}

void FluidSolver::projectParallel(std::vector<float>& u, std::vector<float>& v, 
                                  std::vector<float>& p, std::vector<float>& div) {
    std::vector<std::thread> threads;
    int rowsPerThread = m_height / m_numThreads;

    for (int t = 0; t < m_numThreads; t++) {
        int startJ = t * rowsPerThread + 1;
        int endJ = (t == m_numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
        
        threads.emplace_back([this, &u, &v, &p, &div, startJ, endJ]() {
            for (int j = startJ; j <= endJ; j++) {
                for (int i = 1; i <= m_width; i++) {
                    div[IX(i, j)] = -0.5f * (
                        u[IX(i+1, j)] - u[IX(i-1, j)] +
                        v[IX(i, j+1)] - v[IX(i, j-1)]) / static_cast<float>(m_width);
                    p[IX(i, j)] = 0.0f;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    setBoundary(0, div);
    setBoundary(0, p);

    for (int k = 0; k < 20; k++) {
        threads.clear();
        for (int t = 0; t < m_numThreads; t++) {
            int startJ = t * rowsPerThread + 1;
            int endJ = (t == m_numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
            
            threads.emplace_back([this, &p, &div, startJ, endJ]() {
                for (int j = startJ; j <= endJ; j++) {
                    for (int i = 1; i <= m_width; i++) {
                        p[IX(i, j)] = (div[IX(i, j)] + 
                            p[IX(i-1, j)] + p[IX(i+1, j)] +
                            p[IX(i, j-1)] + p[IX(i, j+1)]) / 4.0f;
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        setBoundary(0, p);
    }

    threads.clear();
    for (int t = 0; t < m_numThreads; t++) {
        int startJ = t * rowsPerThread + 1;
        int endJ = (t == m_numThreads - 1) ? m_height : (t + 1) * rowsPerThread;
        
        threads.emplace_back([this, &u, &v, &p, startJ, endJ]() {
            for (int j = startJ; j <= endJ; j++) {
                for (int i = 1; i <= m_width; i++) {
                    u[IX(i, j)] -= 0.5f * (p[IX(i+1, j)] - p[IX(i-1, j)]) * static_cast<float>(m_width);
                    v[IX(i, j)] -= 0.5f * (p[IX(i, j+1)] - p[IX(i, j-1)]) * static_cast<float>(m_height);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    setBoundary(1, u);
    setBoundary(2, v);
}

void FluidSolver::step() {
    const float viscosity = m_viscosity.load(std::memory_order_acquire);
    
    if (m_numThreads > 1) {
        diffuseParallel(1, u_prev, u, viscosity);
        diffuseParallel(2, v_prev, v, viscosity);
        
        projectParallel(u_prev, v_prev, u, v);
        
        advectParallel(u, u_prev, u_prev, v_prev);
        advectParallel(v, v_prev, u_prev, v_prev);
        
        projectParallel(u, v, u_prev, v_prev);
        
        diffuseParallel(0, dens_prev, dens, 0.0f);
        advectParallel(dens, dens_prev, u, v);
    } else {
        diffuse(1, u_prev, u, viscosity);
        diffuse(2, v_prev, v, viscosity);
        
        project(u_prev, v_prev, u, v);
        
        advect(1, u, u_prev, u_prev, v_prev);
        advect(2, v, v_prev, u_prev, v_prev);
        
        project(u, v, u_prev, v_prev);
        
        diffuse(0, dens_prev, dens, 0.0f);
        advect(0, dens, dens_prev, u, v);
    }
    
    std::fill(u_prev.begin(), u_prev.end(), 0.0f);
    std::fill(v_prev.begin(), v_prev.end(), 0.0f);
    std::fill(dens_prev.begin(), dens_prev.end(), 0.0f);
    
    std::atomic_thread_fence(std::memory_order_release);
}
