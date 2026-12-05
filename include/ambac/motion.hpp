// Motion check for animation tools (C++ side, not part of the ABI): the same config, table and summary as
// ambac_py.motion_check / ambac_py.integrations.maya, on top of the C ABI ambac_motion_check.
// Used by the Maya C++ plugin (maya/); testable without Maya.
#pragma once

#include <string>
#include <vector>

#include "ambac/ambac.h"

namespace ambac {

struct MotionJoint {
  std::string name;
  std::string attr = "rotateX";
  ambac_brake_joint brake{};
  double inertia = 0;  // kg m^2
};

struct MotionConfig {
  std::vector<MotionJoint> joints;
  double td = 0;  // s
};

// From a JSON file path, or JSON text if `src` starts with '{'. Degrees and ms as in the Python config.
// Throws std::runtime_error with a readable message on a bad config.
MotionConfig load_motion_config(const std::string& src);

struct MotionResult {
  std::vector<std::string> names;
  std::vector<int> frames;      // frame numbers
  std::vector<double> t;        // s
  std::vector<double> q, v, reserve;  // frames x joints, rad, rad/s, rad
  std::vector<int> layer;       // frames x joints, AMBAC_LAYER_*

  struct Worst { int layer; double reserve; int frame; };
  std::vector<Worst> worst() const;          // per joint, like MotionReport.worst()
  std::string summary() const;               // same text as MotionReport.summary()
  void write_csv(const std::string& path) const;   // same columns as MotionReport.to_csv()
};

// q: frames x joints [rad]. Throws std::runtime_error if the C ABI refuses the input.
MotionResult check_motion(const MotionConfig& cfg, const std::vector<int>& frames, const std::vector<double>& t,
                          const std::vector<double>& q);

const char* layer_name(int layer);

}  // namespace ambac
