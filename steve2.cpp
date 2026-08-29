#include <GL/glut.h>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <iostream>
#include <ctime>
#include <cfloat>

#ifdef _WIN32
#include <windows.h>
#endif

struct Vec3;
struct Ray;
struct SelectedBlock;
struct Translation;

extern Translation currentTranslation;

bool screenToRay(int mouseX, int mouseY, Vec3& rayOrigin, Vec3& rayDirection);
float getTerrainHeight(float x, float z);
bool castRay(Ray ray, int maxDistance, int* hitX, int* hitY, int* hitZ);
void keyboard(unsigned char key, int x, int y);
void keyboardUp(unsigned char key, int x, int y);
void translatePoint3D(float& x, float& y, float& z, float tx, float ty, float tz);
void applyTranslation(float tx, float ty, float tz);
void resetTranslation();

const int WIN_W = 1024;
const int WIN_H = 720;

const int WORLD_HALF = 16;
const float BLOCK = 1.0f;
const float WALL_X = WORLD_HALF * BLOCK + 0.5f;
const int MAX_HEIGHT = 12;

int heightmap[2*WORLD_HALF + 1][2*WORLD_HALF + 1];

struct Color {
    float r, g, b;
    bool operator==(const Color& other) const {
        return fabs(r - other.r) < 1e-6 &&
               fabs(g - other.g) < 1e-6 &&
               fabs(b - other.b) < 1e-6;
    }
};

struct Vec3 {
    float x, y, z;
};

struct Translation {
    float tx = 0.0f;
    float ty = 0.0f;
    float tz = 0.0f;
    bool active = false;
} currentTranslation;

struct Matrix3x3 {
    float m[3][3];
    
    Matrix3x3() {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                m[i][j] = (i == j) ? 1.0f : 0.0f;
            }
        }
    }
    
    Matrix3x3(float m00, float m01, float m02,
              float m10, float m11, float m12,
              float m20, float m21, float m22) {
        m[0][0] = m00; m[0][1] = m01; m[0][2] = m02;
        m[1][0] = m10; m[1][1] = m11; m[1][2] = m12;
        m[2][0] = m20; m[2][1] = m21; m[2][2] = m22;
    }
};

struct PlayerTransform {
    Matrix3x3 transformMatrix;
    Vec3 originalPosition;
    Vec3 transformedPosition;
    bool transformEnabled = false;
    
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float scaleZ = 1.0f;
    float rotationX = 0.0f;
    float rotationY = 0.0f;
    float rotationZ = 0.0f;
    float translateX = 0.0f;
    float translateY = 0.0f;
    float translateZ = 0.0f;
} playerTransform;

void translatePoint3D(float& x, float& y, float& z, float tx, float ty, float tz) {
    x += tx;
    y += ty;
    z += tz;
}

void applyTranslation(float tx, float ty, float tz) {
    currentTranslation.tx = tx;
    currentTranslation.ty = ty;
    currentTranslation.tz = tz;
    currentTranslation.active = true;
}

void resetTranslation() {
    currentTranslation.tx = 0.0f;
    currentTranslation.ty = 0.0f;
    currentTranslation.tz = 0.0f;
    currentTranslation.active = false;
}

void putPixel3D(Vec3 v){
    glBegin(GL_POINTS);
    glVertex3f(v.x, v.y, v.z);
    glEnd();
}

struct Ray {
    Vec3 origin;
    Vec3 direction;
};

struct SelectedBlock {
    bool active = false;
    int blockX = 0;
    int blockY = 0;
    int blockZ = 0;
    Vec3 worldPos;
};

SelectedBlock selectedBlock;

Color colormap[2*WORLD_HALF+1][2*WORLD_HALF+1][MAX_HEIGHT];

struct Player {
    float x = 0.0f;
    float z = 0.0f;
    float y = 0.0f;
    float yVelocity = 0.0f;
    bool isJumping = false;
    float jumpHeight = 2.0f;
} player;

const float GRAVITY = 0.015f;
const float JUMP_VELOCITY = 0.25f;
const float JUMP_COOLDOWN = 0.3f;
float jumpCooldownTimer = 0.0f;
bool jumpKeyPressed = false;

unsigned int lastFrameTime = 0;
float deltaTime = 0.0f;

float camDistance = 12.0f;
float camAngle = 0.0f;
float camHeight = 6.0f;
float camPitch = 0.0f;
int lastMouseX = WIN_W/2;
int lastMouseY = WIN_H/2;
bool firstMouse = true;

const float MOVE_SPEED = 0.5f;
const float TURN_SPEED = 0.08f;
const float MOUSE_SENSITIVITY = 0.0005f;

float clampf(float v, float a, float b) {
    return (v < a) ? a : (v > b) ? b : v;
}

Matrix3x3 multiplyMatrices3x3(Matrix3x3 A, Matrix3x3 B) {
    Matrix3x3 result;
    
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            result.m[i][j] = 0.0f;
            for (int k = 0; k < 3; k++) {
                result.m[i][j] += A.m[i][k] * B.m[k][j];
            }
        }
    }
    
    return result;
}

Vec3 applyMatrix3x3(Vec3 point, Matrix3x3 matrix) {
    Vec3 result;
    result.x = matrix.m[0][0] * point.x + matrix.m[0][1] * point.y + matrix.m[0][2] * point.z;
    result.y = matrix.m[1][0] * point.x + matrix.m[1][1] * point.y + matrix.m[1][2] * point.z;
    result.z = matrix.m[2][0] * point.x + matrix.m[2][1] * point.y + matrix.m[2][2] * point.z;
    return result;
}

float calculateSine3D(float angleRadians) {
    float pi = 3.14159265f;
    while (angleRadians > pi) angleRadians -= 2 * pi;
    while (angleRadians < -pi) angleRadians += 2 * pi;
    
    float result = angleRadians;
    float term = angleRadians;
    
    for (int n = 1; n <= 4; n++) {
        term = term * (-angleRadians * angleRadians) / ((2 * n) * (2 * n + 1));
        result += term;
    }
    
    return result;
}

