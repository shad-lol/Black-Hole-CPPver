#define _CRT_SECURE_NO_WARNINGS
#define GLAD_GL_IMPLEMENTATION
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <windows.h>
#include <commdlg.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#pragma comment(linker, "/ENTRY:mainCRTStartup")

struct Vec3 {
    float x;
    float y;
    float z;
};

const float M = 1.1f;
const float D = 13.5f;
const float S = 0.65f;

unsigned int prog;
unsigned int VAO;

int curW = 1920;
int curH = 1080;

float camX = 0.0f;
float camY = 0.0f;
float camZ = -6.5f;

float yaw = 90.0f;
float pitch = 0.0f;

float lastX = 400.0f;
float lastY = 300.0f;

bool firstMouse = true;
bool moveMode = false;

void savePNG() {
    OPENFILENAMEA ofn = { sizeof(ofn) };
    char path[MAX_PATH] = "black_hole.png";

    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = "PNG\0*.png\0";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameA(&ofn)) {
        std::vector<unsigned char> px(curW * curH * 3);
        glReadPixels(0, 0, curW, curH, GL_RGB, GL_UNSIGNED_BYTE, px.data());

        stbi_flip_vertically_on_write(1);
        stbi_write_png(path, curW, curH, 3, px.data(), curW * 3);
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!moveMode) {
        return;
    }

    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;

    lastX = (float)xpos;
    lastY = (float)ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw -= xoffset;
    pitch -= yoffset;

    if (pitch > 89.0f) {
        pitch = 89.0f;
    }
    if (pitch < -89.0f) {
        pitch = -89.0f;
    }
}

const char* vs = R"(
    #version 330 core
    layout (location = 0) in vec2 p;
    out vec2 v;
    void main() {
        v = p;
        gl_Position = vec4(p, 0.0, 1.0);
    }
)";

const char* fs = R"(
    #version 330 core
    in vec2 v;
    out vec4 fColor;
    
    uniform vec2 res;
    uniform sampler2D pan;
    uniform float m;
    uniform float d;
    uniform float s;
    uniform float time;
    
    uniform vec3 cam;
    uniform vec3 camF;
    uniform vec3 camR;
    uniform vec3 camU;
    
    #define PI 3.14159265359
    
    float hash(float n) { 
        return fract(sin(n) * 43758.5453123); 
    }
    
    vec2 s360(vec3 p) {
        float phi = asin(clamp(p.y, -1.0, 1.0));
        float theta = atan(p.x, p.z);
        theta += time * 0.03;
        return vec2((theta + PI) / (2.0 * PI), (phi + PI / 2.0) / PI);
    }
    
    vec3 ray(vec2 uv) {
        float r_g = 1.0;
        vec3 rayPos = cam;
        vec3 initDir = normalize(camF + uv.x * camR + uv.y * camU);
        vec3 bhPos = vec3(0.0);
        vec3 relPos = rayPos - bhPos;
        vec3 L = cross(relPos, initDir);
        float b = length(L);
        float bc = r_g * 2.59807 * (m / 1.4) * (1.0 - s * s * 0.11);
        float closestDist = dot(relPos, initDir);
        
        if (b < bc && closestDist < 0.0) {
            return vec3(0.0);
        }
        
        vec3 normL = (b > 0.0) ? normalize(L) : vec3(0.0, 1.0, 0.0);
        vec3 rVec = normalize(cross(normL, initDir));
        float alpha = ((2.0 / (b + 0.001)) + (1.5 / (b * b + 0.001)) + max(0.0, 0.85 * log(1.0 / (max(0.000001, b - bc)))));
        float spinDrag = s * 0.45 / (b * b + 0.01);
        vec3 ld = initDir * cos(alpha) + rVec * sin(alpha);
        ld = normalize(ld + cross(normL, ld) * spinDrag);
        
        return textureLod(pan, s360(ld), 0.0).rgb;
    }
    
    void main() {
        vec2 uv = v * vec2(res.x / res.y, 1.0);
        vec2 ts = 1.0 / res;
        float seed = time * 13.0 + uv.x * 25.0 + uv.y * 71.0;
        vec2 jitter = vec2(hash(seed) - 0.5, hash(seed + 1.4) - 0.5) * 0.35 * ts;
        vec2 targetUV = uv + jitter;
        
        vec3 c = ray(targetUV + vec2(-0.25, -0.25) * ts) + 
                 ray(targetUV + vec2(0.25, -0.25) * ts) + 
                 ray(targetUV + vec2(-0.25, 0.25) * ts) + 
                 ray(targetUV + vec2(0.25, 0.25) * ts);
                 
        fColor = vec4(c * 0.25, 1.0);
    }
)";

