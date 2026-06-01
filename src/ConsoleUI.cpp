#include "ConsoleUI.h"
#include <iostream>
#include <iomanip>
#include <sstream>

ConsoleUI::ConsoleUI()
    : m_shouldExit(false), m_initialized(false),
      m_viscosityDelta(0.0f), m_forceXDelta(0.0f), m_forceYDelta(0.0f), 
      m_resetRequested(false), m_toggleRecording(false),
      m_redForceDelta(0.0f), m_greenForceDelta(0.0f), m_blueForceDelta(0.0f),
      m_avgSpeed(0), m_totalEnergy(0), m_fps(0), m_viscosity(0),
      m_forceX(0), m_forceY(0),
      m_redFx(0), m_redFy(0), m_greenFx(0), m_greenFy(0), m_blueFx(0), m_blueFy(0),
      m_recording(false), m_recTime(0), m_running(false) {}

ConsoleUI::~ConsoleUI() {
    shutdown();
}

bool ConsoleUI::init() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);
    
    if (has_colors()) {
        start_color();
        init_pair(1, COLOR_GREEN, COLOR_BLACK);
        init_pair(2, COLOR_CYAN, COLOR_BLACK);
        init_pair(3, COLOR_YELLOW, COLOR_BLACK);
        init_pair(4, COLOR_RED, COLOR_BLACK);
        init_pair(5, COLOR_MAGENTA, COLOR_BLACK);
        init_pair(6, COLOR_BLUE, COLOR_BLACK);
    }
    
    m_initialized.store(true, std::memory_order_release);
    m_running.store(true, std::memory_order_release);
    m_inputThread = std::thread(&ConsoleUI::inputLoop, this);
    
    return true;
}

void ConsoleUI::shutdown() {
    m_running.store(false, std::memory_order_release);
    if (m_inputThread.joinable()) {
        m_inputThread.join();
    }
    if (m_initialized.load(std::memory_order_acquire)) {
        endwin();
        m_initialized.store(false, std::memory_order_release);
    }
}