float calculateCosine3D(float angleRadians) {
    float pi = 3.14159265f;
    while (angleRadians > pi) angleRadians -= 2 * pi;
    while (angleRadians < -pi) angleRadians += 2 * pi;
    
    float result = 1.0f;
    float term = 1.0f;
    
    for (int n = 1; n <= 4; n++) {
        term = term * (-angleRadians * angleRadians) / ((2 * n - 1) * (2 * n));
        result += term;
    }
    
    return result;
}

Matrix3x3 createScalingMatrix3D(float sx, float sy, float sz) {
    return Matrix3x3(
        sx,   0.0f, 0.0f,
        0.0f, sy,   0.0f,
        0.0f, 0.0f, sz
    );
}

Matrix3x3 createRotationMatrixX(float angleDegrees) {
    float pi = 3.14159265f;
    float angleRadians = angleDegrees * pi / 180.0f;
    
    float cosTheta = calculateCosine3D(angleRadians);
    float sinTheta = calculateSine3D(angleRadians);
    
    return Matrix3x3(
        1.0f, 0.0f,      0.0f,
        0.0f, cosTheta, -sinTheta,
        0.0f, sinTheta,  cosTheta
    );
}

Matrix3x3 createRotationMatrixY(float angleDegrees) {
    float pi = 3.14159265f;
    float angleRadians = angleDegrees * pi / 180.0f;
    
    float cosTheta = calculateCosine3D(angleRadians);
    float sinTheta = calculateSine3D(angleRadians);
    
    return Matrix3x3(
        cosTheta,  0.0f, sinTheta,
        0.0f,      1.0f, 0.0f,
        -sinTheta, 0.0f, cosTheta
    );
}

Matrix3x3 createRotationMatrixZ(float angleDegrees) {
    float pi = 3.14159265f;
    float angleRadians = angleDegrees * pi / 180.0f;
    
    float cosTheta = calculateCosine3D(angleRadians);
    float sinTheta = calculateSine3D(angleRadians);
    
    return Matrix3x3(
        cosTheta, -sinTheta, 0.0f,
        sinTheta,  cosTheta, 0.0f,
        0.0f,      0.0f,     1.0f
    );
}

void updatePlayerTransformMatrix() {
    Matrix3x3 scaleMatrix = createScalingMatrix3D(playerTransform.scaleX, playerTransform.scaleY, playerTransform.scaleZ);
    Matrix3x3 rotateX = createRotationMatrixX(playerTransform.rotationX);
    Matrix3x3 rotateY = createRotationMatrixY(playerTransform.rotationY);
    Matrix3x3 rotateZ = createRotationMatrixZ(playerTransform.rotationZ);
    
    Matrix3x3 rotateXY = multiplyMatrices3x3(rotateY, rotateX);
    Matrix3x3 rotateXYZ = multiplyMatrices3x3(rotateZ, rotateXY);
    
    playerTransform.transformMatrix = multiplyMatrices3x3(rotateXYZ, scaleMatrix);
}

void applyPlayerTransformation() {
    playerTransform.originalPosition.x = player.x;
    playerTransform.originalPosition.y = player.y;
    playerTransform.originalPosition.z = player.z;
    
    if (!playerTransform.transformEnabled) {
        playerTransform.transformedPosition.x = player.x;
        playerTransform.transformedPosition.y = player.y;
        playerTransform.transformedPosition.z = player.z;
        return;
    }
    
    Vec3 rotatedScaled = applyMatrix3x3(playerTransform.originalPosition, playerTransform.transformMatrix);
    
    playerTransform.transformedPosition.x = rotatedScaled.x + playerTransform.translateX;
    playerTransform.transformedPosition.y = rotatedScaled.y + playerTransform.translateY;
    playerTransform.transformedPosition.z = rotatedScaled.z + playerTransform.translateZ;
}

void printPlayerTransformInfo() {
    std::cout << "\n=== PLAYER TRANSFORMATION STATUS ===" << std::endl;
    std::cout << "Transform Enabled: " << (playerTransform.transformEnabled ? "YES" : "NO") << std::endl;
    std::cout << "Original Position: (" << player.x << ", " << player.y << ", " << player.z << ")" << std::endl;
    
    if (playerTransform.transformEnabled) {
        std::cout << "Transformed Position: (" 
                  << playerTransform.transformedPosition.x << ", "
                  << playerTransform.transformedPosition.y << ", "
                  << playerTransform.transformedPosition.z << ")" << std::endl;
        
        std::cout << "\nTransformation Parameters:" << std::endl;
        std::cout << "Scale: (" << playerTransform.scaleX << ", " 
                  << playerTransform.scaleY << ", " << playerTransform.scaleZ << ")" << std::endl;
        std::cout << "Rotation (degrees): X=" << playerTransform.rotationX 
                  << ", Y=" << playerTransform.rotationY 
                  << ", Z=" << playerTransform.rotationZ << std::endl;
        std::cout << "Translation: (" << playerTransform.translateX << ", " 
                  << playerTransform.translateY << ", " 
                  << playerTransform.translateZ << ")" << std::endl;
        
        std::cout << "\nTransformation Matrix:" << std::endl;
        for (int i = 0; i < 3; i++) {
            std::cout << "[";
            for (int j = 0; j < 3; j++) {
                std::cout << playerTransform.transformMatrix.m[i][j];
                if (j < 2) std::cout << ", ";
            }
            std::cout << "]" << std::endl;
        }
    }
    std::cout << "====================================\n" << std::endl;
}

void drawLine_DDA(float x1, float y1, float z1, float x2, float y2, float z2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    float dz = z2 - z1;
    float distance = sqrt(dx*dx + dy*dy + dz*dz);
    float steps = distance * 10.0f;
   
    float x_inc = dx / steps;
    float y_inc = dy / steps;
    float z_inc = dz / steps;
   
    float x = x1, y = y1, z = z1;
    for (int i = 0; i <= steps; i++) {
        Vec3 point = {x, y, z};
        putPixel3D(point);
        x += x_inc;
        y += y_inc;
        z += z_inc;
    }
}