int main() {
    if (!glfwInit()) {
        return -1;
    }

    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    const GLFWvidmode* vm = glfwGetVideoMode(mon);
    glfwWindowHint(GLFW_DECORATED, 0);

    GLFWwindow* win = glfwCreateWindow(vm->width, vm->height, "Kerr 3D Space", 0, 0);
    if (!win) {
        return -1;
    }

    glfwMakeContextCurrent(win);
    glfwSetCursorPosCallback(win, mouseCallback);

    glfwSetMouseButtonCallback(win, [](GLFWwindow* w, int b, int a, int) {
        if (b == 0 && a == 1) {
            savePNG();
        }
        if (b == 1 && a == 1) {
            moveMode = !moveMode;
            glfwSetInputMode(w, GLFW_CURSOR, moveMode ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            firstMouse = true;
        }
        });

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        return -1;
    }

    unsigned int vS = glCreateShader(GL_VERTEX_SHADER);
    unsigned int fS = glCreateShader(GL_FRAGMENT_SHADER);

    glShaderSource(vS, 1, &vs, 0);
    glCompileShader(vS);
    glShaderSource(fS, 1, &fs, 0);
    glCompileShader(fS);

    prog = glCreateProgram();
    glAttachShader(prog, vS);
    glAttachShader(prog, fS);
    glLinkProgram(prog);

    float verts[] = {
        -1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f
    };

    unsigned int VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, 0);
    glEnableVertexAttribArray(0);

    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int w, h, c;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* dX = stbi_load("milkyway.png", &w, &h, &c, 0);
    if (!dX) {
        return -1;
    }

    glTexImage2D(GL_TEXTURE_2D, 0, (c == 4) ? GL_RGBA : GL_RGB, w, h, 0, (c == 4) ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, dX);
    stbi_image_free(dX);

    float speed = 0.06f;
    while (!glfwWindowShouldClose(win)) {
        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            break;
        }

        Vec3 front, right, up;
        front.x = cos(yaw * 0.0174532f) * cos(pitch * 0.0174532f);
        front.y = sin(pitch * 0.0174532f);
        front.z = sin(yaw * 0.0174532f) * cos(pitch * 0.0174532f);
        float lenF = sqrt(front.x * front.x + front.y * front.y + front.z * front.z);
        front.x /= lenF; front.y /= lenF; front.z /= lenF;

        right.x = sin(yaw * 0.0174532f);
        right.y = 0.0f;
        right.z = -cos(yaw * 0.0174532f);
        float lenR = sqrt(right.x * right.x + right.z * right.z);
        right.x /= lenR; right.z /= lenR;

        up.x = right.y * front.z - right.z * front.y;
        up.y = right.z * front.x - right.x * front.z;
        up.z = right.x * front.y - right.y * front.x;

        if (moveMode) {
            if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) { camX += front.x * speed; camY += front.y * speed; camZ += front.z * speed; }
            if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) { camX -= front.x * speed; camY -= front.y * speed; camZ -= front.z * speed; }
            if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) { camX -= right.x * speed; camY -= right.y * speed; camZ -= right.z * speed; }
            if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) { camX += right.x * speed; camY += right.y * speed; camZ += right.z * speed; }
        }

        glfwGetFramebufferSize(win, &curW, &curH);
        glViewport(0, 0, curW, curH);

        glUseProgram(prog);
        glUniform2f(glGetUniformLocation(prog, "res"), (float)curW, (float)curH);
        glUniform1f(glGetUniformLocation(prog, "m"), M);
        glUniform1f(glGetUniformLocation(prog, "d"), D);
        glUniform1f(glGetUniformLocation(prog, "s"), S);
        glUniform1f(glGetUniformLocation(prog, "time"), (float)glfwGetTime());

        glUniform3f(glGetUniformLocation(prog, "cam"), camX, camY, camZ);
        glUniform3f(glGetUniformLocation(prog, "camF"), front.x, front.y, front.z);
        glUniform3f(glGetUniformLocation(prog, "camR"), right.x, right.y, right.z);
        glUniform3f(glGetUniformLocation(prog, "camU"), up.x, up.y, up.z);

        glDrawArrays(GL_TRIANGLES, 0, 6);
        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
