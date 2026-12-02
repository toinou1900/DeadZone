// DeadZone Engine - types d'ennemis : des donnees pures, lues dans assets/enemies.ini (rechargeable avec F5)
#pragma once

#include "components.h"

#include <string>
#include <vector>

// Un "modele" d'ennemi : tout ce qui differencie une sentinelle d'un rodeur.
struct EnemyType {
    std::string name = "Ennemi";
    int         team = 1;
    float       health = 5.0f;
    float       radius = 0.4f;      // taille de la capsule (m) : prise en compte a l'apparition seulement
    float       halfHeight = 0.5f;
    Perception  perception;
    Locomotion  locomotion;
};

// Les types fournis par defaut (utilises si assets/enemies.ini est absent).
std::vector<EnemyType> defaultEnemyTypes();

// Lit des types depuis un texte au format INI : [Nom] puis `cle = valeur`. Les lignes commencant par # ou ; sont
// ignorees. Les problemes (cle inconnue, valeur invalide) sont ajoutes a `warnings` sans interrompre la lecture.
// Retourne false s'il n'y a aucun type valide.
bool parseEnemyTypes(const std::string& text, std::vector<EnemyType>& out, std::vector<std::string>& warnings);

// Lit un fichier. Retourne false (et un avertissement) si le fichier est absent ou ne contient aucun type.
bool loadEnemyTypes(const std::string& path, std::vector<EnemyType>& out, std::vector<std::string>& warnings);
