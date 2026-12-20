#pragma once

#include "config-utils/shared/config-utils.hpp"

#include <string>

DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "Enabled", true);
    CONFIG_VALUE(OnlyWithoutLights, bool, "Only on tracks without lights", false);
    CONFIG_VALUE(IntensityMode, std::string, "Intensity Mode", "Dynamic");
    CONFIG_VALUE(MinimumLightEvents, int, "Minimum light events", 8);
};
