#include "ai.h"

#include "physics.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi        = 3.14159265358979f;
constexpr float kDegToRad  = kPi / 180.0f;
constexpr float kMaxSearch = 20.0f; // secondes : au-dela, il renonce a rejoindre un endroit qu'il n'arrive pas a atteindre

float wrapAngle(float a) { // ramene un angle dans [-pi, pi]
    while (a >  kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

bool hostile(int teamA, int teamB) { return teamA != teamB; }

void setColor(entt::registry& registry, entt::entity e, AIState state) {
    BoxRenderer* box = registry.try_get<BoxRenderer>(e);
    if (!box) return;
    static const float colors[4][3] = {
        {0.45f, 0.75f, 0.45f}, // inactif : vert
        {0.95f, 0.80f, 0.25f}, // alerte : jaune
        {0.90f, 0.20f, 0.20f}, // poursuite : rouge
        {0.95f, 0.55f, 0.20f}, // recherche : orange
    };
    const float* c = colors[static_cast<int>(state)];
    box->color[0] = c[0]; box->color[1] = c[1]; box->color[2] = c[2];
}

struct TargetInfo {
    entt::entity entity;
    float        position[3];
    int          team;
};

} // namespace

const char* aiStateName(AIState state) {
    switch (state) {
    case AIState::Idle:   return "inactif";
    case AIState::Alert:  return "alerte";
    case AIState::Chase:  return "poursuite";
    case AIState::Search: return "recherche";
    }
    return "?";
}

void aiSystem(entt::registry& registry, Physics& physics, const std::vector<NoiseEvent>& noises, float dt) {
    // Cibles possibles : toute entite qui a une equipe (le joueur, les autres ennemis...)
    std::vector<TargetInfo> targets;
    registry.view<Team, Transform>().each([&](entt::entity e, const Team& team, const Transform& t) {
        targets.push_back({e, {t.position[0], t.position[1], t.position[2]}, team.id});
    });

    registry.view<Enemy, Brain, Perception, Locomotion, Team, Transform, CharacterBody>().each(
        [&](entt::entity self, const Enemy&, Brain& brain, const Perception& perc, Locomotion& loco, const Team& team,
            const Transform& tr, const CharacterBody& cb) {
        if (cb.body == CharacterBody::kNoBody) return; // son corps n'existe pas encore

        const float eye[3] = {tr.position[0], tr.position[1] - (cb.halfHeight + cb.radius) + perc.eyeHeight, tr.position[2]};
        brain.stateTime += dt;

        // ---- 1) Vue : un regard toutes les `reactionTime` secondes
        brain.thinkTimer -= dt;
        if (brain.thinkTimer <= 0.0f) {
            brain.thinkTimer = std::max(0.0f, perc.reactionTime);
            const float fx = std::sin(loco.yaw), fz = std::cos(loco.yaw);
            const float cosHalfFov = std::cos(0.5f * perc.sightFov * kDegToRad);

            const TargetInfo* best = nullptr;
            float bestDist = 1e30f;
            for (const TargetInfo& t : targets) {
                if (t.entity == self || !hostile(team.id, t.team)) continue;
                const float dx = t.position[0] - eye[0], dy = t.position[1] - eye[1], dz = t.position[2] - eye[2];
                const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist > perc.sightRange || dist >= bestDist) continue;
                const float horizontal = std::sqrt(dx * dx + dz * dz);
                if (horizontal > 1e-3f && (dx * fx + dz * fz) / horizontal < cosHalfFov) continue; // hors du champ de vision
                if (!physics.lineOfSight(eye, t.position)) continue;                                // cache par un obstacle
                best = &t; bestDist = dist;
            }
            if (best) {
                brain.target = best->entity;
                for (int i = 0; i < 3; ++i) brain.lastKnown[i] = best->position[i];
                brain.hasLastKnown = true;
                brain.canSeeTarget = true;
                if (brain.state != AIState::Chase) { brain.state = AIState::Chase; brain.stateTime = 0.0f; brain.waitTime = 0.0f; }
            } else {
                brain.canSeeTarget = false;
                if (brain.state == AIState::Chase) { // il vient de perdre sa cible : il va voir ou elle etait
                    brain.state = AIState::Search; brain.stateTime = 0.0f; brain.waitTime = 0.0f;
                }
            }
        }
        // Entre deux regards il ne "triche" pas : il va vers le dernier endroit ou il a vu sa cible (un ennemi lent
        // a reagir poursuit donc une position un peu perimee).
        if (brain.state == AIState::Chase && !registry.valid(brain.target)) { // la cible a disparu (detruite)
            brain.state = AIState::Search; brain.stateTime = 0.0f; brain.waitTime = 0.0f; brain.canSeeTarget = false;
        }

        // ---- 2) Ouie : un bruit assez fort et assez proche le met en alerte (sauf s'il poursuit deja quelqu'un)
        if (brain.state != AIState::Chase) {
            const NoiseEvent* heard = nullptr;
            float bestMargin = -1e30f;
            for (const NoiseEvent& n : noises) {
                if (n.sourceTeam == team.id) continue; // les allies ne l'alertent pas
                const float dx = n.position[0] - eye[0], dy = n.position[1] - eye[1], dz = n.position[2] - eye[2];
                const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                const float audible = perc.hearingRange * n.loudness;
                if (dist <= audible && audible - dist > bestMargin) { heard = &n; bestMargin = audible - dist; }
            }
            if (heard) {
                for (int i = 0; i < 3; ++i) brain.lastKnown[i] = heard->position[i];
                brain.hasLastKnown = true;
                brain.state = AIState::Alert; brain.stateTime = 0.0f; brain.waitTime = 0.0f;
            }
        }

        // ---- 3) Comportement : ou aller, a quelle vitesse
        float speed = 0.0f;
        bool  hasGoal = false;
        float gx = 0.0f, gz = 0.0f;
        bool  arrived = false;
        if (brain.state != AIState::Idle && brain.hasLastKnown) {
            hasGoal = true;
            gx = brain.lastKnown[0] - tr.position[0];
            gz = brain.lastKnown[2] - tr.position[2];
            const float dist = std::sqrt(gx * gx + gz * gz);
            arrived = dist <= loco.stopDistance;
            speed = (brain.state == AIState::Chase) ? loco.runSpeed : loco.walkSpeed;
        }
        if (arrived && (brain.state == AIState::Alert || brain.state == AIState::Search)) {
            brain.waitTime += dt;                        // il regarde autour de lui, puis renonce
            if (brain.waitTime >= perc.forgetTime) {
                brain.state = AIState::Idle; brain.hasLastKnown = false; brain.target = entt::null;
                brain.stateTime = 0.0f; brain.waitTime = 0.0f; hasGoal = false;
            }
        } else if (!arrived) {
            brain.waitTime = 0.0f;
            if ((brain.state == AIState::Alert || brain.state == AIState::Search) && brain.stateTime > kMaxSearch) {
                brain.state = AIState::Idle; brain.hasLastKnown = false; brain.target = entt::null; hasGoal = false;
            }
        }

        // ---- 4) Deplacement : il se tourne vers son but (a sa vitesse de rotation), puis avance
        float vx = 0.0f, vz = 0.0f;
        if (hasGoal) {
            const float desiredYaw = std::atan2(gx, gz);
            const float error      = wrapAngle(desiredYaw - loco.yaw);
            const float maxTurn    = loco.turnSpeed * kDegToRad * dt;
            loco.yaw = wrapAngle(loco.yaw + std::max(-maxTurn, std::min(maxTurn, error)));
            if (!arrived) {
                const float remaining = wrapAngle(desiredYaw - loco.yaw);
                const float factor = std::max(0.0f, std::cos(remaining)); // il pivote d'abord, puis accelere
                vx = std::sin(loco.yaw) * speed * factor;
                vz = std::cos(loco.yaw) * speed * factor;
            }
        }
        physics.moveCharacter(cb.body, vx, vz, false, 0.0f, 3.0f);

        setColor(registry, self, brain.state);
    });
}
