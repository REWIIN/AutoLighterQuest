#include "main.hpp"
#include "AutoLighter.hpp"

#include "bsml/shared/BSML.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-functions.hpp"
#include "custom-types/shared/register.hpp"

namespace {

Paper::ConstLoggerContext<12> logger("AutoLighter");
modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

}

Paper::ConstLoggerContext<12>& getLogger() {
    return logger;
}

extern "C" __attribute__((visibility("default"))) void setup(CModInfo& info) {
    info.id = MOD_ID;
    info.version = VERSION;
    modInfo.assign(info);
    getModConfig().Init(modInfo);
}

extern "C" __attribute__((visibility("default"))) void late_load() {
    il2cpp_functions::Init();

    custom_types::Register::AutoRegister();
    BSML::Init();
    AutoLighter::RegisterGameplaySetupTab();
    AutoLighter::InstallHooks();

    getLogger().info("AutoLighter {} loaded for Beat Saber 1.40.6", VERSION);
}
