#pragma once

#include <stddef.h>
#include <stdint.h>

/// Where the log bytes end up. It stores them as they come and knows nothing about their format.
class ILogSink {
	public:
		virtual ~ILogSink() = default;

		/// Opens a new log.
		///
		/// Must succeed before calling write() or sync().
		///
		/// @return true if the log is ready to receive bytes, false otherwise.
		virtual bool begin() = 0;

		/// Appends bytes to the log. They may not survive a power cut until the next sync().
		///
		/// @param data Bytes to append.
		/// @param size Number of bytes to append.
		/// @return true if all the bytes were accepted, false otherwise. Some may have been stored.
		virtual bool write(const uint8_t* data, size_t size) = 0;

		/// Makes the bytes appended so far survive a power cut.
		///
		/// @return true if the log is open, false otherwise.
		virtual bool sync() = 0;

		/// @return The session number of the open log, which goes in its header.
		virtual uint32_t sessionNumber() const = 0;
};
