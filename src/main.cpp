#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "Camera.h"
#include "Scene.h"
#include "Shader.h"

#include <charconv>
#include <cstddef>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;

struct Options {
    std::optional<std::uint32_t> seed;
    fs::path capture;
    bool check = false;
};

Options readOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--check") {
            options.check = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            std::uint32_t seed;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), seed);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
                throw std::runtime_error("Seed must be an unsigned 32-bit integer");
            options.seed = seed;
        } else if (arg == "--capture" && i + 1 < argc) {
            options.capture = fs::u8path(argv[++i]);
        } else {
            throw std::runtime_error("Usage: Backrooms [--seed N] [--capture DIRECTORY] [--check]");
        }
    }
    return options;
}

fs::path executableDirectory(const char* argv0) {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size > 0 && size < path.size()) return fs::path(path.substr(0, size)).parent_path();
#endif
    return fs::absolute(fs::u8path(argv0)).parent_path();
}

struct OverlayVertex {
    Vec2 position;
    glm::vec4 color;
};

class FloorPlan {
public:
    explicit FloorPlan(const Layout& layout) {
        for (const auto& [g, cell] : layout.cells) {
            minX = std::min(minX, g.first);
            maxX = std::max(maxX, g.first);
            minZ = std::min(minZ, g.second);
            maxZ = std::max(maxZ, g.second);
        }
    }

    const std::vector<OverlayVertex>& draw(const Layout& layout, const Camera& camera,
                                            int width, int height) {
        vertices.clear();
        const float scale = std::clamp(std::min(width / 1280.0f, height / 800.0f), .60f, 1.25f);
        const float size = 10.3f * scale;
        const float w = std::max((maxX - minX + 1) * size + 24 * scale, 154 * scale);
        const float h = (maxZ - minZ + 1) * size + 52 * scale;
        const Vec2 base(width - w - 18 * scale, 18 * scale);
        const Vec2 origin = base + Vec2(12 * scale, 31 * scale);
        rect(base, base + Vec2(w, h), {.46f,.51f,.38f,.67f});
        rect(base + Vec2(1), base + Vec2(w - 1, h - 1), {.045f,.057f,.046f,.91f});
        text("FLOOR PLAN", base + Vec2(12, 10) * scale, 1.39f * scale, {.83f,.87f,.73f,1});
        for (const auto& [g, cell] : layout.cells) {
            const Vec2 p = origin + Vec2(g.first - minX, g.second - minZ) * size;
            const glm::vec4 color = cell.north != cell.south ? glm::vec4(.75f,.60f,.31f,1) :
                cell.north < 0 ? glm::vec4(.39f,.60f,.58f,1) : glm::vec4(.59f,.60f,.42f,1);
            rect(p + Vec2(.65f), p + Vec2(size - .65f), color);
        }
        const Vec2 position = Vec2(camera.Position.x, camera.Position.z) / cellWidth;
        const Vec2 arrow = origin + (position - Vec2(minX, minZ)) * size;
        const Vec2 front = glm::normalize(Vec2(camera.Front.x, camera.Front.z));
        const Vec2 wing(-front.y, front.x);
        const auto a = arrow + front * (6.3f * scale);
        const auto b = arrow - front * (4.0f * scale) + wing * (3.8f * scale);
        const auto c = arrow - front * (4.0f * scale) - wing * (3.8f * scale);
        triangle(a + front * scale, b + wing * scale, c - wing * scale, {.07f,.07f,.04f,1});
        triangle(a,b,c,{1,.91f,.55f,1});
        const bool upper = camera.Position.y - eyeHeight > -.01f;
        text(upper ? "LEVEL A" : "LEVEL B", base + Vec2(12 * scale, h - 15 * scale),
             1.04f * scale, {.70f,.77f,.65f,1});
        return vertices;
    }

private:
    int minX = 0, maxX = 0, minZ = 0, maxZ = 0;
    std::vector<OverlayVertex> vertices;

    void triangle(Vec2 a, Vec2 b, Vec2 c, glm::vec4 color) {
        vertices.insert(vertices.end(), {{a,color}, {b,color}, {c,color}});
    }

    void rect(Vec2 a, Vec2 b, glm::vec4 color) {
        triangle(a, {b.x,a.y}, b, color);
        triangle(a, b, {a.x,b.y}, color);
    }

    void text(std::string_view label, Vec2 p, float size, glm::vec4 color) {
        for (char ch : label) {
            const auto rows = glyph(ch);
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (rows[row] & (16u >> col)) {
                        const auto a = p + Vec2(col, row) * size;
                        rect(a, a + size, color);
                    }
                }
            }
            p.x += 6 * size;
        }
    }
};

