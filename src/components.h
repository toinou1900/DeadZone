// DeadZone Engine - composants ECS : de simples donnees, sans logique.
// Une entite = un identifiant auquel on attache des composants (voir scene.h).
#pragma once

#include "model.h"

#include <entt/entt.hpp>

#include <cstdint>
#include <memory>
#include <string>

// Nom lisible (affichage, debug).
struct Name {
    std::string value;
};

// Position / orientation (quaternion x, y, z, w) / echelle dans le monde.
struct Transform {
    float position[3] = {0.0f, 0.0f, 0.0f};
    float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float scale[3]    = {1.0f, 1.0f, 1.0f};
};

// Rotation continue, en radians par seconde, autour de chaque axe (ignoree pour les entites qui ont un RigidBody).
struct Spin {
    float speed[3] = {0.0f, 0.0f, 0.0f};
};

// Deux derniers etats calcules par la physique (elle avance par pas fixes de 1/60 s). On dessine un etat
// interpole entre les deux : sans cela, a 200 FPS le mouvement avancerait par a-coups de 1/60 s.
struct PhysicsState {
    bool  valid           = false;
    float prevPosition[3] = {0.0f, 0.0f, 0.0f};
    float prevRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float position[3]     = {0.0f, 0.0f, 0.0f};
    float rotation[4]     = {0.0f, 0.0f, 0.0f, 1.0f};
};

// Corps physique (collision en boite). Le corps est cree dans le moteur physique au premier tour de
// boucle ; ensuite, pour un corps dynamique, c'est la physique qui pilote le Transform de l'entite.
struct RigidBody {
    static constexpr uint32_t kNoBody = 0xFFFFFFFFu;

    bool     dynamic         = true;                    // false : fixe (sol, murs)
    float    halfExtents[3]  = {1.0f, 1.0f, 1.0f};      // demi-dimensions de la boite, avant echelle du Transform
    float    friction        = 0.5f;
    float    restitution     = 0.3f;                    // rebond : 0 = aucun, 1 = parfait
    float    linearVelocity[3]  = {0.0f, 0.0f, 0.0f};   // vitesse initiale
    float    angularVelocity[3] = {0.0f, 0.0f, 0.0f};   // rotation initiale (rad/s)
    uint32_t body            = kNoBody;                 // identifiant dans le moteur physique (rempli par le systeme)
    PhysicsState state;                                 // rempli par le systeme (interpolation)
};

// Personnage physique en capsule (un joueur, un PNJ...). Le Transform de l'entite est le centre de la capsule.
// Hauteur totale = 2 * (halfHeight + radius). Le personnage marche, saute, pousse les objets et ne tombe pas du sol.
struct CharacterBody {
    static constexpr uint32_t kNoBody = 0xFFFFFFFFu;

    float    radius     = 0.4f;
    float    halfHeight = 0.5f;   // demi-hauteur de la partie cylindrique (entre les deux demi-spheres)
    float    mass       = 70.0f;
    uint32_t body       = kNoBody; // identifiant dans le moteur physique (rempli par le systeme)
    PhysicsState state;
};

// Controle d'un personnage par le joueur : l'entree (clavier) est ecrite dans les champs `input*`, le systeme
// transforme cela en deplacement. Necessite un CharacterBody.
struct Player {
    float walkSpeed   = 5.0f;   // m/s
    float sprintSpeed = 9.0f;
    float jumpSpeed   = 5.0f;   // vitesse verticale au saut (hauteur ~ v^2 / 2g = 1,3 m)
    float airControl  = 3.0f;   // 0 = aucun controle en l'air ; plus grand = plus reactif
    float eyeHeight   = 1.6f;   // hauteur des yeux au-dessus des pieds
    float spawn[3]    = {0.0f, 0.0f, 0.0f}; // position des pieds a la reapparition (si on tombe du monde)

