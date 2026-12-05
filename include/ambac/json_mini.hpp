// Minimal JSON reader (internal, not part of the ABI): enough for the golden files and the motion config.
// Object keys keep the file order (J::keys). "inf", "-inf", "nan" strings read as numbers via num().
#pragma once

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ambac::json {

struct J {
  enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<J> a;
  std::map<std::string, J> o;
  std::vector<std::string> keys;  // object keys in file order
  const J& operator[](const std::string& k) const {
    auto it = o.find(k);
    if (it == o.end()) throw std::runtime_error("missing key " + k);
    return it->second;
  }
  double num() const {  // "inf", "-inf", "nan" are written as strings
    if (t == Num) return n;
    if (t == Str && s == "inf") return INFINITY;
    if (t == Str && s == "-inf") return -INFINITY;
    if (t == Str && s == "nan") return NAN;
    throw std::runtime_error("not a number");
  }
  std::vector<double> vec() const {
    std::vector<double> v;
    for (const auto& x : a) v.push_back(x.num());
    return v;
  }
};

struct Parser {
  const std::string& src;
  size_t i = 0;
  void ws() { while (i < src.size() && std::isspace(static_cast<unsigned char>(src[i]))) ++i; }
  J value() {
    ws();
    J j;
    char c = src[i];
    if (c == '{') {
      j.t = J::Obj; ++i; ws();
      if (src[i] == '}') { ++i; return j; }
      for (;;) {
        ws(); std::string k = str(); ws(); ++i;  // ':'
        j.keys.push_back(k);
        j.o[k] = value(); ws();
        if (src[i++] == '}') break;
      }
    } else if (c == '[') {
      j.t = J::Arr; ++i; ws();
      if (src[i] == ']') { ++i; return j; }
      for (;;) { j.a.push_back(value()); ws(); if (src[i++] == ']') break; }
    } else if (c == '"') {
      j.t = J::Str; j.s = str();
    } else if (src.compare(i, 4, "true") == 0) { j.t = J::Bool; j.b = true; i += 4; }
    else if (src.compare(i, 5, "false") == 0) { j.t = J::Bool; i += 5; }
    else if (src.compare(i, 4, "null") == 0) { i += 4; }
    else {
      char* end = nullptr;
      j.t = J::Num; j.n = std::strtod(src.c_str() + i, &end);  // correctly rounded on glibc / MSVC / libc++
      i = static_cast<size_t>(end - src.c_str());
    }
    return j;
  }
  std::string str() {
    std::string out; ++i;
    while (src[i] != '"') { if (src[i] == '\\') ++i; out += src[i++]; }
    ++i;
    return out;
  }
};

inline J parse(const std::string& text) {
  Parser p{text};
  return p.value();
}

inline J load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  std::stringstream ss; ss << f.rdbuf();
  std::string s = ss.str();
  Parser p{s};
  return p.value();
}


}  // namespace ambac::json
