# Fluid Particle Simulation

一个跨平台的流体粒子模拟程序，使用纳维-斯托克斯方程进行流体动力学模拟，支持10万个粒子的实时渲染。

## 功能特性

- **流体模拟**: 基于MAC网格的纳维-斯托克斯方程求解器
- **多核并行**: CPU多线程并行计算，充分利用多核处理器
- **粒子系统**: 支持10万个粒子的实时模拟和渲染
- **OpenGL渲染**: 使用现代OpenGL (3.3 Core Profile) 进行高性能渲染
- **实时交互**: 鼠标拖拽可在流场中注入速度
- **控制台UI**: 使用ncurses库动态显示统计信息
- **可调参数**: 实时调整粘滞系数和外部力场

## 项目结构

```
.
├── Makefile           # Makefile构建脚本
├── CMakeLists.txt     # CMake构建脚本
├── README.md          # 项目说明文档
└── src/
    ├── main.cpp       # 主程序入口
    ├── FluidSolver.h  # 流体求解器头文件
    ├── FluidSolver.cpp # 流体求解器实现
    ├── ParticleSystem.h # 粒子系统头文件
    ├── ParticleSystem.cpp # 粒子系统实现
    ├── Renderer.h     # OpenGL渲染器头文件
    ├── Renderer.cpp   # OpenGL渲染器实现
    ├── ConsoleUI.h    # 控制台UI头文件
    └── ConsoleUI.cpp  # 控制台UI实现
```

## 依赖项

编译和运行需要以下库：

- OpenGL 3.3+
- GLEW
- GLFW3
- ncurses
- C++17 编译器 (GCC 7+, Clang 5+, MSVC 2017+)

### Ubuntu/Debian 安装依赖:

```bash
sudo apt-get update
sudo apt-get install build-essential libglew-dev libglfw3-dev libncurses5-dev libgl1-mesa-dev
```

### macOS 安装依赖 (使用 Homebrew):

```bash
brew install glew glfw ncurses
```

### Fedora/RHEL 安装依赖:

```bash
sudo dnf install gcc-c++ glew-devel glfw-devel ncurses-devel mesa-libGL-devel
```

## 编译方法

### 方法一: 使用 Makefile

```bash
make
```

### 方法二: 使用 CMake

```bash
mkdir build && cd build
cmake ..
make
```

## 运行程序

```bash
./fluid_sim [options]
```

### 命令行参数

| 参数 | 说明 | 默认值 |
|------|------|--------|
| `--width <pixels>` | 窗口宽度 | 1024 |
| `--height <pixels>` | 窗口高度 | 768 |
| `--particles <count>` | 粒子数量 | 100000 |
| `--viscosity <value>` | 初始粘滞系数 | 0.0001 |
| `--grid-size <size>` | 流体网格分辨率 | 128 |
| `--dt <value>` | 时间步长 | 0.05 |
| `--help` | 显示帮助信息 | - |

### 示例

```bash
# 使用默认参数运行
./fluid_sim

# 20万个粒子，高分辨率
./fluid_sim --particles 200000 --grid-size 256

# 自定义窗口大小
./fluid_sim --width 1920 --height 1080

# 更高的粘滞系数
./fluid_sim --viscosity 0.0005
```

## 操作说明

### OpenGL窗口控制

- **鼠标左键拖拽**: 在流场中注入速度，产生流体运动

### 控制台控制

| 按键 | 功能 |
|------|------|
| `v` | 增加粘滞系数 |
| `V` | 减少粘滞系数 |
| `w` / `↑` | 向上的外部力 |
| `s` / `↓` | 向下的外部力 |
| `a` / `←` | 向左的外部力 |
| `d` / `→` | 向右的外部力 |
| `r` / `R` | 重置粒子 |
| `q` / `Q` | 退出程序 |

### 控制台显示信息

控制台实时显示以下统计数据：

- **Average Speed**: 粒子平均速度
- **Total Energy**: 系统总动能
- **FPS**: 每秒帧数
- **Viscosity**: 当前粘滞系数
- **External Force X/Y**: 外部力场分量

## 技术实现

### 流体求解器

流体求解器使用经典的Stable Fluids算法：

1. **扩散 (Diffusion)**: 速度场的粘性扩散
2. **投影 (Projection)**: 确保速度场无散度
3. **平流 (Advection)**: 使用半拉格朗日方法进行平流

所有计算都支持多线程并行。

### 粒子系统

- 粒子在流体场中根据速度场进行平流
- 粒子具有生命周期，过期后自动重生
- 每个粒子有独立的颜色（HSV色彩空间）
- 粒子更新使用多线程并行处理

### 渲染

- 使用OpenGL点精灵 (Point Sprites) 渲染粒子
- 圆形粒子，带透明度和边缘平滑
- 粒子颜色基于其色相值

## 性能说明

- 10万个粒子在现代CPU上可达到30-60 FPS
- 流体网格分辨率建议64-256，更高分辨率会显著增加计算量
- 粒子数量可以根据需要调整，最多支持百万级（取决于CPU性能）

## 平台兼容性

- Linux (推荐使用)
- macOS
- Windows (使用WSL或MinGW)

**注意**: Windows原生编译可能需要额外配置ncurses和OpenGL环境。

## 许可证

本项目仅供学习和研究使用。
