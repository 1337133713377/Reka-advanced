// Suite de aeffect.h : les structures et les constantes que ces codes d'opération transportent. Mêmes règles.
#pragma once

#pragma pack(push, 8)
// --- Événements MIDI --------------------------------------------------------------------------
struct VstEvent
{
    VstInt32 type, byteSize, deltaFrames, flags;
    char data[16];
};

struct VstEvents
{
    VstInt32 numEvents;
    VstIntPtr reserved;
    VstEvent* events[2]; // en réalité, autant que numEvents
};

struct VstMidiEvent
{
    VstInt32 type, byteSize, deltaFrames, flags;
    VstInt32 noteLength, noteOffset;
    char midiData[4];
    char detune, noteOffVelocity, reserved1, reserved2;
};

struct VstMidiSysexEvent
{
    VstInt32 type, byteSize, deltaFrames, flags;
    VstInt32 dumpBytes;
    VstIntPtr resvd1;
    char* sysexDump;
    VstIntPtr resvd2;
};

struct MidiKeyName
{
    VstInt32 thisProgramIndex, thisKeyNumber;
    char keyName[64];
    VstInt32 reserved, flags;
};

// --- Transport --------------------------------------------------------------------------------
struct VstTimeInfo
{
    double samplePos, sampleRate, nanoSeconds, ppqPos, tempo;
    double barStartPos, cycleStartPos, cycleEndPos;
    VstInt32 timeSigNumerator, timeSigDenominator;
    VstInt32 smpteOffset, smpteFrameRate, samplesToNextClock;
    VstInt32 flags;
};

// --- Entrées et sorties -----------------------------------------------------------------------
struct VstPinProperties
{
    char label[64];
    VstInt32 flags, arrangementType;
    char shortLabel[8];
    char future[48];
};

struct VstSpeakerProperties
{
    float azimuth, elevation, radius, reserved;
    char name[64];
    VstInt32 type;
    char future[28];
};

struct VstSpeakerArrangement
{
    VstInt32 type, numChannels;
    VstSpeakerProperties speakers[8]; // en réalité, autant que numChannels
};
#pragma pack(pop)

static_assert (sizeof (VstEvent) == 32 && sizeof (VstMidiEvent) == 32);
static_assert (sizeof (VstMidiSysexEvent) == (sizeof (void*) == 8 ? 48 : 32));
static_assert (sizeof (VstTimeInfo) == 88);
static_assert (sizeof (VstPinProperties) == 128);
static_assert (sizeof (VstSpeakerProperties) == 112);

enum VstEventTypes { kVstMidiType = 1, kVstSysExType = 6 };

enum VstTimeInfoFlags
{
    kVstTransportChanged     = 1 << 0,
    kVstTransportPlaying     = 1 << 1,
    kVstTransportCycleActive = 1 << 2,
    kVstTransportRecording   = 1 << 3,
    kVstAutomationWriting    = 1 << 6,
    kVstAutomationReading    = 1 << 7,
    kVstNanosValid           = 1 << 8,
    kVstPpqPosValid          = 1 << 9,
    kVstTempoValid           = 1 << 10,
    kVstBarsValid            = 1 << 11,
    kVstCyclePosValid        = 1 << 12,
    kVstTimeSigValid         = 1 << 13,
    kVstSmpteValid           = 1 << 14
};

enum VstSmpteFrameRate
{
    kVstSmpte24fps = 0,
    kVstSmpte25fps,
    kVstSmpte2997fps,
    kVstSmpte30fps,
    kVstSmpte2997dfps,
    kVstSmpte30dfps,
    kVstSmpte239fps = 10,
    kVstSmpte249fps,
    kVstSmpte599fps,
    kVstSmpte60fps
};

enum VstPlugCategory
{
    kPlugCategUnknown = 0,
    kPlugCategEffect,
    kPlugCategSynth,
    kPlugCategAnalysis,
    kPlugCategMastering,
    kPlugCategSpacializer,
    kPlugCategRoomFx,
    kPlugSurroundFx,
    kPlugCategRestoration,
    kPlugCategOfflineProcess,
    kPlugCategShell, // un fichier qui contient plusieurs plugins
    kPlugCategGenerator,
    kPlugCategMaxCount
};

// Tailles des textes, zéro final compris. Beaucoup de plugins les dépassent.
enum VstStringLengths { kVstMaxNameLen = 64, kVstMaxVendorStrLen = 64, kVstMaxProductStrLen = 64 };

enum VstProcessPrecision { kVstProcessPrecision32 = 0, kVstProcessPrecision64 };

enum VstPinPropertiesFlags { kVstPinIsActive = 1 << 0, kVstPinIsStereo = 1 << 1, kVstPinUseSpeaker = 1 << 2 };

enum VstSpeakerType
{
    kSpeakerM = 0,
    kSpeakerL,
    kSpeakerR,
    kSpeakerC,
    kSpeakerLfe,
    kSpeakerLs,
    kSpeakerRs,
    kSpeakerLc,
    kSpeakerRc,
    kSpeakerS,
    kSpeakerSl,
    kSpeakerSr,
    kSpeakerTm,
    kSpeakerTfl,
    kSpeakerTfc,
    kSpeakerTfr,
    kSpeakerTrl,
    kSpeakerTrc,
    kSpeakerTrr,
    kSpeakerLfe2
};

enum VstSpeakerArrangementType
{
    kSpeakerArrUserDefined = -2,
    kSpeakerArrEmpty       = -1,
    kSpeakerArrMono        = 0,
    kSpeakerArrStereo,
    kSpeakerArrStereoSurround,
    kSpeakerArrStereoCenter,
    kSpeakerArrStereoSide,
    kSpeakerArrStereoCLfe,
    kSpeakerArr30Cine,
    kSpeakerArr30Music,
    kSpeakerArr31Cine,
    kSpeakerArr31Music,
    kSpeakerArr40Cine,
    kSpeakerArr40Music,
    kSpeakerArr41Cine,
    kSpeakerArr41Music,
    kSpeakerArr50,
    kSpeakerArr51,
    kSpeakerArr60Cine,
    kSpeakerArr60Music,
    kSpeakerArr61Cine,
    kSpeakerArr61Music,
    kSpeakerArr70Cine,
    kSpeakerArr70Music,
    kSpeakerArr71Cine,
    kSpeakerArr71Music,
    kSpeakerArr80Cine,
    kSpeakerArr80Music,
    kSpeakerArr81Cine,
    kSpeakerArr81Music,
    kSpeakerArr102
};
