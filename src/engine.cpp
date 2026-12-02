#include "engine.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace {
// Duree maximale d'une image (secondes) pour la simulation. Si la fenetre a ete cachee ou le programme
// bloque un moment, la premiere image au retour aurait un `dt` enorme : tout sauterait d'un coup.
constexpr float kMaxDt = 0.1f;

constexpr float kFireInterval = 0.12f; // secondes entre deux tirs en rafale
constexpr float kFireRange    = 200.0f;
constexpr float kFireDamage   = 1.0f;
constexpr float kFireImpulse  = 800.0f; // N.s : un caisson de ~200 kg part a ~4 m/s

constexpr int   kMaxImpactSoundsPerFrame = 6;    // on ne joue que les chocs les plus forts de l'image
constexpr float kStepLength             = 2.2f;  // metres entre deux bruits de pas
constexpr float kLandingMinSpeed        = 4.0f;  // vitesse de chute (m/s) a partir de laquelle on entend l'atterrissage

constexpr float kRunSpeedThreshold = 6.5f;   // m/s : au-dela, les pas sont ceux d'une course
constexpr float kWalkNoise         = 0.25f;  // volume du bruit d'un pas de marche (1 = un tir)
constexpr float kRunNoise          = 0.5f;   // volume du bruit d'un pas de course

constexpr float kThrowSpeed = 16.0f;
constexpr float kBoxHalfSize = 0.3f;

// Couleurs des boites lancees (on boucle dessus)
const float kBoxColors[6][4] = {
    {0.90f, 0.35f, 0.35f, 1.0f}, {0.35f, 0.75f, 0.45f, 1.0f}, {0.35f, 0.55f, 0.90f, 1.0f},
    {0.95f, 0.80f, 0.30f, 1.0f}, {0.75f, 0.45f, 0.90f, 1.0f}, {0.30f, 0.85f, 0.85f, 1.0f},
};
} // namespace

bool Engine::init(int argc, char** argv) {
    if (!m_window.create("DeadZone Engine", 1280, 720)) return false;
    if (!m_renderer.init(m_window)) return false;
    if (!m_physics.init()) return false;
    m_scene.setPhysics(&m_physics);
    m_audio.init(); // pas de peripherique audio : on continue sans son

    loadEnemyTypes();
    buildDefaultScene();
    if (argc > 1) spawnModel(argv[1]);

    m_lastTicks = SDL_GetTicks();
    m_running   = true;
    return true;
}

void Engine::run() {
    while (m_running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) handleEvent(e);

        const uint64_t nowTicks = SDL_GetTicks();
        const float dt = std::min(static_cast<float>(nowTicks - m_lastTicks) / 1000.0f, kMaxDt);
        m_lastTicks = nowTicks;

        if (m_minimized) {   // rien a afficher : on evite de tourner a vide
            SDL_Delay(50);
            continue;
        }

        update(dt);
        render(dt);
    }
}

void Engine::shutdown() {
    m_scene.clear();        // retire les corps physiques et libere les buffers GPU des modeles (avant l'arret de bgfx)
    m_audio.shutdown();
    m_physics.shutdown();
    m_renderer.shutdown();
    m_window.destroy();
}

void Engine::buildDefaultScene() {
    m_scene.createFloor();
    m_scene.createCube("Cube", 0.0f, 3.0f, 0.0f); // tombe sur le sol au demarrage
    m_scene.createPlayer(0.0f, -1.9f, -6.0f);     // le joueur apparait devant le cube, au-dessus du sol (y = -2)
    m_scene.setPlayerVisible(!m_playerMode);
}

void Engine::togglePlayerMode() {
    m_playerMode = !m_playerMode;
    if (m_playerMode) {
        // On repasse en joueur la ou on se trouve : le personnage vient se poser sous la camera.
        float eye[3];
        m_camera.position(eye);
        const float feet[3] = {eye[0], eye[1] - m_scene.playerEyeHeight(), eye[2]};
        m_scene.teleportPlayer(feet);
    }
    m_scene.setPlayerVisible(!m_playerMode); // en camera libre, on voit le personnage (boite orange)
}

