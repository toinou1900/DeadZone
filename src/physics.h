// DeadZone Engine - moteur physique (Jolt Physics) : corps rigides en boite, gravite, collisions
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

struct BoxBodyDesc {
    float position[3]        = {0.0f, 0.0f, 0.0f};
    float rotation[4]        = {0.0f, 0.0f, 0.0f, 1.0f}; // quaternion x, y, z, w
    float halfExtents[3]     = {0.5f, 0.5f, 0.5f};
    bool  dynamic            = true;                      // false : corps fixe
    float friction           = 0.5f;
    float restitution        = 0.3f;
    float linearVelocity[3]  = {0.0f, 0.0f, 0.0f};
    float angularVelocity[3] = {0.0f, 0.0f, 0.0f};
};

// Personnage en capsule. `position` = position des PIEDS.
struct CharacterDesc {
    float position[3] = {0.0f, 0.0f, 0.0f};
    float radius      = 0.4f;
    float halfHeight  = 0.5f; // demi-hauteur du cylindre ; hauteur totale = 2 * (halfHeight + radius)
    float mass        = 70.0f;
    // Force maximale (newtons) avec laquelle il peut pousser les objets : un caisson leger bouge, un gros bloc non.
    float maxPushForce = 3000.0f;
};

// Resultat d'un tir de rayon.
struct RayHit {
    uint32_t body        = 0xFFFFFFFFu; // corps touche
    float    position[3] = {0.0f, 0.0f, 0.0f}; // point d'impact (repere du monde)
    float    normal[3]   = {0.0f, 1.0f, 0.0f}; // normale de la surface touchee
    float    distance    = 0.0f;
};

// Options d'un tir de rayon : quels personnages ignorer.
struct RayFilter {
    bool     ignoreAllCharacters = true;        // vrai : aucun personnage n'est touche (lignes de vue, joueur lui-meme)
    uint32_t ignoreCharacter     = 0xFFFFFFFFu; // sinon : on ignore seulement ce personnage (le tireur)
};

// Un choc entre deux corps (un seul evenement par nouveau contact).
struct ContactEvent {
    float position[3] = {0.0f, 0.0f, 0.0f}; // point de contact (repere du monde)
    float speed       = 0.0f;               // vitesse relative d'impact le long de la normale (m/s)
};

class Physics {
public:
    static constexpr uint32_t kInvalidBody = 0xFFFFFFFFu;
    static constexpr uint32_t kMaxBodies   = 10240; // nombre maximal de corps simultanes (fixe a l'initialisation)

    Physics();
    ~Physics();
    Physics(const Physics&)            = delete;
    Physics& operator=(const Physics&) = delete;

    bool init();
    void shutdown(); // detruit tous les corps

    // Cree un corps en boite. Retourne kInvalidBody si le moteur est plein (kMaxBodies corps).
    uint32_t createBox(const BoxBodyDesc& desc);
    void     destroyBody(uint32_t body);

    // Fait avancer la simulation de `dt` secondes reelles, par pas fixes de 1/60 s (resultat reproductible,
    // quel que soit le nombre d'images par seconde). Retourne le nombre de pas effectues (souvent 0 a haut FPS).
    int update(float dt);

    // Fraction (0..1) du pas suivant deja ecoulee : sert a interpoler l'affichage entre les deux derniers etats.
    float interpolationAlpha() const;

    // Position et orientation (quaternion x, y, z, w) d'un corps. Retourne false si le corps n'existe pas.
    bool getTransform(uint32_t body, float position[3], float rotation[4]) const;

    uint32_t bodyCount() const;

    // Recupere (et vide) les chocs survenus depuis le dernier appel : ceux dont la vitesse d'impact depasse ~1 m/s.
    // Sert a jouer les sons d'impact. Au plus 512 evenements sont gardes entre deux appels.
    void collectContacts(std::vector<ContactEvent>& out);

    // Tire un rayon (direction unitaire) et retourne le premier corps touche dans `maxDistance`.
    // Par defaut les personnages sont ignores (le joueur ne se touche pas lui-meme) ; voir RayFilter.
    bool raycast(const float origin[3], const float direction[3], float maxDistance, RayHit& hit,
                 const RayFilter& filter = RayFilter()) const;

    // Vrai si aucun corps (hors personnages) ne se trouve entre les deux points : sert a la vue des ennemis.
    bool lineOfSight(const float from[3], const float to[3]) const;

    // Applique une impulsion (N.s) a un corps dynamique, au point donne (repere du monde) : il est pousse et peut tourner.
    void applyImpulse(uint32_t body, const float impulse[3], const float point[3]);

    // ---- Personnages (capsule qui marche, saute, pousse les objets ; ne bascule jamais)
    // Un personnage est aussi un corps : il compte dans bodyCount(). Retourne kInvalidBody si le moteur est plein.
    uint32_t createCharacter(const CharacterDesc& desc);
    void     destroyCharacter(uint32_t character);

    // Applique une commande de deplacement : vitesse horizontale souhaitee (m/s, repere du monde), saut eventuel.
    // Au sol, la vitesse est appliquee directement ; en l'air elle est rejointe progressivement (`airControl`).
    // A appeler a chaque image, avant update(). La commande est appliquee a chaque pas de simulation.
    // Le personnage est "cinematique" (Jolt CharacterVirtual) : les objets ne le repoussent pas, il glisse le long
    // des obstacles, monte les marches et pousse les objets avec une force limitee.
    void moveCharacter(uint32_t character, float vx, float vz, bool jump, float jumpSpeed, float airControl);

    bool characterOnGround(uint32_t character) const;
    uint32_t characterBodyId(uint32_t character) const; // corps "interieur" du personnage (pour reconnaitre un tir)
    bool getCharacterPosition(uint32_t character, float feet[3]) const; // position des pieds
    void teleportCharacter(uint32_t character, const float feet[3]);    // deplace les pieds, annule la vitesse

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
