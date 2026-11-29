#pragma once
// ============================================================================
//  LineFramer: turns a byte stream (the Serial Monitor) into barcode lines with
//  a fixed buffer. A line longer than the buffer is thrown away up to its
//  newline, so the tail of an oversized line never turns into a "scan".
//  Plain C++ (no Arduino), so the host tests can drive it.
// ============================================================================
#include <stddef.h>

template <size_t MaxLen>   // longest line kept, in characters (not counting the terminator)
class LineFramer {
 public:
  // Feed one byte. Returns true when a complete, non-empty line is ready in line().
  bool push(char c) {
    if (c == '\r' || c == '\n') {
      const bool wasOverflow = overflow_;
      overflow_ = false;
      while (len_ > 0 && isSpace(buf_[len_ - 1])) --len_;   // trailing spaces go (like String::trim)
      buf_[len_] = '\0';
      const bool ready = !wasOverflow && len_ > 0;
      len_ = 0;
      return ready;
    }
    if (overflow_) return false;                   // discarding until the newline
    if (len_ == 0 && isSpace(c)) return false;     // leading spaces go too
    if (len_ >= MaxLen) {                          // too long to be a barcode: drop the whole line
      overflow_ = true;
      len_ = 0;
      return false;
    }
    buf_[len_++] = c;
    return false;
  }

  const char* line() const { return buf_; }        // valid after push() returned true
  bool discarding() const { return overflow_; }

 private:
  static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\f' || c == '\v'; }

  char   buf_[MaxLen + 1] = {};
  size_t len_ = 0;
  bool   overflow_ = false;
};
