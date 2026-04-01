#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/freeglut.h>
#include <PxPhysicsAPI.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include "BilliardSimulation.h"

using namespace physx;

BilliardSimulation* sim = nullptr;

float cameraAngleX = 0.0f;
float cameraAngleY = 0.3f;
float cameraDistance = 35.0f;

int lastMouseX = 0, lastMouseY = 0;
bool cameraDragging = false;
bool cueAiming = false;
bool cueHit = false;

int selectedBallIndex = -1;

float cuePullDistance = 0.0f;
float cueMaxPull = 4.0f;
float cuePower = 20.0f;


float cueStrikeAnimation = 0.0f;
bool cueStriking = false;
float cueStrikeSpeed = 0.1f;

float lastMouseDistFromBall = 0.0f;

PxRigidDynamic* pendingStrikeBall = nullptr;
float pendingStrikePower = 0.0f;

void initGL() {
    glClearColor(0.1f, 0.2f, 0.1f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    
    GLfloat lightPos[] = {10.0f, 30.0f, 10.0f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    
    GLfloat ambient[] = {0.6f, 0.6f, 0.6f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
    
    GLfloat diffuse[] = {0.9f, 0.9f, 0.9f, 1.0f};
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
}

void drawTable() {
    glColor3f(0.25f, 0.5f, 0.15f);
    glBegin(GL_QUADS);
    glVertex3f(-sim->getTableLength() / 2, 0, -sim->getTableWidth() / 2);
    glVertex3f(sim->getTableLength() / 2, 0, -sim->getTableWidth() / 2);
    glVertex3f(sim->getTableLength() / 2, 0, sim->getTableWidth() / 2);
    glVertex3f(-sim->getTableLength() / 2, 0, sim->getTableWidth() / 2);
    glEnd();

    float railHeight = sim->getWallHeight();
    float wallThickness = sim->getWallThickness();
    float tableLength = sim->getTableLength();
    float tableWidth = sim->getTableWidth();
    float ballRadius = sim->getBallRadius();
    float pocketRadius = sim->getPocketRadius();
    float halfL = tableLength / 2;
    float halfW = tableWidth / 2;
    float cornerGap = sim->getCornerGap();
    float sideGap = sim->getSideGap();

    glColor3f(0.35f, 0.2f, 0.1f);

    // Helper lambda to draw a box
    auto drawBox = [&](float cx, float cy, float cz, float sx, float sy, float sz) {
        float hx = sx / 2, hy = sy / 2, hz = sz / 2;
        glBegin(GL_QUADS);
        // Front (z+)
        glVertex3f(cx - hx, cy - hy, cz + hz); glVertex3f(cx + hx, cy - hy, cz + hz);
        glVertex3f(cx + hx, cy + hy, cz + hz); glVertex3f(cx - hx, cy + hy, cz + hz);
        // Back (z-)
        glVertex3f(cx + hx, cy - hy, cz - hz); glVertex3f(cx - hx, cy - hy, cz - hz);
        glVertex3f(cx - hx, cy + hy, cz - hz); glVertex3f(cx + hx, cy + hy, cz - hz);
        // Top (y+)
        glVertex3f(cx - hx, cy + hy, cz + hz); glVertex3f(cx + hx, cy + hy, cz + hz);
        glVertex3f(cx + hx, cy + hy, cz - hz); glVertex3f(cx - hx, cy + hy, cz - hz);
        // Bottom (y-)
        glVertex3f(cx - hx, cy - hy, cz - hz); glVertex3f(cx + hx, cy - hy, cz - hz);
        glVertex3f(cx + hx, cy - hy, cz + hz); glVertex3f(cx - hx, cy - hy, cz + hz);
        // Right (x+)
        glVertex3f(cx + hx, cy - hy, cz + hz); glVertex3f(cx + hx, cy - hy, cz - hz);
        glVertex3f(cx + hx, cy + hy, cz - hz); glVertex3f(cx + hx, cy + hy, cz + hz);
        // Left (x-)
        glVertex3f(cx - hx, cy - hy, cz - hz); glVertex3f(cx - hx, cy - hy, cz + hz);
        glVertex3f(cx - hx, cy + hy, cz + hz); glVertex3f(cx - hx, cy + hy, cz - hz);
        glEnd();
    };

    float topSegLen = halfL - cornerGap - sideGap;
    float topLeftCenter = (-halfL + cornerGap - sideGap) / 2;
    float topRightCenter = (sideGap + halfL - cornerGap) / 2;

    // Top walls (z = halfW)
    drawBox(topLeftCenter, railHeight / 2, halfW, topSegLen, railHeight, wallThickness);
    drawBox(topRightCenter, railHeight / 2, halfW, topSegLen, railHeight, wallThickness);

    // Bottom walls (z = -halfW)
    drawBox(topLeftCenter, railHeight / 2, -halfW, topSegLen, railHeight, wallThickness);
    drawBox(topRightCenter, railHeight / 2, -halfW, topSegLen, railHeight, wallThickness);

    // Left wall (x = -halfL)
    drawBox(-halfL, railHeight / 2, 0, wallThickness, railHeight, tableWidth - cornerGap * 2);

    // Right wall (x = halfL)
    drawBox(halfL, railHeight / 2, 0, wallThickness, railHeight, tableWidth - cornerGap * 2);

    // Draw pockets (dark circles)
    glColor3f(0.05f, 0.05f, 0.05f);
    GLUquadric* quad = gluNewQuadric();
    
    float pocketPositions[6][2] = {
        {halfL, halfW}, {halfL, -halfW},
        {-halfL, halfW}, {-halfL, -halfW},
        {0, halfW}, {0, -halfW}
    };
    
    for (int i = 0; i < 6; i++) {
        glPushMatrix();
        glTranslatef(pocketPositions[i][0], 0.01f, pocketPositions[i][1]);
        glRotatef(-90, 1, 0, 0);
        gluDisk(quad, 0, pocketRadius, 16, 1);
        glPopMatrix();
    }
    
    gluDeleteQuadric(quad);
}

void drawBall(PxRigidDynamic* ball, float r, float g, float b, bool selected) {
    if (!ball) return;
    
    PxVec3 pos = ball->getGlobalPose().p;
    
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    
    PxVec3 velocity = ball->getLinearVelocity();
    if (velocity.magnitude() > 0.1f) {
        PxVec3 axis = velocity.getNormalized();
        float angle = asin(axis.y) * 2.0f;
        glRotatef(angle * 180.0f / 3.14159f, axis.x, 0, axis.z);
    }
    
    GLUquadric* quad = gluNewQuadric();
    if (selected) {
        glColor3f(1.0f, 0.8f, 0.0f);
    } else {
        glColor3f(r, g, b);
    }
    gluSphere(quad, sim->getBallRadius(), 16, 16);
    gluDeleteQuadric(quad);
    
    glPopMatrix();
}

void drawCue() {
    if (!sim->getSelectedBall()) return;
    
    PxRigidDynamic* ball = sim->getSelectedBall();
    PxVec3 ballPos = ball->getGlobalPose().p;
    PxVec3 direction = sim->getCueDirection();
    
    float cueLength = 8.0f;
    float cueRadius = 0.1f;
    
    float pullOffset = cuePullDistance;
    if (cueStriking) {
        pullOffset = cueStrikeAnimation;
    }
    
    float ballRadius = sim->getBallRadius();
    float baseOffset = ballRadius + 0.2f;
    float cueOffset = baseOffset + pullOffset;
    
    PxVec3 cueTipPos = ballPos - direction * cueOffset;
    cueTipPos.y = ballRadius;
    
    glPushMatrix();
    glTranslatef(cueTipPos.x, cueTipPos.y, cueTipPos.z);
    
    float yaw = atan2(-direction.x, -direction.z) * 180.0f / 3.14159f;
    glRotatef(yaw, 0, 1, 0);
    
    glColor3f(0.9f, 0.85f, 0.7f);
    GLUquadric* cue = gluNewQuadric();
    gluCylinder(cue, cueRadius * 1.2, cueRadius * 0.8, 0.5f, 8, 1);
    
    glTranslatef(0, 0, 0.5f);
    glColor3f(0.6f, 0.35f, 0.15f);
    gluCylinder(cue, cueRadius * 0.8, cueRadius, cueLength - 0.5f, 8, 1);
    
    glPopMatrix();
    gluDeleteQuadric(cue);
}

void drawUI() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, 800, 0, 600);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glDisable(GL_LIGHTING);
    glColor3f(1, 1, 1);
    glRasterPos2i(10, 580);
    
    char buffer[256];
    sprintf_s(buffer, "Pull: %.1f  Balls: %d", 
            (double)cuePullDistance,
            (int)sim->getBalls().size());
    
    for (char* p = buffer; *p; p++) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *p);
    }
    
    glRasterPos2i(10, 560);
    const char* instructions = "Click: Select Ball | A/D or Q/E: Rotate Cue | RMB Drag: Camera | Hold LMB: Pull Cue | R: restart ";
    for (const char* p = instructions; *p; p++) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *p);
    }
    
    if (sim->checkWin()) {
        glColor3f(0, 1, 0);
        glRasterPos2i(350, 300);
        const char* msg = "YOU WIN!";
        for (const char* p = msg; *p; p++) {
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *p);
        }
    }
    else if (sim->checkLoss()) {
        glColor3f(1, 0, 0);
        glRasterPos2i(350, 300);
        const char* msg = "GAME OVER";
        for (const char* p = msg; *p; p++) {
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *p);
        }
    }
    
    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60, 1280.0/960.0, 0.1, 1000.0);
    
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    
    float camX = cameraDistance * sin(cameraAngleX) * cos(cameraAngleY);
    float camY = cameraDistance * sin(cameraAngleY);
    float camZ = cameraDistance * cos(cameraAngleX) * cos(cameraAngleY);
    gluLookAt(camX, camY + 5, camZ, 0, 0, 0, 0, 1, 0);
    
    drawTable();
    
    for (size_t i = 0; i < sim->getBalls().size(); ++i) {
        drawBall(sim->getBalls()[i], 1.0f, 1.0f, 1.0f, 
                (selectedBallIndex >= 0 && (size_t)selectedBallIndex == i));
    }
    
    PxRigidDynamic* cueBall = sim->getCueBall();
    if (cueBall) {
        bool isSelected = sim->getSelectedBall() == cueBall;
        drawBall(cueBall, 1.0f, 0.0f, 0.0f, isSelected);
    }
    
    PxRigidDynamic* selBall = sim->getSelectedBall();
    if (selBall != nullptr) {
        PxVec3 vel = selBall->getLinearVelocity();
        if (vel.magnitude() < 0.5f || cueStriking) {
            drawCue();
        }
    }
    
    drawUI();
    
    glutSwapBuffers();
}

