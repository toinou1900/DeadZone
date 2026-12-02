// DeadZone Engine - intelligence artificielle : vue, ouie, memoire et deplacement des ennemis (et des bots)
#pragma once

#include "components.h"

#include <entt/entt.hpp>

#include <vector>

class Physics;

// Un bruit emis dans le monde : tir, pas, choc... `loudness` : 1 = tres fort (un tir), 0,25 = discret (un pas).
// Un ennemi l'entend s'il est plus proche que (hearingRange x loudness). `sourceTeam` : equipe de l'emetteur
// (ses allies ne reagissent pas), -1 = neutre (un objet qui tombe : tout le monde l'entend).
struct NoiseEvent {
    float position[3] = {0.0f, 0.0f, 0.0f};
    float loudness    = 1.0f;
    int   sourceTeam  = -1;
};

// Systeme : fait voir, entendre, decider et marcher tous les ennemis (entites Enemy + Brain + Perception + Locomotion).
// `noises` : les bruits emis depuis le dernier appel. A appeler une fois par image, avant la simulation physique.
void aiSystem(entt::registry& registry, Physics& physics, const std::vector<NoiseEvent>& noises, float dt);

const char* aiStateName(AIState state); // pour l'affichage
