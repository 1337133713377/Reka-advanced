// Place du son face au reste de l'ordinateur.
//
// Sous Windows, c'est Voicemeeter qui joue le son : pour le système, notre programme est silencieux. Dès que sa
// fenêtre est réduite ou cachée derrière un jeu, il serait donc ralenti (qualité de service « basse »), alors que
// Voicemeeter attend notre réponse à chaque bloc. Un retard de quelques millisecondes s'entend : ça craque.
// https://learn.microsoft.com/windows/win32/procthread/quality-of-service
//
// Sous Linux, PipeWire et JACK donnent eux-mêmes la priorité temps réel à leur thread. Pour les nôtres, on la leur
// demande (offerRealtime).
#pragma once

namespace c1202::priority
{
// Le thread appelant traite du son : il passe avant tout le reste. Sans effet si c'est déjà fait. Rend faux si le système refuse.
bool claimAudioThread() noexcept;

// Le thread appelant calcule des effets : juste derrière le son, devant tout le reste. À appeler à chaque réveil, ne
// coûte rien une fois accordé.
void claimEffectThread() noexcept;

// Linux : comment donner la priorité temps réel au thread appelant. Nul quand le serveur audio disparaît : au retour
// de cette fonction, plus aucun thread n'utilise l'ancien moyen.
using RealtimeGrant = bool (*) (void* context);
void offerRealtime (RealtimeGrant, void* context) noexcept;

// Ce programme garde toute sa vitesse, même réduit ou caché.
void keepFullSpeed() noexcept;

// Ce programme n'est pas pressé et cède la place au son : analyse d'un plugin.
void stepAside() noexcept;
} // namespace c1202::priority
