#ifndef RENDERER_H
#define RENDERER_H

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <vector>
#include "ParticleSystem.h"

class Renderer {
public:
    Renderer(int width, int height);
    ~Renderer();

    bool init();
    void render(const ParticleSystem& particles);
    void renderPlayback(const std::vector<Particle>& playbackParticles);
    void swapBuffers();
    bool shouldClose();
    void pollEvents();
    
    GLFWwindow* getWindow() { return m_window; }
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    
    void getMousePosition(double& x, double& y) const;
    bool isMouseButtonPressed(int button) const;

private:
    int m_width;
    int m_height;
    GLFWwindow* m_window;
    
    GLuint m_particleVAO;
    GLuint m_particleVBO;
    GLuint m_shaderProgram;
    
    bool initShaders();
    void compileShader(GLuint shader, const char* source);
    void hsvToRgb(float h, float s, float v, float& r, float& g, float& b);
};

#endif
