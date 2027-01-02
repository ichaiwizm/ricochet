#pragma once
#include <filesystem>
#include <string>

namespace sm {
// Le moteur reçoit des noms UTF-8. Sous Windows les chemins natifs sont en UTF-16.
inline std::filesystem::path cheminUTF8(const std::string& nom) {
#ifdef _WIN32
    return std::u8string(nom.begin(), nom.end());
#else
    return nom;
#endif
}
}
