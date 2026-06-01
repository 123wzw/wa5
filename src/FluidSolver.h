#ifndef FLUID_SOLVER_H
#define FLUID_SOLVER_H

#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <cmath>

class FluidSolver {
public:
    FluidSolver(int width, int height, float dt, float viscosity, int numThreads = 0);
    ~FluidSolver();

    void step();
    void addVelocity(int x, int y, float vx, float vy, float radius = 20.0f);
    void addDensity(int x, int y, float amount, float radius = 20.0f);
    
    float getVelocityX(float x, float y) const;
    float getVelocityY(float x, float y) const;
    
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    float getViscosity() const { return m_viscosity.load(std::memory_order_acquire); }
    void setViscosity(float v) { m_viscosity.store(v, std::memory_order_release); }
    
    float getAverageSpeed() const;
    float getTotalEnergy() const;

private:
    int m_width;
    int m_height;
    float m_dt;
    std::atomic<float> m_viscosity;
    int m_numThreads;

    std::vector<float> u, v;
    std::vector<float> u_prev, v_prev;
    std::vector<float> dens, dens_prev;

    void diffuse(int b, std::vector<float>& x, const std::vector<float>& x0, float diff);
    void advect(int b, std::vector<float>& d, const std::vector<float>& d0, 
                const std::vector<float>& u, const std::vector<float>& v);
    void project(std::vector<float>& u, std::vector<float>& v, 
                 std::vector<float>& p, std::vector<float>& div);
    void setBoundary(int b, std::vector<float>& x);

    void diffuseParallel(int b, std::vector<float>& x, const std::vector<float>& x0, float diff);
    void advectParallel(std::vector<float>& d, const std::vector<float>& d0, 
                        const std::vector<float>& u, const std::vector<float>& v);
    void projectParallel(std::vector<float>& u, std::vector<float>& v, 
                         std::vector<float>& p, std::vector<float>& div);

    inline int IX(int i, int j) const { return i + (m_width + 2) * j; }
    inline float clamp(float x, float a, float b) const { return x < a ? a : (x > b ? b : x); }
};

#endif