void generateHeightmap() {
    srand(12345);
   
    for (int i = -WORLD_HALF; i <= WORLD_HALF; ++i) {
        for (int j = -WORLD_HALF; j <= WORLD_HALF; ++j) {
            float dx = float(i) / WORLD_HALF;
            float dz = float(j) / WORLD_HALF;
            float h = 3.0f + 2.0f * sin(dx * 3.0f) * cos(dz * 3.0f);
            float distFromCenter = sqrt(dx*dx + dz*dz);
            h -= distFromCenter * 1.5f;
            h = clampf(h, 1.0f, 7.0f);
            float smallNoise = (rand() % 100) / 100.0f * 0.5f;
            heightmap[i+WORLD_HALF][j+WORLD_HALF] = int(h + smallNoise);
        }
    }

    int tempHeightmap[2*WORLD_HALF + 1][2*WORLD_HALF + 1];
    for (int i = -WORLD_HALF; i <= WORLD_HALF; ++i)
        for (int j = -WORLD_HALF; j <= WORLD_HALF; ++j)
            tempHeightmap[i+WORLD_HALF][j+WORLD_HALF] = heightmap[i+WORLD_HALF][j+WORLD_HALF];
   
    for (int i = -WORLD_HALF + 1; i < WORLD_HALF; ++i) {
        for (int j = -WORLD_HALF + 1; j < WORLD_HALF; ++j) {
            int sum = 0, count = 0;
            for (int ni = -1; ni <= 1; ni++) {
                for (int nj = -1; nj <= 1; nj++) {
                    int idx = i + ni + WORLD_HALF;
                    int jdx = j + nj + WORLD_HALF;
                    if (idx >= 0 && idx < 2*WORLD_HALF+1 && jdx >= 0 && jdx < 2*WORLD_HALF+1) {
                        sum += tempHeightmap[idx][jdx];
                        count++;
                    }
                }
            }
            if (count > 0) heightmap[i+WORLD_HALF][j+WORLD_HALF] = sum / count;
        }
    }
   
    for (int i = -WORLD_HALF; i <= WORLD_HALF; ++i) {
        for (int j = -WORLD_HALF; j <= WORLD_HALF; ++j) {
            int stackHeight = heightmap[i+WORLD_HALF][j+WORLD_HALF];
            for (int y = 0; y < MAX_HEIGHT; y++) {
                if (y < stackHeight-1) {
                    colormap[i+WORLD_HALF][j+WORLD_HALF][y] = {0.45f,0.33f,0.22f};
                } else if (y == stackHeight-1) {
                    colormap[i+WORLD_HALF][j+WORLD_HALF][y] = {0.18f,0.60f,0.15f};
                } else {
                    colormap[i+WORLD_HALF][j+WORLD_HALF][y] = {0.0f,0.0f,0.0f};
                }
            }
        }
    }
}

void dfsVoxel(int x, int y, int z, Color oldColor, Color newColor) {
    if (x < 0 || x >= 2*WORLD_HALF+1 ||
        z < 0 || z >= 2*WORLD_HALF+1 ||
        y < 0 || y >= MAX_HEIGHT) return;

    if (!(colormap[x][z][y] == oldColor)) return;

    colormap[x][z][y] = newColor;

    dfsVoxel(x+1, y, z, oldColor, newColor);
    dfsVoxel(x-1, y, z, oldColor, newColor);
    dfsVoxel(x, y+1, z, oldColor, newColor);
    dfsVoxel(x, y-1, z, oldColor, newColor);
    dfsVoxel(x, y, z+1, oldColor, newColor);
    dfsVoxel(x, y, z-1, oldColor, newColor);
}

void floodFillVoxel(int startX, int startY, int startZ, Color newColor) {
    Color oldColor = colormap[startX][startZ][startY];
    if (oldColor == newColor) return;
    dfsVoxel(startX, startY, startZ, oldColor, newColor);
}

void drawCube(float x, float y, float z, Color c, float scale = 1.0f) {
    float s = (BLOCK * 0.5f) * scale;
    float cx = x, cy = y, cz = z;
    
    if (currentTranslation.active) {
        translatePoint3D(cx, cy, cz, currentTranslation.tx, currentTranslation.ty, currentTranslation.tz);
    }

    glColor3f(c.r, c.g, c.b);

    glBegin(GL_QUADS);
      glVertex3f(cx - s, cy - s, cz + s);
      glVertex3f(cx + s, cy - s, cz + s);
      glVertex3f(cx + s, cy + s, cz + s);
      glVertex3f(cx - s, cy + s, cz + s);
    glEnd();

    glBegin(GL_QUADS);
      glVertex3f(cx + s, cy - s, cz - s);
      glVertex3f(cx - s, cy - s, cz - s);
      glVertex3f(cx - s, cy + s, cz - s);
      glVertex3f(cx + s, cy + s, cz - s);
    glEnd();

    glBegin(GL_QUADS);
      glVertex3f(cx - s, cy - s, cz - s);
      glVertex3f(cx - s, cy - s, cz + s);
      glVertex3f(cx - s, cy + s, cz + s);
      glVertex3f(cx - s, cy + s, cz - s);
    glEnd();

    glBegin(GL_QUADS);
      glVertex3f(cx + s, cy - s, cz + s);
      glVertex3f(cx + s, cy - s, cz - s);
      glVertex3f(cx + s, cy + s, cz - s);
      glVertex3f(cx + s, cy + s, cz + s);
    glEnd();

    glBegin(GL_QUADS);
      glVertex3f(cx - s, cy + s, cz + s);
      glVertex3f(cx + s, cy + s, cz + s);
      glVertex3f(cx + s, cy + s,p cz - s);
      glVertex3f(cx - s, cy + s, cz - s);
    glEnd();

    glBegin(GL_QUADS);
      glVertex3f(cx - s, cy - s, cz - s);
      glVertex3f(cx + s, cy - s, cz - s);
      glVertex3f(cx + s, cy - s, cz + s);
      glVertex3f(cx - s, cy - s, cz + s);
    glEnd();

    glColor3f(0.0f, 0.0f, 0.0f);
    glPointSize(2.0f);
    drawLine_DDA(cx - s, cy + s, cz - s, cx + s, cy + s, cz - s);
    drawLine_DDA(cx + s, cy + s, cz - s, cx + s, cy + s, cz + s);
    drawLine_DDA(cx + s, cy + s, cz + s, cx - s, cy + s, cz + s);
    drawLine_DDA(cx - s, cy + s, cz + s, cx - s, cy + s, cz - s);

    drawLine_DDA(cx - s, cy - s, cz - s, cx + s, cy - s, cz - s);
    drawLine_DDA(cx + s, cy - s, cz - s, cx + s, cy - s, cz + s);
    drawLine_DDA(cx + s, cy - s, cz + s, cx - s, cy - s, cz + s);
    drawLine_DDA(cx - s, cy - s, cz + s, cx - s, cy - s, cz - s);

    drawLine_DDA(cx - s, cy - s, cz - s, cx - s, cy + s, cz - s);
    drawLine_DDA(cx + s, cy - s, cz - s, cx + s, cy + s, cz - s);
    drawLine_DDA(cx + s, cy - s, cz + s, cx + s, cy + s, cz + s);
    drawLine_DDA(cx - s, cy - s, cz + s, cx - s, cy + s, cz + s);
}