void mouseMotion(int x, int y) {
    int deltaX = x - lastMouseX;
    int deltaY = y - lastMouseY;
    
    if (cameraDragging) {
        cameraAngleX += deltaX * 0.01f;
        cameraAngleY += deltaY * 0.01f;
        
        if (cameraAngleY > 1.5f) cameraAngleY = 1.5f;
        if (cameraAngleY < 0.1f) cameraAngleY = 0.1f;
    }
    else if (cueAiming && sim->getSelectedBall()) {
        GLint viewport[4];
        GLdouble modelview[16];
        GLdouble projection[16];
        
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
        glGetDoublev(GL_PROJECTION_MATRIX, projection);
        
        PxVec3 ballPos = sim->getSelectedBall()->getGlobalPose().p;
        GLdouble ballSX, ballSY, ballSZ;
        gluProject(ballPos.x, ballPos.y, ballPos.z, modelview, projection, viewport, &ballSX, &ballSY, &ballSZ);
        
        float dx = x - ballSX;
        float dy = (viewport[1] + viewport[3] - y) - ballSY;
        float currentDist = sqrt(dx * dx + dy * dy);
        
        float deltaDist = currentDist - lastMouseDistFromBall;
        cuePullDistance += deltaDist * 0.03f;
        if (cuePullDistance < 0.0f) cuePullDistance = 0.0f;
        if (cuePullDistance > cueMaxPull) cuePullDistance = cueMaxPull;
        
        lastMouseDistFromBall = currentDist;
    }
    
    lastMouseX = x;
    lastMouseY = y;
}

