#include <unity.h>

#include "crc8.h"

void setUp() {}
void tearDown() {}

/// Tests for crc8. Check value from section 5 of log-format/SPEC.md
class TestCrc8 {
	public:
		static void run() {
			RUN_TEST(checkValue);
			RUN_TEST(emptyIsInitialValue);
			RUN_TEST(specRecordExample);
		}

	private:
		static void checkValue() {
			const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
			TEST_ASSERT_EQUAL_HEX8(0xF4, cgslog::crc8(data, sizeof(data)));
		}

		static void emptyIsInitialValue() { TEST_ASSERT_EQUAL_HEX8(0x00, cgslog::crc8(nullptr, 0)); }

		static void specRecordExample() {
			const uint8_t data[] = {0x01, 0x40, 0x42, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00,
			                        0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0xA4, 0x00};
			TEST_ASSERT_EQUAL_HEX8(0x4E, cgslog::crc8(data, sizeof(data)));
		}
};

int main() {
	UNITY_BEGIN();
	TestCrc8::run();
	return UNITY_END();
}
