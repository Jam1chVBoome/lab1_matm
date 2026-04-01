#pragma once
#include <PxPhysicsAPI.h>
#include <vector>
#include <string>
#include <iostream>
#include <GL/glut.h>

using namespace physx;

extern int selectedBallIndex;

class SimpleErrorCallback : public PxErrorCallback {
public:
    virtual void reportError(PxErrorCode::Enum code, const char* message, const char* file, int line) {
        std::cerr << "PhysX Error: " << message << std::endl;
    }
};

class BilliardSimulation {
public:
    BilliardSimulation();
    ~BilliardSimulation();

    void init();
    void update(float dt);
    void handleInput(unsigned char key);

    std::vector<PxRigidDynamic*>& getBalls() { return balls; }
    PxRigidDynamic* getCueBall() { return cueBall; }
    PxVec3 getCueDirection() { return cueDirection; }
    PxRigidDynamic* getSelectedBall() { return selectedBall; }

    float getTableWidth() const { return TABLE_WIDTH; }
    float getTableLength() const { return TABLE_LENGTH; }
    float getBallRadius() const { return BALL_RADIUS; }
    float getPocketRadius() const { return POCKET_RADIUS; }
    const std::vector<PxVec3>& getPocketPositions() const { return mPocketPositions; }

    float getWallHeight() const { return 1.0f; }
    float getWallThickness() const { return 0.5f; }
    float getCornerGap() const { return POCKET_RADIUS * 1.7f; }
    float getSideGap() const { return POCKET_RADIUS * 1.1f; }

    void rotateCueHorizontal(float delta);

    void checkPocketedBalls();
    bool checkWin();
    bool checkLoss();
    void restart();
    void selectBall(PxRigidDynamic* ball);

private:
    void createTable();
    void createBalls();

    PxFoundation* foundation;
    PxPhysics* physics;
    PxScene* scene;
    PxMaterial* ballMaterial;
    PxMaterial* tableMaterial;

    std::vector<PxRigidDynamic*> balls;
    PxRigidDynamic* cueBall;
    PxRigidDynamic* selectedBall;

    PxVec3 cueDirection;
    float cueAngle;

    const float TABLE_WIDTH = 20.0f;
    const float TABLE_LENGTH = 40.0f;
    const float BALL_RADIUS = 0.5f;
    const float POCKET_RADIUS = BALL_RADIUS * 1.5f;

    std::vector<PxVec3> mPocketPositions;

    bool gameOver;
    bool playerWon;

    PxDefaultAllocator mAllocator;
};