void drawTerrain() {
    for (int ix = -WORLD_HALF; ix <= WORLD_HALF; ++ix) {
        for (int iz = -WORLD_HALF; iz <= WORLD_HALF; ++iz) {
            int h = heightmap[ix + WORLD_HALF][iz + WORLD_HALF];
            for (int y = 0; y < h; ++y) {
                Color c = colormap[ix+WORLD_HALF][iz+WORLD_HALF][y];
                if (!(c.r==0 && c.g==0 && c.b==0)) {
                    float wy = (y + 0.5f) * BLOCK;
                    float wx = float(ix) * BLOCK;
                    float wz = float(iz) * BLOCK;
                    drawCube(wx, wy, wz, c);
                }
            }
        }
    }
}

float getTerrainHeight(float x, float z) {
    int ix = int(x / BLOCK) + WORLD_HALF;
    int iz = int(z / BLOCK) + WORLD_HALF;
    ix = clampf(ix, 0, 2*WORLD_HALF);
    iz = clampf(iz, 0, 2*WORLD_HALF);
    return heightmap[ix][iz] * BLOCK;
}

void drawPlayer() {
    float wx = player.x;
    float wz = player.z;
    float terrainHeight = getTerrainHeight(player.x, player.z);
    float wy = terrainHeight + player.y + BLOCK*0.5f;
   
    float legAngle = 0.0f;
    if (player.isJumping) {
        if (player.yVelocity > 0) {
            legAngle = 15.0f;
        } else {
            legAngle = 30.0f;
        }
    }
   
    applyTranslation(wx, wy, wz);
    
    Color body = {0.2f, 0.4f, 0.8f};
    drawCube(0, 0, 0, body, 0.9f);
   
    Color head = {1.0f, 0.8f, 0.6f};
    drawCube(0, BLOCK*0.9f, 0, head, 0.7f);
   
    resetTranslation();
}

void generateTrees(int count = 20) {
    for (int t = 0; t < count; t++) {
        int ix = rand() % (2*WORLD_HALF+1);
        int iz = rand() % (2*WORLD_HALF+1);

        int h = heightmap[ix][iz];
        if (h <= 0 || h >= MAX_HEIGHT-6) continue;

        int trunkHeight = 3 + rand()%3;

        for (int y = h; y < h + trunkHeight && y < MAX_HEIGHT; y++) {
            colormap[ix][iz][y] = {0.55f, 0.27f, 0.07f};
            heightmap[ix][iz] = y+1;
        }

        int leafBase = h + trunkHeight;
        for (int dx = -2; dx <= 2; dx++) {
            for (int dz = -2; dz <= 2; dz++) {
                for (int dy = 0; dy <= 2; dy++) {
                    if (abs(dx) + abs(dz) + dy <= 3) {
                        int x = ix + dx, z = iz + dz, y = leafBase + dy;
                        if (x >= 0 && x <= 2*WORLD_HALF &&
                            z >= 0 && z <= 2*WORLD_HALF &&
                            y < MAX_HEIGHT) {
                            colormap[x][z][y] = {0.0f, 0.6f, 0.0f};
                            if (y >= heightmap[x][z]) heightmap[x][z] = y+1;
                        }
                    }
                }
            }
        }
    }
}

void initGL() {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_FLAT);
    glClearColor(0.53f, 0.81f, 0.92f, 1.0f);
}

struct {
    bool active = false;
    Vec3 origin;
    Vec3 target;
} debugRay;

void drawDebugRay() {
    if (!debugRay.active) return;
    
    glLineWidth(3.0f);
    glColor3f(1.0f, 0.0f, 0.0f);
    
    glBegin(GL_LINES);
    glVertex3f(debugRay.origin.x, debugRay.origin.y, debugRay.origin.z);
    glVertex3f(debugRay.target.x, debugRay.target.y, debugRay.target.z);
    glEnd();
    
    glLineWidth(1.0f);
}

void drawBlockSelection() {
    if (!selectedBlock.active) return;
    
    float wx = float(selectedBlock.blockX - WORLD_HALF) * BLOCK;
    float wy = (selectedBlock.blockY + 0.5f) * BLOCK;
    float wz = float(selectedBlock.blockZ - WORLD_HALF) * BLOCK;
    
    float s = BLOCK * 0.5f + 0.01f;
    
    glDisable(GL_DEPTH_TEST);
    glLineWidth(2.0f);
    glColor3f(1.0f, 1.0f, 1.0f);
    
    drawLine_DDA(wx - s, wy + s, wz - s, wx + s, wy + s, wz - s);
    drawLine_DDA(wx + s, wy + s, wz - s, wx + s, wy + s, wz + s);
    drawLine_DDA(wx + s, wy + s, wz + s, wx - s, wy + s, wz + s);
    drawLine_DDA(wx - s, wy + s, wz + s, wx - s, wy + s, wz - s);
    
    drawLine_DDA(wx - s, wy - s, wz - s, wx + s, wy - s, wz - s);
    drawLine_DDA(wx + s, wy - s, wz - s, wx + s, wy - s, wz + s);
    drawLine_DDA(wx + s, wy - s, wz + s, wx - s, wy - s, wz + s);
    drawLine_DDA(wx - s, wy - s, wz + s, wx - s, wy - s, wz - s);
    
    drawLine_DDA(wx - s, wy - s, wz - s, wx - s, wy + s, wz - s);
    drawLine_DDA(wx + s, wy - s, wz - s, wx + s, wy + s, wz - s);
    drawLine_DDA(wx + s, wy - s, wz + s, wx + s, wy + s, wz + s);
    drawLine_DDA(wx - s, wy - s, wz + s, wx - s, wy + s, wz + s);
    
    glEnable(GL_DEPTH_TEST);
    glLineWidth(1.0f);
}

