#include "AutoLighter.hpp"
#include "main.hpp"

#include "GlobalNamespace/BasicBeatmapEventData.hpp"
#include "GlobalNamespace/BasicBeatmapEventType.hpp"
#include "GlobalNamespace/BeatmapData.hpp"
#include "GlobalNamespace/BeatmapDataTransformHelper.hpp"
#include "GlobalNamespace/BeatmapEventData.hpp"
#include "GlobalNamespace/EnvironmentEffectsFilterPreset.hpp"
#include "GlobalNamespace/EnvironmentIntensityReductionOptions.hpp"
#include "GlobalNamespace/IReadonlyBeatmapData.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "BeatSaber/Settings/Settings.hpp"
#include "System/Collections/Generic/LinkedList_1.hpp"
#include "System/Collections/Generic/LinkedListNode_1.hpp"
#include "UnityEngine/GameObject.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "beatsaber-hook/shared/utils.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-utils.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite/Creation/Layout.hpp"
#include "bsml/shared/BSML-Lite/Creation/Settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace {

constexpr int BackLasers = 0;
constexpr int RingLights = 1;
constexpr int LeftLasers = 2;
constexpr int RightLasers = 3;
constexpr int CenterLights = 4;
constexpr int RingRotation = 8;
constexpr int RingZoom = 9;
constexpr int LeftSpeed = 12;
constexpr int RightSpeed = 13;

constexpr std::array<int, 5> LightChannels{
    BackLasers,
    RingLights,
    LeftLasers,
    RightLasers,
    CenterLights,
};

struct ModeProfile {
    int channelsPerBeat;
    int holdBeats;
    bool animateOnDrops;
};

ModeProfile GetProfile(std::string const& mode) {
    if (mode == "Chill")
        return {1, 4, false};
    if (mode == "Club")
        return {3, 2, true};
    if (mode == "Psycho")
        return {5, 2, true};
    return {2, 2, true};
}

void InsertEvent(
    GlobalNamespace::BeatmapData* beatmapData,
    float time,
    int channel,
    int value,
    float floatValue = 0.0f
) {
    auto* eventData = GlobalNamespace::BasicBeatmapEventData::New_ctor(
        time,
        GlobalNamespace::BasicBeatmapEventType(channel),
        value,
        floatValue
    );
    beatmapData->InsertBeatmapEventDataInOrder(eventData);
}

void GenerateEvents(GlobalNamespace::BeatmapData* beatmapData) {
    if (!getModConfig().Enabled.GetValue())
        return;

    const int minimumEvents = std::clamp(getModConfig().MinimumLightEvents.GetValue(), 1, 512);
    const bool onlyWithoutLights = getModConfig().OnlyWithoutLights.GetValue();
    const auto profile = GetProfile(getModConfig().IntensityMode.GetValue());

    auto* allItems = beatmapData->get_allBeatmapDataItems();
    if (!allItems)
        return;

    int existingLightEvents = 0;
    float maximumBeat = 0.0f;
    std::vector<float> noteTimes;

    for (auto* node = allItems->get_First(); node != nullptr; node = node->get_Next()) {
        auto* item = node->get_Value();
        if (!item)
            continue;

        maximumBeat = std::max(maximumBeat, item->get_time());

        if (auto* note = il2cpp_utils::try_cast<GlobalNamespace::NoteData>(item).value_or(nullptr)) {
            noteTimes.push_back(note->get_time());
        }

        if (auto* lightEvent = il2cpp_utils::try_cast<GlobalNamespace::BasicBeatmapEventData>(item).value_or(nullptr)) {
            const int type = lightEvent->basicBeatmapEventType.value__;
            if (type >= BackLasers && type <= CenterLights)
                ++existingLightEvents;
        }
    }

    if (onlyWithoutLights && existingLightEvents > 0)
        return;
    if (existingLightEvents >= minimumEvents)
        return;

    if (maximumBeat <= 0.0f)
        maximumBeat = 64.0f;

    const int lastBeat = std::clamp(static_cast<int>(std::ceil(maximumBeat)) + 4, 1, 4096);
    std::vector<int> notesPerBeat(static_cast<std::size_t>(lastBeat + 1), 0);
    for (const float time : noteTimes) {
        const int beat = static_cast<int>(std::floor(time));
        if (beat >= 0 && beat <= lastBeat)
            ++notesPerBeat[static_cast<std::size_t>(beat)];
    }

    const bool hasNotes = !noteTimes.empty();
    std::array<bool, 5> active{};
    std::array<int, 5> expiry{};
    int silentBeats = 0;

    for (int beat = 0; beat <= lastBeat; ++beat) {
        const int noteCount = hasNotes ? notesPerBeat[static_cast<std::size_t>(beat)] : (beat % 4 == 0 ? 1 : 0);
        const float previousAverage = [&notesPerBeat, beat]() {
            if (beat == 0)
                return 0.0f;
            const int begin = std::max(0, beat - 4);
            int total = 0;
            for (int i = begin; i < beat; ++i)
                total += notesPerBeat[static_cast<std::size_t>(i)];
            return static_cast<float>(total) / static_cast<float>(beat - begin);
        }();

        const bool resumedAfterPause = noteCount > 0 && silentBeats >= 2;
        const bool drop = noteCount >= 3 && noteCount >= previousAverage * 1.7f;
        const bool energeticSection = drop || resumedAfterPause;

        int channelsToLight = 0;
        std::array<bool, 5> desired{};
        if (noteCount > 0) {
            channelsToLight = std::min(profile.channelsPerBeat, std::max(1, noteCount));
            if (energeticSection)
                channelsToLight = static_cast<int>(LightChannels.size());
            for (int index = 0; index < channelsToLight; ++index) {
                const std::size_t channelIndex = static_cast<std::size_t>((beat + index * 2) % LightChannels.size());
                desired[channelIndex] = true;
            }
        }

        for (std::size_t channelIndex = 0; channelIndex < LightChannels.size(); ++channelIndex) {
            if (active[channelIndex] && expiry[channelIndex] <= beat && !desired[channelIndex]) {
                InsertEvent(beatmapData, static_cast<float>(beat), LightChannels[channelIndex], 0);
                active[channelIndex] = false;
            }
        }

        if (noteCount == 0) {
            ++silentBeats;
            if (silentBeats >= 2) {
                for (std::size_t channelIndex = 0; channelIndex < LightChannels.size(); ++channelIndex) {
                    if (active[channelIndex]) {
                        InsertEvent(beatmapData, static_cast<float>(beat), LightChannels[channelIndex], 0);
                        active[channelIndex] = false;
                    }
                }
            }
            continue;
        }

        silentBeats = 0;
        for (std::size_t channelIndex = 0; channelIndex < LightChannels.size(); ++channelIndex) {
            if (!desired[channelIndex])
                continue;
            if (!active[channelIndex]) {
                InsertEvent(beatmapData, static_cast<float>(beat), LightChannels[channelIndex], 1);
                active[channelIndex] = true;
            }
            expiry[channelIndex] = beat + profile.holdBeats;
        }

        if (energeticSection && profile.animateOnDrops) {
            InsertEvent(beatmapData, static_cast<float>(beat), RingRotation, 1, 0.5f);
            InsertEvent(beatmapData, static_cast<float>(beat), RingZoom, 1, 0.5f);
            if (getModConfig().IntensityMode.GetValue() == "Psycho") {
                InsertEvent(beatmapData, static_cast<float>(beat), LeftSpeed, 1, 0.5f);
                InsertEvent(beatmapData, static_cast<float>(beat), RightSpeed, 1, 0.5f);
            }
        }
    }
}

