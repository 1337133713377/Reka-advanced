// Mise à jour du programme par lui-même, comme REKA : lire la description en ligne, télécharger, vérifier la
// taille et l'empreinte, prendre la place du programme en cours. Windows interdit d'écraser un programme ouvert
// mais permet de le renommer : l'ancien devient « .old », effacé au lancement suivant.
#pragma once

#include "control/HeadphoneLibrary.h"
#include "control/UpdateInfo.h"

#include <juce_core/juce_core.h>

#include <mutex>
#include <thread>

namespace c1202
{
class Updater
{
public:
    Updater (BuildInfo, juce::File program);
    ~Updater();

    const BuildInfo& build() const noexcept { return current; }

    enum class Step { idle, checking, downloading, installed };
    struct Status
    {
        Step step = Step::idle;
        std::optional<UpdateInfo> update; // plus récente que la nôtre
        bool checked = false;             // le serveur a répondu au moins une fois
        std::size_t received = 0;         // octets
        std::string error;                // du dernier essai ; vide s'il a réussi ou a été annulé
    };
    Status status() const;

    // Tout revient aussitôt, le travail se fait dans un autre thread. Sans effet si l'un d'eux est en cours.
    void check();
    void install();
    void cancel(); // interrompt le téléchargement

    // Efface l'ancien programme. Faux s'il est encore ouvert : à retenter.
    static bool removePrevious (const juce::File& program);
    // Met `data` à la place de `program`. Si une étape échoue, l'ancien programme retrouve sa place. Rend l'erreur.
    static juce::String replaceProgram (const juce::File& program, const std::string& data);

private:
    struct Outcome { std::string error; bool installed = false; };
    void start (Step, std::function<Outcome (IWebFetcher&)> work);

    const BuildInfo current;
    const juce::File program;
    mutable std::mutex mutex;
    Status state;
    bool cancelled = false;
    std::shared_ptr<IWebFetcher> active;
    std::jthread worker;
};
} // namespace c1202
