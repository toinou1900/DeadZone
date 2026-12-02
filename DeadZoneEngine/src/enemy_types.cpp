#include "enemy_types.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

bool parseFloat(const std::string& text, float& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    const float v = std::strtof(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0') return false;
    out = v;
    return true;
}

// Applique `cle = valeur` a un type. Retourne false si la cle est inconnue.
bool setKey(EnemyType& t, const std::string& key, float v) {
    if (key == "team")          { t.team = static_cast<int>(v);        return true; }
    if (key == "health")        { t.health = v;                        return true; }
    if (key == "radius")        { t.radius = v;                        return true; }
    if (key == "half_height")   { t.halfHeight = v;                    return true; }
    if (key == "sight_range")   { t.perception.sightRange = v;         return true; }
    if (key == "sight_fov")     { t.perception.sightFov = v;           return true; }
    if (key == "eye_height")    { t.perception.eyeHeight = v;          return true; }
    if (key == "hearing_range") { t.perception.hearingRange = v;       return true; }
    if (key == "reaction_time") { t.perception.reactionTime = v;       return true; }
    if (key == "forget_time")   { t.perception.forgetTime = v;         return true; }
    if (key == "walk_speed")    { t.locomotion.walkSpeed = v;          return true; }
    if (key == "run_speed")     { t.locomotion.runSpeed = v;           return true; }
    if (key == "turn_speed")    { t.locomotion.turnSpeed = v;          return true; }
    if (key == "stop_distance") { t.locomotion.stopDistance = v;       return true; }
    return false;
}

} // namespace

std::vector<EnemyType> defaultEnemyTypes() {
    std::vector<EnemyType> types;
    {   // Sentinelle : voit tres loin mais dans un champ etroit, lente, peu attentive aux bruits
        EnemyType t; t.name = "Sentinelle"; t.health = 8.0f;
        t.perception.sightRange = 40.0f; t.perception.sightFov = 60.0f; t.perception.hearingRange = 10.0f;
        t.locomotion.walkSpeed = 1.5f; t.locomotion.runSpeed = 4.0f; t.locomotion.turnSpeed = 120.0f;
        types.push_back(t);
    }
    {   // Rodeur : voit peu mais entend tout, rapide
        EnemyType t; t.name = "Rodeur"; t.health = 4.0f;
        t.perception.sightRange = 14.0f; t.perception.sightFov = 150.0f; t.perception.hearingRange = 35.0f;
        t.locomotion.walkSpeed = 2.5f; t.locomotion.runSpeed = 6.5f; t.locomotion.turnSpeed = 360.0f;
        types.push_back(t);
    }
    {   // Sourd : voit normalement mais n'entend presque rien
        EnemyType t; t.name = "Sourd"; t.health = 5.0f;
        t.perception.sightRange = 25.0f; t.perception.sightFov = 110.0f; t.perception.hearingRange = 3.0f;
        types.push_back(t);
    }
    return types;
}

bool parseEnemyTypes(const std::string& text, std::vector<EnemyType>& out, std::vector<std::string>& warnings) {
    std::vector<EnemyType> result;
    std::istringstream stream(text);
    std::string line;
    int lineNumber = 0;
    bool inSection = false;
    while (std::getline(stream, line)) {
        ++lineNumber;
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line.front() == '[') {
            if (line.back() != ']' || line.size() < 3) {
                warnings.push_back("ligne " + std::to_string(lineNumber) + " : section mal formee : " + line);
                inSection = false;
                continue;
            }
            EnemyType t;
            t.name = trim(line.substr(1, line.size() - 2));
            result.push_back(t);
            inSection = true;
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            warnings.push_back("ligne " + std::to_string(lineNumber) + " : attendu `cle = valeur` : " + line);
            continue;
        }
        if (!inSection) {
            warnings.push_back("ligne " + std::to_string(lineNumber) + " : parametre hors section : " + line);
            continue;
        }
        const std::string key = trim(line.substr(0, eq));
        const std::string val = trim(line.substr(eq + 1));
        float v = 0.0f;
        if (!parseFloat(val, v)) {
            warnings.push_back("ligne " + std::to_string(lineNumber) + " : valeur invalide pour " + key + " : " + val);
            continue;
        }
        if (!setKey(result.back(), key, v))
            warnings.push_back("ligne " + std::to_string(lineNumber) + " : parametre inconnu : " + key);
    }
    if (result.empty()) return false;
    out = std::move(result);
    return true;
}

bool loadEnemyTypes(const std::string& path, std::vector<EnemyType>& out, std::vector<std::string>& warnings) {
    std::ifstream f(path);
    if (!f) {
        warnings.push_back("fichier introuvable : " + path + " (types par defaut utilises)");
        return false;
    }
    std::stringstream buffer;
    buffer << f.rdbuf();
    if (!parseEnemyTypes(buffer.str(), out, warnings)) {
        warnings.push_back("aucun type d'ennemi valide dans " + path);
        return false;
    }
    return true;
}