void Engine::updateMouseCapture() {
    m_window.setMouseCapture(m_mouseLook || m_mouseLocked);
}

void Engine::handleEvent(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
        m_running = false;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat) break; // ignore la repetition automatique quand une touche reste enfoncee
        if (e.key.key == SDLK_ESCAPE) m_running = false;
        if (e.key.key == SDLK_B) throwBox();
        if (e.key.key == SDLK_E) spawnEnemy();
        if (e.key.key == SDLK_T && !m_enemyTypes.empty()) m_selectedType = (m_selectedType + 1) % m_enemyTypes.size();
        if (e.key.key == SDLK_F5) loadEnemyTypes();
        if (e.key.key == SDLK_P) m_physicsPaused = !m_physicsPaused;
        if (e.key.key == SDLK_F) togglePlayerMode();
        if (e.key.key == SDLK_TAB) { m_mouseLocked = !m_mouseLocked; updateMouseCapture(); }
        if (e.key.key == SDLK_V) m_renderer.setVsync(!m_renderer.vsync());
        if (e.key.key == SDLK_M) { m_muted = !m_muted; m_audio.setMasterVolume(m_muted ? 0.0f : 1.0f); }
        if (e.key.key == SDLK_R) { m_scene.clear(); buildDefaultScene(); m_error.clear(); m_throwCount = 0; }
        if (e.key.key == SDLK_DELETE || e.key.key == SDLK_BACKSPACE) m_scene.destroyLastSpawned();
        break;
    case SDL_EVENT_DROP_FILE:
        if (e.drop.data) spawnModel(e.drop.data);
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_HIDDEN:
        m_minimized = true;
        break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_SHOWN:
        m_minimized = false;
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        m_renderer.resize(static_cast<uint32_t>(m_window.pixelWidth()),
                          static_cast<uint32_t>(m_window.pixelHeight()));
        break;
    // Clic droit maintenu = regarder autour de soi (souris capturee)
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_RIGHT) {
            m_mouseLook = true;
            updateMouseCapture();
        }
        if (e.button.button == SDL_BUTTON_LEFT) m_firing = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_RIGHT) {
            m_mouseLook = false;
            updateMouseCapture();
        }
        if (e.button.button == SDL_BUTTON_LEFT) m_firing = false;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (m_mouseLook || m_mouseLocked) m_camera.look(e.motion.xrel, e.motion.yrel);
        break;
    default:
        break;
    }
}

void Engine::update(float dt) {
    m_scene.update(dt); // animations

    // Tir (clic gauche maintenu = rafale)
    m_fireCooldown -= dt;
    m_hitFlash     -= dt;
    if (m_firing && m_fireCooldown <= 0.0f) {
        fire();
        m_fireCooldown = kFireInterval;
    }

    // Touches physiques : WASD en QWERTY = ZQSD en AZERTY
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const float forward = (keys[SDL_SCANCODE_W] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_S] ? 1.0f : 0.0f);
    const float right   = (keys[SDL_SCANCODE_D] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_A] ? 1.0f : 0.0f);

    if (m_playerMode) {
        m_scene.setPlayerInput(forward, right, m_camera.yaw(), keys[SDL_SCANCODE_LSHIFT], keys[SDL_SCANCODE_SPACE]);
    } else {
        m_scene.setPlayerInput(0.0f, 0.0f, m_camera.yaw(), false, false); // le personnage reste immobile
    }

    if (!m_physicsPaused) m_scene.updatePhysics(dt); // physique (pilote aussi le joueur)

    if (m_playerMode) {
        // Camera a la premiere personne : aux yeux du personnage
        float eye[3];
        if (m_scene.playerEyePosition(eye)) m_camera.setPosition(eye[0], eye[1], eye[2]);
    } else {
        // Camera libre : on vole
        const float speed = (keys[SDL_SCANCODE_LSHIFT] ? 12.0f : 4.0f) * dt;
        const float up    = (keys[SDL_SCANCODE_SPACE] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_LCTRL] ? 1.0f : 0.0f);
        m_camera.move(forward * speed, right * speed, up * speed);
    }

    updateAudio(dt);
}

