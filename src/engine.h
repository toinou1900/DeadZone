// DeadZone Engine - le moteur : relie fenetre, rendu, physique, camera et scene (ECS), et fait tourner la boucle de jeu
#pragma once

#include "camera.h"
#include "physics.h"
#include "renderer.h"
#include "scene.h"
#include "window.h"

#include <cstdint>
#include <random>
#include <string>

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
    void updateMouseCapture();                // capture la souris si clic droit maintenu ou souris verrouillee
    bool checkPhysicsCapacity();              // false (et message d'erreur) si le moteur physique est plein

    Window   m_window;
    Renderer m_renderer;
    Physics  m_physics;
    Camera   m_camera;
    Scene    m_scene;

    std::string  m_error;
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

    // Compteur de FPS lisse (moyenne sur ~0,5 s) : l'image par image est trop instable pour etre lisible.
    float    m_fpsTime   = 0.0f;
    int      m_fpsFrames = 0;
    float    m_fps       = 0.0f;
    float    m_frameMs   = 0.0f;
};
