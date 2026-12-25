// Courte vidéo MPEG-1 gardée en mémoire : l'introduction. Le décodeur est compilé avec l'application, donc le
// même sous Windows et sous Linux, sans codec à installer. Un seul thread à la fois.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace c1202
{
class MpegClip
{
public:
    MpegClip (const void* data, std::size_t size); // `data` doit survivre à cet objet
    ~MpegClip();

    bool isValid() const noexcept { return width() > 0 && height() > 0 && rate > 0.0; }
    int width() const noexcept { return frameWidth; }
    int height() const noexcept { return frameHeight; }
    double seconds() const noexcept { return length; }

    // Tout le son, gauche et droite entrelacées. Vide s'il n'y en a pas.
    struct Sound { std::vector<float> stereo; int sampleRate = 0; };
    Sound decodeSound() const;

    // Avance jusqu'à l'image à montrer à cet instant, sans jamais revenir en arrière. Vrai si elle a changé.
    bool advanceTo (double time);
    bool isFinished() const noexcept { return finished; }
    // Copie l'image courante, bleu en premier : 3 ou 4 octets par pixel (le quatrième reste intact).
    void copyFrame (std::uint8_t* destination, int bytesPerLine, int bytesPerPixel) const;

private:
    struct Decoder;
    const void* source;
    std::size_t sourceSize;
    std::unique_ptr<Decoder> movie;
    int frameWidth = 0, frameHeight = 0;
    double rate = 0.0, length = 0.0;
    int shown = 0; // images décodées
    bool finished = false;
};
} // namespace c1202
