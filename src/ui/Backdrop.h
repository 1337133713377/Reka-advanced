// L'image de fond de la fenêtre principale.
//
// Lire, cadrer et flouter se font sur un fil à part, de la priorité la plus basse : il ne passe jamais devant le son, ni
// devant l'interface. L'image prête a la taille exacte de l'écran ; la dessiner n'est plus qu'une copie.
#pragma once

#include "Theme.h"
#include "control/Wallpaper.h"

#include <mutex>

namespace c1202::ui
{
class Backdrop final : private juce::Thread, private juce::AsyncUpdater, private juce::Timer
{
public:
    // `wallpaper` : les réglages, tenus à jour ici. `folder` : là où l'image choisie est copiée.
    Backdrop (Wallpaper& wallpaper, const juce::File& folder);
    ~Backdrop() override;

    static const char* patterns() { return "*.png;*.jpg;*.jpeg;*.webp;*.gif"; }
    void choose (const juce::File&); // la réponse arrive par onChange, et problem() si elle est refusée
    void clear();
    void adjust (const Wallpaper& look); // flou, assombrissement et opacité ; le nom de l'image est ignoré
    void themeChanged() { request(); }

    // Dessine l'image, si elle est prête. Sinon, ne fait rien et rend faux.
    bool paint (juce::Graphics&, juce::Rectangle<int> area);
    const juce::Image& picture() const noexcept { return shown; } // telle qu'affichée ; nulle : pas d'image
    const Wallpaper& settings() const noexcept { return wallpaper; }
    const juce::String& problem() const noexcept { return trouble; }
    bool isLoading() const noexcept { return loading; }

    std::function<void()> onChange; // à redessiner
    std::function<void()> onChoice; // une autre image, ou plus d'image : à enregistrer

private:
    struct Job
    {
        juce::File load;      // à lire d'abord ; aucun : la même image qu'avant
        bool install = false; // l'image vient d'être choisie : à copier si elle est lisible
        bool forget = false;  // plus d'image : oublier celle qui est en mémoire
        int width = 0, height = 0;
        float blur = 0.0f, darkness = 0.0f;
        std::uint32_t veil = 0;
        int removals = 0;
    };
    struct Result
    {
        juce::Image image;
        std::optional<std::string> installed;
        juce::String problem;
        int removals = 0;
    };

    void run() override;
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void request (const juce::File& load = {}, bool install = false);
    void updatePanels();

    Wallpaper& wallpaper;
    const juce::File folder;
    juce::Image shown;
    juce::String trouble;
    juce::Point<int> size; // en pixels de l'écran
    int removals = 0;      // compte les retraits : une image retirée pendant qu'on la préparait n'apparaît pas
    bool loading = false;

    std::mutex mutex;
    std::optional<Job> next;      // le dernier demandé remplace celui qui attendait
    std::optional<Result> result;
};
} // namespace c1202::ui
