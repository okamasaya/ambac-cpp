// AMBAC motion check for Maya, C++ version (beta, plan C2). Same flags, config, colours, table and summary as
// the Python plugin (ambac-py integrations/maya), with the judging done by the ambac-cpp core.
//
//   ambacCheckCpp -config "C:/ambac/examples/arm_config.json";
//   ambacCheckCpp -config "C:/ambac/examples/arm_config.json" -start 1 -end 120 -csv "C:/ambac/result.csv";
//   ambacCheckCpp -config "C:/ambac/examples/arm_config.json" -clear;
#include <maya/MAnimControl.h>
#include <maya/MArgDatabase.h>
#include <maya/MDGContext.h>
#include <maya/MDGContextGuard.h>
#include <maya/MFnDependencyNode.h>
#include <maya/MFnPlugin.h>
#include <maya/MGlobal.h>
#include <maya/MPlug.h>
#include <maya/MPxCommand.h>
#include <maya/MSelectionList.h>
#include <maya/MString.h>
#include <maya/MSyntax.h>
#include <maya/MTime.h>

#include <cmath>
#include <exception>
#include <string>
#include <vector>

#include "ambac/motion.hpp"

namespace {

const char* kCmd = "ambacCheckCpp";
const int kColours[4] = {14, 17, 21, 13};   // control green, ligament yellow, fuse orange, over red (as in Python)

MObject node_of(const std::string& name) {
  MSelectionList sl;
  MObject obj;
  if (sl.add(MString(name.c_str())) != MS::kSuccess || sl.getDependNode(0, obj) != MS::kSuccess)
    throw std::runtime_error(name + " does not exist in the scene");
  return obj;
}

MPlug plug_of(const std::string& node, const std::string& attr) {
  MSelectionList sl;
  MPlug plug;
  const std::string full = node + "." + attr;
  if (sl.add(MString(full.c_str())) != MS::kSuccess || sl.getPlug(0, plug) != MS::kSuccess)
    throw std::runtime_error(full + " does not exist in the scene");
  return plug;
}

void set_override(const std::string& node, bool enabled, int colour) {
  MFnDependencyNode fn(node_of(node));
  fn.findPlug("overrideEnabled", true).setBool(enabled);
  if (enabled) fn.findPlug("overrideColor", true).setInt(colour);
}

}  // namespace

class AmbacCheckCpp : public MPxCommand {
 public:
  static void* creator() { return new AmbacCheckCpp; }

  static MSyntax syntax() {
    MSyntax s;
    // Maya refuses short names over 3 letters and long names under 4, so "-end" is a short name here
    const struct { const char *s, *l; MSyntax::MArgType type; } flags[] = {
        {"-cfg", "-config", MSyntax::kString}, {"-s", "-start", MSyntax::kDouble},
        {"-end", "-endFrame", MSyntax::kDouble}, {"-csv", "-csvPath", MSyntax::kString},
        {"-clr", "-clear", MSyntax::kNoArg}};
    for (const auto& f : flags)
      if (s.addFlag(f.s, f.l, f.type) != MS::kSuccess)
        MGlobal::displayError(MString("ambacCheckCpp: could not register the flag ") + f.l);
    return s;
  }

  MStatus doIt(const MArgList& args) override {
    MStatus st;
    MArgDatabase db(syntax(), args, &st);
    if (!st) return st;
    if (!db.isFlagSet("-config")) {
      MGlobal::displayError("ambacCheckCpp: -config <path to the JSON> is required");
      return MS::kFailure;
    }
    try {
      MString cfg_path;
      db.getFlagArgument("-config", 0, cfg_path);
      const auto cfg = ambac::load_motion_config(cfg_path.asChar());
      if (db.isFlagSet("-clear")) {
        for (const auto& j : cfg.joints) set_override(j.name, false, 0);
        return MS::kSuccess;
      }
      const MTime::Unit unit = MTime::uiUnit();
      double start = MAnimControl::minTime().as(unit), end = MAnimControl::maxTime().as(unit);
      if (db.isFlagSet("-start")) db.getFlagArgument("-start", 0, start);
      if (db.isFlagSet("-endFrame")) db.getFlagArgument("-endFrame", 0, end);
      const int f0 = static_cast<int>(std::lround(start)), f1 = static_cast<int>(std::lround(end));
      if (f1 - f0 < 1) throw std::runtime_error("need at least 2 frames");
      const double spf = MTime(1.0, unit).as(MTime::kSeconds);   // seconds per frame

      std::vector<MPlug> plugs;
      for (const auto& j : cfg.joints) plugs.push_back(plug_of(j.name, j.attr));
      std::vector<int> frames;
      std::vector<double> t, q;
      for (int f = f0; f <= f1; ++f) {
        frames.push_back(f);
        t.push_back((f - f0) * spf);
        MDGContext ctx(MTime(static_cast<double>(f), unit));
        MDGContextGuard guard(ctx);
        for (auto& p : plugs) q.push_back(p.asDouble());   // rotations come in internal units (rad)
      }
      const auto r = ambac::check_motion(cfg, frames, t, q);
      const auto w = r.worst();
      for (size_t k = 0; k < cfg.joints.size(); ++k) set_override(cfg.joints[k].name, true, kColours[w[k].layer]);
      if (db.isFlagSet("-csvPath")) {
        MString csv;
        db.getFlagArgument("-csvPath", 0, csv);
        r.write_csv(csv.asChar());
      }
      const std::string s = r.summary();
      MGlobal::displayInfo(MString("ambacCheckCpp\n") + s.c_str());
      setResult(MString(s.c_str()));
    } catch (const std::exception& e) {
      MGlobal::displayError(MString("ambacCheckCpp: ") + e.what());
      return MS::kFailure;
    }
    return MS::kSuccess;
  }
};

MStatus initializePlugin(MObject obj) {
  MFnPlugin plugin(obj, "AMBAC", "0.2-beta", "Any");
  return plugin.registerCommand(kCmd, AmbacCheckCpp::creator, AmbacCheckCpp::syntax);
}

MStatus uninitializePlugin(MObject obj) {
  MFnPlugin plugin(obj);
  return plugin.deregisterCommand(kCmd);
}
