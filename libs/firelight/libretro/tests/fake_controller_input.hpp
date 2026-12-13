#pragma once

#include <firelight/controls/frame.hpp>

#include <map>
#include <string>
#include <vector>

namespace firelight::libretro {

class FakeControllerInput final : public controls::IControllerInput {
public:
  explicit FakeControllerInput(const controls::LayoutRegistry &layouts) : m_layouts(layouts) {}

  void plugIn(const int port, const std::string &type) {
    const auto *layout = m_layouts.find({type});
    m_pending[port] = {layout, std::vector<int16_t>(layout->size())};
  }

  void hold(const int port, const std::string &control, const int16_t value = 1,
            const controls::Part part = controls::Part::Value) {
    auto &pad = m_pending.at(port);
    pad.values[pad.layout->indexOf({control}, part).value()] = value;
  }

  void poll() override {
    m_polled = m_pending;
    ++polls;
  }

  int polls = 0;

  [[nodiscard]] controls::ControllerFrame getFrame(const int port) const override {
    const auto it = m_polled.find(port);
    if (it == m_polled.end()) {
      return {};
    }
    return {it->second.layout, it->second.values};
  }

private:
  struct Pad {
    const controls::ControllerLayout *layout;
    std::vector<int16_t> values;
  };

  const controls::LayoutRegistry &m_layouts;
  std::map<int, Pad> m_pending;
  std::map<int, Pad> m_polled;
};

} // namespace firelight::libretro