void updatePlayerJump() {
    float terrainHeight = getTerrainHeight(player.x, player.z);
    
    if (jumpCooldownTimer > 0) {
        jumpCooldownTimer -= deltaTime;
    }
    
    if (player.isJumping || player.y > 0.0f) {
        player.yVelocity -= GRAVITY * deltaTime * 60.0f;
        
        if (player.yVelocity < -0.5f) {
            player.yVelocity = -0.5f;
        }
        
        float previousY = player.y;
        
        player.y += player.yVelocity * deltaTime * 60.0f;
        
        if (player.y <= 0.0f && player.yVelocity < 0) {
            player.y = 0.0f;
            player.yVelocity = 0.0f;
            player.isJumping = false;
            
            glutPostRedisplay();
        }
        
        if (player.y > player.jumpHeight) {
            player.y = player.jumpHeight;
            if (player.yVelocity > 0) {
                player.yVelocity = 0.0f;
            }
        }
    }
}

void display() {
    unsigned int currentTime = glutGet(GLUT_ELAPSED_TIME);
    if (lastFrameTime == 0) {
        lastFrameTime = currentTime;
    }
    
    deltaTime = (currentTime - lastFrameTime) / 1000.0f;
    if (deltaTime > 0.1f) deltaTime = 0.1f;
    lastFrameTime = currentTime;
    
    updatePlayerJump();
    applyPlayerTransformation();
    
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (double)WIN_W / WIN_H, 0.1, 200.0);

    float terrainHeight = getTerrainHeight(player.x, player.z);
    float playerHeight = terrainHeight + player.y + BLOCK*0.5f;
   
    float camX = player.x + camDistance * sinf(camAngle) * cosf(camPitch);
    float camZ = player.z + camDistance * cosf(camAngle) * cosf(camPitch);
    float camYpos = playerHeight + camHeight + camDistance * sinf(camPitch);
   
    float lookX = player.x + sinf(camAngle) * cosf(camPitch);
    float lookZ = player.z + cosf(camAngle) * cosf(camPitch);
    float lookY = playerHeight + BLOCK*0.5f + sinf(camPitch);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(camX, camYpos, camZ,
              lookX, lookY, lookZ,
              0.0f, 1.0f, 0.0f);

    drawTerrain();
    drawPlayer();
    
    if (selectedBlock.active) {
        drawBlockSelection();
    }

    glutSwapBuffers();
}

void reshape(int w, int h) {
    glViewport(0, 0, w, h);
}

void clampPlayerInsideWalls() {
    float margin = 0.9f * BLOCK;
    player.x = clampf(player.x, -WORLD_HALF * BLOCK + margin, WORLD_HALF * BLOCK - margin);
    player.z = clampf(player.z, -WORLD_HALF * BLOCK + margin, WORLD_HALF * BLOCK - margin);
}

bool cursorVisible = true;
bool enableMouseWarp = false;

bool castRay(Ray ray, int maxDistance, int* hitX, int* hitY, int* hitZ) {
    float x = ray.origin.x;
    float y = ray.origin.y;
    float z = ray.origin.z;
    
    float dx = ray.direction.x;
    float dy = ray.direction.y;
    float dz = ray.direction.z;
    
    float len = sqrt(dx*dx + dy*dy + dz*dz);
    if (len < 0.0001f) return false;
    
    dx /= len;
    dy /= len;
    dz /= len;
    
    int voxelX = int(floorf(x / BLOCK)) + WORLD_HALF;
    int voxelY = int(floorf(y / BLOCK));
    int voxelZ = int(floorf(z / BLOCK)) + WORLD_HALF;
    
    int stepX = (dx > 0) ? 1 : -1;
    int stepY = (dy > 0) ? 1 : -1;
    int stepZ = (dz > 0) ? 1 : -1;
    
    float deltaX = (fabs(dx) < 0.0001f) ? FLT_MAX : fabs(BLOCK / dx);
    float deltaY = (fabs(dy) < 0.0001f) ? FLT_MAX : fabs(BLOCK / dy);
    float deltaZ = (fabs(dz) < 0.0001f) ? FLT_MAX : fabs(BLOCK / dz);
    
    float nextX = (dx > 0) ? 
        ((voxelX + 1 - WORLD_HALF) * BLOCK - x) / dx : 
        (x - (voxelX - WORLD_HALF) * BLOCK) / -dx;
    
    float nextY = (dy > 0) ? 
        ((voxelY + 1) * BLOCK - y) / dy : 
        (y - voxelY * BLOCK) / -dy;
    
    float nextZ = (dz > 0) ? 
        ((voxelZ + 1 - WORLD_HALF) * BLOCK - z) / dz : 
        (z - (voxelZ - WORLD_HALF) * BLOCK) / -dz;
    
    float totalDistance = 0.0f;
    
    int playerVoxelX = int(player.x / BLOCK) + WORLD_HALF;
    int playerVoxelZ = int(player.z / BLOCK) + WORLD_HALF;
    float terrainHeight = getTerrainHeight(player.x, player.z);
    int playerVoxelY = int((terrainHeight + BLOCK) / BLOCK);
    
    float playerDist = sqrt(dx*dx + dy*dy + dz*dz) * 0.5f;
    x += dx * playerDist;
    y += dy * playerDist;
    z += dz * playerDist;
    
    while (totalDistance < maxDistance) {
        if (nextX < nextY && nextX < nextZ) {
            totalDistance = nextX;
            nextX += deltaX;
            voxelX += stepX;
        } else if (nextY < nextZ) {
            totalDistance = nextY;
            nextY += deltaY;
            voxelY += stepY;
        } else {
            totalDistance = nextZ;
            nextZ += deltaZ;
            voxelZ += stepZ;
        }
        
        if (totalDistance > maxDistance) {
            break;
        }
        
        if (voxelX < 0 || voxelX >= 2*WORLD_HALF+1 || 
            voxelZ < 0 || voxelZ >= 2*WORLD_HALF+1 || 
            voxelY < 0 || voxelY >= MAX_HEIGHT) {
            continue;
        }
        
        if (voxelX == playerVoxelX && voxelY == playerVoxelY && voxelZ == playerVoxelZ) {
            continue;
        }
        
        Color c = colormap[voxelX][voxelZ][voxelY];
        if (!(c.r==0 && c.g==0 && c.b==0)) {
            float hitPosX = x + totalDistance * dx;
            float hitPosY = y + totalDistance * dy;
            float hitPosZ = z + totalDistance * dz;
            
            float vecX = hitPosX - ray.origin.x;
            float vecY = hitPosY - ray.origin.y;
            float vecZ = hitPosZ - ray.origin.z;
            
            float dotProduct = vecX * dx + vecY * dy + vecZ * dz;
            
            if (dotProduct > 0) {
                *hitX = voxelX;
                *hitY = voxelY;
                *hitZ = voxelZ;
                return true;
            }
        }
    }
    
    return false;
}

