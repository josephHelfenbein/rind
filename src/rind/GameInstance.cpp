#include <rind/GameInstance.h>
#if RIND_ENABLE_STEAM
#include <rind/SteamManager.h>
#include <rind/SteamInput.h>
#include <rind/LeaderboardWindow.h>
#endif

#include <thread>

#include <engine/Renderer.h>
#include <engine/SceneManager.h>
#include <engine/ShaderManager.h>
#include <engine/TextureManager.h>
#include <engine/EntityManager.h>
#include <engine/InputManager.h>
#include <engine/UIManager.h>
#include <engine/ModelManager.h>
#include <engine/ParticleManager.h>
#include <engine/VolumetricManager.h>
#include <engine/LightManager.h>
#include <engine/IrradianceManager.h>
#include <engine/AudioManager.h>
#include <engine/SettingsManager.h>
#include <engine/ThreadPool.h>
#ifdef RIND_PROFILER
#include <engine/Profiler.h>
#endif
#include <engine/Camera.h>
#include <engine/Collider.h>
#include <engine/IO.h>

#include <audio/audio_registry.h>
#include <font/font_registry.h>
#include <model/model_registry.h>
#include <texture/texture_registry.h>
#include <game_shader/game_shader_registry.h>

#include <rind/Player.h>
#include <rind/WalkingEnemy.h>
#include <rind/FlyingEnemy.h>
#include <rind/BashingEnemy.h>
#include <rind/EnemySpawner.h>
#include <rind/FlyingBoss.h>
#include <rind/BashingBoss.h>
#include <rind/GrenadeBoss.h>
#include <rind/MissileBoss.h>
#include <iostream>

