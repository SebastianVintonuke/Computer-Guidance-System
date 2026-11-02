#pragma once

#include <Arduino.h>

#include "log_sink_port.h"

/// ILogSink implementation that sends the log's bytes through a serial port, for the bench.
///
/// Nothing is stored, so it cannot replace real storage in flight. The port carries nothing but the
/// log, ready to pipe into the decoder. It must already be started with begin(), and it may block for
/// up to 1 s if the reader stops reading.
class SerialLogSink : public ILogSink {
	public:
		/// @param serial Port the reader is on. Must outlive this object.
		/// @param connect_timeout_ms How long begin() waits for a reader.
		SerialLogSink(HardwareSerial& serial, uint32_t connect_timeout_ms)
			: serial_(serial), connect_timeout_ms_(connect_timeout_ms) {}

		/// Waits for the port to stay open for a moment, so that the reader receives the log header.
		///
		/// @return true if a reader is there, false if none arrived in time.
		bool begin() override;

		/// Sends bytes to the reader.
		///
		/// @param data Bytes to send.
		/// @param size Number of bytes to send.
		/// @return true if all the bytes were sent, false if there is no reader or it is not reading.
		bool write(const uint8_t* data, size_t size) override;

		/// Sends the pending bytes without waiting for more.
		///
		/// @return true if a reader is there, false otherwise.
		bool sync() override;

		/// @return 0, because a serial port has no numbered files.
		uint32_t sessionNumber() const override { return 0; }

	private:
		HardwareSerial& serial_;
		uint32_t connect_timeout_ms_;
		bool open_ = false;
};
