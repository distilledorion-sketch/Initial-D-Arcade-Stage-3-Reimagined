#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace idas3 {
// Optional replacement names for authored text: <game>/Mods/Character Names.txt
// holds one "OLD NAME = NEW NAME" rule per line and '#' starts a comment.
// Without that file every string below comes back exactly as authored.
//
// The rules are read again by each owner of authored text when it loads.
// root is the IDAS3 folder that holds data/original_assets.
void loadCharacterNames(const std::filesystem::path& root);
void setCharacterNameRules(std::string_view text);
bool characterNamesActive();
// Whole words only, longest rule first, in one pass, so a new name is never
// itself replaced and "GET IN TOUCH = GET IN TOUCH" protects a phrase.
std::string withCharacterNames(std::string_view text);
}
