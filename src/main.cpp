#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
constexpr float PI = 3.14159265358979323846f;
float yaw = -35.0f, pitch = 28.0f, distance = 9.0f;
double lastX = 0.0, lastY = 0.0;
bool dragging = false;

void perspective(float fov, float aspect, float nearPlane, float farPlane) {
    const float top = nearPlane * std::tan(fov * PI / 360.0f);
    const float right = top * aspect;
    glFrustum(-right, right, -top, top, nearPlane, farPlane);
}
void drawGrid() {
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = -20; i <= 20; ++i) {
        const float tone = (i == 0) ? 0.34f : 0.16f;
        glColor3f(tone, tone, tone + 0.025f);
        glVertex3f(static_cast<float>(i), 0.0f, -20.0f);
        glVertex3f(static_cast<float>(i), 0.0f, 20.0f);
        glVertex3f(-20.0f, 0.0f, static_cast<float>(i));
        glVertex3f(20.0f, 0.0f, static_cast<float>(i));
    }
    glEnd();
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glColor3f(0.85f, 0.22f, 0.22f); glVertex3f(0, 0.01f, 0); glVertex3f(3, 0.01f, 0);
    glColor3f(0.25f, 0.75f, 0.38f); glVertex3f(0, 0.01f, 0); glVertex3f(0, 3, 0);
    glColor3f(0.25f, 0.48f, 0.95f); glVertex3f(0, 0.01f, 0); glVertex3f(0, 0.01f, 3);
    glEnd();
}
void drawCube() {
    const float s = 1.0f;
    glBegin(GL_QUADS);
    glColor3f(0.27f,0.48f,0.78f); glVertex3f(-s,-s,s); glVertex3f(s,-s,s); glVertex3f(s,s,s); glVertex3f(-s,s,s);
    glColor3f(0.19f,0.36f,0.65f); glVertex3f(s,-s,-s); glVertex3f(-s,-s,-s); glVertex3f(-s,s,-s); glVertex3f(s,s,-s);
    glColor3f(0.35f,0.57f,0.85f); glVertex3f(-s,s,s); glVertex3f(s,s,s); glVertex3f(s,s,-s); glVertex3f(-s,s,-s);
    glColor3f(0.16f,0.29f,0.52f); glVertex3f(-s,-s,-s); glVertex3f(s,-s,-s); glVertex3f(s,-s,s); glVertex3f(-s,-s,s);
    glColor3f(0.23f,0.42f,0.72f); glVertex3f(s,-s,s); glVertex3f(s,-s,-s); glVertex3f(s,s,-s); glVertex3f(s,s,s);
    glColor3f(0.30f,0.51f,0.80f); glVertex3f(-s,-s,-s); glVertex3f(-s,-s,s); glVertex3f(-s,s,s); glVertex3f(-s,s,-s);
    glEnd();
    glColor3f(0.07f,0.10f,0.16f);
    glLineWidth(1.4f);
    glBegin(GL_LINE_LOOP); glVertex3f(-s,-s,s); glVertex3f(s,-s,s); glVertex3f(s,s,s); glVertex3f(-s,s,s); glEnd();
    glBegin(GL_LINE_LOOP); glVertex3f(-s,-s,-s); glVertex3f(s,-s,-s); glVertex3f(s,s,-s); glVertex3f(-s,s,-s); glEnd();
    glBegin(GL_LINES);
    glVertex3f(-s,-s,-s); glVertex3f(-s,-s,s); glVertex3f(s,-s,-s); glVertex3f(s,-s,s);
    glVertex3f(s,s,-s); glVertex3f(s,s,s); glVertex3f(-s,s,-s); glVertex3f(-s,s,s);
    glEnd();
}
void framebufferSize(GLFWwindow*, int width, int height) {
    glViewport(0, 0, width, std::max(height, 1));
}
void mouseButton(GLFWwindow* window, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        dragging = action == GLFW_PRESS;
        glfwGetCursorPos(window, &lastX, &lastY);
    }
}
void cursorMove(GLFWwindow*, double x, double y) {
    if (!dragging) return;
    yaw += static_cast<float>(x - lastX) * 0.45f;
    pitch = std::clamp(pitch + static_cast<float>(y - lastY) * 0.35f, -85.0f, 85.0f);
    lastX = x; lastY = y;
}
void scroll(GLFWwindow*, double, double y) {
    distance = std::clamp(distance - static_cast<float>(y) * 0.7f, 3.0f, 35.0f);
}
void key(GLFWwindow* window, int keyCode, int, int action, int) {
    if (action != GLFW_PRESS) return;
    if (keyCode == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (keyCode == GLFW_KEY_R) { yaw = -35.0f; pitch = 28.0f; distance = 9.0f; }
}
}

int main() {
    if (!glfwInit()) {
        std::cerr << "Could not initialize GLFW. Check your graphics drivers.\n";
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    GLFWwindow* window = glfwCreateWindow(1100, 720, "Nwras Imator | Modeling Viewport", nullptr, nullptr);
    if (!window) {
        std::cerr << "Could not create an OpenGL window. OpenGL 2.1 or newer is required.\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(window, framebufferSize);
    glfwSetMouseButtonCallback(window, mouseButton);
    glfwSetCursorPosCallback(window, cursorMove);
    glfwSetScrollCallback(window, scroll);
    glfwSetKeyCallback(window, key);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    while (!glfwWindowShouldClose(window)) {
        int width = 1, height = 1;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.055f, 0.065f, 0.085f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        perspective(45.0f, static_cast<float>(width) / static_cast<float>(std::max(height, 1)), 0.1f, 100.0f);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glTranslatef(0.0f, -0.25f, -distance);
        glRotatef(pitch, 1.0f, 0.0f, 0.0f);
        glRotatef(yaw, 0.0f, 1.0f, 0.0f);
        drawGrid();
        glPushMatrix();
        glTranslatef(0.0f, 1.0f, 0.0f);
        drawCube();
        glPopMatrix();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
