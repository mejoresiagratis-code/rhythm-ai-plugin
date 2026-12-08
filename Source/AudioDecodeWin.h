#pragma once
#include <string>
#include <vector>

// Windows: lee cualquier audio que entienda Media Foundation (m4a, aac, mp3, wma, wav...) y lo pasa a mono.
// En otros sistemas no existe y no se llama.
#if defined (_WIN32)
bool decodeWithMediaFoundation (const wchar_t* path, std::vector<float>& mono, double& sampleRate, std::string& error);
#endif
