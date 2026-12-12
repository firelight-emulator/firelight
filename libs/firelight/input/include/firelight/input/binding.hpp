#pragma once

#include <firelight/controls/layout.hpp>
#include <firelight/input/input_source.hpp>
#include <firelight/platforms/control.hpp>

#include <compare>
#include <cstdint>
#include <map>
#include <nlohmann/json.hpp>
#include <vector>

namespace firelight::input {

struct TurboOptions {
  bool enabled = false;
  float rateHz = 10.0f;

  bool operator==(const TurboOptions &o) const { return enabled == o.enabled && rateHz == o.rateHz; }
};

inline void to_json(nlohmann::json &j, const TurboOptions &t) {
  j = nlohmann::json{{"enabled", t.enabled}, {"rateHz", t.rateHz}};
}

inline void from_json(const nlohmann::json &j, TurboOptions &t) {
  t.enabled = j.value("enabled", false);
  t.rateHz = j.value("rateHz", 10.0f);
}

enum class Sign : uint8_t { Positive, Negative };

struct BindTarget {
  platforms::ControlId control;
  controls::Part part = controls::Part::Value;
  Sign sign = Sign::Positive;

  auto operator<=>(const BindTarget &) const = default;
};

struct Binding {
  InputSource source;
  bool toggle = false; // vs hold
  TurboOptions turbo;
  float threshold = 0.5f; // how far an analog source has to go to press a button

  bool operator==(const Binding &o) const {
    return source == o.source && toggle == o.toggle && turbo == o.turbo && threshold == o.threshold;
  }
};

using BindingSet = std::map<BindTarget, std::vector<Binding>>;

inline void to_json(nlohmann::json &j, const Binding &b) {
  j = nlohmann::json{{"source", b.source}};
  if (b.toggle) {
    j["toggle"] = b.toggle;
  }

  if (b.turbo.enabled) {
    j["turbo"] = b.turbo;
  }

  if (b.threshold != 0.5f) {
    j["threshold"] = b.threshold;
  }
}

inline void from_json(const nlohmann::json &j, Binding &b) {
  j.at("source").get_to(b.source);
  b.toggle = j.value("toggle", false);
  if (j.contains("turbo")) {
    j.at("turbo").get_to(b.turbo);
  }
  b.threshold = j.value("threshold", 0.5f);
}

} // namespace firelight::input

namespace firelight::controls {
NLOHMANN_JSON_SERIALIZE_ENUM(Part, {
                                       {Part::Value, "value"},
                                       {Part::X, "x"},
                                       {Part::Y, "y"},
                                       {Part::OnScreen, "on_screen"},
                                   })
} // namespace firelight::controls

namespace firelight::input {
NLOHMANN_JSON_SERIALIZE_ENUM(Sign, {
                                       {Sign::Positive, "pos"},
                                       {Sign::Negative, "neg"},
                                   })

inline void to_json(nlohmann::json &j, const BindTarget &t) {
  j = nlohmann::json{{"control", t.control.value}, {"part", t.part}, {"sign", t.sign}};
}

inline void from_json(const nlohmann::json &j, BindTarget &t) {
  t.control.value = j.at("control").get<std::string>();
  t.part = j.value("part", controls::Part::Value);
  t.sign = j.value("sign", Sign::Positive);
}

inline nlohmann::json bindingSetToJson(const BindingSet &set) {
  auto list = nlohmann::json::array();
  for (const auto &[target, bindings] : set) {
    list.push_back({{"target", target}, {"bindings", bindings}});
  }

  return list;
}

inline BindingSet bindingSetFromJson(const nlohmann::json &j) {
  BindingSet set;
  if (!j.is_array()) {
    return set;
  }

  for (const auto &item : j) {
    if (!item.is_object() || !item.contains("target")) {
      continue;
    }
    set[item.at("target").get<BindTarget>()] = item.value("bindings", std::vector<Binding>{});
  }

  return set;
}

} // namespace firelight::input
