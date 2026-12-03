// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace trisprite {

  // Small JSON writer with a fixed key order, so equal documents give
  // equal bytes. Output is indented with two spaces. Arrays opened with
  // beginArray(true) or beginObject(true) are written on one line.
  class JsonWriter {
  public:
    JsonWriter& beginObject(bool inlined = false) { open('{', inlined); return *this; }
    JsonWriter& endObject() { close('}'); return *this; }
    JsonWriter& beginArray(bool inlined = false) { open('[', inlined); return *this; }
    JsonWriter& endArray() { close(']'); return *this; }

    JsonWriter& key(const std::string& k) {
      separator();
      writeString(k);
      m_out += (inlined() ? ":" : ": ");
      m_afterKey = true;
      return *this;
    }

    JsonWriter& value(const std::string& s) { separator(); writeString(s); return *this; }
    JsonWriter& value(const char* s) { return value(std::string(s)); }
    JsonWriter& value(bool b) { separator(); m_out += (b ? "true": "false"); return *this; }
    JsonWriter& value(int v) { separator(); m_out += std::to_string(v); return *this; }
    JsonWriter& value(int64_t v) { separator(); m_out += std::to_string(v); return *this; }
    JsonWriter& value(uint32_t v) { separator(); m_out += std::to_string(v); return *this; }
    JsonWriter& value(double v) {
      separator();
      char buf[64];
      std::snprintf(buf, sizeof(buf), "%.17g", v);
      m_out += buf;
      return *this;
    }
    JsonWriter& null() { separator(); m_out += "null"; return *this; }

    template<typename T>
    JsonWriter& field(const std::string& k, const T& v) { key(k); return value(v); }

    const std::string& str() const { return m_out; }

  private:
    struct Level {
      bool first = true;
      bool inlined = false;
    };

    bool inlined() const { return !m_stack.empty() && m_stack.back().inlined; }

    void newline() {
      m_out += '\n';
      m_out.append(m_stack.size() * 2, ' ');
    }

    void separator() {
      if (m_afterKey) {
        m_afterKey = false;
        return;
      }
      if (m_stack.empty())
        return;
      Level& l = m_stack.back();
      if (!l.first)
        m_out += (l.inlined ? ", " : ",");
      if (!l.inlined)
        newline();
      l.first = false;
    }

    void open(char c, bool inl) {
      separator();
      m_out += c;
      Level l;
      l.inlined = inl || inlined();
      m_stack.push_back(l);
    }

    void close(char c) {
      Level l = m_stack.back();
      m_stack.pop_back();
      if (!l.first && !l.inlined)
        newline();
      m_out += c;
    }

    void writeString(const std::string& s) {
      m_out += '"';
      for (unsigned char ch : s) {
        switch (ch) {
          case '"': m_out += "\\\""; break;
          case '\\': m_out += "\\\\"; break;
          case '\n': m_out += "\\n"; break;
          case '\r': m_out += "\\r"; break;
          case '\t': m_out += "\\t"; break;
          default:
            if (ch < 0x20) {
              char buf[8];
              std::snprintf(buf, sizeof(buf), "\\u%04x", ch);
              m_out += buf;
            }
            else
              m_out += char(ch);   // UTF-8 is passed through unchanged
        }
      }
      m_out += '"';
    }

    std::string m_out;
    std::vector<Level> m_stack;
    bool m_afterKey = false;
  };

} // namespace trisprite
