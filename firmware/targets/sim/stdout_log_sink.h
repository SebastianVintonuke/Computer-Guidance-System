#pragma once

#include <stdio.h>

#include "log_sink_port.h"

/// ILogSink implementation that sends the log's bytes to stdout, ready to pipe into the decoder.
class StdoutLogSink : public ILogSink {
	public:
		/// @return true, because stdout is already open.
		bool begin() override { return true; }

		/// Sends bytes to stdout.
		///
		/// @param data Bytes to send.
		/// @param size Number of bytes to send.
		/// @return true if all the bytes were accepted, false otherwise.
		bool write(const uint8_t* data, size_t size) override {
			return fwrite(data, 1, size, stdout) == size;
		}

		/// Sends the pending bytes.
		///
		/// @return true if they were sent, false otherwise.
		bool sync() override { return fflush(stdout) == 0; }

		/// @return 0, because stdout has no numbered files.
		uint32_t sessionNumber() const override { return 0; }
};