void Engine::updateAudio(float dt) {
    // Les oreilles suivent la camera
    float pos[3], fwd[3];
    m_camera.position(pos);
    m_camera.forward(fwd);
    m_audio.setListener(pos, fwd);

    // Chocs entre objets : on ne joue que les plus forts (un gros tas de boites en genererait des milliers)
    m_contacts.clear();
    m_physics.collectContacts(m_contacts);
    if (m_contacts.size() > static_cast<size_t>(kMaxImpactSoundsPerFrame)) {
        std::partial_sort(m_contacts.begin(), m_contacts.begin() + kMaxImpactSoundsPerFrame, m_contacts.end(),
                          [](const ContactEvent& a, const ContactEvent& b) { return a.speed > b.speed; });
        m_contacts.resize(kMaxImpactSoundsPerFrame);
    }
    std::uniform_real_distribution<float> pitchDist(0.9f, 1.1f);
    for (const ContactEvent& c : m_contacts) {
        m_audio.play(Sound::Impact, c.position, std::min(1.0f, std::max(0.15f, c.speed / 10.0f)), pitchDist(m_rng));
        m_scene.emitNoise(c.position, std::min(0.6f, std::max(0.1f, c.speed / 15.0f))); // les ennemis l'entendent aussi
    }

    // Pas et atterrissage du joueur
    if (!m_playerMode || dt <= 0.0f) { m_hasLastPos = false; return; }
    const bool ground = m_scene.playerOnGround();
    if (m_hasLastPos) {
        const float dx = pos[0] - m_lastPos[0], dy = pos[1] - m_lastPos[1], dz = pos[2] - m_lastPos[2];
        const float horizontal = std::sqrt(dx * dx + dz * dz);
        if (horizontal < 3.0f && std::fabs(dy) < 3.0f) { // sinon : teleportation (reapparition...), on ignore
            const float feet[3] = {pos[0], pos[1] - m_scene.playerEyeHeight(), pos[2]};
            if (ground) {
                if (!m_wasOnGround && m_airVy < -kLandingMinSpeed) {
                    m_audio.play(Sound::Land, feet, std::min(1.0f, std::max(0.3f, -m_airVy / 12.0f)), pitchDist(m_rng));
                    m_scene.emitNoise(feet, 0.5f, 0);
                }
                m_stepDistance += horizontal;
                if (m_stepDistance >= kStepLength) {
                    m_audio.play(Sound::Footstep, feet, 0.6f, pitchDist(m_rng));
                    // Courir fait plus de bruit que marcher : c'est ce qui permet d'avancer discretement
                    m_scene.emitNoise(feet, (horizontal / dt) > kRunSpeedThreshold ? kRunNoise : kWalkNoise, 0);
                    m_stepDistance = 0.0f;
                }
            } else {
                m_airVy = dy / dt;
            }
        }
    }
    m_wasOnGround = ground;
    for (int i = 0; i < 3; ++i) m_lastPos[i] = pos[i];
    m_hasLastPos = true;
}

