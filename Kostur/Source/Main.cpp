#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define _USE_MATH_DEFINES
#include <cmath>

#include "../Header/Util.h"

#include "../Header/shader.hpp"
#include "../Header/model.hpp"

#define X_MIN_LIMIT -0.1f
#define X_MAX_LIMIT 0.1f
#define X_HOLE_MIN_LIMIT 0.02f
#define X_HOLE_MAX_LIMIT 0.09f
#define Z_MIN_LIMIT -0.1f
#define Z_MAX_LIMIT 0.1f
#define Z_HOLE_MIN_LIMIT 0.02f
#define Z_HOLE_MAX_LIMIT 0.09f
#define Y_MAX_LIMIT 0.3f
#define Y_FLOOR_LIMIT 0.1f
#define Y_HOLE_LIMIT -0.04f

// after scaling with 0.0001
#define RABBIT_X_MIN -0.0124123f
#define RABBIT_X_MAX 0.0124123f
#define RABBIT_Y_MIN 0.0f
#define RABBIT_Y_MAX 0.0293891f
#define RABBIT_Z_MIN -0.0113508f
#define RABBIT_Z_MAX 0.0113508f
#define RABBIT_Y_AVG 0.015f

// after scaling with 0.003
#define MIKU_X_MIN -0.0188853f
#define MIKU_X_MAX 0.0188853f
#define MIKU_Y_MIN 0.0f
#define MIKU_Y_MAX 0.0478272f
#define MIKU_Z_MIN -0.00708782f
#define MIKU_Z_MAX 0.0130962f
#define MIKU_Y_AVG 0.0235f

#define CLAW_X_MIN -0.023f
#define CLAW_X_MAX 0.023f
#define CLAW_Y_MIN 0.223f
#define CLAW_Y_MAX 0.3f
#define CLAW_Z_MIN -0.001f
#define CLAW_Z_MAX 0.001f
#define CLAW_X_AVG 0.0f
#define CLAW_Z_AVG 0.0f

#define GRAVITY -0.001f

float mikuX = 0.05f;
float mikuY = 0.1f;
float mikuZ = -0.05f;
float bunnyX = -0.05f;
float bunnyY = 0.1f;
float bunnyZ = 0.05f;
float entireClawX = 0.0f;
float entireClawY = 0.3f;
float entireClawZ = 0.0f;

float mikuSpeed = 0.0f;
float bunnySpeed = 0.0f;
float totalRotation = 0.0f;

bool isMoveable = false;
bool isClawFalling = false;
bool isClawRising = false;
bool isClawHoldingBunny = false;
bool isClawHoldingMiku = false;
bool isClawOpen = false;

bool isBunnyFalling = false;
bool isMikuFalling = false; 

bool isBunnyPresent = true;
bool isMikuPresent = true;

bool isBunnyPrize = false;
bool isMikuPrize = false;

bool gameMode = false;
bool prizeMode = false;

unsigned int hudTexture;
unsigned int hudShader;
GLint hudLocPos = -1;
GLint hudLocScale = -1;
GLint hudLocAlpha = -1;
GLint hudLocUseTex1 = -1;
GLint hudLocBlend = -1;
GLuint hudVAO = 0;

glm::vec3 lampPos(0.01f, 0.335f, 0.11f);
float lampRadius = 0.005f;

glm::vec3 cameraPos = glm::vec3(0.0, 0.22, 0.3);
glm::vec3 cameraUp = glm::vec3(0.0, 1.0, 0.0);

bool firstMouse = true;
float lastX, lastY = 500.0f; // Ekran nam je 1000 x 1000 piksela, kursor je inicijalno na sredini
float yaw = -90.0f, pitch = 0.0f; // yaw -90: kamera gleda u pravcu z ose; pitch = 0: kamera gleda vodoravno
glm::vec3 cameraFront = glm::vec3(0.0, 0.0, -1.0); // at-vektor je inicijalno u pravcu z ose
float fov = 90.0f;

// Call once after glewInit() — create a unit quad we'll scale/translate
void initHUD() {
    float verts[] = {
        -1, -1, 0, 0,
         1, -1, 1, 0,
         1,  1, 1, 1,
        -1,  1, 0, 1
    };

    GLuint vbo;
    glGenVertexArrays(1, &hudVAO);
    glGenBuffers(1, &vbo);

    glBindVertexArray(hudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void drawName(GLuint tex, float x, float y, float sx, float sy) {
    if (sy < 0.0f) sy = sx;

    GLint prevTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTexture);

    glUseProgram(hudShader);
    glDisable(GL_DEPTH_TEST);

    glUniform2f(hudLocPos, x, y);
    glUniform2f(hudLocScale, sx, sy);
    glUniform1f(hudLocAlpha, 1.0f);
    glUniform1i(hudLocUseTex1, 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);

    glBindVertexArray(hudVAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prevTexture);
}

void screenPosToWorldRay(
    double mouseX, double mouseY,               // mouse position, in pixels, from bottom-left
    int windowWidth, int windowHeight,
    glm::mat4 viewMatrix,
    glm::mat4 projectionMatrix,
    glm::vec3& out_origin,
    glm::vec3& out_direction)
{
    // Normalized device coordinates [-1,1]
    glm::vec2 ndc(
        (2.0f * mouseX) / windowWidth - 1.0f,
        1.0f - (2.0f * mouseY) / windowHeight   // Y is inverted in most window systems
    );

    // Clip space (z = -1 for near plane, z = +1 for far plane)
    glm::vec4 near_clip(ndc.x, ndc.y, -1.0f, 1.0f);
    glm::vec4 far_clip(ndc.x, ndc.y, +1.0f, 1.0f);

    // Back to eye space
    glm::vec4 near_eye = glm::inverse(projectionMatrix) * near_clip;
    near_eye /= near_eye.w;

    glm::vec4 far_eye = glm::inverse(projectionMatrix) * far_clip;
    far_eye /= far_eye.w;

    // Back to world space
    glm::vec4 near_world = glm::inverse(viewMatrix) * near_eye;
    near_world /= near_world.w;

    glm::vec4 far_world = glm::inverse(viewMatrix) * far_eye;
    far_world /= far_world.w;

    out_origin = glm::vec3(near_world);
    out_direction = glm::normalize(glm::vec3(far_world - near_world));
}

bool rayIntersectsAABB(
    const glm::vec3& rayOrigin,
    const glm::vec3& rayDir,          // normalized
    const glm::vec3& boxMin,
    const glm::vec3& boxMax,
    float& out_distance)              // optional: distance to hit
{
    glm::vec3 invDir = 1.0f / rayDir;

    float tmin = (boxMin.x - rayOrigin.x) * invDir.x;
    float tmax = (boxMax.x - rayOrigin.x) * invDir.x;

    if (tmin > tmax) std::swap(tmin, tmax);

    float tymin = (boxMin.y - rayOrigin.y) * invDir.y;
    float tymax = (boxMax.y - rayOrigin.y) * invDir.y;

    if (tymin > tymax) std::swap(tymin, tymax);

    if (tmin > tymax || tymin > tmax) return false;

    if (tymin > tmin) tmin = tymin;
    if (tymax < tmax) tmax = tymax;

    float tzmin = (boxMin.z - rayOrigin.z) * invDir.z;
    float tzmax = (boxMax.z - rayOrigin.z) * invDir.z;

    if (tzmin > tzmax) std::swap(tzmin, tzmax);

    if (tmin > tzmax || tzmin > tmax) return false;

    if (tzmin > tmin) tmin = tzmin;

    out_distance = tmin;
    return true;
}

// Coin slot - small rectangle on front wall (adjust these values!)
glm::vec3 coinSlotMin(-0.08f, -0.04f, 0.06f);
glm::vec3 coinSlotMax(-0.04f, 0.04f, 0.15f);   // very thin in Z

// Prize hole - square on floor
glm::vec3 holeMin(0.0f, Y_HOLE_LIMIT - 0.01f, 0.0f);
glm::vec3 holeMax(0.1f, Y_FLOOR_LIMIT + 0.01f, 0.1f);

unsigned int preprocessTexture(const char* filepath) {
    unsigned int texture = loadImageToTexture(filepath); // Učitavanje teksture
    glBindTexture(GL_TEXTURE_2D, texture); // Vezujemo se za teksturu kako bismo je podesili

    // Generisanje mipmapa - predefinisani različiti formati za lakše skaliranje po potrebi (npr. da postoji 32 x 32 verzija slike, ali i 16 x 16, 256 x 256...)
    glGenerateMipmap(GL_TEXTURE_2D);

    // Podešavanje strategija za wrap-ovanje - šta da radi kada se dimenzije teksture i poligona ne poklapaju
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); // S - tekseli po x-osi
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); // T - tekseli po y-osi

    // Podešavanje algoritma za smanjivanje i povećavanje rezolucije: nearest - bira najbliži piksel, linear - usrednjava okolne piksele
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

void clickCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {

        double mx, my;
        glfwGetCursorPos(window, &mx, &my);

        int w, h;
        glfwGetWindowSize(window, &w, &h);

        // Current matrices (you need to keep them accessible or pass them)
        // → easiest: make view & projection global or static, or query uniforms (ugly)
        // For simplicity, recompute them here (copy from your loop)
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, glm::vec3(0, 1, 0));
        glm::mat4 proj = glm::perspective(glm::radians(fov), (float)w / (float)h, 0.1f, 100.0f);

        glm::vec3 rayOrigin, rayDir;
        screenPosToWorldRay(mx, my, w, h, view, proj, rayOrigin, rayDir);

        float dist = 0.0f;

        if (!gameMode && !prizeMode) {
            if (rayIntersectsAABB(rayOrigin, rayDir, coinSlotMin, coinSlotMax, dist) && totalRotation <= glm::radians(45.0f) && totalRotation >= glm::radians(-45.0f))
            {
                gameMode = true;
                isMoveable = true;
                isClawOpen = true;
            }
        }
        else if (prizeMode) {
            if (rayIntersectsAABB(rayOrigin, rayDir, holeMin, holeMax, dist) && totalRotation <= glm::radians(45.0f) && totalRotation >= glm::radians(-45.0f))
            {
                if (isMikuPrize)
                {
                    isMikuPrize = false;
                    isMikuPresent = false;
                }
                else if (isBunnyPrize)
                {
                    isBunnyPrize = false;
                    isBunnyPresent = false;
                }
                prizeMode = false;
                return;
            }
        }
    }
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) {
        if (isClawHoldingBunny || isClawHoldingMiku) {
            if (isClawHoldingBunny) {
                isBunnyFalling = true;
            }
            else {
                isMikuFalling = true;
            }
            isClawOpen = true;
            isClawHoldingBunny = false;
            isClawHoldingMiku = false;
            isMoveable = false;
        }
        else {
            isMoveable = false;
            isClawFalling = true;
        }
        
    }
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    if (pitch > 89.0f)
        pitch = 89.0f;
    if (pitch < -89.0f)
        pitch = -89.0f;

    glm::vec3 direction;
    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(direction);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    fov -= (float)yoffset;
    if (fov < 1.0f)
        fov = 1.0f;
    if (fov > 90.0f)
        fov = 90.0f;
}

// ────────────────────────────────────────────────────────────────
// Globals (add near your other VAO declarations)
unsigned int sphereVAO = 0;
unsigned int sphereVBO = 0;
unsigned int sphereEBO = 0;
int sphereIndexCount = 0;

// Call this once during initialization (after glewInit, before main loop)
void createSphereBase(int sectorCount = 36, int stackCount = 18) {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    float sectorStep = 2.0f * M_PI / sectorCount;
    float stackStep = M_PI / stackCount;

    // Unit sphere vertices first (radius = 1), we'll scale later
    for (int i = 0; i <= stackCount; ++i) {
        float stackAngle = M_PI / 2.0f - i * stackStep;
        float xy = cosf(stackAngle);
        float z = sinf(stackAngle);

        for (int j = 0; j <= sectorCount; ++j) {
            float sectorAngle = j * sectorStep;

            float x = xy * cosf(sectorAngle);
            float y = xy * sinf(sectorAngle);

            // Position (unit sphere)
            vertices.push_back(x);
            vertices.push_back(y);
            vertices.push_back(z);

            // Color (you can override per-instance later if needed)
            vertices.push_back(0.9f); vertices.push_back(0.9f);
            vertices.push_back(0.95f); vertices.push_back(1.0f);

            // Texcoord (optional / dummy)
            vertices.push_back((float)j / sectorCount);
            vertices.push_back((float)i / stackCount);

            // Normal = position (since unit sphere)
            vertices.push_back(x);
            vertices.push_back(y);
            vertices.push_back(z);
        }
    }

    // Indices – same for any radius
    for (int i = 0; i < stackCount; ++i) {
        int k1 = i * (sectorCount + 1);
        int k2 = k1 + sectorCount + 1;
        for (int j = 0; j < sectorCount; ++j, ++k1, ++k2) {
            if (i != 0) {
                indices.push_back(k1);
                indices.push_back(k2);
                indices.push_back(k1 + 1);
            }
            if (i != (stackCount - 1)) {
                indices.push_back(k1 + 1);
                indices.push_back(k2);
                indices.push_back(k2 + 1);
            }
        }
    }

    sphereIndexCount = (int)indices.size();

    glGenVertexArrays(1, &sphereVAO);
    glGenBuffers(1, &sphereVBO);
    glGenBuffers(1, &sphereEBO);

    glBindVertexArray(sphereVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sphereVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    GLsizei stride = (3 + 4 + 2 + 3) * sizeof(float);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);                    // pos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));  // color
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));  // tex
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));  // normal
    glEnableVertexAttribArray(3);

    glBindVertexArray(0);
}

