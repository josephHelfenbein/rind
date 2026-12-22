#pragma once

#include <string>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <unordered_map>
#include <vector>
#include <functional>
#include <algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <engine/Renderer.h>
#include <engine/TextureManager.h>
#include <engine/UIManager.h>
#include <engine/InputManager.h>
#include <engine/IO.h>

namespace engine {
    class SettingsManager {
    public:
        struct Settings {
            uint32_t aoMode = 2; // 0 = disabled, 1 = ssao, 2 = gtao
            uint32_t aaMode = 2; // 0 = none, 1 = FXAA, 2 = SMAA
            uint32_t screenMode = 0; // 0 = windowed, 1 = borderless, 2 = fullscreen
            float fpsLimit = 13.0f; // <=14.1 = vsync, >=299.9 = unlimited
            float shadowQuality = 2.0f; // 0=256 1 sample, 1=512 2 samples, 2=1024 4 samples, 3=2048 8 samples
            float volumetricQuality = 2.0f; // 0 = very low, 1 = low, 2 = medium, 3 = high
            float ssrQuality = 1.0f; // 0 = off, 1 = low, 2 = medium, 3 = high
            float sensitivity = 0.01f;
            float masterVolume = 1.0f;
            bool showFPS = false;
            uint32_t hdrMode = 0; // 0=Off, 1=HDR10 (PQ), 2=scRGB
            float hdrPaperWhiteNits = 203.0f; // user-facing "HDR Brightness"
            float uiScale = 1.0f; // user UI scale modifier, 0.5 to 2.0
            float resolutionScale = 0.8f; // internal render resolution scale, 0.5 to 1.0
        };

        struct SettingsDefinition {
            enum Type { Bool, Enum, Slider } type;
            std::string label;
            std::string key;

            bool Settings::* boolPtr = nullptr;

            uint32_t Settings::* enumPtr = nullptr;
            std::vector<std::string> enumOptions{};

            float Settings::* floatPtr = nullptr;
            float minVal = 0.0f, maxVal = 1.0f;
            std::string textSuffix{};
            bool isInt = false;
            float textMultiplier = 1.0f;
            bool roundOnApply = false;
            float clampMin = 0.0f, clampMax = 0.0f; // 0,0 = no clamp
            std::vector<std::pair<float, std::string>> sliderTextOverrides{}; // value, text
            
            std::function<void(Settings* prev, Settings* curr, Renderer*)> onChange = nullptr;
            std::function<bool(Renderer*)> enabledIf = nullptr;

            bool* extBool = nullptr;
            uint32_t* extEnum = nullptr;
            float* extFloat = nullptr;
            bool defaultBool = false;
            uint32_t defaultEnum = 0;
            float defaultFloat = 0.0f;
        };

        SettingsManager(
            engine::Renderer* renderer,
            std::vector<SettingsDefinition> newDefs = {},
            const std::string& settingsLocation = "rind"
        ) : renderer(renderer), settingsLocation(settingsLocation) {
                renderer->registerSettingsManager(this);
                addToDefs(std::move(newDefs));
                loadSettings();
            };

        ~SettingsManager() {
            cleanupTempStorage();
            delete currentSettings;
            delete tempSettings;
        }

        void addToDefs(std::vector<SettingsDefinition> newDefs) {
            defs.insert(defs.end(), newDefs.begin(), newDefs.end());
        }