bool pickBallAt(int x, int y, bool& isCueBall) {
    GLint viewport[4];
    GLdouble modelview[16];
    GLdouble projection[16];
    
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);
    
    float winX = x;
    float winY = viewport[1] + viewport[3] - y;
    
    float closestDist = 1000.0f;
    int closestIdx = -1;
    
    for (size_t i = 0; i < sim->getBalls().size(); ++i) {
        PxVec3 pos = sim->getBalls()[i]->getGlobalPose().p;
        
        GLdouble ballX, ballY, ballZ;
        gluProject(pos.x, pos.y, pos.z, modelview, projection, viewport, &ballX, &ballY, &ballZ);
        
        float dx = ballX - winX;
        float dy = ballY - winY;
        float dist = sqrt(dx*dx + dy*dy);
        
        if (dist < 30.0f && dist < closestDist) {
            closestDist = dist;
            closestIdx = i;
        }
    }
    
    PxRigidDynamic* cueBall = sim->getCueBall();
    if (cueBall) {
        PxVec3 pos = cueBall->getGlobalPose().p;
        GLdouble ballX, ballY, ballZ;
        gluProject(pos.x, pos.y, pos.z, modelview, projection, viewport, &ballX, &ballY, &ballZ);
        
        float dx = ballX - winX;
        float dy = ballY - winY;
        float dist = sqrt(dx*dx + dy*dy);
        
        if (dist < 30.0f && dist < closestDist) {
            isCueBall = true;
            return true;
        }
    }
    
    isCueBall = false;
    if (closestIdx >= 0) {
        selectedBallIndex = closestIdx;
        sim->selectBall(sim->getBalls()[closestIdx]);
        return true;
    }
    return false;
}

