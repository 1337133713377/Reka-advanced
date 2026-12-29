#pragma once

#include <string>

namespace c1202
{
// Effet stéréo hébergé dans un slot : plugin VST ou effet interne.
class IRackEffect
{
public:
    virtual ~IRackEffect() = default;

    virtual std::string name() const = 0;
    // Qui fait tourner le plugin, pour le journal du son : « REKA » ou « JUCE ». Vide pour un effet interne.
    virtual const char* host() const noexcept { return ""; }

    // Thread de messages, traitement audio suspendu.
    virtual void prepare (double sampleRate, int maxBlockSize) = 0;

    // Vrai pour un effet dont la durée de calcul n'est pas garantie : un plugin. Son rack travaille alors à part,
    // avec un peu d'avance, pour qu'un retard ne s'entende pas.
    virtual bool mayStall() const noexcept { return false; }

    // Thread audio, ou celui du rack. Le résultat remplace l'entrée ; le mixage dry/wet est fait par le slot.
    virtual void process (float* const* stereo, int numSamples) noexcept = 0;
    // Vrai si le dernier process() n'a rien fait, parce que l'effet se reconfigure. Le slot met alors le signal d'origine,
    // aligné, sans que le passage claque.
    virtual bool skippedLast() const noexcept { return false; }

    // Tout thread.
    virtual int latencySamples() const noexcept = 0;

    // Thread de messages : état opaque à enregistrer dans la scène (base64 pour un plugin).
    virtual std::string saveState() { return {}; }
    // Faux : saveState() rendrait encore la même chose que la dernière fois.
    virtual bool stateMayHaveChanged() const noexcept { return true; }
};
} // namespace c1202
