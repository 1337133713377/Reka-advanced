#pragma once

#include "Theme.h"
#include "host/Updater.h"

namespace c1202::ui
{
// Fenêtre « Mise à jour » : version en ligne, nouveautés, puis installer, télécharger soi-même, plus tard, ou
// ignorer cette version.
class UpdatePanel final : public juce::Component, private juce::Timer
{
public:
    explicit UpdatePanel (Updater&);
    ~UpdatePanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;

    std::function<void()> onClose, onRestart; // onRestart : le nouveau programme est en place
    std::function<void (int build)> onSkip;

private:
    void timerCallback() override { refresh(); }
    void refresh();

    Updater& updater;
    juce::SharedResourcePointer<Brand> brand;
    juce::Label title, versions, message;
    juce::TextEditor notes;
    double fraction = 0.0;
    juce::ProgressBar progress { fraction };
    juce::TextButton skip { utf8 ("Ignorer cette version") }, later { "Plus tard" }, browser { "Navigateur" }, install { utf8 ("Mettre à jour") };
    bool restarting = false;
};
} // namespace c1202::ui