void drawSphereAt(float centerX, float centerY, float centerZ, float radius, glm::vec3 color,
    unsigned int shaderProgram, GLint modelLoc, glm::mat4 model, GLint objectColorLoc) {
    glUseProgram(shaderProgram);

    model = glm::translate(model, glm::vec3(centerX, centerY, centerZ));
    model = glm::scale(model, glm::vec3(radius));  // scales the unit sphere

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3f(objectColorLoc, color.r, color.g, color.b);

    glBindVertexArray(sphereVAO);
    glDrawElements(GL_TRIANGLES, sphereIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

int main()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    int screenWidth = mode->width;
    int screenHeight = mode->height;
    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "Kandza", monitor, NULL);
    if (window == NULL) return endProgram("Prozor nije uspeo da se kreira.");

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, clickCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetScrollCallback(window, scroll_callback);

    glfwMakeContextCurrent(window);

    if (glewInit() != GLEW_OK) return endProgram("GLEW nije uspeo da se inicijalizuje.");

    initHUD();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float vertices[] =
    {
        //X    Y    Z      R    G    B    A         S   T
          // Prednja strana (1)
          /*0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         -0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         -0.1,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
          0.1,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,*/

          // Leva strana (2) ind 0
         -0.1, 0.1, 0.1,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
         -0.1, 0.1,-0.1,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
         -0.1,-0.1,-0.1,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
         -0.1,-0.1, 0.1,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

         // Donja strana (3) ind 1
         0.1,-0.1, 0.1,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
        -0.1,-0.1, 0.1,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
        -0.1,-0.1,-0.1,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
         0.1,-0.1,-0.1,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

         // Gornja strana (4)
         /*0.1, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
         0.1, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
        -0.1, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
        -0.1, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,*/

        // Desna strana (5) ind 2
        0.1, 0.1, 0.1,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
        0.1,-0.1, 0.1,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
        0.1,-0.1,-0.1,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
        0.1, 0.1,-0.1,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

        // Zadnja strana (6) ind 3
        0.1, 0.1,-0.1,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
        0.1,-0.1,-0.1,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
       -0.1,-0.1,-0.1,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
       -0.1, 0.1,-0.1,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

       // koordinate rupe na "podu"
       /*0.09, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 1, 0,
       0.09, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 1, 0,
       0.02, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 1, 0,
       0.02, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 1, 0,*/

       // naredna 4: 'pod' ind 4
       0.1, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.1, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
       0.09, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
       0.09, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

       // ind 5

        0.09, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.09, 0.1, 0.09,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
       -0.1, 0.1, 0.09,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
       -0.1, 0.1, 0.1,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

       // ind 6

        0.09, 0.1, 0.02,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.09, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
       -0.1, 0.1,-0.1,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
       -0.1, 0.1, 0.02,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

       // ind 7

        0.02, 0.1, 0.09,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.02, 0.1, 0.02,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
       -0.1, 0.1, 0.02,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
       -0.1, 0.1, 0.09,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

       // Donja strana krova (3) // ind 8
       0.1, 0.3, 0.1, 1.0, 0.0, 1.0, 1.0, 0, 0, 0, -1, 0,
       -0.1, 0.3, 0.1, 1.0, 0.0, 1.0, 1.0, 1, 0, 0, -1, 0,
       -0.1, 0.3, -0.1, 1.0, 0.0, 1.0, 1.0, 1, 1, 0, -1, 0,
       0.1, 0.3, -0.1, 1.0, 0.0, 1.0, 1.0, 0, 1, 0, -1, 0,

       // koordinate rupe na prednjoj strani
       /*0.09, 0.03, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
       0.02, 0.03, 0.1,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
       0.02,-0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
       0.09,-0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,*/

       // naredne 4: prednja strana // ind 9
         0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         0.09, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         0.09,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.1,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // ind 10
         0.09, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
        -0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
        -0.1, 0.03, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.09,0.03, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // ind 11
         0.09, -0.04, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
        -0.1, -0.04, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
        -0.1,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.09,-0.1, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // ind 12
     0.02, 0.03, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
    -0.1, 0.03, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
    -0.1,-0.04, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
     0.02,-0.04, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

        // coin slot
         -0.058, 0.003, 0.10001,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         -0.06, 0.003, 0.10001,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         -0.06,-0.003, 0.10001,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         -0.058,-0.003, 0.10001,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

     // donji deo rupe // ind 13
     0.09, -0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 1, 0,
     0.09, -0.04, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 1, 0,
     0.02, -0.04, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 1, 0,
     0.02, -0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 1, 0,

     // "deo koji gledamo, pravo ispred" // ind 14
     0.09, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
     0.02, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
     0.02,-0.04, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
     0.09,-0.04, 0.02,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

     // "deo sa leve strane" // ind 15
     0.02, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  0,    1, 0, 0,
     0.02,-0.04, 0.09,   0.0, 0.0, 0.0, 1.0,      1,  0,    1, 0, 0,
     0.02,-0.04,0.02,   0.0, 0.0, 0.0, 1.0,      1,  1,    1, 0, 0,
     0.02, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      0,  1,    1, 0, 0,

     // "produzetak dela sa leve strane" // ind 16
     0.02, 0.03, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  0,    1, 0, 0,
     0.02,-0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      1,  0,    1, 0, 0,
     0.02,-0.04,0.09,   0.0, 0.0, 0.0, 1.0,      1,  1,    1, 0, 0,
     0.02, 0.03, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  1,    1, 0, 0,

     // "deo sa desne strane" // ind 17
     0.09, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  0,    -1, 0, 0,
     0.09, 0.1, 0.02,   0.0, 0.0, 0.0, 1.0,      1,  0,    -1, 0, 0,
     0.09,-0.04,0.02,   0.0, 0.0, 0.0, 1.0,      1,  1,    -1, 0, 0,
     0.09,-0.04, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  1,    -1, 0, 0,

     // "produzetak dela sa desne strane" // ind 18
     0.09, 0.03, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  0,    -1, 0, 0,
     0.09, 0.03, 0.09,   0.0, 0.0, 0.0, 1.0,      1,  0,    -1, 0, 0,
     0.09,-0.04,0.09,   0.0, 0.0, 0.0, 1.0,      1,  1,    -1, 0, 0,
     0.09,-0.04, 0.1,   0.0, 0.0, 0.0, 1.0,      0,  1,    -1, 0, 0,

     // "deo odpozadi" // ind 19
     0.09, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, -1,
     0.09, 0.03, 0.09,   0.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, -1,
     0.02, 0.03, 0.09,   0.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, -1,
     0.02, 0.1, 0.09,   0.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, -1,

     //Prednje staklo (1) // ind 20
     0.1, 0.3, 0.1,   1.0, 0.0, 0.0, 0.2,      0,  0,    0, 0, 1,
    -0.1, 0.3, 0.1,   1.0, 0.0, 0.0, 0.2,      1,  0,    0, 0, 1,
    -0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 0.2,      1,  1,    0, 0, 1,
     0.1, 0.1, 0.1,   1.0, 0.0, 0.0, 0.2,      0,  1,    0, 0, 1,

     // Levo staklo (2) // ind 21
     -0.1, 0.3, 0.1, 0.0, 0.0, 1.0, 0.2, 0, 0, -1, 0, 0,
     -0.1, 0.3, -0.1, 0.0, 0.0, 1.0, 0.2, 1, 0, -1, 0, 0,
     -0.1, 0.1, -0.1, 0.0, 0.0, 1.0, 0.2, 1, 1, -1, 0, 0,
     -0.1, 0.1, 0.1, 0.0, 0.0, 1.0, 0.2, 0, 1, -1, 0, 0,

     // Desno staklo (5) // ind 22
     0.1, 0.3, 0.1, 0.0, 1.0, 0.0, 0.2, 0, 0, 1, 0, 0,
     0.1, 0.1, 0.1, 0.0, 1.0, 0.0, 0.2, 1, 0, 1, 0, 0,
     0.1, 0.1, -0.1, 0.0, 1.0, 0.0, 0.2, 1, 1, 1, 0, 0,
     0.1, 0.3, -0.1, 0.0, 1.0, 0.0, 0.2, 0, 1, 1, 0, 0,

     // Zadnje staklo (6) // ind 23
     0.1, 0.3, -0.1, 1.0, 0.5, 0.0, 0.2, 0, 0, 0, 0, -1,
     0.1, 0.1, -0.1, 1.0, 0.5, 0.0, 0.2, 1, 0, 0, 0, -1,
     -0.1, 0.1, -0.1, 1.0, 0.5, 0.0, 0.2, 1, 1, 0, 0, -1,
     -0.1, 0.3, -0.1, 1.0, 0.5, 0.0, 0.2, 0, 1, 0, 0, -1,

     // Prednja strana krova (1) // ind 24
      0.1, 0.35, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
     -0.1, 0.35, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
     -0.1, 0.3, 0.1,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
      0.1, 0.3, 0.1,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

      // Leva strana krova (2) // ind 25
     -0.1, 0.35, 0.1, 0.0, 0.0, 1.0, 1.0, 0, 0, -1, 0, 0,
     -0.1, 0.35, -0.1, 0.0, 0.0, 1.0, 1.0, 1, 0, -1, 0, 0,
     -0.1, 0.3, -0.1, 0.0, 0.0, 1.0, 1.0, 1, 1, -1, 0, 0,
     -0.1, 0.3, 0.1, 0.0, 0.0, 1.0, 1.0, 0, 1, -1, 0, 0,

     // Desna strana krova (5) // ind 26
     0.1, 0.35, 0.1, 0.0, 1.0, 0.0, 1.0, 0, 0, 1, 0, 0,
     0.1, 0.3, 0.1, 0.0, 1.0, 0.0, 1.0, 1, 0, 1, 0, 0,
     0.1, 0.3, -0.1, 0.0, 1.0, 0.0, 1.0, 1, 1, 1, 0, 0,
     0.1, 0.35, -0.1, 0.0, 1.0, 0.0, 1.0, 0, 1, 1, 0, 0,

     // Zadnja strana krova (6) // ind 27
     0.1, 0.35, -0.1, 1.0, 0.5, 0.0, 1.0, 0, 0, 0, 0, -1,
     0.1, 0.3, -0.1, 1.0, 0.5, 0.0, 1.0, 1, 0, 0, 0, -1,
     -0.1, 0.3, -0.1, 1.0, 0.5, 0.0, 1.0, 1, 1, 0, 0, -1,
     -0.1, 0.35, -0.1, 1.0, 0.5, 0.0, 1.0, 0, 1, 0, 0, -1,

     // narednih 8: cilindar poluge
    // "dole"
    -0.075, 0.04, 0.12, 1.0, 0.8, 0.8, 1.0, 0, 0, 0, 0, 1,
    -0.076, 0.04, 0.12, 1.0, 0.8, 0.8, 1.0, 1, 0, 0, 0, 1,
    -0.076, -0.005, 0.1, 1.0, 0.8, 0.8, 1.0, 1, 1, 0, 0, 1,
    -0.075, -0.005, 0.1, 1.0, 0.8, 0.8, 1.0, 0, 1, 0, 0, 1,

    // "dole levo"
   -0.076, 0.04, 0.12, 1.0, 0.8, 0.8, 1.0, 0, 0, 0, 0, 1,
   -0.077, 0.04, 0.119,   1.0, 0.8, 0.8, 1.0,      1,  0,    0, 0, 1,
   -0.077, -0.004, 0.1, 1.0, 0.8, 0.8, 1.0, 0, 1, 0, 0, 1,
   -0.076,-0.005, 0.1,   1.0, 0.8, 0.8, 1.0,      1,  1,    0, 0, 1,

   // "levo"
   -0.077, 0.04, 0.119, 0.0, 0.0, 1.0, 1.0, 0, 0, -1, 0, 0,
   -0.077, 0.04, 0.118, 0.0, 0.0, 1.0, 1.0, 1, 0, -1, 0, 0,
   -0.077, -0.003, 0.1, 0.0, 0.0, 1.0, 1.0, 1, 1, -1, 0, 0,
   -0.077, -0.004, 0.1, 0.0, 0.0, 1.0, 1.0, 0, 1, -1, 0, 0,

   // "gore levo"
   -0.077, 0.04, 0.118, 0.0, 1.0, 1.0, 1.0, 0, 0, -1, 0, 0,
       -0.076, 0.04, 0.117, 0.0, 1.0, 1.0, 1.0, 1, 0, -1, 0, 0,
       -0.076, -0.002, 0.1, 0.0, 1.0, 1.0, 1.0, 1, 1, -1, 0, 0,
       -0.077, -0.003, 0.1, 0.0, 1.0, 1.0, 1.0, 0, 1, -1, 0, 0,

       // "gore"
        -0.076, 0.04, 0.117, 0.0, 1.0, 1.0, 1.0, 0, 0, -1, 0, 0,
        -0.075, 0.04, 0.117, 0.0, 1.0, 1.0, 1.0, 1, 0, -1, 0, 0,
        -0.075, -0.002, 0.1, 0.0, 1.0, 1.0, 1.0, 1, 1, -1, 0, 0,
        -0.076, -0.002, 0.1, 0.0, 1.0, 1.0, 1.0, 0, 1, -1, 0, 0,

        // "gore desno"
        -0.075, 0.04, 0.117, 0.0, 0.6, 1.0, 1.0, 0, 0, -1, 0, 0,
        -0.074, 0.04, 0.118, 0.0, 0.6, 1.0, 1.0, 1, 0, -1, 0, 0,
        -0.074, -0.003, 0.1, 0.0, 0.6, 1.0, 1.0, 1, 1, -1, 0, 0,
        -0.075, -0.002, 0.1, 0.0, 0.6, 1.0, 1.0, 0, 1, -1, 0, 0,

        // "desno"
        -0.074, 0.04, 0.118, 0.0, 1.0, 0.0, 1.0, 0, 0, 1, 0, 0,
        -0.074, 0.04, 0.119, 0.0, 1.0, 0.0, 1.0, 1, 0, 1, 0, 0,
        -0.074, -0.004, 0.1, 0.0, 1.0, 0.0, 1.0, 1, 1, 1, 0, 0,
        -0.074, -0.003, 0.1, 0.0, 1.0, 0.0, 1.0, 0, 1, 1, 0, 0,

        // "dole desno"
        -0.074, 0.04, 0.119, 0.0, 1.0, 0.0, 1.0, 0, 0, 1, 0, 0,
        -0.075, 0.04, 0.12, 0.0, 1.0, 0.0, 1.0, 1, 0, 1, 0, 0,
        -0.075, -0.005, 0.1, 0.0, 1.0, 0.0, 1.0, 1, 1, 1, 0, 0,
        -0.074, -0.004, 0.1, 0.0, 1.0, 0.0, 1.0, 0, 1, 1, 0, 0,
    };

    float ropeVertices[] = {
        // Prednja strana
         0.001, 0.3, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
        -0.001, 0.3, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
        -0.001,0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.001,0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // Leva strana (2) ind 0
        -0.001, 0.3, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
        -0.001, 0.3,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
        -0.001,0.25,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
        -0.001,0.25, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

        // Donja strana (3) ind 1
         0.001,0.25, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
        -0.001,0.25, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
        -0.001,0.25,-0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
         0.001,0.25,-0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

         // Desna strana (5) ind 2
           0.001, 0.3, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
           0.001,0.25, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
           0.001,0.25,-0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
           0.001, 0.3,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

           // Zadnja strana (6) ind 3
             0.001, 0.3,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
             0.001,0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
            -0.001,0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
            -0.001, 0.3,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

            /* // Donja strana krova (3) // ind 8
            0.1, 0.3, 0.1, 1.0, 0.0, 1.0, 1.0, 0, 0, 0, -1, 0,
            -0.1, 0.3, 0.1, 1.0, 0.0, 1.0, 1.0, 1, 0, 0, -1, 0,
            -0.1, 0.3, -0.1, 1.0, 0.0, 1.0, 1.0, 1, 1, 0, -1, 0,
            0.1, 0.3, -0.1, 1.0, 0.0, 1.0, 1.0, 0, 1, 0, -1, 0, */
    };

    float openedClawVertices[] = {
        // Gornja strana (4)
         0.023, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
         0.023, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
         0.001, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
         0.001, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

         // Prednja strana
          0.023, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
          0.001, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
          0.001,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
          0.023,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

          // Leva strana (2) ind 0
          0.001, 0.25, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
          0.001, 0.25, -0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
          0.001,0.248, -0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
          0.001,0.248, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

          // Donja strana (3) ind 1
           0.023,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
           0.001,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
           0.001,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
           0.023,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

           // Desna strana (5) ind 2
           0.023, 0.250, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
           0.023,0.248, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
           0.023,0.248, -0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
           0.023, 0.250, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

           // Zadnja strana (6) ind 3
         0.023, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
         0.023,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
         0.001,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
         0.001, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

         // Gornja strana (4)
        0.001, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.001, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
        -0.023, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
        -0.023, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

        // Prednja strana
         0.001, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         -0.023, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         -0.023,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.001,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // Leva strana (2) ind 0
         -0.023, 0.25, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
         -0.023, 0.25, -0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
         -0.023,0.248, -0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
         -0.023,0.248, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

         // Donja strana (3) ind 1
          0.001,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
          -0.023,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
          -0.023,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
          0.001,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

          // Desna strana (5) ind 2
          0.001, 0.250, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
          0.001,0.248, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
          0.001,0.248, -0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
          0.001, 0.250, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

          // Zadnja strana (6) ind 3
        0.001, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
        0.001,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
        -0.023,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
        -0.023, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

        // "viljuske"

        // Prednja strana
        -0.021, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
        -0.023, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
        -0.023,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
        -0.021,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

        // Leva strana (2) ind 0
       -0.023, 0.248, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
       -0.023, 0.248,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
       -0.023,0.223,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
       -0.023,0.223, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

       // Donja strana (3) ind 1
       -0.021,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
       -0.023,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
       -0.023,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
       -0.021,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

       // Desna strana (5) ind 2
         -0.021, 0.248, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
         -0.021,0.223, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
         -0.021,0.223,-0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
         -0.021, 0.248,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

         // Zadnja strana (6) ind 3
          -0.021, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
          -0.021, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
          -0.023, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
          -0.023, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

          // ####

          // Prednja strana
          0.023, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
          0.021, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
          0.021,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
          0.023,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

          // Leva strana (2) ind 0
         0.021, 0.248, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
         0.021, 0.248,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
         0.021,0.223,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
         0.021,0.223, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

         // Donja strana (3) ind 1
         0.023,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
         0.021,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
         0.021,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
         0.023,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

         // Desna strana (5) ind 2
           0.023, 0.248, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
           0.023,0.223, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
           0.023,0.223,-0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
           0.023, 0.248,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

           // Zadnja strana (6) ind 3
            0.023, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
            0.023, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
            0.021, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
            0.021, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,
    };
    float closedClawVertices[] = { 
        // Donja strana (3) ind 1
             /*0.001,0.25, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
            -0.001,0.25, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
            -0.001,0.25,-0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
             0.001,0.25,-0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,*/

             // "viljuske"

       // Prednja strana
       -0.001, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
       -0.003, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
       -0.023,0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
       -0.021,0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

       // Leva strana (2) ind 0
      -0.003, 0.25, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
      -0.003, 0.25,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
      -0.023,0.2365,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
      -0.023,0.2365, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

        // Zadnja strana (6) ind 3
         -0.003, 0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
         -0.001, 0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
         -0.021, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
         -0.023, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

         // Desna strana (5) ind 2
        -0.001, 0.25, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
        -0.001,0.25, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
        -0.021,0.2365, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
        -0.021, 0.2365,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

         // ####

         // Prednja strana
       0.003, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
       0.001, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
       0.021,0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
       0.023,0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

       // Leva strana (2) ind 0
      0.001, 0.25, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
      0.001, 0.25,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
      0.021,0.2365,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
      0.021,0.2365, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

      // Zadnja strana (6) ind 3
       0.001, 0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
       0.003, 0.25,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
       0.023, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
       0.021, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

       // Desna strana (5) ind 2
      0.003, 0.25, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
      0.003,0.25, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
      0.023,0.2365, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
      0.023, 0.2365,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

      // "povezivac"
         // Gornja strana (4)
        0.003, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  0,    0, 1, 0,
        0.003, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  0,    0, 1, 0,
        -0.003, 0.25, -0.001,   1.0, 1.0, 0.0, 1.0,      1,  1,    0, 1, 0,
        -0.003, 0.25, 0.001,   1.0, 1.0, 0.0, 1.0,      0,  1,    0, 1, 0,

        // Prednja strana
         0.003, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         -0.003, 0.25, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         -0.004,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.004,0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // Donja strana (3) ind 1
          0.004,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
          -0.004,0.248, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
          -0.004,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
          0.004,0.248, -0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

          // Zadnja strana (6) ind 3
        0.003, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
        0.004,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
        -0.004,0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
        -0.003, 0.250,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

        // "donji deo viljuski"
        // Prednja strana
       -0.021, 0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
       -0.023, 0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
       -0.003,0.226, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
       -0.001,0.226, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

       // Leva strana (2) ind 0
      -0.023, 0.2365, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
      -0.023, 0.2365,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
      -0.003,0.226,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
      -0.003,0.226, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

      // Zadnja strana (6) ind 3
       -0.023, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
       -0.021, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
       -0.001, 0.226,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
       -0.003, 0.226,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

       // Desna strana (5) ind 2
      -0.021, 0.2365, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
      -0.021,0.2365, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
      -0.001,0.226, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
      -0.001, 0.226,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

    // Donja strana (3) ind 1
          -0.001,0.226, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
          -0.003,0.226, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
          -0.003,0.226, -0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
          -0.001,0.226, -0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

      // ####

      // Prednja strana
    0.023, 0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
    0.021, 0.2365, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
    0.001,0.226, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
    0.003,0.226, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

    // Leva strana (2) ind 0
   0.021, 0.2365, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
   0.021, 0.2365,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
   0.001,0.226,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
   0.001,0.226, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

   // Zadnja strana (6) ind 3
    0.021, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
    0.023, 0.2365,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
    0.003, 0.226,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
    0.001, 0.226,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,

    // Desna strana (5) ind 2
   0.023, 0.2365, -0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
   0.023,0.2365, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
   0.003,0.226, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
   0.003, 0.226,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

          // Donja strana (3) ind 1
          0.003, 0.226, 0.001, 1.0, 1.0, 1.0, 1.0, 0, 0, 0, -1, 0,
          0.001, 0.226, 0.001, 1.0, 1.0, 1.0, 1.0, 1, 0, 0, -1, 0,
          0.001, 0.226, -0.001, 1.0, 1.0, 1.0, 1.0, 1, 1, 0, -1, 0,
          0.003, 0.226, -0.001, 1.0, 1.0, 1.0, 1.0, 0, 1, 0, -1, 0,

        /*
         // Prednja strana
         0.023, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  0,    0, 0, 1,
         0.021, 0.248, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  0,    0, 0, 1,
         0.021,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      1,  1,    0, 0, 1,
         0.023,0.223, 0.001,   1.0, 0.0, 0.0, 1.0,      0,  1,    0, 0, 1,

         // Leva strana (2) ind 0
        0.021, 0.248, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  0,    -1, 0, 0,
        0.021, 0.248,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  0,    -1, 0, 0,
        0.021,0.223,-0.001,   0.0, 0.0, 1.0, 1.0,      1,  1,    -1, 0, 0,
        0.021,0.223, 0.001,   0.0, 0.0, 1.0, 1.0,      0,  1,    -1, 0, 0,

        // Donja strana (3) ind 1
        0.023,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      0,  0,    0, -1, 0,
        0.021,0.223, 0.001,   1.0, 1.0, 1.0, 1.0,      1,  0,    0, -1, 0,
        0.021,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      1,  1,    0, -1, 0,
        0.023,0.223,-0.001,   1.0, 1.0, 1.0, 1.0,      0,  1,    0, -1, 0,

        // Desna strana (5) ind 2
          0.023, 0.248, 0.001,   0.0, 1.0, 0.0, 1.0,      0,  0,    1, 0, 0,
          0.023,0.223, 0.001,   0.0, 1.0, 0.0, 1.0,      1,  0,    1, 0, 0,
          0.023,0.223,-0.001,   0.0, 1.0, 0.0, 1.0,      1,  1,    1, 0, 0,
          0.023, 0.248,-0.001,   0.0, 1.0, 0.0, 1.0,      0,  1,    1, 0, 0,

          // Zadnja strana (6) ind 3
           0.023, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  0,    0, 0, -1,
           0.023, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  0,    0, 0, -1,
           0.021, 0.223,-0.001,   1.0, 0.5, 0.0, 1.0,      1,  1,    0, 0, -1,
           0.021, 0.248,-0.001,   1.0, 0.5, 0.0, 1.0,      0,  1,    0, 0, -1,*/
    };

    unsigned int phongShader = createShader("phong.vert", "phong.frag");
    Shader phongTextureShader("phongTexture.vert", "phongTexture.frag");
    hudShader = createShader("basic.vert", "basic.frag");

    /*frameTextureNormal = preprocessTexture("Resources/frameTextureNormal.png");
    frameTextureCoinSlot = preprocessTexture("Resources/frameTextureCoinSlot.png");
    holeTexture = preprocessTexture("Resources/holeTexture.png");
    floorTexture  = preprocessTexture("Resources/floorTexture.png");*/
    Model bunnyToy("Resources/7/models/7.obj");
    Model mikuToy("Resources/Default.obj");
    hudTexture = preprocessTexture("Resources/name.png");

    phongTextureShader.use();
    phongTextureShader.setVec3("uLightPos", 0, 2, 2);
    phongTextureShader.setVec3("uViewPos", 0, 0.22, 0.3);
    phongTextureShader.setVec3("uLightColor", 1, 1, 1);

    unsigned int stride = (3 + 4 + 2 + 3) * sizeof(float);
    unsigned int VAO;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    unsigned int VBO;
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOrope;
    glGenVertexArrays(1, &VAOrope);
    glBindVertexArray(VAOrope);

    unsigned int VBOrope;
    glGenBuffers(1, &VBOrope);
    glBindBuffer(GL_ARRAY_BUFFER, VBOrope);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ropeVertices), ropeVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOrope2;
    glGenVertexArrays(1, &VAOrope2);
    glBindVertexArray(VAOrope2);

    unsigned int VBOrope2;
    glGenBuffers(1, &VBOrope2);
    glBindBuffer(GL_ARRAY_BUFFER, VBOrope2);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ropeVertices), ropeVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOrope3;
    glGenVertexArrays(1, &VAOrope3);
    glBindVertexArray(VAOrope3);

    unsigned int VBOrope3;
    glGenBuffers(1, &VBOrope3);
    glBindBuffer(GL_ARRAY_BUFFER, VBOrope3);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ropeVertices), ropeVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOrope4;
    glGenVertexArrays(1, &VAOrope4);
    glBindVertexArray(VAOrope4);

    unsigned int VBOrope4;
    glGenBuffers(1, &VBOrope4);
    glBindBuffer(GL_ARRAY_BUFFER, VBOrope4);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ropeVertices), ropeVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOopenedClaw;
    glGenVertexArrays(1, &VAOopenedClaw);
    glBindVertexArray(VAOopenedClaw);

    unsigned int VBOopenedClaw;
    glGenBuffers(1, &VBOopenedClaw);
    glBindBuffer(GL_ARRAY_BUFFER, VBOopenedClaw);
    glBufferData(GL_ARRAY_BUFFER, sizeof(openedClawVertices), openedClawVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    unsigned int VAOclosedClaw;
    glGenVertexArrays(1, &VAOclosedClaw);
    glBindVertexArray(VAOclosedClaw);

    unsigned int VBOclosedClaw;
    glGenBuffers(1, &VBOclosedClaw);
    glBindBuffer(GL_ARRAY_BUFFER, VBOclosedClaw);
    glBufferData(GL_ARRAY_BUFFER, sizeof(closedClawVertices), closedClawVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);


    createSphereBase(36, 18);

    glm::mat4 model = glm::mat4(1.0f); //Matrica transformacija - mat4(1.0f) generise jedinicnu matricu
    unsigned int modelLoc = glGetUniformLocation(phongShader, "uM");

    glm::mat4 view; //Matrica pogleda (kamere)
    

    view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp); // lookAt(Gdje je kamera, u sta kamera gleda, jedinicni vektor pozitivne Y ose svijeta  - ovo rotira kameru)
    unsigned int viewLoc = glGetUniformLocation(phongShader, "uV");
    phongTextureShader.setMat4("uV", view);

    glm::mat4 projectionP = glm::perspective(glm::radians(fov), (float)screenWidth / (float)screenHeight, 0.1f, 100.0f); //Matrica perspektivne projekcije (FOV, Aspect Ratio, prednja ravan, zadnja ravan)
    //glm::mat4 projectionO = glm::ortho(-1.0f, 1.0f, -1.0f, 1.0f, 0.1f, 100.0f); //Matrica ortogonalne projekcije (Lijeva, desna, donja, gornja, prednja i zadnja ravan)
    unsigned int projectionLoc = glGetUniformLocation(phongShader, "uP");
    phongTextureShader.setMat4("uP", projectionP);

    unsigned int viewPosLoc = glGetUniformLocation(phongShader, "uViewPos");

    unsigned int lightPosLoc = glGetUniformLocation(phongShader, "uLight.pos");
    unsigned int lightALoc = glGetUniformLocation(phongShader, "uLight.kA");
    unsigned int lightDLoc = glGetUniformLocation(phongShader, "uLight.kD");
    unsigned int lightSLoc = glGetUniformLocation(phongShader, "uLight.kS");

    unsigned int materialShineLoc = glGetUniformLocation(phongShader, "uMaterial.shine");
    unsigned int materialALoc = glGetUniformLocation(phongShader, "uMaterial.kA");
    unsigned int materialDLoc = glGetUniformLocation(phongShader, "uMaterial.kD");
    unsigned int materialSLoc = glGetUniformLocation(phongShader, "uMaterial.kS");

    unsigned int objectColorLoc = glGetUniformLocation(phongShader, "uObjectColor");
    GLint numPointLightsLoc = glGetUniformLocation(phongShader, "uNumPointLights");
    GLint pointLightsPosLoc = glGetUniformLocation(phongShader, "uPointLights[0].pos");     // base for array
    GLint pointLightsKALoc = glGetUniformLocation(phongShader, "uPointLights[0].kA");
    GLint pointLightsKDLoc = glGetUniformLocation(phongShader, "uPointLights[0].kD");
    GLint pointLightsKSLoc = glGetUniformLocation(phongShader, "uPointLights[0].kS");

    hudLocPos = glGetUniformLocation(hudShader, "uPos");
    hudLocScale = glGetUniformLocation(hudShader, "uScale");
    hudLocAlpha = glGetUniformLocation(hudShader, "uAlpha");
    hudLocUseTex1 = glGetUniformLocation(hudShader, "useTex1");
    hudLocBlend = glGetUniformLocation(hudShader, "uBlend");

    glm::vec3 vector_white = glm::vec3(1.0f, 1.0f, 1.0f);
    glm::vec3 vector_black = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 vector_red = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 vector_green = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 vector_blue = glm::vec3(0.0f, 0.0f, 1.0f);

    glm::mat4 clawModel = glm::mat4(1.0f);
    clawModel = glm::translate(clawModel, glm::vec3(entireClawX, entireClawY - 0.3f, entireClawZ));

    glUseProgram(phongShader); //Slanje default vrijednosti uniformi
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model)); //(Adresa matrice, broj matrica koje saljemo, da li treba da se transponuju, pokazivac do matrica)
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionP));
    glUniform3f(viewPosLoc, 0.0, 0.22, 0.3);
    glUniform3f(lightPosLoc, 0.0f, 2.0f, 2.0f);
    glUniform3f(lightALoc, 0.6f, 0.6f, 0.6f);
    glUniform3f(lightDLoc, 1.0f, 1.0f, 1.0f);
    glUniform3f(lightSLoc, 2.0f, 2.0f, 2.0f);

    glUniform1f(materialShineLoc, 0.6 * 128); //Materijal: Rubin
    glUniform3f(materialALoc, 0.1745, 0.01175, 0.1175);
    glUniform3f(materialDLoc, 0.5f, 0.5f, 0.5f); // Diffuse Material
    glUniform3f(materialSLoc, 0.5f, 0.5f, 0.5f); // Specular Material
    glBindVertexArray(VAO);
    glm::mat4 bunnyToyModel = glm::mat4(1.0f);  // Identity matrix

    glm::mat4 mikuToyModel = glm::mat4(1.0f);  // Identity matrix

    glCullFace(GL_BACK);//Biranje lica koje ce se eliminisati (tek nakon sto ukljucimo Face Culling)

    glClearColor(0.2f, 0.8f, 0.6f, 1.0f);

    bool wasEnabled = false;

    while (!glfwWindowShouldClose(window))
    {
        double initFrameTime = glfwGetTime();

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, GL_TRUE);
        }

        //Testiranje dubine
        if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS)
        {
            glEnable(GL_DEPTH_TEST); //Ukljucivanje testiranja Z bafera
            wasEnabled = true;
        }
        if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS)
        {
            glDisable(GL_DEPTH_TEST);
            wasEnabled = false;
        }

        //Odstranjivanje lica (Prethodno smo podesili koje lice uklanjamo sa glCullFace)
        if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS)
        {
            glEnable(GL_CULL_FACE);
        }
        if (glfwGetKey(window, GLFW_KEY_4) == GLFW_PRESS)
        {
            glDisable(GL_CULL_FACE);
        }

        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
        {
            float delta = glm::radians(0.5f);
            totalRotation += delta;
            model = glm::rotate(model, glm::radians(0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
            bunnyToyModel = glm::rotate(bunnyToyModel, glm::radians(0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
            mikuToyModel = glm::rotate(mikuToyModel, glm::radians(0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        }
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
        {
            float delta = glm::radians(0.5f);
            totalRotation -= delta;
            model = glm::rotate(model, glm::radians(-0.5f), glm::vec3(0.0f, 1.0f, 0.0f)); //Rotiranje (Matrica transformacije, ugao rotacije u radijanima, osa rotacije)
            bunnyToyModel = glm::rotate(bunnyToyModel, glm::radians(-0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
            mikuToyModel = glm::rotate(mikuToyModel, glm::radians(-0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        }

        if (isMoveable && totalRotation <= glm::radians(45.0f) && totalRotation >= glm::radians(-45.0f)) {
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
                entireClawZ += -0.001f;
                if (entireClawZ + CLAW_Z_MIN <= Z_MIN_LIMIT) {
                    entireClawZ = Z_MIN_LIMIT - CLAW_Z_MIN;
                    if (isClawHoldingBunny) {
                        bunnyZ = Z_MIN_LIMIT - CLAW_Z_MIN;
                    }
                    if (isClawHoldingMiku) {
                        mikuZ = Z_MIN_LIMIT - CLAW_Z_MIN;
                    }
                }
                if (isClawHoldingBunny) {
                    bunnyZ += -0.001f;
                    if (bunnyZ + RABBIT_Z_MIN <= Z_MIN_LIMIT) {
                        bunnyZ = Z_MIN_LIMIT - RABBIT_Z_MIN;
                        entireClawZ = Z_MIN_LIMIT - RABBIT_Z_MIN;
                    }
                }
                if (isClawHoldingMiku) {
                    mikuZ += -0.001f;
                    if (mikuZ + MIKU_Z_MIN <= Z_MIN_LIMIT) {
                        mikuZ = Z_MIN_LIMIT - MIKU_Z_MIN;
                        entireClawZ = Z_MIN_LIMIT - MIKU_Z_MIN;
                    }
                }
            }
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
                entireClawZ += 0.001f;
                if (entireClawZ + CLAW_Z_MAX >= Z_MAX_LIMIT) {
                    entireClawZ = Z_MAX_LIMIT - CLAW_Z_MAX;
                    if (isClawHoldingBunny) {
                        bunnyZ = Z_MAX_LIMIT - CLAW_Z_MAX;
                    }
                    if (isClawHoldingMiku) {
                        mikuZ = Z_MAX_LIMIT - CLAW_Z_MAX;
                    }
                }
                if (isClawHoldingBunny) {
                    bunnyZ += 0.001f;
                    if (bunnyZ + RABBIT_Z_MAX >= Z_MAX_LIMIT) {
                        bunnyZ = Z_MAX_LIMIT - RABBIT_Z_MAX;
                        entireClawZ = Z_MAX_LIMIT - RABBIT_Z_MAX;
                    }
                }
                if (isClawHoldingMiku) {
                    mikuZ += 0.001f;
                    if (mikuZ + MIKU_Z_MAX >= Z_MAX_LIMIT) {
                        mikuZ = Z_MAX_LIMIT - MIKU_Z_MAX;
                        entireClawZ = Z_MAX_LIMIT - MIKU_Z_MAX;
                    }
                }
            }
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
                entireClawX += -0.001f;
                if (entireClawX + CLAW_X_MIN <= X_MIN_LIMIT) {
                    entireClawX = X_MIN_LIMIT - CLAW_X_MIN;
                    if (isClawHoldingBunny) {
                        bunnyX = X_MIN_LIMIT - CLAW_X_MIN;
                    }
                    if (isClawHoldingMiku) {
                        mikuX = X_MIN_LIMIT - CLAW_X_MIN;
                    }
                }
                if (isClawHoldingBunny) {
                    bunnyX += -0.001f;
                    if (bunnyX + RABBIT_X_MIN <= X_MIN_LIMIT) {
                        bunnyX = X_MIN_LIMIT - RABBIT_X_MIN;
                        entireClawX = X_MIN_LIMIT - RABBIT_X_MIN;
                    }
                }
                if (isClawHoldingMiku) {
                    mikuX += -0.001f;
                    if (mikuX + MIKU_X_MIN <= X_MIN_LIMIT) {
                        mikuX = X_MIN_LIMIT - MIKU_X_MIN;
                        entireClawX = X_MIN_LIMIT - MIKU_X_MIN;
                    }
                }
            }
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
                entireClawX += 0.001f;
                if (entireClawX + CLAW_X_MAX >= X_MAX_LIMIT) {
                    entireClawX = X_MAX_LIMIT - CLAW_X_MAX;
                    if (isClawHoldingBunny) {
                        bunnyX = X_MAX_LIMIT - CLAW_X_MAX;
                    }
                    if (isClawHoldingMiku) {
                        mikuX = X_MAX_LIMIT - CLAW_X_MAX;
                    }
                }
                if (isClawHoldingBunny) {
                    bunnyX += 0.001f;
                    if (bunnyX + RABBIT_X_MAX >= X_MAX_LIMIT) {
                        bunnyX = X_MAX_LIMIT - RABBIT_X_MAX;
                        entireClawX = X_MAX_LIMIT - RABBIT_X_MAX;
                    }
                }
                if (isClawHoldingMiku) {
                    mikuX += 0.001f;
                    if (mikuX + MIKU_X_MAX >= X_MAX_LIMIT) {
                        mikuX = X_MAX_LIMIT - MIKU_X_MAX;
                        entireClawX = X_MAX_LIMIT - MIKU_X_MAX;
                    }
                }
            }
        }

        if (isClawFalling) {
            entireClawY += -0.001f;
            if (entireClawY - 0.3f + CLAW_Y_MIN <= MIKU_Y_AVG + mikuY && entireClawX + CLAW_X_AVG <= mikuX + MIKU_X_MAX && entireClawX + CLAW_X_AVG >= mikuX + MIKU_X_MIN && entireClawZ + CLAW_Z_AVG <= mikuZ + MIKU_Z_MAX && entireClawZ + CLAW_Z_AVG >= mikuZ + MIKU_Z_MIN) {
                entireClawY = 0.3f - CLAW_Y_MIN + MIKU_Y_AVG + mikuY;
                isClawFalling = false;
                isClawRising = true;
                isClawHoldingMiku = true;
                isClawOpen = false;
            }

            if (entireClawY - 0.3f + CLAW_Y_MIN <= RABBIT_Y_AVG + bunnyY && entireClawX + CLAW_X_AVG <= bunnyX + RABBIT_X_MAX && entireClawX + CLAW_X_AVG >= bunnyX + RABBIT_X_MIN && entireClawZ + CLAW_Z_AVG <= bunnyZ + RABBIT_Z_MAX && entireClawZ + CLAW_Z_AVG >= bunnyZ + RABBIT_Z_MIN) {
                entireClawY = 0.3f - CLAW_Y_MIN + RABBIT_Y_AVG + bunnyY;
                isClawFalling = false;
                isClawRising = true;
                isClawHoldingBunny = true;
                isClawOpen = false;
            }

            if (entireClawY - 0.3f + CLAW_Y_MIN <= Y_FLOOR_LIMIT) {
                entireClawY = 0.3f - CLAW_Y_MIN + Y_FLOOR_LIMIT;
                isClawFalling = false;
                isClawRising = true;
            }
        }

        if (isClawRising) {
            entireClawY += 0.001f;
            if (entireClawY - 0.3f + CLAW_Y_MAX >= Y_MAX_LIMIT) {
                entireClawY = 0.3f - CLAW_Y_MAX + Y_MAX_LIMIT;
                isClawRising = false;
                isMoveable = true;
            }
            if (isClawHoldingBunny) {
                bunnyY += 0.001f;
            }
            if (isClawHoldingMiku) {
                mikuY += 0.001f;
            }
        }

        if (isBunnyFalling) {
            bunnySpeed += GRAVITY;
            bunnyY += bunnySpeed;

            if (bunnyX + RABBIT_X_MIN >= X_HOLE_MIN_LIMIT && bunnyX + RABBIT_X_MAX <= X_HOLE_MAX_LIMIT && bunnyZ + RABBIT_Z_MIN >= Z_HOLE_MIN_LIMIT && bunnyZ + RABBIT_Z_MAX <= Z_HOLE_MAX_LIMIT) {
                if (bunnyY + RABBIT_Y_MIN <= Y_HOLE_LIMIT) {
                    bunnyY = Y_HOLE_LIMIT - RABBIT_Y_MIN;
                    bunnySpeed = 0.0f;
                    isBunnyFalling = false;
                    isBunnyPrize = true;
                    prizeMode = true;
                    gameMode = false;
                    isClawOpen = false;
                }
            }
            else if (bunnyY + RABBIT_Y_MIN <= Y_FLOOR_LIMIT) {
                bunnyY = Y_FLOOR_LIMIT - RABBIT_Y_MIN;
                isMoveable = true;
                bunnySpeed = 0.0f;
                isBunnyFalling = false;
            }
        }

        if (isMikuFalling) {
            mikuSpeed += GRAVITY;
            mikuY += mikuSpeed;

            if (mikuX + MIKU_X_MIN >= X_HOLE_MIN_LIMIT && mikuX + MIKU_X_MAX <= X_HOLE_MAX_LIMIT && mikuZ + MIKU_Z_MIN >= Z_HOLE_MIN_LIMIT && mikuZ + MIKU_Z_MAX <= Z_HOLE_MAX_LIMIT) {
                if (mikuY + MIKU_Y_MIN <= Y_HOLE_LIMIT) {
                    mikuY = Y_HOLE_LIMIT - MIKU_Y_MIN;
                    mikuSpeed = 0.0f;
                    isMikuFalling = false;
                    isMikuPrize = true;
                    prizeMode = true;
                    gameMode = false;
                    isClawOpen = false;
                }
            }
            else if (mikuY + MIKU_Y_MIN <= Y_FLOOR_LIMIT) {
                mikuY = Y_FLOOR_LIMIT - MIKU_Y_MIN;
                isMoveable = true;
                mikuSpeed = 0.0f;
                isMikuFalling = false;
            }
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); //Osvjezavamo i Z bafer i bafer boje

        glUseProgram(phongShader);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

        view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

        projectionP = glm::perspective(glm::radians(fov), (float)screenWidth / (float)screenHeight, 0.1f, 100.0f);
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionP));

        //glUniform1i(glGetUniformLocation(phongShader, "useTex"), useTex);
        //glUniform1i(glGetUniformLocation(unifiedShader, "transparent"), transparent);

        phongTextureShader.use();
        phongTextureShader.setMat4("uV", view);

        if (isBunnyPresent) {
            bunnyToyModel = model;
            bunnyToyModel = glm::translate(bunnyToyModel, glm::vec3(bunnyX, bunnyY, bunnyZ));
            bunnyToyModel = glm::scale(bunnyToyModel, glm::vec3(0.0001f));
            phongTextureShader.setMat4("uM", bunnyToyModel);
            bunnyToy.Draw(phongTextureShader, bunnyToyModel);
        }

        if (isMikuPresent) {
            mikuToyModel = model;
            mikuToyModel = glm::translate(mikuToyModel, glm::vec3(mikuX, mikuY, mikuZ));
            mikuToyModel = glm::scale(mikuToyModel, glm::vec3(0.003f));
            phongTextureShader.setMat4("uM", mikuToyModel);
            mikuToy.Draw(phongTextureShader, mikuToyModel);
        }
        
        view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

        projectionP = glm::perspective(glm::radians(fov), (float)screenWidth / (float)screenHeight, 0.1f, 100.0f);
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionP));

        glUseProgram(phongShader);
        clawModel = model;
        clawModel = glm::translate(clawModel, glm::vec3(entireClawX, entireClawY - 0.3f, entireClawZ));
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(clawModel));

        glBindVertexArray(VAOrope);
        for (int i = 0; i < 5; ++i) {
            glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
        }

        

        if (entireClawY < 0.3f) {
            glm::mat4 rope2Model = model;
            rope2Model = glm::translate(rope2Model, glm::vec3(entireClawX, entireClawY - 0.25f, entireClawZ));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(rope2Model));
            glBindVertexArray(VAOrope2);
            for (int i = 0; i < 5; ++i) {
                glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            }
        }

        if (entireClawY < 0.25f) {
            glm::mat4 rope3Model = model;
            rope3Model = glm::translate(rope3Model, glm::vec3(entireClawX, entireClawY - 0.20f, entireClawZ));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(rope3Model));
            glBindVertexArray(VAOrope3);
            for (int i = 0; i < 5; ++i) {
                glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            }
        }

        if (entireClawY < 0.20f) {
            glm::mat4 rope4Model = model;
            rope4Model = glm::translate(rope4Model, glm::vec3(entireClawX, entireClawY - 0.15f, entireClawZ));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(rope4Model));
            glBindVertexArray(VAOrope4);
            for (int i = 0; i < 5; ++i) {
                glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            }
        }

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(clawModel));
        if (isClawOpen) {
            glBindVertexArray(VAOopenedClaw);
            for (int i = 0; i < 22; ++i) {
                glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            }
        }
        else {
            glBindVertexArray(VAOclosedClaw);
            for (int i = 0; i < 22; ++i) {
                glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            }
        }
        
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(VAO);
        glActiveTexture(GL_TEXTURE0);
        for (int i = 0; i < 37; ++i) {
            //glBindTexture(GL_TEXTURE_2D, dice[i]);
            glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
        }
        drawSphereAt(-0.075f, 0.04f, 0.1185f, 0.005f, vector_black, phongShader, modelLoc, model, objectColorLoc);

        // Determine current color
        glm::vec3 currentColor = vector_white;  // default

        if (gameMode) {
            currentColor = vector_blue;
        }
        else if (prizeMode) {
            double t = glfwGetTime();
            bool showRed = fmod(t, 1.0) < 0.5;
            currentColor = showRed ? vector_red : vector_green;
        }

        // ─── Set the extra point light (index 0 in the array) ─────────────
        glUseProgram(phongShader);

        // Always enable at least 1 point light (your lamp)
        glUniform1i(numPointLightsLoc, 1);  // number of active extra lights

        // Set values for uPointLights[0]
        glUniform3fv(pointLightsPosLoc, 1, glm::value_ptr(lampPos));

        // Light color = lamp color (strong diffuse/specular)
        glUniform3fv(pointLightsKDLoc, 1, glm::value_ptr(currentColor * 1.5f));  // boost intensity if needed
        glUniform3fv(pointLightsKSLoc, 1, glm::value_ptr(currentColor * 1.2f));

        // Small ambient from this light (optional – prevents pure black in shadows)
        glUniform3fv(pointLightsKALoc, 1, glm::value_ptr(currentColor * 0.08f));

        // If prizeMode off or gameMode off → make it white/neutral or disable
        // (set intensity very low or set uNumPointLights = 0)

        // ─── Draw the sphere itself ───────────────────────────────────────
        drawSphereAt(lampPos.x - 0.01f, lampPos.y - 0.01f, lampPos.z - 0.01f,
            lampRadius,
            currentColor,                // visual color matches light
            phongShader, modelLoc, model, objectColorLoc);
        glUniform3f(objectColorLoc, 1.0f, 1.0f, 1.0f);

        /*{
            int w, h;
            glfwGetFramebufferSize(window, &w, &h);   // or use your screenWidth/Height
            glDisable(GL_DEPTH_TEST);           // important — overlay on top

            // Simple colored shader — you can reuse phong but easier with minimal one
            // If you don't have a 2D shader yet, use this quick passthrough:
            glUseProgram(phongShader);          // or create a separate simple shader

            // Ortho matrix: (0,0) = bottom-left, width/height = pixels
            

            glm::mat4 ortho = glm::ortho(0.0f, (float)w, 0.0f, (float)h, -1.0f, 1.0f);

            // Important: override projection & view (no camera rotation for HUD)
            glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(ortho));
            glm::mat4 identity = glm::mat4(1.0f);
            glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(identity));

            glm::vec3 oldColor;
            glGetUniformfv(phongShader, objectColorLoc, glm::value_ptr(oldColor));

            // Now set black for HUD
            glUniform3f(objectColorLoc, 0.0f, 0.0f, 0.0f);

            // ... rest of your HUD code (ortho, identity view, translate+scale, draw) ...

            // Restore the color the 3D objects were using
            glUniform3f(objectColorLoc, oldColor.r, oldColor.g, oldColor.b);

            // Position & size in pixels (upper right)
            float rectWidth = 520.0f;
            float rectHeight = 140.0f;
            float margin = 20.0f;

            glm::mat4 hudModel = glm::mat4(1.0f);
            hudModel = glm::translate(hudModel, glm::vec3(w - rectWidth - margin, h - rectHeight - margin, 0.0f));
            hudModel = glm::scale(hudModel, glm::vec3(rectWidth, rectHeight, 1.0f));

            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(hudModel));

            glBindVertexArray(hudVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glBindVertexArray(0);

            // Restore 3D state for next frame (optional but good practice)
            if (wasEnabled)
            glEnable(GL_DEPTH_TEST);
        }*/

        drawName(hudTexture, 0.8f, 0.9f, 0.2f, 0.075f);

        if (wasEnabled) {
            glEnable(GL_DEPTH_TEST);
        }
        
        while (glfwGetTime() - initFrameTime < 1 / 75.0) {}
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}