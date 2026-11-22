#include "json_writer.h"

#include <math.h>
#include <stdio.h>

namespace cgslog {

JsonWriter::JsonWriter(char* buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {
	buffer_[0] = '\0';
}

void JsonWriter::beginObject() { open('{'); }

void JsonWriter::endObject() { close('}'); }

void JsonWriter::beginArray() { open('['); }

void JsonWriter::endArray() { close(']'); }

void JsonWriter::key(const char* name) {
	string(name);
	append(':');
	after_key_ = true;
}

void JsonWriter::string(const char* text) {
	separate();
	append('"');
	for (const char* c = text; *c != '\0'; c++) {
		if (*c == '"' || *c == '\\') {
			append('\\');
			append(*c);
		} else if (static_cast<unsigned char>(*c) < 0x20) {
			char escaped[7];
			snprintf(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned>(*c));
			append(escaped);
		} else {
			append(*c);
		}
	}
	append('"');
}

void JsonWriter::integer(int32_t value) {
	separate();
	char text[12];
	snprintf(text, sizeof(text), "%ld", static_cast<long>(value));
	append(text);
}

void JsonWriter::boolean(bool value) {
	separate();
	append(value ? "true" : "false");
}

void JsonWriter::number(float value) {
	separate();
	if (!isfinite(value)) {
		append("null");
		return;
	}
	char text[16];
	snprintf(text, sizeof(text), "%.6g", static_cast<double>(value));
	append(text);
}

void JsonWriter::separate() {
	if (after_key_) {
		after_key_ = false;
		return;
	}
	if (has_members_[depth_]) append(',');
	has_members_[depth_] = true;
}

void JsonWriter::open(char bracket) {
	separate();
	append(bracket);
	if (depth_ == kMaxDepth) {
		failed_ = true;
		return;
	}
	depth_++;
	has_members_[depth_] = false;
}

void JsonWriter::close(char bracket) {
	if (depth_ == 0) {
		failed_ = true;
		return;
	}
	depth_--;
	append(bracket);
}

void JsonWriter::append(char c) {
	if (size_ + 1 >= capacity_) {
		failed_ = true;
		return;
	}
	buffer_[size_++] = c;
	buffer_[size_] = '\0';
}

void JsonWriter::append(const char* text) {
	for (const char* c = text; *c != '\0'; c++) append(*c);
}

}  // namespace cgslog