    // Entree (ecrite par le moteur a chaque image)
    float inputForward = 0.0f;  // -1..1 (avant / arriere)
    float inputRight   = 0.0f;  // -1..1
    float inputYaw     = 0.0f;  // direction du regard (radians)
    bool  inputSprint  = false;
    bool  inputJump    = false;

    bool  onGround     = false; // resultat : le joueur est-il au sol ?
};

// Dessine un modele 3D. Le modele est partage : plusieurs entites peuvent utiliser le meme.
struct MeshRenderer {
    std::shared_ptr<Model> model;
};

// Dessine le cube de test, colore par sommets (composant "etiquette", sans donnee).
struct CubeRenderer {};

// Dessine une boite eclairee de couleur unie (taille = Transform.scale). `checker` : motif en damier,
// repete `repeat` fois, pour mieux voir le mouvement (sol).
struct BoxRenderer {
    float color[4] = {0.8f, 0.8f, 0.8f, 1.0f};
    bool  checker  = false;
    float repeat   = 1.0f;
};

// Points de vie : un tir en retire ; a zero ou moins, l'entite est detruite.
struct Health {
    float hp = 3.0f;
};

// Duree de vie : l'entite est detruite quand `remaining` (secondes) arrive a zero (marques d'impact...).
struct Lifetime {
    float remaining = 1.0f;
};

// ------------------------------------------------------------------ Intelligence artificielle (ennemis, bots)
// Tout est exprime en unites "humaines" (metres, degres, secondes) et en donnees pures : un fichier (enemies.ini),
// puis l'editeur, n'auront qu'a modifier ces champs.

// Equipe : deux entites d'equipes differentes sont hostiles. Le joueur est dans l'equipe 0.
struct Team {
    int id = 0;
};

// Ce que l'entite voit et entend.
struct Perception {
    float sightRange   = 25.0f;  // distance maximale de vue (m)
    float sightFov     = 110.0f; // champ de vision horizontal total (degres)
    float eyeHeight    = 1.6f;   // hauteur des yeux au-dessus des pieds (m)
    float hearingRange = 18.0f;  // distance a laquelle un bruit de volume 1 (un tir) est entendu (m) ; un bruit de volume 0,25 l'est 4 fois moins loin
    float reactionTime = 0.15f;  // intervalle entre deux regards (s) : plus il est grand, plus l'ennemi reagit lentement
    float forgetTime   = 5.0f;   // duree pendant laquelle il cherche, une fois arrive au dernier endroit connu, avant de renoncer (s)
};

// Deplacement. Le type decrit le mode de locomotion (d'autres viendront : rampant, volant...).
struct Locomotion {
    enum class Type { Walker };       // marche sur le sol
    Type  type         = Type::Walker;
    float walkSpeed    = 2.0f;        // m/s (alerte, recherche)
    float runSpeed     = 5.0f;        // m/s (poursuite)
    float turnSpeed    = 240.0f;      // degres par seconde
    float stopDistance = 1.2f;        // distance a laquelle il s'arrete devant sa cible / le point a atteindre (m)
    float yaw          = 0.0f;        // orientation actuelle (radians) : 0 = regarde vers +Z, comme la camera
};

enum class AIState { Idle, Alert, Chase, Search };

// Etat mental d'un ennemi : ce qu'il fait et ce qu'il sait.
struct Brain {
    AIState      state          = AIState::Idle;
    entt::entity target         = entt::null; // derniere cible vue
    float        lastKnown[3]   = {0.0f, 0.0f, 0.0f}; // dernier endroit ou il a vu / entendu quelque chose
    bool         hasLastKnown   = false;
    bool         canSeeTarget   = false;
    float        stateTime      = 0.0f;       // temps passe dans l'etat actuel
    float        waitTime       = 0.0f;       // temps passe arrive au but, a attendre
    float        thinkTimer     = 0.0f;       // compte a rebours jusqu'au prochain regard
};

// Marque une entite comme ennemi ; `type` est le nom du type dans enemies.ini.
struct Enemy {
    std::string type;
};
