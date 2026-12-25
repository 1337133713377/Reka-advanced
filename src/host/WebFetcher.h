// Téléchargement par le système : WinINet sous Windows, qui suit les réglages de proxy de l'utilisateur, libcurl
// sous Linux.
#pragma once

#include "control/HeadphoneLibrary.h"

#include <functional>

namespace c1202
{
// `onProgress` : octets reçus jusqu'ici, depuis le thread qui télécharge.
std::unique_ptr<IWebFetcher> createWebFetcher (std::function<void (std::size_t)> onProgress = {});
} // namespace c1202