void GameplaySetupMenu(UnityEngine::GameObject* parent, bool firstActivation) {
    if (!firstActivation)
        return;

    auto* layout = BSML::Lite::CreateVerticalLayoutGroup(parent);
    layout->spacing = 0.5f;
    layout->childControlHeight = false;
    layout->childForceExpandHeight = false;
    layout->childForceExpandWidth = true;

    BSML::Lite::CreateToggle(
        layout,
        "Enable AutoLighter",
        getModConfig().Enabled.GetValue(),
        [](bool enabled) { getModConfig().Enabled.SetValue(enabled); }
    );
    BSML::Lite::CreateToggle(
        layout,
        "Only on tracks without lights",
        getModConfig().OnlyWithoutLights.GetValue(),
        [](bool enabled) { getModConfig().OnlyWithoutLights.SetValue(enabled); }
    );

    static const std::vector<std::string_view> modes{"Chill", "Dynamic", "Club", "Psycho"};
    BSML::Lite::CreateDropdown(
        layout,
        "Intensity Mode",
        getModConfig().IntensityMode.GetValue(),
        modes,
        [](StringW mode) { getModConfig().IntensityMode.SetValue(std::string(mode)); }
    );

    static const std::vector<std::string_view> thresholds{"4", "8", "16", "32", "64", "128"};
    BSML::Lite::CreateDropdown(
        layout,
        "Minimum light events",
        std::to_string(getModConfig().MinimumLightEvents.GetValue()),
        thresholds,
        [](StringW value) {
            const int threshold = std::clamp(std::stoi(std::string(value)), 1, 512);
            getModConfig().MinimumLightEvents.SetValue(threshold);
        }
    );
}

MAKE_HOOK_MATCH(
    CreateTransformedBeatmapDataHook,
    &GlobalNamespace::BeatmapDataTransformHelper::CreateTransformedBeatmapData,
    GlobalNamespace::IReadonlyBeatmapData*,
    GlobalNamespace::IReadonlyBeatmapData* beatmapData,
    GlobalNamespace::BeatmapLevel* beatmapLevel,
    GlobalNamespace::GameplayModifiers* gameplayModifiers,
    bool leftHanded,
    GlobalNamespace::EnvironmentEffectsFilterPreset environmentEffectsFilterPreset,
    GlobalNamespace::EnvironmentIntensityReductionOptions* environmentIntensityReductionOptions,
    ByRef<BeatSaber::Settings::Settings> settings
) {
    auto* transformedData = CreateTransformedBeatmapDataHook(
        beatmapData,
        beatmapLevel,
        gameplayModifiers,
        leftHanded,
        environmentEffectsFilterPreset,
        environmentIntensityReductionOptions,
        settings
    );

    if (!transformedData)
        return transformedData;
    if (environmentEffectsFilterPreset.value__ == 10)
        return transformedData;

    auto* mutableData = il2cpp_utils::try_cast<GlobalNamespace::BeatmapData>(transformedData).value_or(nullptr);
    static std::unordered_set<GlobalNamespace::BeatmapData*> processedMaps;
    static std::mutex processedMapsMutex;
    if (mutableData) {
        bool shouldProcess = false;
        {
            std::lock_guard<std::mutex> lock(processedMapsMutex);
            if (processedMaps.size() >= 128)
                processedMaps.clear();
            shouldProcess = processedMaps.insert(mutableData).second;
        }
        if (shouldProcess)
            GenerateEvents(mutableData);
    }

    return transformedData;
}

}

namespace AutoLighter {

void RegisterGameplaySetupTab() {
    BSML::Register::RegisterGameplaySetupTab("AutoLighter", GameplaySetupMenu, BSML::MenuType::All);
}

void InstallHooks() {
    INSTALL_HOOK(getLogger(), CreateTransformedBeatmapDataHook);
}

}
