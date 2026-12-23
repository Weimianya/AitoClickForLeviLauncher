// Link-time import stub for the Preloader shared library that LeviLauncher
// already loads in the game process. It is built as libpreloader.so so that
// libautoclick.so records a DT_NEEDED entry for it (matching an official mod
// built against the SDK target). This stub is NOT copied into the .levipack;
// at runtime the linker binds these symbols to LeviLauncher's real library.
//
// None of these functions should ever be executed in the game: only the real
// libpreloader.so is loaded there.

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace pl::mod {

NativeMod *NativeMod::current() noexcept {
    return nullptr;
}

} // namespace pl::mod

namespace pl::modmenu {

bool registerModule(const ModuleInfo &) {
    return false;
}

void unregisterModule(std::string_view) {}

bool registerButton(const ButtonInfo &) {
    return false;
}

void unregisterButton(std::string_view) {}

void submitDrawCommands(std::string_view, std::span<const DrawCommand>) {}

void submitHudEditorElements(std::string_view,
                             std::span<const HudEditorElement>) {}

} // namespace pl::modmenu