void deleteBlock(int x, int y, int z) {
    if (x >= 0 && x < 2*WORLD_HALF+1 &&
        z >= 0 && z < 2*WORLD_HALF+1 &&
        y >= 0 && y < MAX_HEIGHT) {
        colormap[x][z][y] = {0.0f, 0.0f, 0.0f};
        
        if (y == heightmap[x][z] - 1) {
            int newHeight = y;
            while (newHeight > 0) {
                newHeight--;
                Color c = colormap[x][z][newHeight];
                if (!(c.r==0 && c.g==0 && c.b==0)) {
                    heightmap[x][z] = newHeight + 1;
                    return;
                }
            }
            heightmap[x][z] = 0;
        }
    }
}

void addBlock(int x, int y, int z, int faceDir) {
    std::cout << "Adding block adjacent to: (" << x << "," << y << "," << z << ")" << std::endl;
    std::cout << "Face direction: " << faceDir << std::endl;
    
    int newX = x;
    int newY = y;
    int newZ = z;
    
    switch(faceDir) {
        case 0: newX += 1; break;
        case 1: newX -= 1; break;
        case 2: newY += 1; break;
        case 3: newY -= 1; break;
        case 4: newZ += 1; break;
        case 5: newZ -= 1; break;
    }
    
    std::cout << "New block position: (" << newX << "," << newY << "," << newZ << ")" << std::endl;
    
    if (newX < 0 || newX >= 2*WORLD_HALF+1 ||
        newZ < 0 || newZ >= 2*WORLD_HALF+1 ||
        newY < 0 || newY >= MAX_HEIGHT) {
        std::cout << "Block position out of bounds!" << std::endl;
        return;
    }
    
    Color c = colormap[newX][newZ][newY];
    if (c.r==0 && c.g==0 && c.b==0) {
        colormap[newX][newZ][newY] = {0.45f, 0.33f, 0.22f};
        std::cout << "Block placed successfully!" << std::endl;
        
        if (newY >= heightmap[newX][newZ]) {
            heightmap[newX][newZ] = newY + 1;
            std::cout << "Heightmap updated to: " << heightmap[newX][newZ] << std::endl;
        }
    } else {
        std::cout << "Position already occupied by another block!" << std::endl;
    }
}

