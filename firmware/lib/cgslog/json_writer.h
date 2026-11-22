#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cgslog {

/// Writes minified JSON into a fixed buffer, without dynamic memory.
///
/// It handles commas and escaping. It does not check that keys and values alternate correctly.
class JsonWriter {
	public:
		/// @param buffer Receives the JSON, always null-terminated. Must outlive this object.
		/// @param capacity Size of the buffer in bytes. Must be at least 1.
		JsonWriter(char* buffer, size_t capacity);

		/// Opens an object.
		void beginObject();

		/// Closes the current object.
		void endObject();

		/// Opens an array.
		void beginArray();

		/// Closes the current array.
		void endArray();

		/// Writes the key of an object member. The next call writes its value.
		///
		/// @param name Name of the key.
		void key(const char* name);

		/// Writes a string value.
		///
		/// @param text Value to write. It is escaped as needed.
		void string(const char* text);

		/// Writes an integer value.
		///
		/// @param value Value to write.
		void integer(int32_t value);

		/// Writes true or false.
		///
		/// @param value Value to write.
		void boolean(bool value);

		/// Writes a number with up to 6 significant digits.
		///
		/// @param value Value to write. If it is not finite, null is written.
		void number(float value);

		/// @return true if the JSON fit in the buffer and every object and array was closed.
		bool ok() const { return !failed_ && depth_ == 0; }

		/// @return The length of the JSON in bytes, without the terminator.
		size_t size() const { return size_; }

	private:
		/// Writes a comma if the next value needs one.
		void separate();

		/// Opens a nesting level.
		///
		/// @param bracket Character that opens it.
		void open(char bracket);

		/// Closes a nesting level.
		///
		/// @param bracket Character that closes it.
		void close(char bracket);

		/// Appends one character, or marks the writer as failed if it does not fit.
		///
		/// @param c Character to append.
		void append(char c);

		/// Appends text as it is.
		///
		/// @param text Text to append.
		void append(const char* text);

		static constexpr size_t kMaxDepth = 8;

		char* buffer_;
		size_t capacity_;
		size_t size_ = 0;
		size_t depth_ = 0;
		bool has_members_[kMaxDepth + 1] = {};
		bool after_key_ = false;
		bool failed_ = false;
};

}  // namespace cgslog
