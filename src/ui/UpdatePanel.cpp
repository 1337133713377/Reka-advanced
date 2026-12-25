#include "UpdatePanel.h"

namespace c1202::ui
{
UpdatePanel::UpdatePanel (Updater& u) : updater (u)
{
    title.setFont (font (18.0f, true));
    versions.setFont (font (14.0f));
    versions.setJustificationType (juce::Justification::topLeft);
    message.setFont (font (13.0f));
    message.setColour (juce::Label::textColourId, colour::dim);
    message.setJustificationType (juce::Justification::topLeft);
    message.setMinimumHorizontalScale (1.0f);
    notes.setMultiLine (true);
    notes.setReadOnly (true);
    notes.setFont (font (13.0f));
    install.setColour (juce::TextButton::buttonColourId, colour::brandGreen.darker (0.45f));
    progress.setColour (juce::ProgressBar::foregroundColourId, colour::brandGreen);
    progress.setColour (juce::ProgressBar::backgroundColourId, colour::groove);
    browser.setTooltip (utf8 ("Télécharger le programme avec le navigateur"));
    for (auto* child : std::initializer_list<juce::Component*> { &title, &versions, &message, &notes, &progress, &skip, &later, &browser, &install })
        addChildComponent (child);

    skip.onClick    = [this] { if (const auto s = updater.status(); s.update && onSkip) onSkip (s.update->build); };
    browser.onClick = [this] { if (const auto s = updater.status(); s.update) juce::URL (utf8 (s.update->url)).launchInDefaultBrowser(); };
    install.onClick = [this] { updater.status().update ? updater.install() : updater.check(); refresh(); };
    later.onClick   = [this]
    {
        if (updater.status().step == Updater::Step::downloading)
            updater.cancel();
        else if (onClose)
            onClose();
    };
    setSize (560, 330);
    refresh();
    startTimerHz (15);
}

UpdatePanel::~UpdatePanel()
{
    if (updater.status().step == Updater::Step::downloading)
        updater.cancel();
}

void UpdatePanel::refresh()
{
    using Step = Updater::Step;
    const auto s = updater.status();
    const auto& build = updater.build();
    const bool ready = s.update && s.step != Step::installed, busy = s.step == Step::downloading;

    juce::String heading, text;
    if (! build.canUpdate())
    {
        heading = utf8 ("Pas de mise à jour automatique");
        text    = utf8 ("Cette version a été compilée sur un ordinateur : elle se met à jour en compilant la suivante, comme l'explique le guide.");
    }
    else if (s.step == Step::installed)
    {
        heading = utf8 ("Mise à jour installée");
        text    = utf8 ("REKA Advanced redémarre...");
    }
    else if (s.update)
    {
        heading = utf8 ("Nouvelle version de REKA Advanced");
        text    = busy ? utf8 ("Téléchargement de la nouvelle version...")
                       : utf8 ("REKA Advanced va télécharger la nouvelle version, la vérifier, puis redémarrer dessus. Le son s'interrompt pendant quelques secondes. Vos réglages sont conservés.");
    }
    else if (s.step == Step::checking || (! s.checked && s.error.empty()))
        heading = utf8 ("Recherche d'une mise à jour...");
    else if (s.error.empty())
        heading = utf8 ("REKA Advanced est à jour");
    else
        heading = utf8 ("Recherche impossible");

    const bool problem = ! s.error.empty() && ! busy;
    if (problem)
        text = utf8 (s.error) + (s.update ? utf8 ("\nVous pouvez aussi le télécharger avec le navigateur.") : juce::String());
    message.setColour (juce::Label::textColourId, problem ? colour::ledYellow : colour::dim);

    title.setText (heading, juce::dontSendNotification);
    versions.setText ((s.update ? utf8 ("En ligne : ") + utf8 (s.update->describe()) + "\n" : juce::String()) + utf8 ("Installée : ") + utf8 (build.describe()), juce::dontSendNotification);
    message.setText (text, juce::dontSendNotification);
    if (const auto news = s.update ? utf8 (s.update->notes) : juce::String(); notes.getText() != news)
        notes.setText (news, false);
    fraction = s.update ? (double) s.received / (double) s.update->size : 0.0;

    for (auto* label : { &title, &versions, &message })
        label->setVisible (true);
    notes.setVisible (ready && ! s.update->notes.empty());
    progress.setVisible (busy);
    skip.setVisible (ready);
    skip.setEnabled (! busy);
    browser.setVisible (ready);
    install.setVisible (ready || (build.canUpdate() && problem));
    install.setEnabled (! busy);
    install.setButtonText (problem ? utf8 ("Réessayer") : utf8 ("Mettre à jour"));
    later.setVisible (s.step != Step::installed);
    later.setButtonText (busy ? "Annuler" : ready ? "Plus tard" : "Fermer");

    if (s.step == Step::installed && ! std::exchange (restarting, true) && onRestart)
        juce::MessageManager::callAsync (onRestart);
}

void UpdatePanel::resized()
{
    auto area = getLocalBounds().reduced (20, 16);
    auto buttons = area.removeFromBottom (30);
    skip.setBounds (buttons.removeFromLeft (160));
    install.setBounds (buttons.removeFromRight (120));
    buttons.removeFromRight (8);
    browser.setBounds (buttons.removeFromRight (100));
    buttons.removeFromRight (8);
    later.setBounds (buttons.removeFromRight (90));
    area.removeFromBottom (10);

    auto top = area.removeFromTop (76).withTrimmedLeft (142); // le logo est à gauche
    title.setBounds (top.removeFromTop (28));
    versions.setBounds (top);
    area.removeFromTop (8);
    auto bottom = area.removeFromBottom (92);
    progress.setBounds (bottom.removeFromBottom (20));
    message.setBounds (bottom.withTrimmedBottom (4));
    area.removeFromBottom (6);
    notes.setBounds (area);
}

void UpdatePanel::paint (juce::Graphics& g)
{
    g.fillAll (colour::chassis);
    brand->drawLogo (g, { 20.0f, 18.0f, 130.0f, 66.0f });
}
} // namespace c1202::ui