rind::GameInstance::GameInstance() {
    std::function<void(engine::Renderer*)> titleScreenScene = [](engine::Renderer* renderer){
        // Title screen UI setup
        engine::UIManager* uiManager = renderer->getUIManager();
        engine::EntityManager* entityManager = renderer->getEntityManager();
        engine::ModelManager* modelManager = renderer->getModelManager();
        engine::SceneManager* sceneManager = renderer->getSceneManager();
        engine::LightManager* lightManager = renderer->getLightManager();
        engine::IrradianceManager* irradianceManager = renderer->getIrradianceManager();
        engine::UIObject* logoObject = new engine::UIObject(
            uiManager,
            glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.5f, -0.5f, 1.0f)), glm::vec3(0.0f, -200.0f, 0.0f)),
            "LogoObject",
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
            "ui_logo_light",
            engine::Corner::Center
        );
        engine::ButtonObject* startButton = new engine::ButtonObject(
            uiManager,
            glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -100.0f, 0.0f)), glm::vec3(0.12, 0.04, 1.0)),
            "StartButton",
            glm::vec4(0.5f, 0.5f, 0.6f, 1.0f),
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
            "ui_window",
            "START",
            "Lato",
            [sceneManager]() {
#if RIND_ENABLE_STEAM
                rind::steam::beginRun();
#endif
                sceneManager->setActiveSceneDeferred(1);
            }
        );
        engine::ButtonObject* quitButton = new engine::ButtonObject(
            uiManager,
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -200.0f, 0.0f)), glm::vec3(0.12, 0.04, 1.0)),
            "QuitButton",
            glm::vec4(0.5f, 0.5f, 0.6f, 1.0f),
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
            "ui_window",
            "QUIT",
            "Lato",
            []() {
                std::exit(0);
            }
        );
        std::function<void()> settingsCallback = [renderer, logoObject, startButton, quitButton]() {
            renderer->getSettingsManager()->showSettingsUI();
            auto setTitleButtonsVisible = [renderer, logoObject, startButton, quitButton](bool visible) {
                logoObject->setEnabled(visible);
                startButton->setEnabled(visible);
                quitButton->setEnabled(visible);
                if (engine::UIObject* settingsBtn = renderer->getUIManager()->getObject("SettingsButton")) {
                    settingsBtn->setEnabled(visible);
                }
            };
            setTitleButtonsVisible(false);
            renderer->getSettingsManager()->setUIOnClose(
                [setTitleButtonsVisible](){
                    setTitleButtonsVisible(true);
                }
            );
        };
        new engine::ButtonObject(
            uiManager,
            glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -150.0f, 0.0f)), glm::vec3(0.12, 0.04, 1.0)),
            "SettingsButton",
            glm::vec4(0.5f, 0.5f, 0.6f, 1.0f),
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
            "ui_window",
            "SETTINGS",
            "Lato",
            settingsCallback
        );
        new engine::Camera(
            entityManager,
            "titleCamera",
            glm::inverse(glm::lookAt(
                glm::vec3(0.0f, 0.5f, 3.0f),
                glm::vec3(0.0f, 1.0f, 0.0f),
                glm::vec3(0.0f, 1.0f, 0.0f)
            )),
            45.0f,
            0.1f,
            150.0f
        );
        std::vector<std::string> groundMaterial = {
            "materials_ground_albedo",
            "materials_ground_metallic",
            "materials_ground_roughness",
            "materials_ground_normal"
        };
        engine::Model* platformModel = modelManager->getModel("groundplatform");
        engine::Entity* boxplatform = new engine::Entity(
            renderer->getEntityManager(),
            "boxPlatform",
            "gbuffer",
            glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(1.5f, 1.0f,1.5f)), glm::vec3(0.0f, -2.0f, 0.0f)),
            groundMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        boxplatform->setModel(platformModel);
        engine::Model* playerModel = modelManager->getModel("robot");
        std::vector<std::string> gunMaterial = {
            "materials_lasergun_albedo",
            "materials_lasergun_metallic",
            "materials_lasergun_roughness",
            "materials_lasergun_normal"
        };
        std::vector<std::string> wallsMaterial = {
            "materials_walls_albedo",
            "materials_walls_metallic",
            "materials_walls_roughness",
            "materials_walls_normal"
        };
        engine::Model* walls = modelManager->getModel("walls");
        engine::Entity* wallEntity = new engine::Entity(
            entityManager,
            "walls",
            "gbuffer",
            glm::mat4(1.0f),
            wallsMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        wallEntity->setModel(walls);
        engine::Entity* playerEntity = new engine::Entity(
            entityManager,
            "titlePlayer",
            "gbuffer",
            glm::scale(glm::mat4(1.0f), glm::vec3(0.22f)),
            gunMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        playerEntity->setModel(playerModel);
        lightManager->addLight(
            "titleLight",
            glm::translate(glm::mat4(1.0f), glm::vec3(-3.0f, 3.5f, -4.0f)),
            glm::vec3(1.0f, 0.0f, 0.0f),
            0.7f,
            200.0f
        );
        lightManager->addLight(
            "titleLight2",
            glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, 1.0f, 1.0f)),
            glm::vec3(0.25f, 0.25f, 1.0f),
            0.95f,
            30.0f
        );
        lightManager->addLight(
            "titleLight3",
            glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 9.0f, -30.0f)),
            glm::vec3(1.0f),
            3.5f,
            80.0f
        );
        lightManager->addLight(
            "titleLight4",
            glm::translate(glm::mat4(1.0f), glm::vec3(-15.0f, 12.0f, -50.0f)),
            glm::vec3(1.0f),
            3.0f,
            80.0f
        );
        lightManager->addLight(
            "titleLight5",
            glm::translate(glm::mat4(1.0f), glm::vec3(-5.0f, 4.0f, -50.0f)),
            glm::vec3(1.0f),
            1.5f,
            70.0f
        );
        lightManager->addLight(
            "titleLight5",
            glm::translate(glm::mat4(1.0f), glm::vec3(-2.5f, 2.0f, 0.5f)),
            glm::vec3(1.0f),
            3.5f,
            12.0f
        );
        for (int i = -2; i <= 2; i++) {
            for (int j = -2; j <= 2; j++) {
                irradianceManager->addIrradianceProbe(
                    "titleProbe" + std::to_string(i) + std::to_string(j),
                    glm::translate(glm::mat4(1.0f), glm::vec3(i * 6.0f, 1.0f, j * 6.0f)),
                    10.0f
                );
            }
        }
        renderer->getInputManager()->setUIFocused(true);
        renderer->toggleLockCursor(false);
    #if RIND_ENABLE_STEAM
        rind::LeaderboardWindow* leaderboardWindow = new rind::LeaderboardWindow(renderer);
    #endif
    };

    std::function<void(engine::Renderer*)> mainGameLevel = [](engine::Renderer* renderer) {
        // Main game level setup
        engine::ModelManager* modelManager = renderer->getModelManager();
        engine::EntityManager* entityManager = renderer->getEntityManager();
        engine::LightManager* lightManager = renderer->getLightManager();
        engine::IrradianceManager* irradianceManager = renderer->getIrradianceManager();
        std::vector<std::string> rockMaterial = {
            "materials_rock_albedo",
            "materials_rock_metallic",
            "materials_rock_roughness",
            "materials_rock_normal"
        };
        std::vector<std::string> wallsMaterial = {
            "materials_walls_albedo",
            "materials_walls_metallic",
            "materials_walls_roughness",
            "materials_walls_normal"
        };
        std::vector<std::string> lightMaterial = {
            "materials_light_albedo",
            "materials_light_metallic",
            "materials_light_roughness",
            "materials_light_normal"
        };
        std::vector<std::string> groundMaterial = {
            "materials_ground_albedo",
            "materials_ground_metallic",
            "materials_ground_roughness",
            "materials_ground_normal"
        };
        engine::Entity* groundplatform = new engine::Entity(
            entityManager,
            "groundplatform",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.8f, 0.0f)), glm::vec3(1.5f, 1.0f, 1.5f)),
            groundMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        engine::Model* platformModel = modelManager ? modelManager->getModel("groundplatform") : nullptr;
        engine::Model* platformColliderModel = modelManager ? modelManager->getModel("groundplatform-collider") : nullptr;
        groundplatform->setModel(platformModel);
        auto [platformVerts, platformIndices] = platformColliderModel->loadVertsForModel();
        engine::ConvexHullCollider* platformCollider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "groundplatform"
        );
        platformCollider->setVertsFromModel(
            std::move(platformVerts),
            std::move(platformIndices),
            glm::mat4(1.0f)
        );
        groundplatform->addChild(platformCollider);
        engine::Entity* groundblock = new engine::Entity(
            entityManager,
            "groundblock",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)),
            groundMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        engine::Model* groundModel = modelManager ? modelManager->getModel("groundblock") : nullptr;
        groundblock->setModel(groundModel);
        engine::Model* groundColliderModel = modelManager ? modelManager->getModel("groundblock-collider") : nullptr;
        auto [vertices, indices] = groundColliderModel->loadVertsForModel();
        engine::ConvexHullCollider* groundCollider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "groundblock"
        );
        groundCollider->setVertsFromModel(
            std::move(vertices),
            std::move(indices),
            glm::mat4(1.0f)
        );
        groundblock->addChild(groundCollider);

        engine::Model* groundCubesModel = modelManager ? modelManager->getModel("groundcubes") : nullptr;
        engine::Entity* groundcubes = new engine::Entity(
            entityManager,
            "groundcubes",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)),
            rockMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        groundcubes->setModel(groundCubesModel);

        engine::Model* trueGroundModel = modelManager ? modelManager->getModel("trueground") : nullptr;
        engine::Entity* trueground = new engine::Entity(
            entityManager,
            "trueground",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)),
            rockMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        trueground->setModel(trueGroundModel);

        engine::Model* walls = modelManager ? modelManager->getModel("walls") : nullptr;
        engine::Entity* wallEntity = new engine::Entity(
            entityManager,
            "walls",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)),
            wallsMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        wallEntity->setModel(walls);

        engine::Model* lightModel = modelManager ? modelManager->getModel("light") : nullptr;
        engine::Model* lightColliderModel = modelManager ? modelManager->getModel("light-collider") : nullptr;
        
        engine::Entity* lightObject1 = new engine::Entity(
            entityManager,
            "lightObject1",
            "gbuffer",
            glm::translate(
                glm::scale(
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(13.5296f, -13.3857f, -0.136268f))
            ),
            lightMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        lightObject1->setModel(lightModel);
        lightManager->addLight(
            "light1",
            glm::translate(
                glm::scale(
                    glm::mat4(1.0f),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(13.5296f, -13.3857f, -0.136268f))
            ),
            glm::vec3(1.0f),
            6.0f,
            175.0f
        );
        
        engine::ConvexHullCollider* lightCollider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "lightObject1"
        );
        auto [lightVerts, lightIndices] = lightColliderModel->loadVertsForModel();
        lightCollider->setVertsFromModel(
            lightVerts,
            lightIndices,
            glm::mat4(1.0f)
        );
        lightObject1->addChild(lightCollider);

        engine::Entity* lightObject2 = new engine::Entity(
            entityManager,
            "lightObject2",
            "gbuffer",
            glm::translate(
                glm::scale(
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f)),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(13.5296f, 13.6124f, -0.136268f))
            ),
            lightMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        lightObject2->setModel(lightModel);
        lightManager->addLight(
            "light2",
            glm::translate(
                glm::scale(
                    glm::mat4(1.0f),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(13.5296f, 13.6124f, -0.136268f))
            ),
            glm::vec3(1.0f),
            6.0f,
            175.0f
        );

        engine::ConvexHullCollider* light2Collider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "lightObject2"
        );
        light2Collider->setVertsFromModel(
            lightVerts,
            lightIndices,
            glm::mat4(1.0f)
        );
        lightObject2->addChild(light2Collider);

        engine::Entity* lightObject3 = new engine::Entity(
            entityManager,
            "lightObject3",
            "gbuffer",
            glm::translate(
                glm::scale(
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f)),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(-13.365f, 13.6124f, -0.136268f))
            ),
            lightMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        lightObject3->setModel(lightModel);
        lightManager->addLight(
            "light3",
            glm::translate(
                glm::scale(
                    glm::mat4(1.0f),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(-13.365f, 13.6124f, -0.136268f))
            ),
            glm::vec3(1.0f),
            6.0f,
            175.0f
        );

        engine::ConvexHullCollider* light3Collider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "lightObject3"
        );
        light3Collider->setVertsFromModel(
            lightVerts,
            lightIndices,
            glm::mat4(1.0f)
        );
        lightObject3->addChild(light3Collider);

        engine::Entity* lightObject4 = new engine::Entity(
            entityManager,
            "lightObject4",
            "gbuffer",
            glm::translate(
                glm::scale(
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f)),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(-13.365f, -13.3857f, -0.136268f))
            ),
            lightMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        lightObject4->setModel(lightModel);
        lightManager->addLight(
            "light4",
            glm::translate(
                glm::scale(
                    glm::mat4(1.0f),
                    glm::vec3(1.5f, 1.5f, 1.5f)
                ), engine::blenderRemap(glm::vec3(-13.365f, -13.3857f, -0.136268f))
            ),
            glm::vec3(1.0f),
            6.0f,
            175.0f
        );

        engine::ConvexHullCollider* light4Collider = new engine::ConvexHullCollider(
            entityManager,
            glm::mat4(1.0f),
            "lightObject4"
        );
        light4Collider->setVertsFromModel(
            std::move(lightVerts),
            std::move(lightIndices),
            glm::mat4(1.0f)
        );
        lightObject4->addChild(light4Collider);

        std::vector<std::string> enemyMaterial = {
            "materials_damaged_albedo",
            "materials_damaged_metallic",
            "materials_damaged_roughness",
            "materials_damaged_normal"
        };
        engine::Entity* hangingDamagedEnemies = new engine::Entity(
            entityManager,
            "hangingDamagedEnemies",
            "gbuffer",
            glm::scale(glm::translate(glm::mat4(1.0), glm::vec3(0.0f, -1.5f, 0.0f)), glm::vec3(1.5f, 1.5f, 1.5f)),
            enemyMaterial,
            false,
            engine::Entity::EntityType::Static
        );
        engine::Model* hangingDamagedEnemiesModel = modelManager ? modelManager->getModel("damaged") : nullptr;
        hangingDamagedEnemies->setModel(hangingDamagedEnemiesModel);

        for (int i = -3; i <= 3; ++i) {
            for (int j = -3; j <= 3; ++j) {
                irradianceManager->addIrradianceProbe(
                    "gameProbe" + std::to_string(i) + std::to_string(j),
                    glm::translate(glm::mat4(1.0f), glm::vec3(i * 8.0f, 4.0f, j * 8.0f)),
                    8.0f
                );
            }
        }
    };

    std::function<void(engine::Renderer*)> mainGameScene = [this, mainGameLevel](engine::Renderer* renderer){
        // Gameplay scene logic here
        mainGameLevel(renderer);

        engine::EntityManager* entityManager = renderer->getEntityManager();

        rind::Player* player = new rind::Player(
            entityManager,
            renderer->getInputManager(),
            "player1",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 5.0f, 0.0f))
        );
        new rind::EnemySpawner<rind::WalkingEnemy>(
            entityManager,
            this,
            player,
            "groundEnemySpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(-50.0f, -25.0f, 0.0f)),
            2,
            2,
            9.0f
        );
        new rind::EnemySpawner<rind::FlyingEnemy>(
            entityManager,
            this,
            player,
            "airEnemySpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(50.0f, -25.0f, 0.0f)),
            1,
            3,
            6.0f
        );
        new rind::EnemySpawner<rind::BashingEnemy>(
            entityManager,
            this,
            player,
            "bashingEnemySpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -25.0f, 50.0f)),
            1,
            1,
            6.5f
        );
        new rind::EnemySpawner<rind::FlyingBoss>(
            entityManager,
            this,
            player,
            "flyingBossSpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -25.0f, 50.0f)),
            0,
            1,
            8.0f,
            0.1f
        );
        new rind::EnemySpawner<rind::BashingBoss>(
            entityManager,
            this,
            player,
            "bashingBossSpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -25.0f, 50.0f)),
            0,
            1,
            8.0f,
            0.1f
        );
        new rind::EnemySpawner<rind::GrenadeBoss>(
            entityManager,
            this,
            player,
            "grenadeBossSpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -25.0f, 50.0f)),
            0,
            1,
            8.0f,
            0.075f
        );
        new rind::EnemySpawner<rind::MissileBoss>(
            entityManager,
            this,
            player,
            "missileBossSpawner",
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -25.0f, 50.0f)),
            0,
            1,
            8.0f,
            0.065f
        );

        renderer->getInputManager()->setUIFocused(false);
        renderer->toggleLockCursor(true);
    };

