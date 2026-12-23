// A small stand-in for the Maya API calls that maya/ambac_check_cpp.cpp uses, so the plugin can be compiled and
// run without Maya and without Autodesk's devkit. Written from scratch for this test: nothing is copied from the
// devkit. It holds one scene: the joints and motion of tests/test_motion.cpp.
#pragma once
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

class MString {
 public:
  MString(const char* s = "") : s_(s) {}
  const char* asChar() const { return s_.c_str(); }
  MString operator+(const char* o) const { return MString((s_ + o).c_str()); }

 private:
  std::string s_;
};

struct MStatus {
  int code = 0;
  MStatus(int c = 0) : code(c) {}
  explicit operator bool() const { return code == 0; }
  bool operator==(const MStatus& o) const { return code == o.code; }
  bool operator!=(const MStatus& o) const { return code != o.code; }
};
namespace MS { inline const MStatus kSuccess{0}, kFailure{1}; }

namespace fake {
inline double frame = 1, range_min = 1, range_max = 24;
inline std::map<std::string, int> ints;                   // "node.attr" -> value
inline std::vector<std::string> info, errors;
inline std::string result;
inline bool has_node(const std::string& n) { return n == "R_shoulder" || n == "R_elbow" || n == "R_wrist"; }
inline double angle(const std::string& plug) {            // rad, at the current frame
  const double deg = std::numbers::pi / 180;
  if (plug == "R_shoulder.rotateZ") return 10 * deg;
  if (plug == "R_elbow.rotateY") return std::fmin(10 + 20 * frame, 144.0) * deg;
  return (-60 + 7 * frame) * deg;
}
}  // namespace fake

struct MGlobal {
  static void displayInfo(const MString& s) { fake::info.push_back(s.asChar()); }
  static void displayError(const MString& s) { fake::errors.push_back(s.asChar()); }
};

struct MObject { std::string name; };

class MTime {
 public:
  enum Unit { kSeconds, kFilm };
  MTime(double v, Unit u) : film_(u == kSeconds ? v * 24 : v) {}
  double as(Unit u) const { return u == kSeconds ? film_ / 24 : film_; }
  static Unit uiUnit() { return kFilm; }

 private:
  double film_;
};

struct MAnimControl {
  static MTime minTime() { return {fake::range_min, MTime::kFilm}; }
  static MTime maxTime() { return {fake::range_max, MTime::kFilm}; }
};
struct MDGContext {
  explicit MDGContext(const MTime& t) : frame(t.as(MTime::kFilm)) {}
  double frame;
};
struct MDGContextGuard {
  explicit MDGContextGuard(const MDGContext& c) : old(fake::frame) { fake::frame = c.frame; }
  ~MDGContextGuard() { fake::frame = old; }
  double old;
};

class MPlug {
 public:
  std::string name;
  double asDouble() const { return fake::angle(name); }
  MStatus setBool(bool v) { fake::ints[name] = v; return MS::kSuccess; }
  MStatus setInt(int v) { fake::ints[name] = v; return MS::kSuccess; }
};
class MFnDependencyNode {
 public:
  explicit MFnDependencyNode(const MObject& o) : o_(o) {}
  MPlug findPlug(const char* attr, bool) const { MPlug p; p.name = o_.name + "." + attr; return p; }

 private:
  MObject o_;
};
class MSelectionList {
 public:
  MStatus add(const MString& s) { n_ = s.asChar(); return fake::has_node(n_.substr(0, n_.find('.'))) ? MS::kSuccess : MS::kFailure; }
  MStatus getDependNode(unsigned, MObject& o) const { o.name = n_; return MS::kSuccess; }
  MStatus getPlug(unsigned, MPlug& p) const { p.name = n_; return MS::kSuccess; }

 private:
  std::string n_;
};

class MSyntax {
 public:
  enum MArgType { kNoArg, kString, kDouble };
  struct Flag { std::string s, l; MArgType type; };
  // Maya's rule: at most 3 letters in the short name, at least 4 in the long one (the dash is not counted)
  MStatus addFlag(const char* s, const char* l, MArgType type = kNoArg) {
    const std::string a(s), b(l);
    if (a.size() > 4 || b.size() < 5) return MS::kFailure;
    flags.push_back({a, b, type});
    return MS::kSuccess;
  }
  const Flag* find(const std::string& n) const {
    for (const auto& f : flags) if (n == f.s || n == f.l) return &f;
    return nullptr;
  }
  std::vector<Flag> flags;
};

using MArgList = std::vector<std::string>;
class MArgDatabase {
 public:
  MArgDatabase(const MSyntax& s, const MArgList& a, MStatus* st) : s_(s) {
    *st = MS::kSuccess;
    for (size_t i = 0; i < a.size(); ++i) {
      const auto* f = s_.find(a[i]);
      if (!f || (f->type != MSyntax::kNoArg && i + 1 >= a.size())) { *st = MS::kFailure; return; }
      v_[f->l] = f->type == MSyntax::kNoArg ? "" : a[++i];
    }
  }
  bool isFlagSet(const char* n) const { const auto* f = s_.find(n); return f && v_.count(f->l); }
  MStatus getFlagArgument(const char* n, unsigned, MString& out) const { out = MString(v_.at(s_.find(n)->l).c_str()); return MS::kSuccess; }
  MStatus getFlagArgument(const char* n, unsigned, double& out) const { out = std::stod(v_.at(s_.find(n)->l)); return MS::kSuccess; }

 private:
  MSyntax s_;
  std::map<std::string, std::string> v_;
};

class MPxCommand {
 public:
  virtual ~MPxCommand() = default;
  virtual MStatus doIt(const MArgList&) = 0;
  static void setResult(const MString& s) { fake::result = s.asChar(); }
};

namespace fake {
struct Command { std::function<void*()> make; MSyntax syntax; };
inline std::map<std::string, Command> commands;
}  // namespace fake
class MFnPlugin {
 public:
  explicit MFnPlugin(MObject&, const char* = "", const char* = "", const char* = "") {}
  MStatus registerCommand(const char* n, void* (*make)(), MSyntax (*syntax)()) { fake::commands[n] = {make, syntax()}; return MS::kSuccess; }
  MStatus deregisterCommand(const char* n) { return fake::commands.erase(n) ? MS::kSuccess : MS::kFailure; }
};
