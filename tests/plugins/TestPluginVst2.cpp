// Plugin VST2 de test : un gain de ×0 à ×1, latence déclarée de 32 échantillons. Compilé deux fois, car un VST2 donne
// ses réglages de deux façons : un bloc de données à lui, ou la valeur de chacun de ses paramètres.
#include <pluginterfaces/vst2.x/aeffect.h>
#include <pluginterfaces/vst2.x/aeffectx.h>

#include <cstring>

#if defined(_WIN32)
 #define EXPORT extern "C" __declspec (dllexport)
#else
 #define EXPORT extern "C" __attribute__ ((visibility ("default")))
#endif

namespace
{
constexpr char kMark[] = "GAIN"; // au début du bloc de données

struct Gain
{
    AEffect effect {};
    float gain = 0.5f, unused = 0.25f;
    char chunk[8] {};
    ERect window { 0, 0, 90, 240 };
};

Gain& of (AEffect* e) { return *static_cast<Gain*> (e->object); }

VstIntPtr VSTCALLBACK dispatch (AEffect* e, VstInt32 opcode, VstInt32, [[maybe_unused]] VstIntPtr value, void* ptr, float)
{
    const auto say = [ptr] (const char* text) { std::memcpy (ptr, text, std::strlen (text) + 1); return VstIntPtr { 1 }; };
    switch (opcode)
    {
        case effClose:            delete &of (e); return 1;
        case effGetEffectName:    return say (C1202_CHUNK ? "Vieux Bloc" : "Vieux Gain");
        case effGetVendorString:  return say ("REKA Advanced");
        case effGetProductString: return say ("Tests");
        case effGetParamName:     return say ("Gain");
        case effGetVstVersion:    return 2400;
        case effGetPlugCategory:  return kPlugCategEffect;
        case effEditGetRect:      *static_cast<ERect**> (ptr) = &of (e).window; return 1;
        case effEditOpen:         return 1; // une fenêtre vide
       #if C1202_CHUNK
        case effGetChunk:
            std::memcpy (of (e).chunk, kMark, 4);
            std::memcpy (of (e).chunk + 4, &of (e).gain, 4);
            *static_cast<void**> (ptr) = of (e).chunk;
            return 8;
        case effSetChunk:
            if (value == 8 && std::memcmp (ptr, kMark, 4) == 0)
                std::memcpy (&of (e).gain, static_cast<const char*> (ptr) + 4, 4);
            return 1;
       #endif
        default: return 0;
    }
}

float& parameter (AEffect* e, VstInt32 index) { return index == 0 ? of (e).gain : of (e).unused; }
void VSTCALLBACK setParameter (AEffect* e, VstInt32 index, float value) { parameter (e, index) = value; }
float VSTCALLBACK getParameter (AEffect* e, VstInt32 index) { return parameter (e, index); }

void VSTCALLBACK process (AEffect* e, float** in, float** out, VstInt32 numSamples)
{
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < numSamples; ++i)
            out[ch][i] = in[ch][i] * of (e).gain;
}
} // namespace

EXPORT AEffect* VSTPluginMain (audioMasterCallback host)
{
    if (host (nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) < 2400)
        return nullptr;
    auto* plugin = new Gain;
    auto& e = plugin->effect;
    e.magic            = kEffectMagic;
    e.dispatcher       = dispatch;
    e.setParameter     = setParameter;
    e.getParameter     = getParameter;
    e.numPrograms      = 1;
    e.numParams        = 2;
    e.numInputs        = e.numOutputs = 2;
    e.flags            = effFlagsHasEditor | effFlagsCanReplacing | (C1202_CHUNK ? effFlagsProgramChunks : 0);
    e.initialDelay     = 32;
    e.object           = plugin;
    e.uniqueID         = C1202_CHUNK ? 0x52414232 : 0x52414731; // « RAB2 », « RAG1 »
    e.version          = 1;
    e.processReplacing = process;
    return &e;
}
