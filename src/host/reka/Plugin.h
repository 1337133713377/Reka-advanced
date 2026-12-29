// L'hôte de plugins de REKA (reaper_mixer/native/reka-host), repris tel quel : interface commune aux formats VST2 et
// VST3. Windows seulement. Écarts avec l'original : la classe VST3 se retrouve aussi par `hash`, une entrée mono reçoit
// les deux côtés, et chaque plugin prévient son propre hôte (HostHooks) de sa latence et de sa taille.
//
// Fils d'exécution :
//   - fil principal (fenêtres) : chargement, préparation, réglages, interface ;
//   - fil audio (callback de Voicemeeter) : process() seulement.
// Un plugin n'est traité qu'une fois préparé.
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace c1202::native {

struct PluginDesc {
    std::string format;  // "VST2" ou "VST3"
    std::string path;    // UTF-8
    std::string uid;     // VST2 : identifiant (plugins « shell ») ; VST3 : classe (hex)
    std::string name;
    std::string vendor;
    int hash = 0, oldHash = 0;  // VST3 : identifiant de la classe dans le catalogue (0 : inconnu)
};

// Liens du plugin vers l'hôte.
struct HostHooks {
    std::function<void(int width, int height)> resizeEditor;  // fil principal
    std::function<void()> latencyChanged;                     // n'importe quel fil
};

class Plugin {
public:
    virtual ~Plugin() = default;
    HostHooks hooks;

    const PluginDesc& desc() const { return desc_; }

    // ---- fil principal
    // (Re)prépare le traitement ; false si le plugin refuse ces réglages.
    virtual bool prepare(double sampleRate, int maxBlock) = 0;
    virtual void unprepare() = 0;
    virtual int latency() const = 0;
    virtual bool getState(std::vector<uint8_t>& out) = 0;
    virtual bool setState(const std::vector<uint8_t>& data) = 0;
    virtual bool hasEditor() const = 0;
    // Ouvre l'interface dans `parent` ; renvoie sa taille.
    virtual bool openEditor(HWND parent, int& width, int& height) = 0;
    virtual bool canResizeEditor() const { return false; }
    virtual void constrainEditor(int&, int&) {}
    virtual void editorResized(int, int) {}  // la fenêtre a pris cette taille
    virtual void closeEditor() = 0;
    virtual void editorIdle() {}

    // ---- fil audio : stéréo, numSamples <= maxBlock de prepare()
    virtual void process(float* const* in, float* const* out, int numSamples) = 0;

    bool isPrepared() const { return prepared_.load(std::memory_order_acquire); }
    double preparedRate() const { return preparedRate_; }
    int preparedBlock() const { return preparedBlock_; }

protected:
    PluginDesc desc_;
    std::atomic<bool> prepared_{false};
    double preparedRate_ = 0;
    int preparedBlock_ = 0;
};

std::unique_ptr<Plugin> loadVst2(const PluginDesc& desc, std::string& error);
std::unique_ptr<Plugin> loadVst3(const PluginDesc& desc, std::string& error);
std::unique_ptr<Plugin> loadPlugin(const PluginDesc& desc, std::string& error);  // l'un ou l'autre

// ---- utilitaires
std::wstring widen(const std::string& utf8);
std::string fileStem(const std::string& path);

}  // namespace c1202::native
