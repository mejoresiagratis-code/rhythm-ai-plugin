// Lector de audio con Media Foundation (incluido en Windows). Sin cabeceras de JUCE para no mezclar
// las de Windows: solo devuelve muestras en mono.
#if defined (_WIN32)
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include "AudioDecodeWin.h"

#pragma comment (lib, "mfplat.lib")
#pragma comment (lib, "mfreadwrite.lib")
#pragma comment (lib, "mfuuid.lib")
#pragma comment (lib, "ole32.lib")

namespace
{
    template <typename T> void release (T*& p) { if (p != nullptr) { p->Release(); p = nullptr; } }

    std::string hresultText (const char* what, HRESULT hr)
    {
        char buf[96];
        wsprintfA (buf, "%s 0x%08lX", what, (unsigned long) hr);
        return buf;
    }
}

bool decodeWithMediaFoundation (const wchar_t* path, std::vector<float>& mono, double& sampleRate, std::string& error)
{
    mono.clear();
    const HRESULT co = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
    const bool uninitCom = SUCCEEDED (co);   // si el hilo ya tenía otro modo (RPC_E_CHANGED_MODE), se usa tal cual
    HRESULT hr = MFStartup (MF_VERSION, MFSTARTUP_LITE);
    if (FAILED (hr)) { error = hresultText ("MFStartup", hr); if (uninitCom) CoUninitialize(); return false; }

    IMFSourceReader* reader = nullptr;
    IMFMediaType* wanted = nullptr;
    IMFMediaType* actual = nullptr;
    const DWORD stream = (DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    bool ok = false;

    do
    {
        hr = MFCreateSourceReaderFromURL (path, nullptr, &reader);
        if (FAILED (hr)) { error = hresultText ("no se pudo abrir", hr); break; }
        reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE);
        reader->SetStreamSelection (stream, TRUE);

        hr = MFCreateMediaType (&wanted);
        if (FAILED (hr)) { error = hresultText ("MFCreateMediaType", hr); break; }
        wanted->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        wanted->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_Float);
        hr = reader->SetCurrentMediaType (stream, nullptr, wanted);
        if (FAILED (hr)) { error = hresultText ("sin pista de audio", hr); break; }
        hr = reader->GetCurrentMediaType (stream, &actual);
        if (FAILED (hr)) { error = hresultText ("GetCurrentMediaType", hr); break; }

        UINT32 channels = 0, rate = 0;
        actual->GetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, &channels);
        actual->GetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
        if (channels == 0 || rate == 0) { error = "formato de audio desconocido"; break; }
        sampleRate = (double) rate;

        for (;;)
        {
            DWORD flags = 0;
            IMFSample* sample = nullptr;
            hr = reader->ReadSample (stream, 0, nullptr, &flags, nullptr, &sample);
            if (FAILED (hr)) { error = hresultText ("ReadSample", hr); break; }
            if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) { release (sample); ok = true; break; }
            if (sample == nullptr) continue;
            IMFMediaBuffer* buffer = nullptr;
            if (SUCCEEDED (sample->ConvertToContiguousBuffer (&buffer)))
            {
                BYTE* data = nullptr;
                DWORD length = 0;
                if (SUCCEEDED (buffer->Lock (&data, nullptr, &length)))
                {
                    const float* f = reinterpret_cast<const float*> (data);
                    const size_t frames = (size_t) length / (sizeof (float) * channels);
                    for (size_t i = 0; i < frames; ++i)
                    {
                        float s = 0.0f;
                        for (UINT32 c = 0; c < channels; ++c) s += f[i * channels + c];
                        mono.push_back (s / (float) channels);
                    }
                    buffer->Unlock();
                }
                release (buffer);
            }
            release (sample);
            if (mono.size() > (size_t) rate * 60u * 20u) { error = "el audio dura más de 20 minutos"; break; }
        }
    } while (false);

    release (actual);
    release (wanted);
    release (reader);
    MFShutdown();
    if (uninitCom) CoUninitialize();
    return ok && ! mono.empty();
}
#endif
