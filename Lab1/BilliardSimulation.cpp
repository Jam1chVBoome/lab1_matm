#include "BilliardSimulation.h"
#include <cmath>

static SimpleErrorCallback gErrorCallback;

namespace {
    const float BALL_MASS = 1.0f;
    const float BALL_RESTITUTION = 0.9f;
    const float BALL_FRICTION = 0.1f;
    const float TABLE_RESTITUTION = 0.8f;
    const float TABLE_FRICTION = 0.3f;
    const float LINEAR_DAMPING = 0.5f;
    const float ANGULAR_DAMPING = 0.5f;
}

BilliardSimulation::BilliardSimulation()
    : foundation(nullptr), physics(nullptr), scene(nullptr)
    , ballMaterial(nullptr), tableMaterial(nullptr)
    , cueBall(nullptr), selectedBall(nullptr)
    , cueDirection(1, 0, 0)
    , cueAngle(0.0f)
    , gameOver(false), playerWon(false)
{
}

BilliardSimulation::~BilliardSimulation() {
    for (auto ball : balls) {
        if (ball) ball->release();
    }
    if (scene) scene->release();
    if (physics) physics->release();
    if (foundation) foundation->release();
}

void BilliardSimulation::init() {
    foundation = PxCreateFoundation(PX_PHYSICS_VERSION, mAllocator, gErrorCallback);
    if (!foundation) {
        std::cerr << "Failed to create PhysX Foundation" << std::endl;
        return;
    }

    physics = PxCreatePhysics(PX_PHYSICS_VERSION, *foundation, PxTolerancesScale());
    if (!physics) {
        std::cerr << "Failed to create PhysX Physics" << std::endl;
        return;
    }

    PxSceneDesc sceneDesc(physics->getTolerancesScale());
    sceneDesc.gravity = PxVec3(0.0f, -9.81f, 0.0f);
    sceneDesc.filterShader = PxDefaultSimulationFilterShader;
    
    PxDefaultCpuDispatcher* cpuDispatcher = PxDefaultCpuDispatcherCreate(2);
    if (!cpuDispatcher) {
        std::cerr << "Failed to create CPU dispatcher" << std::endl;
        return;
    }
    sceneDesc.cpuDispatcher = cpuDispatcher;
    
    scene = physics->createScene(sceneDesc);
    if (!scene) {
        std::cerr << "Failed to create PhysX Scene" << std::endl;
        return;
    }

    ballMaterial = physics->createMaterial(BALL_FRICTION, BALL_FRICTION, BALL_RESTITUTION);
    tableMaterial = physics->createMaterial(TABLE_FRICTION, TABLE_FRICTION, TABLE_RESTITUTION);

    createTable();
    createBalls();
}

