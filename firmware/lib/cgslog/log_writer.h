#pragma once

#include <stddef.h>
#include <stdint.h>

#include "log_sink_port.h"

namespace cgslog {

/// Writes the log container: the header and the framed records. It knows nothing about sensors.
///
/// Spec: log-format/SPEC.md
class LogWriter {
	public:
		/// Largest record payload accepted by writeRecord(), in bytes.
		static constexpr size_t kMaxPayloadSize = 64;

		/// @param sink Where the bytes go. Must outlive this object.
		explicit LogWriter(ILogSink& sink) : sink_(sink) {}

		/// Opens a new log in the sink. Must be called before writeHeader().
		///
		/// @return true if the log is open, false otherwise.
		bool open();

		/// Writes the preamble, the JSON and the padding up to a multiple of 512 bytes.
		///
		/// Must be called once, before writeRecord(). It may use several writes to the sink.
		///
		/// @param json Header JSON, without terminator.
		/// @param size Length of the JSON in bytes.
		/// @return true if the whole header was written, false if the log is not open, the header
		///         does not fit in 16 bits or the sink failed.
		bool writeHeader(const char* json, size_t size);

		/// Writes one record, using exactly one write to the sink.
		///
		/// @param stream_id Id of the stream, from 1 to 254.
		/// @param payload Payload of the record, in the layout its stream declares.
		/// @param size Size of the payload in bytes.
		/// @return true if the record was accepted, false if there is no header yet, the id is
		///         reserved, the payload is too large or the sink failed.
		bool writeRecord(uint8_t stream_id, const void* payload, size_t size);

		/// Makes everything written so far survive a power cut.
		///
		/// @return true if the sink succeeded, false if the log is not open or the sink failed.
		bool sync();

		/// @return The session number of the open log.
		uint32_t sessionNumber() const { return sink_.sessionNumber(); }

		/// @return true if the header was written and nothing has failed since the last accepted write.
		bool healthy() const { return header_written_ && last_ok_; }

	private:
		ILogSink& sink_;
		bool open_ = false;
		bool header_written_ = false;
		bool last_ok_ = false;
};

}  // namespace cgslog
