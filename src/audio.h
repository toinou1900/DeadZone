// DeadZone Engine - audio (miniaudio) : sons 3D positionnes dans la scene
#pragma once

#include <cstdint>
#include <memory>

// Sons du moteur. Chacun est genere par le code au demarrage ; pour utiliser un vrai son, deposer un fichier
// `assets/sounds/<nom>.wav` (noms : shot, impact, break, step, land) : il remplace alors le son genere.
enum class Sound { Shot, Impact, Break, Footstep, Land, Count };

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&)            = delete;
    Audio& operator=(const Audio&) = delete;

    // Ouvre le peripherique audio par defaut. Retourne false s'il n'y en a pas (le jeu continue alors sans son).
    // `useDevice = false` : pas de peripherique, le mixage se fait a la demande avec mixOffline() (tests).
    bool init(bool useDevice = true);
    void shutdown();
    bool initialized() const;

    // Oreilles du joueur : position et direction du regard (vecteur unitaire), repere du monde du moteur (+Y en haut).
    void setListener(const float position[3], const float forward[3]);

    // Joue un son positionne dans l'espace (volume 0..1, hauteur 1 = normale). Plusieurs exemplaires peuvent jouer en
    // meme temps ; au-dela du nombre de voix prevu, le plus ancien est coupe.
    void play(Sound id, const float position[3], float volume = 1.0f, float pitch = 1.0f);
    // Joue un son non positionne (interface, tir du joueur...).
    void play2D(Sound id, float volume = 1.0f, float pitch = 1.0f);

    void  setMasterVolume(float volume); // 0 = muet
    float masterVolume() const;

    unsigned activeVoices() const;                        // nombre de sons en cours de lecture
    void     mixOffline(float* stereoOut, uint32_t frames); // tests : mixe `frames` images stereo (si init(false))

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