void BilliardSimulation::createTable() {
    PxBoxGeometry groundGeom(TABLE_LENGTH / 2, 0.5f, TABLE_WIDTH / 2);
    PxTransform groundTrans(PxVec3(0, -0.5f, 0));
    PxRigidStatic* ground = physics->createRigidStatic(groundTrans);
    PxShape* groundShape = physics->createShape(groundGeom, *tableMaterial);
    ground->attachShape(*groundShape);
    ground->setName("Ground");
    scene->addActor(*ground);

    float wallHeight = 1.0f;
    float wallThickness = 0.5f;
    float pocketRadius = POCKET_RADIUS;

    float halfL = TABLE_LENGTH / 2;
    float halfW = TABLE_WIDTH / 2;

    mPocketPositions.clear();
    mPocketPositions.push_back(PxVec3(halfL, 0, halfW));
    mPocketPositions.push_back(PxVec3(halfL, 0, -halfW));
    mPocketPositions.push_back(PxVec3(-halfL, 0, halfW));
    mPocketPositions.push_back(PxVec3(-halfL, 0, -halfW));
    mPocketPositions.push_back(PxVec3(0, 0, halfW));
    mPocketPositions.push_back(PxVec3(0, 0, -halfW));

    float cornerGap = pocketRadius * 1.7f;
    float sideGap = pocketRadius * 1.1f;

    float topSegLen = halfL - cornerGap - sideGap;
    float topLeftCenter = (-halfL + cornerGap - sideGap) / 2;
    float topRightCenter = (sideGap + halfL - cornerGap) / 2;
    
    {
        PxBoxGeometry wallGeom(topSegLen / 2, wallHeight / 2, wallThickness / 2);
        PxTransform wallTrans(PxVec3(topLeftCenter, wallHeight / 2, halfW));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }
    {
        PxBoxGeometry wallGeom(topSegLen / 2, wallHeight / 2, wallThickness / 2);
        PxTransform wallTrans(PxVec3(topRightCenter, wallHeight / 2, halfW));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }

    {
        PxBoxGeometry wallGeom(topSegLen / 2, wallHeight / 2, wallThickness / 2);
        PxTransform wallTrans(PxVec3(topLeftCenter, wallHeight / 2, -halfW));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }
    {
        PxBoxGeometry wallGeom(topSegLen / 2, wallHeight / 2, wallThickness / 2);
        PxTransform wallTrans(PxVec3(topRightCenter, wallHeight / 2, -halfW));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }

    {
        PxBoxGeometry wallGeom(wallThickness / 2, wallHeight / 2, halfW - cornerGap);
        PxTransform wallTrans(PxVec3(-halfL, wallHeight / 2, 0));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }

    {
        PxBoxGeometry wallGeom(wallThickness / 2, wallHeight / 2, halfW - cornerGap);
        PxTransform wallTrans(PxVec3(halfL, wallHeight / 2, 0));
        PxRigidStatic* wall = physics->createRigidStatic(wallTrans);
        wall->attachShape(*physics->createShape(wallGeom, *tableMaterial));
        scene->addActor(*wall);
    }
}

void BilliardSimulation::createBalls() {
    float startZ = 0.0f;
    float startX = 8.0f;
    int rows = 5;
    float spacing = BALL_RADIUS * 2.1f;

    int ballIndex = 0;
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col <= row; ++col) {
            float x = startX + row * spacing * 0.866f;
            float z = -startZ + col * spacing - (row * spacing / 2);

            PxSphereGeometry ballGeom(BALL_RADIUS);
            PxTransform ballTrans(PxVec3(x, BALL_RADIUS, z));
            PxRigidDynamic* ball = physics->createRigidDynamic(ballTrans);
            PxShape* ballShape = physics->createShape(ballGeom, *ballMaterial);
            ball->attachShape(*ballShape);
            ball->setMass(BALL_MASS);
            ball->setLinearDamping(LINEAR_DAMPING);
            ball->setAngularDamping(ANGULAR_DAMPING);
            ball->setLinearVelocity(PxVec3(0, 0, 0));
            ball->setAngularVelocity(PxVec3(0, 0, 0));

            std::string name = "Ball_" + std::to_string(ballIndex);
            ball->setName(name.c_str());
            
            scene->addActor(*ball);
            ball->putToSleep();
            balls.push_back(ball);
            ballIndex++;
        }
    }

    float cueBallZ = 0.0f;
    float cueBallX = -10.0f;
    
    PxSphereGeometry cueBallGeom(BALL_RADIUS);
    PxTransform cueBallTrans(PxVec3(cueBallX, BALL_RADIUS, cueBallZ));
    cueBall = physics->createRigidDynamic(cueBallTrans);
    PxShape* cueBallShape = physics->createShape(cueBallGeom, *ballMaterial);
    cueBall->attachShape(*cueBallShape);
    cueBall->setMass(BALL_MASS);
    cueBall->setLinearDamping(LINEAR_DAMPING);
    cueBall->setAngularDamping(ANGULAR_DAMPING);
    cueBall->setLinearVelocity(PxVec3(0, 0, 0));
    cueBall->setAngularVelocity(PxVec3(0, 0, 0));
    cueBall->setName("CueBall");
    scene->addActor(*cueBall);
    cueBall->putToSleep();
}

