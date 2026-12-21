#pragma once

#include <engine/SettingsManager.h>
#include <engine/EmbeddedAssets.h>
#include <engine/Random.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <miniaudio/miniaudio.h>
#include <glm/glm.hpp>

namespace engine {
    class Renderer;
    struct SoundData {
        ma_sound sound;
        bool isLoaded = false;
        std::string filePath;
    };

    class AudioManager {
    public:
        AudioManager(Renderer* renderer);
        ~AudioManager();

        void registerEmbeddedAudio(const std::unordered_map<std::string, EmbeddedAsset>& assets);

        void update();
        void cleanup();

        void updateListener(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up);

        // returned pointer is owned by AudioManager and is freed once the sound finishes, only pass it to stopSound
        SoundData* playSound(const std::string& name, float volume = 1.0f, float pitchVariation = 0.0f, bool persistent = false);
        SoundData* playSound3D(const std::string& name, const glm::vec3& position, float volume = 1.0f, float pitchVariation = 0.0f);

        void stopSound(const SoundData* sound);
        void stopAllSounds(bool includePersistent = false);

        void setGlobalVolume(float volume);

    private:
        ma_engine m_engine;
        Renderer* renderer;
        std::vector<std::unique_ptr<SoundData>> m_oneShots;
        std::vector<std::unique_ptr<SoundData>> m_persistentSounds;
        bool m_initialized = false;

        SettingsManager::Settings* settings = nullptr;

        Random& random = Random::global();
    };
}