#ifdef RIND_PROFILER
    std::function<void(engine::Renderer*)> profileScene = [this, mainGameLevel](engine::Renderer* renderer){
        // Debug-only profiler scene
        mainGameLevel(renderer);

        engine::EntityManager* entityManager = renderer->getEntityManager();

        rind::Player* player = new rind::Player(
            entityManager,
            renderer->getInputManager(),
            "player1",
            glm::rotate(
                glm::translate(
                    glm::mat4(1.0f),
                    glm::vec3(3.0f, 5.0f, 1.0f)
                ), glm::radians(-45.0f), glm::vec3(0.0f, 1.0f, 0.0f)
            )
        );

        static uint32_t enemyCount = 4; // enemySpawner mock

        new rind::WalkingEnemy(
            entityManager,
            player,
            this,
            "walkingEnemy1",
            glm::translate(glm::mat4(1.0f), glm::vec3(12.0f, 2.5f, -10.0f)),
            enemyCount
        );

        new rind::BashingEnemy(
            entityManager,
            player,
            this,
            "bashingEnemy1",
            glm::translate(glm::mat4(1.0f), glm::vec3(14.0f, 3.0f, -2.0f)),
            enemyCount
        );

        new rind::GrenadeBoss(
            entityManager,
            player,
            this,
            "grenadeBoss1",
            glm::rotate(
                glm::translate(
                    glm::mat4(1.0f),
                    glm::vec3(8.0f, 6.0f, -10.0f)
                ), glm::radians(-90.0f), glm::vec3(0.0f, 1.0f, 0.0f)
            ),
            enemyCount
        );

        renderer->getInputManager()->setUIFocused(false);
        renderer->toggleLockCursor(true);

        engine::ThreadPool::global().asyncChunk([renderer, player, this](size_t, size_t, size_t) {
            std::this_thread::sleep_for(std::chrono::seconds(2u));
            renderer->postTask([renderer, player, this]() {
                new rind::FlyingEnemy(
                    renderer->getEntityManager(),
                    player,
                    this,
                    "flyingEnemy1",
                    glm::rotate(
                        glm::translate(
                            glm::mat4(1.0f),
                            glm::vec3(6.0f, 6.0f, -10.0f)
                        ), glm::radians(-90.0f), glm::vec3(0.0f, 1.0f, 0.0f)
                    ),
                    enemyCount
                );
            });
            std::this_thread::sleep_for(std::chrono::seconds(1u));
            renderer->getProfiler()->dumpFrames();
            glfwSetWindowShouldClose(renderer->getWindow(), GLFW_TRUE);
        });
    };