void ConsoleUI::inputLoop() {
    while (m_running.load(std::memory_order_acquire)) {
        int ch = getch();
        if (ch != ERR) {
            switch (ch) {
                case 'q':
                case 'Q':
                    m_shouldExit.store(true, std::memory_order_release);
                    break;
                case 'v':
                    m_viscosityDelta.store(0.0001f, std::memory_order_release);
                    break;
                case 'V':
                    m_viscosityDelta.store(-0.0001f, std::memory_order_release);
                    break;
                case 'w':
                case KEY_UP:
                    m_forceYDelta.store(-5.0f, std::memory_order_release);
                    break;
                case 's':
                case KEY_DOWN:
                    m_forceYDelta.store(5.0f, std::memory_order_release);
                    break;
                case 'a':
                case KEY_LEFT:
                    m_forceXDelta.store(-5.0f, std::memory_order_release);
                    break;
                case 'd':
                case KEY_RIGHT:
                    m_forceXDelta.store(5.0f, std::memory_order_release);
                    break;
                case 'r':
                case 'R':
                    m_resetRequested.store(true, std::memory_order_release);
                    break;
                case 't':
                case 'T':
                    m_toggleRecording.store(true, std::memory_order_release);
                    break;
                case '1':
                    m_redForceDelta.store(5.0f, std::memory_order_release);
                    break;
                case '2':
                    m_greenForceDelta.store(5.0f, std::memory_order_release);
                    break;
                case '3':
                    m_blueForceDelta.store(5.0f, std::memory_order_release);
                    break;
                case '!':
                    m_redForceDelta.store(-5.0f, std::memory_order_release);
                    break;
                case '@':
                    m_greenForceDelta.store(-5.0f, std::memory_order_release);
                    break;
                case '#':
                    m_blueForceDelta.store(-5.0f, std::memory_order_release);
                    break;
                default:
                    break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

void ConsoleUI::updateStats(float avgSpeed, float totalEnergy, float fps, float viscosity, 
                            float forceX, float forceY,
                            float redFx, float redFy, float greenFx, float greenFy, 
                            float blueFx, float blueFy,
                            bool recording, float recTime) {
    std::lock_guard<std::mutex> lock(m_statsMutex);
    m_avgSpeed = avgSpeed;
    m_totalEnergy = totalEnergy;
    m_fps = fps;
    m_viscosity = viscosity;
    m_forceX = forceX;
    m_forceY = forceY;
    m_redFx = redFx; m_redFy = redFy;
    m_greenFx = greenFx; m_greenFy = greenFy;
    m_blueFx = blueFx; m_blueFy = blueFy;
    m_recording = recording;
    m_recTime = recTime;
    draw();
}

void ConsoleUI::draw() {
    if (!m_initialized) return;
    
    clear();
    
    int y = 0;
    
    std::string title = " FLUID PARTICLE SIMULATION - 3-GROUP MIXING ";
    int width = getmaxx(stdscr);
    int titlePos = (width - static_cast<int>(title.length())) / 2;
    attron(A_REVERSE | COLOR_PAIR(2));
    mvprintw(y++, std::max(0, titlePos), "%s", title.c_str());
    attroff(A_REVERSE | COLOR_PAIR(2));
    y++;
    
    attron(COLOR_PAIR(3));
    mvprintw(y++, 2, "=== SIMULATION STATISTICS ======================================");
    attroff(COLOR_PAIR(3));
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(4);
    
    ss.str("");
    ss << "  Average Speed: " << std::setw(10) << m_avgSpeed << "   Total Energy: " << std::setw(10) << m_totalEnergy;
    mvprintw(y++, 2, "%s", ss.str().c_str());
    
    ss.str("");
    ss << std::setprecision(1);
    ss << "  FPS: " << std::setw(8) << m_fps << " Hz";
    if (m_recording) {
        ss << "   [REC " << std::setprecision(1) << m_recTime << "/10.0s]";
    }
    mvprintw(y++, 2, "%s", ss.str().c_str());
    y++;
    
    attron(COLOR_PAIR(3));
    mvprintw(y++, 2, "=== GLOBAL PARAMETERS ==========================================");
    attroff(COLOR_PAIR(3));
    
    ss.str("");
    ss << std::fixed << std::setprecision(6);
    ss << "  Viscosity: " << std::setw(10) << m_viscosity;
    ss << std::setprecision(2);
    ss << "   Global Force: (" << m_forceX << ", " << m_forceY << ")";
    mvprintw(y++, 2, "%s", ss.str().c_str());
    y++;
    
    attron(COLOR_PAIR(4));
    mvprintw(y++, 2, "=== RED GROUP FORCE ============================================");
    attroff(COLOR_PAIR(4));
    ss.str("");
    ss << std::fixed << std::setprecision(2);
    ss << "  Force: (" << std::setw(8) << m_redFx << ", " << std::setw(8) << m_redFy << ")";
    mvprintw(y++, 2, "%s", ss.str().c_str());
    
    attron(COLOR_PAIR(1));
    mvprintw(y++, 2, "=== GREEN GROUP FORCE ==========================================");
    attroff(COLOR_PAIR(1));
    ss.str("");
    ss << "  Force: (" << std::setw(8) << m_greenFx << ", " << std::setw(8) << m_greenFy << ")";
    mvprintw(y++, 2, "%s", ss.str().c_str());
    
    attron(COLOR_PAIR(6));
    mvprintw(y++, 2, "=== BLUE GROUP FORCE ===========================================");
    attroff(COLOR_PAIR(6));
    ss.str("");
    ss << "  Force: (" << std::setw(8) << m_blueFx << ", " << std::setw(8) << m_blueFy << ")";
    mvprintw(y++, 2, "%s", ss.str().c_str());
    y++;
    
    attron(COLOR_PAIR(3));
    mvprintw(y++, 2, "=== CONTROLS ===================================================");
    attroff(COLOR_PAIR(3));
    
    mvprintw(y++, 2, "  v/V        : Increase/Decrease viscosity");
    mvprintw(y++, 2, "  WASD/Arrows: Adjust global force");
    mvprintw(y++, 2, "  1/!        : Increase/Decrease RED group force");
    mvprintw(y++, 2, "  2/@        : Increase/Decrease GREEN group force");
    mvprintw(y++, 2, "  3/#        : Increase/Decrease BLUE group force");
    mvprintw(y++, 2, "  t/T        : Toggle recording (10s max)");
    mvprintw(y++, 2, "  r/R        : Reset particles");
    mvprintw(y++, 2, "  q/Q        : Quit simulation");
    mvprintw(y++, 2, "  Mouse drag : Add velocity in OpenGL window");
    
    refresh();
}

void ConsoleUI::showHelp() {
    std::cout << "\n=== Fluid Particle Simulation (3-Group Mixing) ===\n";
    std::cout << "Usage: ./fluid_sim [options]\n\n";
    std::cout << "Options:\n";
    std::cout << "  --width <pixels>       Window width (default: 1024)\n";
    std::cout << "  --height <pixels>      Window height (default: 768)\n";
    std::cout << "  --particles <count>    Number of particles (default: 100000)\n";
    std::cout << "  --viscosity <value>    Initial viscosity (default: 0.0001)\n";
    std::cout << "  --grid-size <size>     Fluid grid resolution (default: 128)\n";
    std::cout << "  --playback <file>      Playback a recorded trajectory file\n";
    std::cout << "  --help                 Show this help message\n\n";
    std::cout << "Group Controls:\n";
    std::cout << "  1/! = RED group force +/-    2/@ = GREEN group force +/-\n";
    std::cout << "  3/# = BLUE group force +/-   t/T = Toggle 10s recording\n\n";
    std::cout << "Playback:\n";
    std::cout << "  ./fluid_sim --playback trajectory.bin\n\n";
}
