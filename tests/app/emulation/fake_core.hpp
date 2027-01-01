#pragma once

#include <firelight/libretro/audio_input_provider.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/icore.hpp>

#include <array>
#include <cstring>

namespace firelight::emulation {

class FakeCore final : public ::libretro::ICore {
public:
  void setVideoReceiver(libretro::IVideoDataReceiver *) override {}
  void setAudioReceiver(std::shared_ptr<IAudioDataReceiver>) override {}
  void setControllerFeedback(controls::IControllerFeedback *) override {}
  void setInputAdapter(libretro::CoreInputAdapter *adapter) override {
    inputAdapter = adapter;
    adapterBeforeInit = inits == 0;
  }
  ~FakeCore() override {
    if (microphone) {
      audioInputProvider->closeMicrophone(microphone);
    }
  }

  void setAudioInputProvider(libretro::IAudioInputProvider *provider) override { audioInputProvider = provider; }
  void setSystemDirectory(const std::string &) override {}
  void setSaveDirectory(const std::string &) override {}

  void init() override {
    ++inits;

    if (audioInputProvider) {
      microphone = audioInputProvider->openMicrophone(nullptr);
      audioInputProvider->setMicrophoneState(microphone, true);
    }
  }
  bool loadGame(::libretro::Game *) override { return loads; }

  void run(double) override {
    ++frames;
    systemRam[0] = static_cast<uint8_t>(frames);

    if (inputAdapter) {
      inputAdapter->beginFrame(*this);
    }

    if (microphone) {
      audioInputProvider->readMicrophone(microphone, heard.data(), heard.size());
    }
  }
  void reset() override { frames = 0; }

  void writeMemoryData(const ::libretro::MemoryType type, const std::vector<char> &data) override {
    if (type == ::libretro::SAVE_RAM) {
      saveRam = data;
    }
  }
  [[nodiscard]] std::vector<char> getMemoryData(const ::libretro::MemoryType type) const override {
    return type == ::libretro::SAVE_RAM ? saveRam : std::vector<char>{};
  }

  [[nodiscard]] std::vector<uint8_t> serializeState() const override {
    std::vector<uint8_t> state(sizeof(frames));
    std::memcpy(state.data(), &frames, sizeof(frames));
    return state;
  }
  [[nodiscard]] std::size_t getSerializeSize() const override { return sizeof(frames); }
  bool deserializeState(const std::vector<uint8_t> &state) const override {
    if (state.size() != sizeof(frames)) {
      return false;
    }
    std::memcpy(&frames, state.data(), sizeof(frames));
    return true;
  }

  [[nodiscard]] void *getMemoryData(const unsigned id) const override {
    return id == RETRO_MEMORY_SYSTEM_RAM ? systemRam.data() : nullptr;
  }

  [[nodiscard]] std::size_t getMemorySize(const unsigned id) const override {
    return id == RETRO_MEMORY_SYSTEM_RAM ? systemRam.size() : 0;
  }

  retro_memory_map *getMemoryMap() override { return &memoryMap; }

  [[nodiscard]] unsigned getDiskCount() const override { return 0; }
  [[nodiscard]] unsigned getCurrentDiskIndex() const override { return 0; }
  bool setDiskIndex(unsigned) override { return false; }

  [[nodiscard]] std::vector<std::vector<ControllerDeviceOption>> getControllerDevices() const override { return {}; }
  void setControllerPortDevice(unsigned, unsigned) override {}

  void setCheat(unsigned, bool, const std::string &) override {}
  void clearCheats() override {}

  void sendKeyboardEvent(bool, unsigned, uint32_t, uint16_t) override {}
  [[nodiscard]] bool wantsKeyboard() const override { return false; }

  libretro::CoreInputAdapter *inputAdapter = nullptr;
  bool adapterBeforeInit = false;
  libretro::IAudioInputProvider *audioInputProvider = nullptr;
  retro_microphone_t *microphone = nullptr;
  std::array<int16_t, 64> heard{};
  int inits = 0;
  bool loads = true;
  mutable int frames = 0;
  std::vector<char> saveRam;
  mutable std::array<uint8_t, 16> systemRam{};
  retro_memory_map memoryMap{};
};

} // namespace firelight::emulation
