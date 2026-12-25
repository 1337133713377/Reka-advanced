// Joue un son sur la sortie par défaut du système, comme n'importe quel programme : il ne passe pas par la
// console, ni par ses enregistrements.
#pragma once

#include <memory>
#include <vector>

namespace c1202
{
class SystemSound
{
public:
    virtual ~SystemSound() = default; // coupe le son s'il n'est pas fini

    // `stereo` : gauche et droite entrelacées. Rend la main aussitôt ; nul s'il n'y a pas de sortie.
    static std::unique_ptr<SystemSound> play (std::vector<float> stereo, int sampleRate);
};

// Fichier WAV 16 bits complet, en mémoire : ce que lit Windows.
std::vector<char> wavInMemory (const std::vector<float>& stereo, int sampleRate);
} // namespace c1202