void Engine::render(float dt) {
    m_fpsTime += dt;
    ++m_fpsFrames;
    if (m_fpsTime >= 0.5f) {
        m_fps       = static_cast<float>(m_fpsFrames) / m_fpsTime;
        m_frameMs   = 1000.0f * m_fpsTime / static_cast<float>(m_fpsFrames);
        m_fpsTime   = 0.0f;
        m_fpsFrames = 0;
    }

    m_renderer.beginFrame(m_camera);
    m_scene.render(m_renderer);
    m_renderer.drawCrosshair(m_hitFlash > 0.0f);

    // --- Texte de debug
    m_renderer.text(1, 1, 0x0f, "DeadZone Engine");
    m_renderer.text(1, 2, 0x07, "Renderer : %s", m_renderer.rendererName());
    m_renderer.text(1, 3, 0x07, "FPS : %.0f (%.1f ms)   Vsync : %s", m_fps, m_frameMs, m_renderer.vsync() ? "on" : "off");
    if (m_playerMode)
        m_renderer.text(1, 5, 0x07, "ZQSD / WASD : marcher   Espace : sauter   Shift : courir   Souris : regarder (clic droit maintenu, ou Tab pour verrouiller)");
    else
        m_renderer.text(1, 5, 0x07, "ZQSD / WASD : voler   Espace / Ctrl : monter / descendre   Shift : vite   Souris : regarder (clic droit maintenu, ou Tab)");
    m_renderer.text(1, 6, 0x07, "Clic gauche : tirer   B : lancer une boite   F : joueur / camera libre   P : pause   R : reinitialiser   V : vsync   Suppr : retirer   Echap : quitter");
    m_renderer.text(1, 7, 0x07, "Glisser un modele (.fbx .obj .stl .gltf .glb .ply .dae .3ds) sur la fenetre : l'ajouter a la scene");

    int y = 9;
    m_renderer.text(1, y++, 0x0b, "Mode : %s%s%s   Son : %s (M)", m_playerMode ? "joueur" : "camera libre",
                    m_playerMode ? (m_scene.playerOnGround() ? "  (au sol)" : "  (en l'air)") : "",
                    m_mouseLocked ? "   [souris verrouillee]" : "",
                    !m_audio.initialized() ? "indisponible" : (m_muted ? "coupe" : "on"));
    m_renderer.text(1, y++, 0x0e, "Scene : %u entites, %u / %u corps physiques%s", static_cast<unsigned>(m_scene.entityCount()),
                    m_physics.bodyCount(), Physics::kMaxBodies, m_physicsPaused ? "   [PHYSIQUE EN PAUSE]" : "");
    const auto& models = m_scene.models();
    const size_t shown = std::min<size_t>(models.size(), 10);
    for (size_t i = 0; i < shown; ++i) {
        const entt::entity e = models[i];
        const Name&         name = m_scene.registry().get<Name>(e);
        const MeshRenderer& mr   = m_scene.registry().get<MeshRenderer>(e);
        m_renderer.text(2, y++, 0x0a, "- %s (%u sommets, %u triangles, %u textures)", name.value.c_str(),
                        mr.model->vertexCount(), mr.model->triangleCount(), mr.model->textureCount());
        for (const std::string& w : mr.model->warnings()) m_renderer.text(4, y++, 0x0e, "! %s", w.c_str());
    }
    if (models.size() > shown) m_renderer.text(2, y++, 0x07, "... et %u autres", static_cast<unsigned>(models.size() - shown));
    if (!m_error.empty())      m_renderer.text(1, y++, 0x0c, "Erreur : %s", m_error.c_str());

    // --- Ennemis
    y++;
    if (!m_enemyTypes.empty())
        m_renderer.text(1, y++, 0x0b, "Ennemi : %s   (E : faire apparaitre   T : changer de type   F5 : recharger enemies.ini)",
                        m_enemyTypes[m_selectedType].name.c_str());
    float camPos[3];
    m_camera.position(camPos);
    int shownEnemies = 0;
    m_scene.registry().view<const Enemy, const Brain, const Transform>().each(
        [&](const Enemy& enemy, const Brain& brain, const Transform& t) {
        if (shownEnemies++ >= 8) return;
        const float dx = t.position[0] - camPos[0], dy = t.position[1] - camPos[1], dz = t.position[2] - camPos[2];
        static const uint8_t colors[4] = {0x0a, 0x0e, 0x0c, 0x06}; // inactif vert, alerte jaune, poursuite rouge, recherche orange
        m_renderer.text(2, y++, colors[static_cast<int>(brain.state)], "- %s : %s (a %.0f m)", enemy.type.c_str(),
                        aiStateName(brain.state), std::sqrt(dx * dx + dy * dy + dz * dz));
    });
    if (shownEnemies > 8) m_renderer.text(2, y++, 0x07, "... et %d autres", shownEnemies - 8);
    for (size_t i = 0; i < m_enemyWarnings.size() && i < 3; ++i) m_renderer.text(1, y++, 0x0e, "enemies.ini : %s", m_enemyWarnings[i].c_str());

    m_renderer.endFrame();
}

