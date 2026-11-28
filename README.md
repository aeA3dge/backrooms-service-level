# 后室 维修层

计算机图形图像处理上机项目。使用 C++17、OpenGL 3.3 Core、GLAD、GLFW 3.4 和 GLM 0.9.8.5 实现的第一人称低恐场景。

[项目说明 Word](docs/项目说明.docx)介绍场景实现与六项氛围设计，并配有六张实机截图。

![从暖光主路进入青绿色维修支线](docs/screenshots/03-junction.png)

## 运行

Windows 试玩版解压后双击 `Backrooms.exe`。保留同目录的 `shaders` 文件夹。显卡及驱动须支持 OpenGL 3.3 Core。

- **W / A / S / D** 前进、左移、后退、右移
- **鼠标** 转动视角
- **Esc** 退出

右上角小地图标出可走区域、坡道、相机位置和朝向。窗口标题约每 0.42 秒刷新 FPS、相机的世界坐标和本次种子。默认启动时重新取随机种子。

## 从源码构建

在 Windows 上安装 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载和 CMake 3.20 或以上版本。在本目录打开 PowerShell，运行：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\Backrooms.exe
```

三项库随源代码提供，配置时无需下载。CMake 会将四个独立的 GLSL 文件复制到程序旁边的 `shaders` 目录。程序启动时从磁盘读取并编译它们。

## 验证和截图

```powershell
.\build\Release\Backrooms.exe --check
.\build\Release\Backrooms.exe --seed 87031
.\build\Release\Backrooms.exe --seed 87031 --capture captures
```

`--check` 遍历 512 组布局，检查所有格子从入口可达、开放边的地面连续、圆形碰撞体能越过开放边且会被墙阻挡。固定种子可复现说明文档中的布局。截图模式通过相同着色器渲染六个观察点，将实际帧缓冲保存为 PPM。随作业提供的 PNG 由这些 PPM 无损转换。

## 文件

- `src/Layout.h` 走廊布局、坡面和碰撞
- `src/Scene.h` 顶点数据、灯具、管线与标牌
- `src/main.cpp` GLFW 输入、渲染、小地图和截图
- `shaders/` 场景与小地图的顶点及片元着色器
- `docs/` 项目说明与六张场景截图
- `third_party/` 配套库，保留 GLFW 和 GLM 的许可文件及 GLAD 生成文件内的原有标识和许可声明