#endif

    renderer = std::make_unique<engine::Renderer>("Rind");

#if RIND_ENABLE_STEAM
    // pump Steam callbacks each frame, kept game-side
    renderer->setOnFrameBegin([]{ rind::steam::runCallbacks(); });
#endif

    std::vector<std::unique_ptr<engine::Scene>> scenes;
    scenes.emplace_back(std::make_unique<engine::Scene>(titleScreenScene));
    scenes.emplace_back(std::make_unique<engine::Scene>(mainGameScene));
#ifdef RIND_PROFILER
    scenes.emplace_back(std::make_unique<engine::Scene>(profileScene)); // always last scene, for debug profiling
#endif

    entityManager = std::make_unique<engine::EntityManager>(renderer.get(), 2.0f, glm::vec3(55.0f, 25.0f, 55.0f));
    lightManager = std::make_unique<engine::LightManager>(renderer.get());
    irradianceManager = std::make_unique<engine::IrradianceManager>(renderer.get());
    inputManager = std::make_unique<engine::InputManager>(renderer.get());
    sceneManager = std::make_unique<engine::SceneManager>(renderer.get(), std::move(scenes));
    textureManager = std::make_unique<engine::TextureManager>(renderer.get());
    shaderManager = std::make_unique<engine::ShaderManager>(renderer.get());
    uiManager = std::make_unique<engine::UIManager>(renderer.get());
    modelManager = std::make_unique<engine::ModelManager>(renderer.get());
    particleManager = std::make_unique<engine::ParticleManager>(renderer.get());
    volumetricManager = std::make_unique<engine::VolumetricManager>(renderer.get());
    audioManager = std::make_unique<engine::AudioManager>(renderer.get());