void keyboard(unsigned char key, int, int) {
    switch (key) {
        case 's': player.x += MOVE_SPEED * sinf(camAngle); player.z += MOVE_SPEED * cosf(camAngle); break;
        case 'w': player.x -= MOVE_SPEED * sinf(camAngle); player.z -= MOVE_SPEED * cosf(camAngle); break;
        case 'a': player.x -= MOVE_SPEED * cosf(camAngle); player.z += MOVE_SPEED * sinf(camAngle); break;
        case 'd': player.x += MOVE_SPEED * cosf(camAngle); player.z -= MOVE_SPEED * sinf(camAngle); break;
        case ' ':
            if (!jumpKeyPressed && !player.isJumping && jumpCooldownTimer <= 0) {
                player.isJumping = true;
                player.yVelocity = JUMP_VELOCITY;
                jumpCooldownTimer = JUMP_COOLDOWN;
                jumpKeyPressed = true;
            }
            break;
        case 'c':
            cursorVisible = !cursorVisible;
            glutSetCursor(cursorVisible ? GLUT_CURSOR_INHERIT : GLUT_CURSOR_NONE);
            break;
        case 'm':
            enableMouseWarp = !enableMouseWarp;
            break;
        case 'r':
            player.x = 0.0f;
            player.z = 0.0f;
            player.y = 0.0f;
            player.yVelocity = 0.0f;
            player.isJumping = false;
            jumpKeyPressed = false;
            break;
        case 't': case 'T':
            playerTransform.transformEnabled = !playerTransform.transformEnabled;
            std::cout << "Transform " << (playerTransform.transformEnabled ? "ENABLED" : "DISABLED") << std::endl;
            break;
        case '1': 
            playerTransform.scaleX += 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale X: " << playerTransform.scaleX << std::endl;
            break;
        case '2': 
            playerTransform.scaleX -= 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale X: " << playerTransform.scaleX << std::endl;
            break;
        case '3': 
            playerTransform.scaleY += 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale Y: " << playerTransform.scaleY << std::endl;
            break;
        case '4': 
            playerTransform.scaleY -= 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale Y: " << playerTransform.scaleY << std::endl;
            break;
        case '5': 
            playerTransform.scaleZ += 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale Z: " << playerTransform.scaleZ << std::endl;
            break;
        case '6': 
            playerTransform.scaleZ -= 0.1f;
            updatePlayerTransformMatrix();
            std::cout << "Scale Z: " << playerTransform.scaleZ << std::endl;
            break;
        case '7': 
            playerTransform.rotationX += 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation X: " << playerTransform.rotationX << std::endl;
            break;
        case '8': 
            playerTransform.rotationX -= 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation X: " << playerTransform.rotationX << std::endl;
            break;
        case '9': 
            playerTransform.rotationY += 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation Y: " << playerTransform.rotationY << std::endl;
            break;
        case '0': 
            playerTransform.rotationY -= 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation Y: " << playerTransform.rotationY << std::endl;
            break;
        case '-': 
            playerTransform.rotationZ += 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation Z: " << playerTransform.rotationZ << std::endl;
            break;
        case '=': 
            playerTransform.rotationZ -= 5.0f;
            updatePlayerTransformMatrix();
            std::cout << "Rotation Z: " << playerTransform.rotationZ << std::endl;
            break;
        case 'u': case 'U': 
            playerTransform.translateX += 0.5f;
            std::cout << "Translate X: " << playerTransform.translateX << std::endl;
            break;
        case 'j': case 'J': 
            playerTransform.translateX -= 0.5f;
            std::cout << "Translate X: " << playerTransform.translateX << std::endl;
            break;
        case 'i': case 'I': 
            playerTransform.translateY += 0.5f;
            std::cout << "Translate Y: " << playerTransform.translateY << std::endl;
            break;
        case 'k': case 'K': 
            playerTransform.translateY -= 0.5f;
            std::cout << "Translate Y: " << playerTransform.translateY << std::endl;
            break;
        case 'o': case 'O': 
            playerTransform.translateZ += 0.5f;
            std::cout << "Translate Z: " << playerTransform.translateZ << std::endl;
            break;
        case 'l': case 'L': 
            playerTransform.translateZ -= 0.5f;
            std::cout << "Translate Z: " << playerTransform.translateZ << std::endl;
            break;
        case 'p': case 'P':
            printPlayerTransformInfo();
            break;
        case 'x': case 'X':
            playerTransform.scaleX = 1.0f;
            playerTransform.scaleY = 1.0f;
            playerTransform.scaleZ = 1.0f;
            playerTransform.rotationX = 0.0f;
            playerTransform.rotationY = 0.0f;
            playerTransform.rotationZ = 0.0f;
            playerTransform.translateX = 0.0f;
            playerTransform.translateY = 0.0f;
            playerTransform.translateZ = 0.0f;
            updatePlayerTransformMatrix();
            std::cout << "Transform reset to identity" << std::endl;
            break;
        case 27: exit(0);
    }
    clampPlayerInsideWalls();
    glutPostRedisplay();
}

void keyboardUp(unsigned char key, int, int) {
    switch (key) {
        case ' ':
            jumpKeyPressed = false;
            break;
    }
}

void specialKeys(int key, int, int) {
    switch (key) {
        case GLUT_KEY_LEFT:  camAngle -= TURN_SPEED; break;
        case GLUT_KEY_RIGHT: camAngle += TURN_SPEED; break;
        case GLUT_KEY_UP:    camDistance -= 1.0f; if (camDistance < 3.0f) camDistance = 3.0f; break;
        case GLUT_KEY_DOWN:  camDistance += 1.0f; if (camDistance > 60.0f) camDistance = 60.0f; break;
    }
    glutPostRedisplay();
}

bool isWarping = false;

void updateBlockSelection(int x, int y) {
    Vec3 rayOrigin, rayDirection;
    if (!screenToRay(x, y, rayOrigin, rayDirection)) {
        selectedBlock.active = false;
        return;
    }
    
    Ray ray;
    ray.origin = rayOrigin;
    ray.direction = rayDirection;
    
    int hitX, hitY, hitZ;
    if (castRay(ray, 100, &hitX, &hitY, &hitZ)) {
        std::cout << "Ray hit at: (" << hitX << "," << hitY << "," << hitZ << ")" << std::endl;
        
        selectedBlock.active = true;
        selectedBlock.blockX = hitX;
        selectedBlock.blockY = hitY;
        selectedBlock.blockZ = hitZ;
        
        selectedBlock.worldPos.x = (hitX - WORLD_HALF) * BLOCK;
        selectedBlock.worldPos.y = hitY * BLOCK;
        selectedBlock.worldPos.z = (hitZ - WORLD_HALF) * BLOCK;
    } else {
        selectedBlock.active = false;
    }
    
    glutPostRedisplay();
}

void passiveMouseMotion(int x, int y) {
    if (enableMouseWarp) {
        if (firstMouse) {
            lastMouseX = x;
            lastMouseY = y;
            firstMouse = false;
            return;
        }
        
        if (isWarping) {
            isWarping = false;
            return;
        }
        
        int deltaX = x - lastMouseX;
        int deltaY = y - lastMouseY;
        
        if (deltaX != 0 || deltaY != 0) {
            camAngle -= deltaX * MOUSE_SENSITIVITY;
            
            camPitch -= deltaY * MOUSE_SENSITIVITY;
            
            camPitch = clampf(camPitch, -1.0f, 1.0f);
            
            if (enableMouseWarp) {
                isWarping = true;
                lastMouseX = WIN_W/2;
                lastMouseY = WIN_H/2;
                glutWarpPointer(WIN_W/2, WIN_H/2);
            } else {
                lastMouseX = x;
                lastMouseY = y;
            }
        }
    } else {
        updateBlockSelection(x, y);
        
        lastMouseX = x;
        lastMouseY = y;
    }
}

void centerMouse() {
    if (enableMouseWarp) {
        isWarping = true;
        lastMouseX = WIN_W/2;
        lastMouseY = WIN_H/2;
        glutWarpPointer(WIN_W/2, WIN_H/2);
    }
}

