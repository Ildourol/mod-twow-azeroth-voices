#include "AzerothVoicesConfig.h"

#include "Config/Config.h"
#include "Log.h"

#undef sConfig
#define sConfig (MaNGOS::Singleton<::Config, ::Config::Lock>::Instance())

#include <algorithm>
#include <cstdint>
#include <limits>
#include <random>

namespace AzerothVoices
{
    namespace
    {
        constexpr uint32_t DefaultMinimumTypingDelayMilliseconds = 50;
        constexpr uint32_t DefaultMaximumTypingDelayMilliseconds = 100;
        constexpr int32_t MissingTypingDelay = std::numeric_limits<int32_t>::min();

        uint32_t NormalizeTypingDelay(char const* key, int32_t value, uint32_t fallback)
        {
            if (value == MissingTypingDelay)
                return fallback;
            if (value < 0)
            {
                sLog.outError("[AzerothVoices][CONFIG] %s=%d is below 0; using 0.", key, value);
                return 0;
            }
            return static_cast<uint32_t>(value);
        }
    }

    TypingDelayRange& TypingDelayRange::operator=(uint32_t legacyDelayMilliseconds)
    {
        int32_t const configuredMinimum = sConfig.GetIntDefault(
            "AzerothVoices.Typing.MinimumDelayPerCharacterMilliseconds", MissingTypingDelay);
        int32_t const configuredMaximum = sConfig.GetIntDefault(
            "AzerothVoices.Typing.MaximumDelayPerCharacterMilliseconds", MissingTypingDelay);
        int32_t const configuredLegacy = sConfig.GetIntDefault(
            "AzerothVoices.Typing.DelayPerCharacterMilliseconds", MissingTypingDelay);

        bool const hasMinimum = configuredMinimum != MissingTypingDelay;
        bool const hasMaximum = configuredMaximum != MissingTypingDelay;
        bool const hasLegacy = configuredLegacy != MissingTypingDelay;

        // Preserve an existing fixed-delay installation when neither new range
        // key is present. New installations default to a 50-100 ms range.
        if (!hasMinimum && !hasMaximum && hasLegacy)
        {
            uint32_t const fixedDelay = NormalizeTypingDelay(
                "AzerothVoices.Typing.DelayPerCharacterMilliseconds",
                configuredLegacy, legacyDelayMilliseconds);
            minimum = fixedDelay;
            maximum = fixedDelay;
            return *this;
        }

        LoadRange(
            "AzerothVoices.Typing.MinimumDelayPerCharacterMilliseconds",
            "AzerothVoices.Typing.MaximumDelayPerCharacterMilliseconds",
            DefaultMinimumTypingDelayMilliseconds,
            DefaultMaximumTypingDelayMilliseconds);
        return *this;
    }

    void TypingDelayRange::LoadRange(char const* minimumKey, char const* maximumKey,
                                     uint32_t defaultMinimum, uint32_t defaultMaximum)
    {
        int32_t const configuredMinimum = sConfig.GetIntDefault(minimumKey, MissingTypingDelay);
        int32_t const configuredMaximum = sConfig.GetIntDefault(maximumKey, MissingTypingDelay);

        minimum = NormalizeTypingDelay(minimumKey, configuredMinimum, defaultMinimum);
        maximum = NormalizeTypingDelay(maximumKey, configuredMaximum, defaultMaximum);

        if (maximum < minimum)
        {
            sLog.outError(
                "[AzerothVoices][CONFIG] %s=%u is below %s=%u; swapping the values.",
                maximumKey, maximum, minimumKey, minimum);
            std::swap(minimum, maximum);
        }
    }

    TypingDelayRange::operator uint32_t() const
    {
        if (maximum <= minimum)
            return minimum;

        // The existing delivery path evaluates this conversion once per reply
        // line, giving each line a stable but slightly different typing speed.
        static thread_local std::mt19937 engine(std::random_device{}());
        return std::uniform_int_distribution<uint32_t>(minimum, maximum)(engine);
    }
}