#ifdef RIND_PROFILER
    profiler = std::make_unique<engine::profiler::Profiler>(renderer.get(), "rind");
#endif

    // hand the consumer's embedded asset registries to the engine managers before Renderer::run()
    shaderManager->registerShaderBytes(getEmbedded_game_shader());
    audioManager->registerEmbeddedAudio(getEmbedded_audio());
    textureManager->registerEmbeddedTextures(getEmbedded_texture());
    modelManager->registerEmbeddedModels(getEmbedded_model());
    uiManager->registerEmbeddedFonts(getEmbedded_font());

#if RIND_ENABLE_STEAM
    rind::steaminput::setTextureManager(textureManager.get());
    inputManager->setExternalEventProducer([this](std::vector<engine::InputEvent>& events) {
        rind::steaminput::runFrame();
        bool active = rind::steaminput::isActive();
        inputManager->setGamepadPollingEnabled(!active);
        size_t before = events.size();
        rind::steaminput::collectEvents(events);
        if (!active) return;
        bool gamepadInput = false;
        for (size_t i = before; i < events.size(); ++i) {
            auto t = events[i].type;
            if (t == engine::InputEvent::Type::GamepadButtonPress ||
                t == engine::InputEvent::Type::GamepadAxisMove ||
                t == engine::InputEvent::Type::GamepadAxisPress) {
                gamepadInput = true;
                break;
            }
        }
        if (gamepadInput && !inputManager->isControllerMode()) {
            inputManager->setControllerMode(true);
        }
        if (inputManager->getUIFocused() && inputManager->isControllerMode()) {
            float cx, cy, ct;
            rind::steaminput::getCursorInput(cx, cy, ct);
            inputManager->updateControllerCursor(cx, cy, ct);
        }
    });
#endif

    settingsManager = std::make_unique<engine::SettingsManager>(renderer.get(),
        std::vector<engine::SettingsManager::SettingsDefinition>{
            {
                .type = engine::SettingsManager::SettingsDefinition::Enum,
                .label = "Difficulty",
                .key = "difficulty",
                .enumOptions = {"Easy", "Normal", "Hard"},
                .extEnum = &difficulty,
            }
        }, "rind"
    );
}

rind::GameInstance::~GameInstance() {
    entityManager->clear();
    uiManager->clear();
    lightManager->clear();
    irradianceManager->clear();
    particleManager->clear();
    volumetricManager->clear();
}

void rind::GameInstance::run() {
    renderer->run();
}

#ifdef RIND_PROFILER
void rind::GameInstance::profileSituation() {
    std::error_code ec;
    std::filesystem::remove(profiler->dumpPath(), ec); // never open a stale trace
    sceneManager->setActiveSceneDeferred(sceneManager->getSceneCount() - 1); // profile scene
    renderer->run();
    profiler->openTraceInPerfettoUI(profiler->dumpPath());
}
#endif