void mouseClickHandler(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        bool isCueBall;
        bool hitBall = pickBallAt(x, y, isCueBall);
        
        if (hitBall) {
            if (isCueBall) {
                sim->selectBall(sim->getCueBall());
                selectedBallIndex = -1;
            } else {
                sim->selectBall(sim->getBalls()[selectedBallIndex]);
            }
        } else {
            PxRigidDynamic* selBall = sim->getSelectedBall();
            if (selBall != nullptr) {
                float velMag = selBall->getLinearVelocity().magnitude();
                if (velMag < 0.5f) {
                    cueAiming = true;
                    cueHit = false;
                    cuePullDistance = 0.0f;
                    cueStriking = false;
                    cueStrikeAnimation = 0.0f;
                
                GLint viewport[4];
                GLdouble modelview[16];
                GLdouble projection[16];
                glGetIntegerv(GL_VIEWPORT, viewport);
                glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
                glGetDoublev(GL_PROJECTION_MATRIX, projection);
                
                PxVec3 ballPos = selBall->getGlobalPose().p;
                GLdouble ballSX, ballSY, ballSZ;
                gluProject(ballPos.x, ballPos.y, ballPos.z, modelview, projection, viewport, &ballSX, &ballSY, &ballSZ);
                
                float dx = x - ballSX;
                float dy = (viewport[1] + viewport[3] - y) - ballSY;
                lastMouseDistFromBall = sqrt(dx * dx + dy * dy);
                }
            }
        }
    }
    else if (button == GLUT_LEFT_BUTTON && state == GLUT_UP) {
        if (cueAiming && !cueHit) {
            PxRigidDynamic* ball = sim->getSelectedBall();
            if (ball != nullptr && cuePullDistance > 0.3f) {
                pendingStrikeBall = ball;
                pendingStrikePower = cuePullDistance * cuePower;
                cueHit = true;
                cueStriking = true;
                cueStrikeAnimation = cuePullDistance;
            }
        }
        cueAiming = false;
        cuePullDistance = 0.0f;
    }
    
    if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN) {
        cameraDragging = true;
    } else if (button == GLUT_RIGHT_BUTTON && state == GLUT_UP) {
        cameraDragging = false;
    }
}

void mousePassiveMotion(int x, int y) {
    lastMouseX = x;
    lastMouseY = y;
}

void idle() {
    static int lastTime = 0;
    if (lastTime == 0) lastTime = glutGet(GLUT_ELAPSED_TIME);
    int currentTime = glutGet(GLUT_ELAPSED_TIME);
    float dt = (currentTime - lastTime) / 1000.0f;
    lastTime = currentTime;
    
    if (dt > 0) {
        sim->update(dt);
    }
    
    if (cueStriking) {
        cueStrikeAnimation -= cueStrikeSpeed;
        if (cueStrikeAnimation <= 0.0f) {
            cueStrikeAnimation = 0.0f;
            cueStriking = false;
            if (pendingStrikeBall) {
                PxVec3 direction = sim->getCueDirection();
                PxVec3 impulse = direction * pendingStrikePower;
                pendingStrikeBall->addForce(impulse, PxForceMode::eIMPULSE);
                pendingStrikeBall = nullptr;
                pendingStrikePower = 0.0f;
            }
        }
    }
    
    glutPostRedisplay();
}

void keyboard(unsigned char key, int x, int y) {
    sim->handleInput(key);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("Billiard Simulation - PhysX");
    
    initGL();
    
    sim = new BilliardSimulation();
    sim->init();
    
    glutDisplayFunc(display);
    glutIdleFunc(idle);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseClickHandler);
    glutMotionFunc(mouseMotion);
    glutPassiveMotionFunc(mousePassiveMotion);
    
    glutMainLoop();
    
    delete sim;
    return 0;
}