Vec3 calculateDirection(Vec3 from, Vec3 to) {
    Vec3 dir;
    dir.x = to.x - from.x;
    dir.y = to.y - from.y;
    dir.z = to.z - from.z;
    
    float length = sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (length > 0.0001f) {
        dir.x /= length;
        dir.y /= length;
        dir.z /= length;
    }
    
    return dir;
}

bool screenToRay(int mouseX, int mouseY, Vec3& rayOrigin, Vec3& rayDirection) {
    GLint viewport[4];
    GLdouble modelview[16];
    GLdouble projection[16];
    GLdouble posX, posY, posZ;
    
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);
    
    GLint winY = viewport[3] - mouseY;
    
    if (!gluUnProject(mouseX, winY, 0.0, modelview, projection, viewport, &posX, &posY, &posZ)) {
        return false;
    }
    rayOrigin.x = (float)posX;
    rayOrigin.y = (float)posY;
    rayOrigin.z = (float)posZ;
    
    Vec3 farPoint;
    if (!gluUnProject(mouseX, winY, 1.0, modelview, projection, viewport, &posX, &posY, &posZ)) {
        return false;
    }
    farPoint.x = (float)posX;
    farPoint.y = (float)posY;
    farPoint.z = (float)posZ;
    
    rayDirection.x = farPoint.x - rayOrigin.x;
    rayDirection.y = farPoint.y - rayOrigin.y;
    rayDirection.z = farPoint.z - rayOrigin.z;
    
    float len = sqrt(rayDirection.x * rayDirection.x + 
                    rayDirection.y * rayDirection.y + 
                    rayDirection.z * rayDirection.z);
    if (len > 0.0001f) {
        rayDirection.x /= len;
        rayDirection.y /= len;
        rayDirection.z /= len;
    }
    
    return true;
}

void mouseButton(int button, int state, int x, int y) {
    if (state == GLUT_DOWN) {
        updateBlockSelection(x, y);
        
        if (button == GLUT_LEFT_BUTTON) {
            if (selectedBlock.active) {
                std::cout << "Block coords in array: (" << selectedBlock.blockX << "," 
                          << selectedBlock.blockY << "," << selectedBlock.blockZ << ")" << std::endl;
                          
                std::cout << "Block world position: (" << selectedBlock.worldPos.x << "," 
                          << selectedBlock.worldPos.y << "," << selectedBlock.worldPos.z << ")" << std::endl;
                          
                std::cout << "Deleting block at: " << selectedBlock.blockX-WORLD_HALF << "," 
                          << selectedBlock.blockY << "," << selectedBlock.blockZ-WORLD_HALF << std::endl;
                
                deleteBlock(selectedBlock.blockX, selectedBlock.blockY, selectedBlock.blockZ);
                
                updateBlockSelection(x, y);
                
                glutPostRedisplay();
            }
        }
        else if (button == GLUT_RIGHT_BUTTON) {
            if (selectedBlock.active) {
                std::cout << "Right click detected - placing blocks on all faces of selected block" << std::endl;
                
                for (int faceDir = 0; faceDir < 6; faceDir++) {
                    std::cout << "Adding block on face: " << faceDir << std::endl;
                    addBlock(selectedBlock.blockX, selectedBlock.blockY, selectedBlock.blockZ, faceDir);
                }
                
                updateBlockSelection(x, y);
                
                glutPostRedisplay();
                
                std::cout << "All blocks placed" << std::endl;
            }
        }
    }
}

void visibilityFunc(int state) {
    if (state == GLUT_VISIBLE && enableMouseWarp) {
        centerMouse();
    }
}

void idleFunc(void) {
    static int idleCounter = 0;
    idleCounter++;
    
    if (idleCounter > 30 && !cursorVisible && enableMouseWarp) {
        idleCounter = 0;
        centerMouse();
    }
}

void demonstrate2DPointTranslation() {
    std::vector<int> P = {5, 8};
    std::vector<int> T = {2, 1};

    std::cout << "Original Coordinates: (" << P[0] << ", " << P[1] << ")" << std::endl;

    P[0] += T[0];
    P[1] += T[1];

    std::cout << "Translated Coordinates: (" << P[0] << ", " << P[1] << ")" << std::endl;
}

int main(int argc, char** argv) {
    demonstrate2DPointTranslation();
    
    generateHeightmap();
    generateTrees(25);

    Color red = {1.0f, 0.0f, 0.0f};
    Color brown = {0.45f,0.33f,0.22f};
    floodFillVoxel(WORLD_HALF, 0, WORLD_HALF, brown);

    player.x = 0.0f; player.z = 0.0f;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Minecraft with 3D Transformations");
    initGL();
    
    glutSetCursor(GLUT_CURSOR_INHERIT);
    cursorVisible = true;
    enableMouseWarp = false;
    
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouseButton);
    glutMotionFunc(passiveMouseMotion);
    glutPassiveMotionFunc(passiveMouseMotion);
    glutKeyboardUpFunc(keyboardUp);
    glutVisibilityFunc(visibilityFunc);
    glutIdleFunc(idleFunc);
    
    centerMouse();
    
    std::cout << "\n=== TRANSFORMATION CONTROLS ===" << std::endl;
    std::cout << "T - Toggle transformation on/off" << std::endl;
    std::cout << "1/2 - Scale X axis" << std::endl;
    std::cout << "3/4 - Scale Y axis" << std::endl;
    std::cout << "5/6 - Scale Z axis" << std::endl;
    std::cout << "7/8 - Rotate around X axis" << std::endl;
    std::cout << "9/0 - Rotate around Y axis" << std::endl;
    std::cout << "-/= - Rotate around Z axis" << std::endl;
    std::cout << "U/J - Translate X" << std::endl;
    std::cout << "I/K - Translate Y" << std::endl;
    std::cout << "O/L - Translate Z" << std::endl;
    std::cout << "P - Print transformation info" << std::endl;
    std::cout << "X - Reset all transformations" << std::endl;
    std::cout << "===============================\n" << std::endl;
    
    glutMainLoop();
    return 0;
}