class Renderer {
public:
    Renderer(const fs::path& root, const Scene& scene)
        : world(root / "scene.vert", root / "scene.frag"),
          overlay(root / "map.vert", root / "map.frag"),
          lightPositions(glGetUniformLocation(world.ID, "lightPosition[0]")),
          lightPowers(glGetUniformLocation(world.ID, "lightPower[0]")) {
        glGenVertexArrays(2, arrays);
        glGenBuffers(2, buffers);
        glBindVertexArray(arrays[0]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
        glBufferData(GL_ARRAY_BUFFER, scene.vertices.size() * sizeof(Vertex),
                     scene.vertices.data(), GL_STATIC_DRAW);
        attribute(0, 3, sizeof(Vertex), offsetof(Vertex, position));
        attribute(1, 3, sizeof(Vertex), offsetof(Vertex, normal));
        attribute(2, 2, sizeof(Vertex), offsetof(Vertex, uv));
        attribute(3, 3, sizeof(Vertex), offsetof(Vertex, color));
        attribute(4, 1, sizeof(Vertex), offsetof(Vertex, material));
        glBindVertexArray(arrays[1]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
        attribute(0, 2, sizeof(OverlayVertex), offsetof(OverlayVertex, position));
        attribute(1, 4, sizeof(OverlayVertex), offsetof(OverlayVertex, color));
    }

    ~Renderer() {
        glDeleteBuffers(2, buffers);
        glDeleteVertexArrays(2, arrays);
    }

    void draw(const Scene& scene, const Layout& layout, Camera& camera, FloorPlan& plan,
              int width, int height) {
        glViewport(0, 0, width, height);
        glClearColor(.173f,.150f,.097f,1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        world.use();
        const auto projection = glm::perspective(glm::radians(71.0f),
            static_cast<float>(width) / static_cast<float>(height), .07f, 75.0f);
        world.setMat4("projectionView", projection * camera.GetViewMatrix());
        world.setVec3("viewPosition", camera.Position);
        glBindVertexArray(arrays[0]);
        for (const auto& chunk : scene.chunks) {
            glUniform3fv(lightPositions, 6, &chunk.lightPositions[0].x);
            glUniform3fv(lightPowers, 6, &chunk.lightPowers[0].x);
            glDrawArrays(GL_TRIANGLES, chunk.start, chunk.count);
        }
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        overlay.use();
        overlay.setVec2("viewport", static_cast<float>(width), static_cast<float>(height));
        const auto& map = plan.draw(layout, camera, width, height);
        glBindVertexArray(arrays[1]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
        glBufferData(GL_ARRAY_BUFFER, map.size() * sizeof(OverlayVertex), map.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(map.size()));
        glDisable(GL_BLEND);
    }

private:
    Shader world;
    Shader overlay;
    GLint lightPositions, lightPowers;
    GLuint arrays[2]{}, buffers[2]{};

    static void attribute(GLuint index, GLint count, GLsizei stride, std::size_t offset) {
        glVertexAttribPointer(index, count, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(offset));
        glEnableVertexAttribArray(index);
    }
};

struct Player {
    Camera camera;
    double mouseX = 0, mouseY = 0;
    bool resetMouse = true;
};

Camera makeCamera(const Layout& layout, const View& view) {
    const Vec2 p = center(view.grid) + view.offset;
    return Camera({p.x, layout.floorAt(p) + eyeHeight, p.y}, {0,1,0}, view.yaw, view.pitch);
}

void mouseMoved(GLFWwindow* window, double x, double y) {
    auto& player = *static_cast<Player*>(glfwGetWindowUserPointer(window));
    if (!player.resetMouse)
        player.camera.ProcessMouseMovement(static_cast<float>(x - player.mouseX),
                                           static_cast<float>(player.mouseY - y));
    player.resetMouse = false;
    player.mouseX = x;
    player.mouseY = y;
}

void updatePlayer(GLFWwindow* window, const Layout& layout, Camera& camera, float dt) {
    const auto down = [window](int key) { return glfwGetKey(window, key) == GLFW_PRESS; };
    if (down(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(window, GLFW_TRUE);
    const Vec2 front = glm::normalize(Vec2(camera.Front.x, camera.Front.z));
    const Vec2 right(-front.y, front.x);
    const Vec2 wish = static_cast<float>(down(GLFW_KEY_W) - down(GLFW_KEY_S)) * front +
                      static_cast<float>(down(GLFW_KEY_D) - down(GLFW_KEY_A)) * right;
    if (glm::dot(wish, wish) == 0.0f) return;
    Vec2 p(camera.Position.x, camera.Position.z);
    layout.move(p, glm::normalize(wish) * camera.MovementSpeed * dt);
    camera.Position = {p.x, layout.floorAt(p) + eyeHeight, p.y};
}

void writeFrame(const fs::path& file, int width, int height) {
    const auto stride = static_cast<std::size_t>(width) * 3;
    std::vector<char> pixels(stride * height);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL capture failed");
    std::ofstream output(file, std::ios::binary);
    output << "P6\n" << width << ' ' << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y)
        output.write(pixels.data() + stride * y, static_cast<std::streamsize>(stride));
    if (!output) throw std::runtime_error("Could not save the framebuffer");
}

void explore(GLFWwindow* window, const Layout& layout, const Scene& scene, Renderer& renderer,
             FloorPlan& plan, unsigned seed) {
    Player player{makeCamera(layout, layout.views.front())};
    glfwSetWindowUserPointer(window, &player);
    glfwSetCursorPosCallback(window, mouseMoved);
    glfwSetWindowFocusCallback(window, [](GLFWwindow* focused, int) {
        static_cast<Player*>(glfwGetWindowUserPointer(focused))->resetMouse = true;
    });
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    glfwSwapInterval(1);

    double lastFrame = glfwGetTime(), lastReport = lastFrame;
    int frames = 0;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width < 1 || height < 1 || glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
            glfwWaitEventsTimeout(.1);
            continue;
        }
        const double now = glfwGetTime();
        updatePlayer(window, layout, player.camera, static_cast<float>(
            std::clamp(now - lastFrame, 0.0, .075)));
        lastFrame = now;
        renderer.draw(scene, layout, player.camera, plan, width, height);
        glfwSwapBuffers(window);
        ++frames;
        if (now - lastReport >= .42) {
            auto& p = player.camera.Position;
            std::ostringstream title;
            title << "Backrooms - Service Level  |  " << std::fixed << std::setprecision(0)
                  << frames / (now - lastReport) << " FPS  |  XYZ  " << std::setprecision(2)
                  << p.x << " / " << p.y << " / " << p.z << "  |  Seed " << seed;
            glfwSetWindowTitle(window, title.str().c_str());
            lastReport = now;
            frames = 0;
        }
    }
    glfwSetCursorPosCallback(window, nullptr);
    glfwSetWindowFocusCallback(window, nullptr);
    glfwSetWindowUserPointer(window, nullptr);
}

void run(const Options& options, const fs::path& shaders) {
    const auto seed = options.seed ? *options.seed : std::random_device{}();
    const Layout layout(seed);
    layout.verify();
    const Scene scene(layout, seed);
    if (scene.lights.size() < 2) throw std::runtime_error("Layout has too few lights");

    glfwSetErrorCallback([](int, const char* error) { std::cerr << "GLFW: " << error << '\n'; });
    if (!glfwInit()) throw std::runtime_error("Failed to initialize GLFW");
    struct Terminate { ~Terminate() { glfwTerminate(); } } terminate;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    const bool captures = !options.capture.empty();
    if (captures) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(captures ? 1440 : 1280, captures ? 900 : 800,
                                          "Backrooms - Service Level", nullptr, nullptr);
    if (!window) throw std::runtime_error("An OpenGL 3.3 Core context is required");
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
        throw std::runtime_error("Failed to initialize GLAD");
    std::cout << "OpenGL " << glGetString(GL_VERSION) << " | " << glGetString(GL_RENDERER)
              << " | seed " << seed << " | " << layout.cells.size() << " cells | "
              << scene.lights.size() << " fluorescent lights\n";

    Renderer renderer(shaders, scene);
    FloorPlan plan(layout);
    if (captures) {
        fs::create_directories(options.capture);
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) throw std::runtime_error("Empty framebuffer");
        for (const auto& view : layout.views) {
            auto camera = makeCamera(layout, view);
            renderer.draw(scene, layout, camera, plan, width, height);
            writeFrame(options.capture / (std::string(view.name) + ".ppm"), width, height);
        }
    } else {
        explore(window, layout, scene, renderer, plan, seed);
    }
}

int main(int argc, char** argv) {
    try {
        const auto options = readOptions(argc, argv);
        if (options.check) {
            std::mt19937 sample(87031);
            for (int i = 0; i < 512; ++i) Layout(sample()).verify();
            std::cout << "512 layouts passed connectivity, slope continuity and collision checks.\n";
        } else {
            run(options, executableDirectory(argv[0]) / "shaders");
        }
    } catch (const std::exception& error) {
        std::cerr << "Backrooms: " << error.what() << '\n';
        return 1;
    }
}
