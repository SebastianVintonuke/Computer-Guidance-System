#pragma once

#include <SPI.h>
#include <SdFat.h>

#include "log_sink_port.h"

/// ILogSink implementation that writes the log to a new file on a microSD card over SPI.
///
/// Each boot creates the first free name from CGS00001.BIN on, as log-format/SPEC.md asks. The card
/// must be FAT32. A write or a sync can block while the card is busy.
class SdLogSink : public ILogSink {
	public:
		/// @param spi SPI bus the card is on. Must outlive this object.
		/// @param cs_pin GPIO pin of the card's chip select.
		/// @param sck_pin GPIO pin of the clock.
		/// @param mosi_pin GPIO pin of the data to the card.
		/// @param miso_pin GPIO pin of the data from the card.
		SdLogSink(SPIClassRP2040& spi, uint8_t cs_pin, uint8_t sck_pin, uint8_t mosi_pin, uint8_t miso_pin)
			: spi_(spi), cs_pin_(cs_pin), sck_pin_(sck_pin), mosi_pin_(mosi_pin), miso_pin_(miso_pin) {}

		/// Starts the card and creates the log's file.
		///
		/// @return true if the file is open, false if there is no card, it is not FAT32 or all names are
		/// taken.
		bool begin() override;

		/// Appends bytes to the file.
		///
		/// @param data Bytes to append.
		/// @param size Number of bytes to append.
		/// @return true if all the bytes were written, false otherwise.
		bool write(const uint8_t* data, size_t size) override;

		/// Writes the pending bytes and the file's size to the card.
		///
		/// @return true if it succeeded, false otherwise.
		bool sync() override;

		/// @return The number in the file's name, or 0 if no file is open.
		uint32_t sessionNumber() const override { return session_; }

	private:
		SPIClassRP2040& spi_;
		uint8_t cs_pin_;
		uint8_t sck_pin_;
		uint8_t mosi_pin_;
		uint8_t miso_pin_;
		SdFat32 card_;
		File32 file_;
		uint32_t session_ = 0;
};
