#pragma once
/**
 * @file JsonText.h
 * @brief Reads JSON strings of any length with TinyJSON.
 *
 * TinyJSON::Reader::on() buffers at most TinyJSON_MAX_VALUE_LENGTH (32)
 * bytes: a longer string ends the parse with BufferTooSmall (and every value
 * after it is lost). onString() delivers a string in chunks instead; JsonText
 * collects them and calls the handler with the whole (decoded) text.
 *
 * @code
 *   auto onTitle = jsonText([&](const std::string& title) { e.title = title; return true; });
 *   reader.onString("events[].title", onTitle);  // onTitle must outlive the parse
 * @endcode
 */
#include <string>

#include "TinyJSON.h"

namespace tinyos {

template <class F>
class JsonText {
 public:
  explicit JsonText(F handler) : handler_(handler) {}

  /// The chunk handler of TinyJSON::Reader::onString().
  bool operator()(TinyJSON::StringView chunk, bool last) {
    text_.append(chunk.data, chunk.size);
    if (!last) return true;
    std::string text;
    text.swap(text_);
    return handler_(text);
  }

 private:
  F handler_;
  std::string text_;
};

/// A JsonText for the handler bool(const std::string& text).
template <class F>
JsonText<F> jsonText(F handler) {
  return JsonText<F>(handler);
}

}  // namespace tinyos