        void loadSettings() {
            currentSettings = new Settings();
            std::filesystem::path configPath = getConfigFilePath(settingsLocation);
            if (!std::filesystem::exists(configPath)) {
                saveSettings();
                return;
            }
            std::vector<char> buffer = readFile(configPath.string());
            std::string content(buffer.begin(), buffer.end());

            Settings defaults;
            for (const auto& def : defs) {
                switch (def.type) {
                    case SettingsDefinition::Bool: {
                        bool defaultVal = def.boolPtr ? defaults.*(def.boolPtr) : def.defaultBool;
                        bool parsed = parseBool(content, def.key, defaultVal);
                        if (def.boolPtr) currentSettings->*(def.boolPtr) = parsed;
                        else if (def.extBool) *(def.extBool) = parsed;
                        break;
                    }
                    case SettingsDefinition::Enum: {
                        uint32_t maxVal = static_cast<uint32_t>(def.enumOptions.size()) - 1;
                        uint32_t defaultVal = def.enumPtr ? defaults.*(def.enumPtr) : def.defaultEnum;
                        uint32_t parsed = std::clamp(
                            static_cast<uint32_t>(parseInt(content, def.key, static_cast<int>(defaultVal))),
                            0u, maxVal
                        );
                        if (def.enumPtr) currentSettings->*(def.enumPtr) = parsed;
                        else if (def.extEnum) *(def.extEnum) = parsed;
                        break;
                    }
                    case SettingsDefinition::Slider: {
                        float defaultVal = def.floatPtr ? defaults.*(def.floatPtr) : def.defaultFloat;
                        float val = parseFloat(content, def.key, defaultVal);
                        if (def.clampMax > def.clampMin) {
                            val = std::clamp(val, def.clampMin, def.clampMax);
                        } else {
                            val = std::clamp(val, def.minVal, def.maxVal);
                        }
                        if (def.roundOnApply) {
                            val = static_cast<float>(static_cast<int>(val + 0.5f));
                        }
                        if (def.floatPtr) currentSettings->*(def.floatPtr) = val;
                        else if (def.extFloat) *(def.extFloat) = val;
                        break;
                    }
                }
            }
            tempSettings = new Settings(*currentSettings);
            renderer->requestScreenModeApply();
        }

        void saveSettings() {
            std::filesystem::path configPath = getConfigFilePath(settingsLocation);
            std::filesystem::path configDir = configPath.parent_path();
            if (!std::filesystem::exists(configDir)) {
                std::filesystem::create_directories(configDir);
            }

            std::ofstream file(configPath);
            if (!file.is_open()) {
                return;
            }

            file << "{\n";
            for (size_t i = 0; i < defs.size(); ++i) {
                const auto& def = defs[i];
                file << "    \"" << def.key << "\": ";
                switch (def.type) {
                    case SettingsDefinition::Bool: {
                        bool val = def.boolPtr ? currentSettings->*(def.boolPtr) : (def.extBool ? *(def.extBool) : false);
                        file << (val ? "true" : "false");
                        break;
                    }
                    case SettingsDefinition::Enum: {
                        uint32_t val = def.enumPtr ? currentSettings->*(def.enumPtr) : (def.extEnum ? *(def.extEnum) : 0);
                        file << val;
                        break;
                    }
                    case SettingsDefinition::Slider: {
                        float val = def.floatPtr ? currentSettings->*(def.floatPtr) : (def.extFloat ? *(def.extFloat) : 0.0f);
                        file << val;
                        break;
                    }
                }
                if (i + 1 < defs.size()) file << ",";
                file << "\n";
            }
            file << "}\n";
            file.close();
        }

        void applySettings(Settings* newSettings) {
            for (const auto& enumState : this->enumStates) {
                for (uint32_t i = 0; i < enumState.flags.size(); ++i) {
                    if (*enumState.flags[i]) {
                        if (enumState.memberField) tempSettings->*(enumState.memberField) = i;
                        else if (enumState.extField) *(enumState.extField) = i;
                        break;
                    }
                }
            }
            for (const auto& def : defs) {
                if (def.type == SettingsDefinition::Slider) {
                    if (def.floatPtr) {
                        float& value = tempSettings->*(def.floatPtr);
                        if (def.clampMax > def.clampMin) value = std::clamp(value, def.clampMin, def.clampMax);
                        if (def.roundOnApply) value = float(static_cast<int>(value + 0.5f));
                    } else if (def.extFloat && tempExtFloats.count(def.key)) {
                        float& value = *tempExtFloats[def.key];
                        if (def.clampMax > def.clampMin) value = std::clamp(value, def.clampMin, def.clampMax);
                        if (def.roundOnApply) value = float(static_cast<int>(value + 0.5f));
                        *(def.extFloat) = value;
                    }
                } else if (def.type == SettingsDefinition::Bool && def.extBool && tempExtBools.count(def.key)) {
                    *(def.extBool) = *tempExtBools[def.key];
                }
            }
            Settings prev = *currentSettings;
            *currentSettings = *newSettings;
            for (const auto& def : defs) {
                if (def.onChange) {
                    def.onChange(&prev, currentSettings, renderer);
                }
            }
            saveSettings();
            this->hideSettingsUI();
            if (this->onCloseCallback) {
                this->onCloseCallback();
            }
        }

