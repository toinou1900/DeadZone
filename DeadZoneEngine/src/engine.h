// DeadZone Engine - le moteur : relie fenetre, rendu, physique, camera et scene (ECS), et fait tourner la boucle de jeu
#pragma once

#include "audio.h"
#include "camera.h"
#include "physics.h"
#include "renderer.h"
#include "scene.h"
#include "window.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

union SDL_Event;

class Engine {
public:
    Engine() = default;
    Engine(const Engine&)            = delete;
    Engine& operator=(const Engine&) = delete;

    // `argv[1]` (optionnel) : un modele 3D a ajouter a la scene au demarrage.
    bool init(int argc, char** argv);
    void run();
    void shutdown(); // sans danger meme si init() a echoue

private:
    void handleEvent(const SDL_Event& e);
    void update(float dt);
    void render(float dt);
    void buildDefaultScene();                 // sol + cube
    void spawnModel(const std::string& path); // charge un fichier et cree une entite dans la scene
    void throwBox();                          // lance une boite devant la camera
    void togglePlayerMode();                  // joueur <-> camera libre
    void fire();                              // un tir depuis la camera
    void updateAudio(float dt);               // oreilles, sons d'impact, pas du joueur
    void loadEnemyTypes();                    // lit assets/enemies.ini (types par defaut si absent) et met a jour les ennemis presents
    void spawnEnemy();                        // fait apparaitre un ennemi du type selectionne devant le joueur
    void updateMouseCapture();                // capture la souris si clic droit maintenu ou souris verrouillee
    bool checkPhysicsCapacity();              // false (et message d'erreur) si le moteur physique est plein

    Window   m_window;
    Audio    m_audio;
    Renderer m_renderer;
    Physics  m_physics;
    Camera   m_camera;
    Scene    m_scene;

    std::string  m_error;

    // Types d'ennemis (assets/enemies.ini)
    std::vector<EnemyType>   m_enemyTypes;
    size_t                   m_selectedType = 0;
    std::vector<std::string> m_enemyWarnings;
    std::mt19937 m_rng{12345};

    bool     m_running       = false;
    bool     m_mouseLook     = false; // clic droit maintenu
    bool     m_mouseLocked   = false; // souris verrouillee (touche Tab)
    bool     m_playerMode    = true;  // true : on controle le joueur ; false : camera libre (vol)
    bool     m_minimized     = false; // fenetre reduite : on met le rendu en pause
    bool     m_physicsPaused = false;
    bool     m_firing        = false; // clic gauche maintenu : tir en rafale
    float    m_fireCooldown  = 0.0f;
    float    m_hitFlash      = 0.0f;  // le viseur devient rouge un court instant apres un tir qui touche
    uint64_t m_lastTicks     = 0;
    unsigned m_throwCount    = 0;

    // Suivi du joueur pour les bruits de pas et d'atterrissage
    std::vector<ContactEvent> m_contacts;      // chocs recuperes de la physique a chaque image
    bool     m_hasLastPos    = false;
    float    m_lastPos[3]    = {0.0f, 0.0f, 0.0f};
    bool     m_wasOnGround   = true;
    float    m_airVy         = 0.0f;           // vitesse verticale (m/s) pendant le saut / la chute
    float    m_stepDistance  = 0.0f;           // distance marchee depuis le dernier pas
    bool     m_muted         = false;

    // Compteur de FPS lisse (moyenne sur ~0,5 s) : l'image par image est trop instable pour etre lisible.
    float    m_fpsTime   = 0.0f;
    int      m_fpsFrames = 0;
    float    m_fps       = 0.0f;
    float    m_frameMs   = 0.0f;
};
