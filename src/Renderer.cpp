#include "Renderer.h"
#include <iostream>
#include <cmath>

const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec2 aPos;
    layout (location = 1) in vec3 aColor;
    layout (location = 2) in float aSize;
    
    out vec3 particleColor;
    
    uniform vec2 screenSize;
    
    void main() {
        vec2 normalizedPos = (aPos / screenSize) * 2.0 - 1.0;
        normalizedPos.y = -normalizedPos.y;
        gl_Position = vec4(normalizedPos, 0.0, 1.0);
        gl_PointSize = aSize;
        particleColor = aColor;
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    in vec3 particleColor;
    out vec4 FragColor;
    
    void main() {
        vec2 coord = gl_PointCoord - vec2(0.5);
        float dist = length(coord);
        if (dist > 0.5) discard;
        
        float alpha = 1.0 - smoothstep(0.0, 0.5, dist);
        FragColor = vec4(particleColor, alpha * 0.8);
    }
)";

Renderer::Renderer(int width, int height)
    : m_width(width), m_height(height), m_window(nullptr),
      m_particleVAO(0), m_particleVBO(0), m_shaderProgram(0) {}

Renderer::~Renderer() {
    if (m_particleVAO != 0) glDeleteVertexArrays(1, &m_particleVAO);
    if (m_particleVBO != 0) glDeleteBuffers(1, &m_particleVBO);
    if (m_shaderProgram != 0) glDeleteProgram(m_shaderProgram);
    if (m_window != nullptr) glfwDestroyWindow(m_window);
    glfwTerminate();
}

bool Renderer::init() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef APPLE
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    m_window = glfwCreateWindow(m_width, m_height, "Fluid Particle Simulation", nullptr, nullptr);
    if (!m_window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        return false;
    }

    if (!initShaders()) {
        return false;
    }

    glGenVertexArrays(1, &m_particleVAO);
    glGenBuffers(1, &m_particleVBO);

    glBindVertexArray(m_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_particleVBO);
    
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));
    
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(5 * sizeof(float)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_PROGRAM_POINT_SIZE);

    return true;
}

bool Renderer::initShaders() {
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    compileShader(vertexShader, vertexShaderSource);

    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    compileShader(fragmentShader, fragmentShaderSource);

    m_shaderProgram = glCreateProgram();
    glAttachShader(m_shaderProgram, vertexShader);
    glAttachShader(m_shaderProgram, fragmentShader);
    glLinkProgram(m_shaderProgram);

    GLint success;
    GLchar infoLog[512];
    glGetProgramiv(m_shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(m_shaderProgram, 512, nullptr, infoLog);
        std::cerr << "Shader program linking error: " << infoLog << std::endl;
        return false;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return true;
}

void Renderer::compileShader(GLuint shader, const char* source) {
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success;
    GLchar infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "Shader compilation error: " << infoLog << std::endl;
    }
}

void Renderer::hsvToRgb(float h, float s, float v, float& r, float& g, float& b) {
    float c = v * s;
    float x = c * (1 - std::abs(std::fmod(h / 60.0f, 2.0f) - 1));
    float m = v - c;

    if (h >= 0 && h < 60) { r = c; g = x; b = 0; }
    else if (h >= 60 && h < 120) { r = x; g = c; b = 0; }
    else if (h >= 120 && h < 180) { r = 0; g = c; b = x; }
    else if (h >= 180 && h < 240) { r = 0; g = x; b = c; }
    else if (h >= 240 && h < 300) { r = x; g = 0; b = c; }
    else { r = c; g = 0; b = x; }

    r += m; g += m; b += m;
}

void Renderer::render(const ParticleSystem& particles) {
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const auto& particleList = particles.getParticles();
    std::vector<float> particleData;
    particleData.reserve(particleList.size() * 6);

    for (const auto& p : particleList) {
        float r, g, b;
        ParticleSystem::getGroupColor(p.group, r, g, b);
        
        particleData.push_back(p.x);
        particleData.push_back(p.y);
        particleData.push_back(r);
        particleData.push_back(g);
        particleData.push_back(b);
        particleData.push_back(3.0f);
    }

    glUseProgram(m_shaderProgram);
    
    GLint screenSizeLoc = glGetUniformLocation(m_shaderProgram, "screenSize");
    glUniform2f(screenSizeLoc, static_cast<float>(m_width), static_cast<float>(m_height));

    glBindVertexArray(m_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_particleVBO);
    glBufferData(GL_ARRAY_BUFFER, particleData.size() * sizeof(float), particleData.data(), GL_DYNAMIC_DRAW);
    
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(particleList.size()));
    
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Renderer::renderPlayback(const std::vector<Particle>& playbackParticles) {
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    std::vector<float> particleData;
    particleData.reserve(playbackParticles.size() * 6);

    for (const auto& p : playbackParticles) {
        float r, g, b;
        ParticleSystem::getGroupColor(p.group, r, g, b);
        
        particleData.push_back(p.x);
        particleData.push_back(p.y);
        particleData.push_back(r);
        particleData.push_back(g);
        particleData.push_back(b);
        particleData.push_back(3.0f);
    }

    glUseProgram(m_shaderProgram);
    
    GLint screenSizeLoc = glGetUniformLocation(m_shaderProgram, "screenSize");
    glUniform2f(screenSizeLoc, static_cast<float>(m_width), static_cast<float>(m_height));

    glBindVertexArray(m_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_particleVBO);
    glBufferData(GL_ARRAY_BUFFER, particleData.size() * sizeof(float), particleData.data(), GL_DYNAMIC_DRAW);
    
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(playbackParticles.size()));
    
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Renderer::swapBuffers() {
    glfwSwapBuffers(m_window);
}

bool Renderer::shouldClose() {
    return glfwWindowShouldClose(m_window);
}

void Renderer::pollEvents() {
    glfwPollEvents();
}

void Renderer::getMousePosition(double& x, double& y) const {
    glfwGetCursorPos(m_window, &x, &y);
}

bool Renderer::isMouseButtonPressed(int button) const {
    return glfwGetMouseButton(m_window, button) == GLFW_PRESS;
}