void BilliardSimulation::update(float dt) {
    if (scene && !gameOver) {
        scene->simulate(dt);
        scene->fetchResults(true);
        checkPocketedBalls();
        
        if (checkWin()) {
            gameOver = true;
            playerWon = true;
        }
        else if (checkLoss()) {
            gameOver = true;
            playerWon = false;
        }
    }
}

void BilliardSimulation::checkPocketedBalls() {
    std::vector<PxRigidDynamic*> ballsToRemove;

    float detectionRadius = POCKET_RADIUS * 1.4f;

    for (size_t i = 0; i < balls.size(); ++i) {
        PxVec3 pos = balls[i]->getGlobalPose().p;
        
        bool isPocketed = false;
        for (const auto& pocket : mPocketPositions) {
            float dx = pos.x - pocket.x;
            float dz = pos.z - pocket.z;
            float dist = sqrt(dx * dx + dz * dz);
            if (dist < detectionRadius) {
                isPocketed = true;
                break;
            }
        }
        
        if (pos.y < -BALL_RADIUS) {
            isPocketed = true;
        }
        
        if (isPocketed) {
            ballsToRemove.push_back(balls[i]);
        }
    }

    for (auto ball : ballsToRemove) {
        if (selectedBall == ball) {
            selectedBall = nullptr;
        }
        scene->removeActor(*ball);
        ball->release();
        
        for (size_t i = 0; i < balls.size(); ++i) {
            if (balls[i] == ball) {
                balls.erase(balls.begin() + i);
                break;
            }
        }
    }

    if (cueBall) {
        PxVec3 pos = cueBall->getGlobalPose().p;
        
        bool isPocketed = false;
        for (const auto& pocket : mPocketPositions) {
            float dx = pos.x - pocket.x;
            float dz = pos.z - pocket.z;
            float dist = sqrt(dx * dx + dz * dz);
            if (dist < detectionRadius) {
                isPocketed = true;
                break;
            }
        }
        
        if (pos.y < -BALL_RADIUS) {
            isPocketed = true;
        }
        
        if (isPocketed) {
            if (selectedBall == cueBall) {
                selectedBall = nullptr;
            }
            scene->removeActor(*cueBall);
            cueBall->release();
            cueBall = nullptr;
        }
    }
}

bool BilliardSimulation::checkWin() {
    return balls.empty() && cueBall != nullptr;
}

bool BilliardSimulation::checkLoss() {
    return cueBall == nullptr;
}

void BilliardSimulation::rotateCueHorizontal(float delta) {
    cueAngle += delta;
    cueDirection = PxVec3(cos(cueAngle), 0, sin(cueAngle));
}

void BilliardSimulation::handleInput(unsigned char key) {
    const float ROTATION_SPEED = 0.025f;
    
    switch (key) {
        case 'a':
        case 'A':
            rotateCueHorizontal(ROTATION_SPEED); break;
        case 'q':
        case 'Q':
            rotateCueHorizontal(ROTATION_SPEED*4); break;
        case 'd':
        case 'D':
            rotateCueHorizontal(-ROTATION_SPEED); break;
        case 'e':
        case 'E':
            rotateCueHorizontal(-ROTATION_SPEED*4); break;
        case 'r':
        case 'R':
            restart(); break;
    }
}

void BilliardSimulation::restart() {
    gameOver = false;
    playerWon = false;
    selectedBall = nullptr;
    selectedBallIndex = -1;

    for (auto ball : balls) {
        scene->removeActor(*ball);
        ball->release();
    }
    balls.clear();

    if (cueBall) {
        scene->removeActor(*cueBall);
        cueBall->release();
    }

    createBalls();
}

void BilliardSimulation::selectBall(PxRigidDynamic* ball) {
    selectedBall = ball;
    if (ball) {
        cueDirection = PxVec3(1, 0, 0);
        cueAngle = 0.0f;
    }
}
