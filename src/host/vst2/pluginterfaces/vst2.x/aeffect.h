// Interface binaire des plugins VST 2.4 : ce qu'un plugin et un hôte se passent.
//
// Écrit pour REKA Advanced ; ce n'est pas le SDK de Steinberg, qui n'est plus distribué. Comme le moteur de REKA et
// d'autres hôtes libres, on décrit soi-même la disposition en mémoire et les valeurs que fixent les plugins existants.
// Les noms, et la place de ce fichier, sont ceux que JUCE demande.
//
// JUCE l'inclut à l'intérieur d'un namespace : aucun autre fichier ne doit être inclus d'ici.
#pragma once

#if defined(_WIN32)
 #define VSTCALLBACK __cdecl
#else
 #define VSTCALLBACK
#endif

using VstInt16  = short;
using VstInt32  = int;
using VstIntPtr = decltype (static_cast<char*> (nullptr) - static_cast<char*> (nullptr));

#pragma pack(push, 8)
struct AEffect;

using audioMasterCallback      = VstIntPtr (VSTCALLBACK*) (AEffect*, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt);
using AEffectDispatcherProc    = VstIntPtr (VSTCALLBACK*) (AEffect*, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt);
using AEffectProcessProc       = void (VSTCALLBACK*) (AEffect*, float** inputs, float** outputs, VstInt32 numSamples);
using AEffectProcessDoubleProc = void (VSTCALLBACK*) (AEffect*, double** inputs, double** outputs, VstInt32 numSamples);
using AEffectSetParameterProc  = void (VSTCALLBACK*) (AEffect*, VstInt32 index, float value);
using AEffectGetParameterProc  = float (VSTCALLBACK*) (AEffect*, VstInt32 index);

inline constexpr VstInt32 kEffectMagic = 0x56737450; // 'VstP'

struct AEffect
{
    VstInt32 magic;
    AEffectDispatcherProc dispatcher;
    AEffectProcessProc process;              // ajoute à la sortie ; abandonné depuis la version 2.4
    AEffectSetParameterProc setParameter;
    AEffectGetParameterProc getParameter;
    VstInt32 numPrograms, numParams, numInputs, numOutputs;
    VstInt32 flags;
    VstIntPtr resvd1, resvd2;                // à l'hôte
    VstInt32 initialDelay;                   // latence, en échantillons
    VstInt32 realQualities, offQualities;
    float ioRatio;
    void* object;                            // au plugin
    void* user;                              // à l'hôte
    VstInt32 uniqueID, version;
    AEffectProcessProc processReplacing;
    AEffectProcessDoubleProc processDoubleReplacing;
    char future[56];
};

struct ERect { VstInt16 top, left, bottom, right; }; // taille de la fenêtre du plugin
#pragma pack(pop)

static_assert (sizeof (AEffect) == (sizeof (void*) == 8 ? 192 : 144));
static_assert (sizeof (ERect) == 8);

enum VstAEffectFlags
{
    effFlagsHasEditor          = 1 << 0,
    effFlagsCanReplacing       = 1 << 4,
    effFlagsProgramChunks      = 1 << 5, // les réglages sont un bloc de données, et non la valeur de chaque paramètre
    effFlagsIsSynth            = 1 << 8,
    effFlagsNoSoundInStop      = 1 << 9,
    effFlagsCanDoubleReplacing = 1 << 12
};

// De l'hôte vers le plugin.
enum AEffectOpcodes
{
    effOpen = 0,
    effClose,
    effSetProgram,
    effGetProgram,
    effSetProgramName,
    effGetProgramName,
    effGetParamLabel,
    effGetParamDisplay,
    effGetParamName,
    effSetSampleRate = 10,
    effSetBlockSize,
    effMainsChanged,
    effEditGetRect,
    effEditOpen,
    effEditClose,
    effEditIdle = 19,
    effEditTop,
    effIdentify = 22,
    effGetChunk,
    effSetChunk,
    effProcessEvents,
    effCanBeAutomated,
    effGetProgramNameIndexed = 29,
    effConnectInput = 31,
    effConnectOutput,
    effGetInputProperties,
    effGetOutputProperties,
    effGetPlugCategory,
    effSetSpeakerArrangement = 42,
    effSetBypass = 44,
    effGetEffectName,
    effGetVendorString = 47,
    effGetProductString,
    effGetVendorVersion,
    effVendorSpecific,
    effCanDo,
    effGetTailSize,
    effIdle,
    effKeysRequired = 57,
    effGetVstVersion,
    effGetMidiKeyName = 66,
    effGetSpeakerArrangement = 69,
    effShellGetNextPlugin,
    effStartProcess,
    effStopProcess,
    effSetProcessPrecision = 77
};

// Du plugin vers l'hôte.
enum AudioMasterOpcodes
{
    audioMasterAutomate = 0,
    audioMasterVersion,
    audioMasterCurrentId,
    audioMasterIdle,
    audioMasterPinConnected,
    audioMasterWantMidi = 6,
    audioMasterGetTime,
    audioMasterProcessEvents,
    audioMasterSetTime,
    audioMasterTempoAt,
    audioMasterGetNumAutomatableParameters,
    audioMasterGetParameterQuantization,
    audioMasterIOChanged,
    audioMasterNeedIdle,
    audioMasterSizeWindow,
    audioMasterGetSampleRate,
    audioMasterGetBlockSize,
    audioMasterGetInputLatency,
    audioMasterGetOutputLatency,
    audioMasterGetPreviousPlug,
    audioMasterGetNextPlug,
    audioMasterWillReplaceOrAccumulate,
    audioMasterGetCurrentProcessLevel,
    audioMasterGetAutomationState,
    audioMasterOfflineStart,
    audioMasterOfflineRead,
    audioMasterOfflineWrite,
    audioMasterOfflineGetCurrentPass,
    audioMasterOfflineGetCurrentMetaPass,
    audioMasterSetOutputSampleRate,
    audioMasterGetOutputSpeakerArrangement,
    audioMasterGetVendorString,
    audioMasterGetProductString,
    audioMasterGetVendorVersion,
    audioMasterVendorSpecific,
    audioMasterSetIcon,
    audioMasterCanDo,
    audioMasterGetLanguage,
    audioMasterOpenWindow,
    audioMasterCloseWindow,
    audioMasterGetDirectory,
    audioMasterUpdateDisplay,
    audioMasterBeginEdit,
    audioMasterEndEdit
};