        Settings* getSettings() { return currentSettings; }

        void showSettingsUI() {
            if (settingsUIObject) return;
            UIManager* uiManager = renderer->getUIManager();
            delete tempSettings;
            tempSettings = new Settings(*currentSettings);

            settingsUIObject = new UIObject(
                uiManager,
                glm::scale(glm::mat4(1.0f), glm::vec3(0.6f, 0.7f, 1.0f)),
                "settingsUI",
                glm::vec4(0.5f, 0.5f, 0.5f, 1.0f),
                "ui_window",
                Corner::Center
            );
            settingsUIObject->addChild(new TextObject(
                uiManager,
                glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.12f, 0.12f, 1.0f)), glm::vec3(0.0f, -200.0f, 0.0f)),
                "settingsTitle",
                glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
                "SETTINGS",
                uiManager->getDefaultTitleFontName(),
                Corner::Top
            ));
            settingsUIObject->addChild(new ButtonObject(
                uiManager,
                glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.075f, 0.03f, 1.0f)), glm::vec3(-300.0f, -750.0f, 0.0f)),
                "closeSettingsButton",
                glm::vec4(0.8f, 0.2f, 0.2f, 1.0f),
                glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), 
                "ui_window",
                "Close",
                "",
                [this]() {
                    this->hideSettingsUI();
                    if (this->onCloseCallback) {
                        this->onCloseCallback();
                    }
                },
                Corner::TopRight
            ));

            float labelY = -1300.0f;
            cleanupTempStorage();
            const glm::vec4 disabledTextTint(1.0f, 1.0f, 1.0f, 0.35f);
            const glm::vec4 disabledWidgetTint(1.0f, 1.0f, 1.0f, 0.35f);
            for (const SettingsDefinition& def : defs) {
                bool isEnabled = !def.enabledIf || def.enabledIf(renderer);
                TextObject* labelObj = new TextObject(
                    uiManager,
                    glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.0675f)), glm::vec3(450.0f, labelY, 0.0f)),
                    def.key + "Label",
                    isEnabled ? glm::vec4(1.0f) : disabledTextTint,
                    def.label,
                    "",
                    Corner::TopLeft
                );
                settingsUIObject->addChild(labelObj);
                std::vector<UIObject*> interactiveWidgets;
                switch (def.type) {
                    case SettingsDefinition::Bool: {
                        bool* tempRef;
                        if (def.boolPtr) {
                            tempRef = &(tempSettings->*(def.boolPtr));
                        } else {
                            tempRef = new bool(*(def.extBool));
                            tempExtBools[def.key] = tempRef;
                        }
                        CheckboxObject* checkbox = new CheckboxObject(
                            uiManager,
                            glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.09f)), glm::vec3(-350.0f, labelY * 0.75f, 0.0f)),
                            def.key + "Checkbox",
                            isEnabled ? glm::vec4(1.0f) : disabledWidgetTint,
                            *tempRef,
                            *tempRef,
                            Corner::TopRight
                        );
                        settingsUIObject->addChild(checkbox);
                        interactiveWidgets.push_back(checkbox);
                        break;
                    }
                    case SettingsDefinition::Enum: {
                        float amountIn = def.enumOptions.size() * -500.0f - 50.0f;
                        std::string enumOptionsLabel = "";
                        for (const std::string& option : def.enumOptions) {
                            enumOptionsLabel += "   " + option;
                        }
                        TextObject* enumLabel = new TextObject(
                            uiManager,
                            glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.054f)), glm::vec3(-600, labelY * 1.25 - 350.0f, 0.0f)),
                            def.key + "EnumLabel",
                            isEnabled ? glm::vec4(1.0f) : disabledTextTint,
                            enumOptionsLabel,
                            "",
                            Corner::TopRight
                        );
                        settingsUIObject->addChild(enumLabel);
                        std::vector<CheckboxObject*> checkboxes;
                        EnumState state;
                        state.memberField = def.enumPtr;
                        state.extField = def.extEnum;
                        uint32_t currentVal = def.enumPtr ? tempSettings->*(def.enumPtr) : *(def.extEnum);
                        for (size_t i = 0; i < def.enumOptions.size(); i++) {
                            bool* flag = new bool(currentVal == i);
                            CheckboxObject* checkbox = new CheckboxObject(
                                uiManager,
                                glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.09f)), glm::vec3(amountIn, labelY * 0.75f, 0.0f)),
                                def.key + "Option" + std::to_string(i),
                                isEnabled ? glm::vec4(1.0f) : disabledWidgetTint,
                                *flag,
                                *flag,
                                Corner::TopRight
                            );
                            settingsUIObject->addChild(checkbox);
                            checkboxes.push_back(checkbox);
                            interactiveWidgets.push_back(checkbox);
                            state.flags.push_back(flag);
                            amountIn += 500.0f;
                        }
                        for (size_t i = 0; i < checkboxes.size(); i++) {
                            std::vector<CheckboxObject*> otherCheckboxes = checkboxes;
                            otherCheckboxes.erase(otherCheckboxes.begin() + i);
                            checkboxes[i]->setBoundBools(otherCheckboxes);
                        }
                        enumStates.push_back(std::move(state));
                        break;
                    }
                    case SettingsDefinition::Slider: {
                        float* tempRef;
                        if (def.floatPtr) {
                            tempRef = &(tempSettings->*(def.floatPtr));
                        } else {
                            tempRef = new float(*(def.extFloat));
                            tempExtFloats[def.key] = tempRef;
                        }
                        SliderObject* slider = new SliderObject(
                            uiManager,
                            glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.4f, 0.126f, 1.0f)), glm::vec3(-100.0f, labelY * 0.55f, 0.0f)),
                            def.key + "Slider",
                            def.minVal,
                            def.maxVal,
                            *tempRef,
                            Corner::TopRight,
                            def.textSuffix,
                            def.isInt,
                            def.textMultiplier,
                            def.sliderTextOverrides
                        );
                        if (!isEnabled) slider->setTint(disabledWidgetTint);
                        settingsUIObject->addChild(slider);
                        interactiveWidgets.push_back(slider);
                        break;
                    }
                };
                if (!isEnabled) {
                    for (UIObject* w : interactiveWidgets) w->setInteractable(false);
                }
                labelY -= (def.type == SettingsDefinition::Enum) ? 630.0f : 540.0f;
            }

            // Apply Button
            settingsUIObject->addChild(new ButtonObject(
                uiManager,
                glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(0.09f, 0.0375f, 1.0f)), glm::vec3(0.0f, 600.0f, 0.0f)),
                "applySettingsButton",
                glm::vec4(0.8f, 0.8f, 0.8f, 1.0f),
                glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
                "ui_window",
                "Apply",
                "",
                [this]() {
                    this->applySettings(this->tempSettings);
                },
                Corner::Bottom
            ));

            settingsUIScale = 1.0f;
            applySettingsScreenFit();
            renderer->getInputManager()->registerRecreateSwapChainCallback(
                "settingsScreenFit", [this]() { applySettingsScreenFit(); });
            renderer->refreshDescriptorSets();
        }

        void hideSettingsUI() {
            if (!settingsUIObject) return;
            renderer->getInputManager()->unregisterCallback("settingsScreenFit");
            cleanupTempStorage();
            renderer->setHoveredObject(nullptr);
            renderer->setActiveSlider(nullptr);
            renderer->getUIManager()->removeObjectDeferred(settingsUIObject->getName());
            settingsUIObject = nullptr;
            renderer->refreshDescriptorSets();
        }

        void setUIOnClose(std::function<void()> callback) {
            onCloseCallback = callback;
        }

        void editSingleValue(const std::string& key, uint32_t value) {
            Settings* singleChangeSettings = new Settings(*currentSettings);
            for (const auto& def : defs) {
                if (def.key != key) continue;
                if (def.type != SettingsDefinition::Enum) return;
                uint32_t maxIndex = def.enumOptions.empty()
                    ? 0u
                    : static_cast<uint32_t>(def.enumOptions.size() - 1);
                value = std::min(value, maxIndex);
                uint32_t prev = def.enumPtr
                    ? (singleChangeSettings->*(def.enumPtr))
                    : (def.extEnum ? *(def.extEnum) : 0u);
                if (def.enumPtr) singleChangeSettings->*(def.enumPtr) = value;
                else if (def.extEnum) *(def.extEnum) = value;
                if (prev == value) return;
                for (auto& state : enumStates) {
                    bool match = (def.enumPtr && state.memberField == def.enumPtr)
                              || (def.extEnum && state.extField == def.extEnum);
                    if (!match) continue;
                    if (value >= state.flags.size()) break;
                    std::string cbName = def.key + "Option" + std::to_string(value);
                    UIObject* obj = renderer->getUIManager()->getObject(cbName);
                    if (obj && obj->getType() == UIType::Checkbox) {
                        CheckboxObject* cb = static_cast<CheckboxObject*>(obj);
                        if (!cb->isChecked()) cb->toggle();
                    } else {
                        for (size_t i = 0; i < state.flags.size(); ++i) {
                            *state.flags[i] = (i == value);
                        }
                    }
                    break;
                }
                return;
            }
            applySettings(singleChangeSettings);
            delete singleChangeSettings;
        }

    private:
        Settings* currentSettings = nullptr;
        Settings* tempSettings = nullptr;
        Renderer* renderer;
        UIObject* settingsUIObject = nullptr;
        float settingsUIScale = 1.0f;

        std::function<void()> onCloseCallback;
        std::string settingsLocation;

        struct EnumState {
            std::vector<bool*> flags;
            uint32_t Settings::* memberField = nullptr;
            uint32_t* extField = nullptr;
        };
        std::vector<EnumState> enumStates;
        std::unordered_map<std::string, bool*> tempExtBools;
        std::unordered_map<std::string, float*> tempExtFloats;

        void applySettingsScreenFit() {
            if (!settingsUIObject) return;
            if (settingsUIScale < 1.0f) {
                float undo = 1.0f / settingsUIScale;
                glm::mat4 undoMat = glm::scale(glm::mat4(1.0f), glm::vec3(undo, undo, 1.0f));
                glm::mat4 rt = settingsUIObject->getTransform();
                settingsUIObject->setTransform(glm::scale(glm::mat4(1.0f),
                    glm::vec3(rt[0][0] * undo, rt[1][1] * undo, 1.0f)));
                std::function<void(UIObject*)> undoChildren = [&](UIObject* parent) {
                    for (auto& child : parent->getChildren()) {
                        if (std::holds_alternative<UIObject*>(child)) {
                            UIObject* obj = std::get<UIObject*>(child);
                            obj->setTransform(undoMat * obj->getTransform());
                            undoChildren(obj);
                        } else {
                            TextObject* textObj = std::get<TextObject*>(child);
                            glm::mat4 t = textObj->getTransform();
                            t[3][0] *= undo;
                            t[3][1] *= undo;
                            textObj->setTransform(t);
                        }
                    }
                };
                undoChildren(settingsUIObject);
                settingsUIScale = 1.0f;
            }
            float contentScale = 1.0f;
#ifdef __APPLE__
            float xscale = 1.0f, yscale = 1.0f;
            glfwGetWindowContentScale(renderer->getWindow(), &xscale, &yscale);
            contentScale = std::max(xscale, yscale);
#endif
            float layoutScale = std::max(renderer->getUIScale() * contentScale, 0.0001f);
            glm::mat4 currentTransform = settingsUIObject->getTransform();
            float rootScaleY = currentTransform[1][1];
            if (Texture* tex = renderer->getTextureManager()->getTexture("ui_window")) {
                float panelPixelHeight = static_cast<float>(tex->height) * rootScaleY * layoutScale;
                float screenHeight = static_cast<float>(renderer->getSwapChainExtent().height);
                float maxHeight = 0.9f * screenHeight;
                if (panelPixelHeight > maxHeight) {
                    float s = maxHeight / panelPixelHeight;
                    settingsUIObject->setTransform(glm::scale(glm::mat4(1.0f),
                        glm::vec3(currentTransform[0][0] * s, rootScaleY * s, 1.0f)));
                    glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), glm::vec3(s, s, 1.0f));
                    std::function<void(UIObject*)> scaleChildren = [&](UIObject* parent) {
                        for (auto& child : parent->getChildren()) {
                            if (std::holds_alternative<UIObject*>(child)) {
                                UIObject* obj = std::get<UIObject*>(child);
                                obj->setTransform(scaleMat * obj->getTransform());
                                scaleChildren(obj);
                            } else {
                                TextObject* textObj = std::get<TextObject*>(child);
                                glm::mat4 t = textObj->getTransform();
                                t[3][0] *= s;
                                t[3][1] *= s;
                                textObj->setTransform(t);
                            }
                        }
                    };
                    scaleChildren(settingsUIObject);
                    settingsUIScale = s;
                }
            }
        }

        void cleanupTempStorage() {
            for (auto& es : enumStates) {
                for (auto* f : es.flags) delete f;
            }
            enumStates.clear();
            for (auto& [key, ptr] : tempExtBools) delete ptr;
            tempExtBools.clear();
            for (auto& [key, ptr] : tempExtFloats) delete ptr;
            tempExtFloats.clear();
        }

        std::vector<SettingsDefinition> defs = {
            {
                .type = SettingsDefinition::Bool,
                .label = "Show FPS Counter",
                .key = "showFPS",
                .boolPtr = &Settings::showFPS
            },
            {
                .type = SettingsDefinition::Enum,
                .label = "Ambient Occlusion Mode",
                .key = "aoMode",
                .enumPtr = &Settings::aoMode,
                .enumOptions = {"Disabled", "SSAO", "GTAO"},
                .maxVal = 0.0f,
                .textMultiplier = 0.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if ((prev->aoMode == 0) != (curr->aoMode == 0)) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Enum,
                .label = "Anti-Aliasing Mode",
                .key = "aaMode",
                .enumPtr = &Settings::aaMode,
                .enumOptions = {"Disabled", "FXAA", "SMAA"},
                .maxVal = 0.0f,
                .textMultiplier = 0.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if ((prev->aaMode == 2) != (curr->aaMode == 2)) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Enum,
                .label = "Screen Mode",
                .key = "screenMode",
                .enumPtr = &Settings::screenMode,
                .enumOptions = {"Windowed", "Borderless", "Fullscreen"},
                .maxVal = 0.0f,
                .textMultiplier = 0.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if (prev->screenMode != curr->screenMode) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "Sensitivity",
                .key = "sensitivity",
                .floatPtr = &Settings::sensitivity,
                .minVal = 0.0001f,
                .maxVal = 0.03f,
                .isInt = true,
                .textMultiplier = 10000.0f,
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "Master Volume",
                .key = "masterVolume",
                .floatPtr = &Settings::masterVolume,
                .textSuffix = "%",
                .isInt = true,
                .textMultiplier = 100.0f,
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "UI Scale",
                .key = "uiScale",
                .floatPtr = &Settings::uiScale,
                .minVal = 0.5f,
                .maxVal = 2.0f,
                .textSuffix = "%",
                .isInt = true,
                .textMultiplier = 100.0f,
                .clampMin = 0.5f,
                .clampMax = 2.0f
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "FPS Limit",
                .key = "fpsLimit",
                .floatPtr = &Settings::fpsLimit,
                .minVal = 13.91f,
                .maxVal = 300.0f,
                .textSuffix = " FPS",
                .isInt = true,
                .roundOnApply = true,
                .clampMin = 14.0f,
                .clampMax = 300.0f,
                .sliderTextOverrides = {{14.0f, "VSync"}, {300.0f, "Unlimited"}},
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if ((prev->fpsLimit <= 14.1f) != (curr->fpsLimit <= 14.1f)) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "Shadow Quality",
                .key = "shadowQuality",
                .floatPtr = &Settings::shadowQuality,
                .maxVal = 3.0f,
                .isInt = true,
                .roundOnApply = true,
                .clampMax = 3.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if (prev->shadowQuality != curr->shadowQuality) {
                        renderer->requestShadowMapRecreation();
                    }
                }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "Volumetric Quality",
                .key = "volumetricQuality",
                .floatPtr = &Settings::volumetricQuality,
                .maxVal = 3.0f, 
                .isInt = true,
                .roundOnApply = true,
                .clampMax = 3.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    // for resolution quality change
                    if ((prev->volumetricQuality < 0.5f) != (curr->volumetricQuality < 0.5f)) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "SSR Quality",
                .key = "ssrQuality",
                .floatPtr = &Settings::ssrQuality,
                .maxVal = 3.0f,
                .isInt = true,
                .roundOnApply = true,
                .clampMax = 3.0f,
                .sliderTextOverrides = {{0.0f, "Off"}},
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if ((prev->ssrQuality >= 0.5f) != (curr->ssrQuality >= 0.5f)) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "Resolution Scale",
                .key = "resolutionScale",
                .floatPtr = &Settings::resolutionScale,
                .minVal = 0.5f,
                .textSuffix = "%",
                .isInt = true,
                .textMultiplier = 100.0f,
                .clampMin = 0.5f,
                .clampMax = 1.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if (prev->resolutionScale != curr->resolutionScale) {
                        renderer->recreateSwapChain();
                    }
                }
            },
            {
                .type = SettingsDefinition::Enum,
                .label = "HDR Output",
                .key = "hdrMode",
                .enumPtr = &Settings::hdrMode,
                .enumOptions = {"Off", "HDR10", "scRGB"},
                .maxVal = 0.0f,
                .textMultiplier = 0.0f,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if (prev->hdrMode != curr->hdrMode) {
                        renderer->recreateSwapChain();
                    }
                },
                .enabledIf = [](Renderer* r) { return r->isHdrSupported(); }
            },
            {
                .type = SettingsDefinition::Slider,
                .label = "HDR Brightness",
                .key = "hdrPaperWhiteNits",
                .floatPtr = &Settings::hdrPaperWhiteNits,
                .minVal = 100.0f,
                .maxVal = 300.0f,
                .textSuffix = " nits",
                .isInt = true,
                .roundOnApply = true,
                .onChange = [](Settings* prev, Settings* curr, Renderer* renderer) {
                    if (prev->hdrPaperWhiteNits != curr->hdrPaperWhiteNits) {
                        renderer->setHdrPaperWhiteNits(curr->hdrPaperWhiteNits);
                    }
                },
                .enabledIf = [](Renderer* r) { return r->isHdrSupported(); }
            },
        };

        static std::filesystem::path getConfigFilePath(const std::string& location) {
            return engine::getConfigDirectory(location) / "config.json";
        }

        static float parseFloat(const std::string& json, const std::string& key, float defaultValue) {
            std::string searchKey = "\"" + key + "\"";
            size_t pos = json.find(searchKey);
            if (pos == std::string::npos) return defaultValue;

            pos = json.find(':', pos);
            if (pos == std::string::npos) return defaultValue;

            size_t start = json.find_first_not_of(" \t\n\r", pos + 1);
            if (start == std::string::npos) return defaultValue;

            size_t end = json.find_first_of(",}\n", start);
            std::string value = json.substr(start, end - start);

            size_t numEnd = value.find_first_not_of("0123456789+-.eE");
            if (numEnd != std::string::npos) {
                value = value.substr(0, numEnd);
            }

            try {
                return std::stof(value);
            } catch (...) {
                return defaultValue;
            }
        }
        static int parseInt(const std::string& json, const std::string& key, int defaultValue) {
            std::string searchKey = "\"" + key + "\"";
            size_t pos = json.find(searchKey);
            if (pos == std::string::npos) return defaultValue;

            pos = json.find(':', pos);
            if (pos == std::string::npos) return defaultValue;

            size_t start = json.find_first_not_of(" \t\n\r", pos + 1);
            if (start == std::string::npos) return defaultValue;

            size_t end = json.find_first_of(",}\n", start);
            std::string value = json.substr(start, end - start);
            
            try {
                return std::stoi(value);
            } catch (...) {
                return defaultValue;
            }
        }
        static bool parseBool(const std::string& json, const std::string& key, bool defaultValue) {
            std::string searchKey = "\"" + key + "\"";
            size_t pos = json.find(searchKey);
            if (pos == std::string::npos) return defaultValue;

            pos = json.find(':', pos);
            if (pos == std::string::npos) return defaultValue;

            size_t start = json.find_first_not_of(" \t\n\r", pos + 1);
            if (start == std::string::npos) return defaultValue;

            if (json.compare(start, 4, "true") == 0) return true;
            if (json.compare(start, 5, "false") == 0) return false;
            return defaultValue;
        }
    };
}