// Il reste de la place dans le moteur physique ? Sinon, affiche un message et refuse l'ajout.
bool Engine::checkPhysicsCapacity() {
    if (m_physics.bodyCount() < Physics::kMaxBodies) return true;
    m_error = "Limite de " + std::to_string(Physics::kMaxBodies) + " corps physiques atteinte (Suppr ou R pour en retirer)";
    return false;
}

void Engine::spawnModel(const std::string& path) {
    if (!checkPhysicsCapacity()) return;
    auto model = std::make_shared<Model>();
    std::string err;
    if (!model->load(path, err)) {
        m_error = err;
        return;
    }
    m_error.clear();

    const size_t slash = path.find_last_of("/\\");
    const std::string name = (slash == std::string::npos) ? path : path.substr(slash + 1);

    // Les modeles apparaissent en hauteur, de part et d'autre du cube : +3, -3, +6, -6, ... puis tombent.
    const size_t n = m_scene.models().size();
    const float side = (n % 2 == 0) ? 1.0f : -1.0f;
    const float x = side * 3.0f * static_cast<float>(n / 2 + 1);
    m_scene.createModel(std::move(model), name, x, 3.0f, 0.0f);
}

void Engine::fire() {
    float pos[3], fwd[3];
    m_camera.position(pos);
    m_camera.forward(fwd);
    m_audio.play2D(Sound::Shot, 0.8f);
    m_scene.emitNoise(pos, 1.0f, 0); // un tir s'entend de loin
    ShotResult shot;
    if (m_scene.shoot(pos, fwd, kFireRange, kFireDamage, kFireImpulse, &shot)) {
        m_hitFlash = 0.15f;
        m_audio.play(shot.destroyed ? Sound::Break : Sound::Impact, shot.position, shot.destroyed ? 1.0f : 0.7f);
    }
}

void Engine::loadEnemyTypes() {
    m_enemyWarnings.clear();
    std::vector<EnemyType> types;
    if (!::loadEnemyTypes("assets/enemies.ini", types, m_enemyWarnings)) types = defaultEnemyTypes();
    m_enemyTypes = std::move(types);
    if (m_selectedType >= m_enemyTypes.size()) m_selectedType = 0;
    m_scene.applyEnemyTypes(m_enemyTypes); // les ennemis deja presents prennent les nouvelles valeurs
}

void Engine::spawnEnemy() {
    if (m_enemyTypes.empty() || !checkPhysicsCapacity()) return;
    float pos[3], fwd[3];
    m_camera.position(pos);
    m_camera.forward(fwd);
    // 8 m devant, a l'horizontale ; le sol est cherche en tirant un rayon vers le bas
    float hx = fwd[0], hz = fwd[2];
    const float len = std::sqrt(hx * hx + hz * hz);
    if (len > 1e-3f) { hx /= len; hz /= len; } else { hx = 0.0f; hz = 1.0f; }
    const float origin[3] = {pos[0] + hx * 8.0f, pos[1] + 2.0f, pos[2] + hz * 8.0f}, down[3] = {0.0f, -1.0f, 0.0f};
    RayHit ground;
    if (!m_physics.raycast(origin, down, 60.0f, ground)) { m_error = "Pas de sol devant toi pour faire apparaitre un ennemi"; return; }
    m_error.clear();
    std::uniform_real_distribution<float> yawDist(-3.14159f, 3.14159f);
    m_scene.createEnemy(m_enemyTypes[m_selectedType], origin[0], ground.position[1] + 0.05f, origin[2], yawDist(m_rng));
}

void Engine::throwBox() {
    if (!checkPhysicsCapacity()) return;
    float pos[3], fwd[3];
    m_camera.position(pos);
    m_camera.forward(fwd);

    float start[3], velocity[3], spin[3];
    std::uniform_real_distribution<float> spinDist(-4.0f, 4.0f);
    for (int i = 0; i < 3; ++i) {
        start[i]    = pos[i] + fwd[i] * 3.0f;
        velocity[i] = fwd[i] * kThrowSpeed;
        spin[i]     = spinDist(m_rng);
    }
    m_error.clear();
    m_scene.createBox(start, velocity, spin, kBoxHalfSize, kBoxColors[m_throwCount++ % 6]);
}
