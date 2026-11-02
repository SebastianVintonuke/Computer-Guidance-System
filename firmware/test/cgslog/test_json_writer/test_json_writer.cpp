#include <math.h>
#include <unity.h>

#include "json_writer.h"

using cgslog::JsonWriter;

void setUp() {}
void tearDown() {}

/// Tests for json_writer.
class TestJsonWriter {
	public:
		static void run() {
			RUN_TEST(emptyObject);
			RUN_TEST(membersAreSeparatedByCommas);
			RUN_TEST(nestedObjectsAndArrays);
			RUN_TEST(escapesStrings);
			RUN_TEST(integersIncludeNegativesAndLimits);
			RUN_TEST(numbersAreCompact);
			RUN_TEST(nonFiniteNumbersAreNull);
			RUN_TEST(failsWhenItDoesNotFit);
			RUN_TEST(exactFitIsOk);
			RUN_TEST(failsIfNotClosed);
			RUN_TEST(failsIfClosedTooManyTimes);
			RUN_TEST(failsWhenNestedTooDeep);
		}

	private:
		static void emptyObject() {
			char buffer[16];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			json.endObject();
			TEST_ASSERT_TRUE(json.ok());
			TEST_ASSERT_EQUAL_STRING("{}", buffer);
			TEST_ASSERT_EQUAL_size_t(2, json.size());
		}

		static void membersAreSeparatedByCommas() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			json.key("a");
			json.integer(1);
			json.key("b");
			json.string("x");
			json.endObject();
			TEST_ASSERT_TRUE(json.ok());
			TEST_ASSERT_EQUAL_STRING("{\"a\":1,\"b\":\"x\"}", buffer);
		}

		static void nestedObjectsAndArrays() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			json.key("a");
			json.beginArray();
			json.integer(1);
			json.beginObject();
			json.endObject();
			json.beginArray();
			json.endArray();
			json.endArray();
			json.key("b");
			json.beginObject();
			json.key("c");
			json.integer(2);
			json.endObject();
			json.endObject();
			TEST_ASSERT_TRUE(json.ok());
			TEST_ASSERT_EQUAL_STRING("{\"a\":[1,{},[]],\"b\":{\"c\":2}}", buffer);
		}

		static void escapesStrings() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.string("a\"b\\c\n");
			TEST_ASSERT_TRUE(json.ok());
			TEST_ASSERT_EQUAL_STRING("\"a\\\"b\\\\c\\u000a\"", buffer);
		}

		static void integersIncludeNegativesAndLimits() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginArray();
			json.integer(-7);
			json.integer(INT32_MAX);
			json.integer(INT32_MIN);
			json.endArray();
			TEST_ASSERT_EQUAL_STRING("[-7,2147483647,-2147483648]", buffer);
		}

		static void numbersAreCompact() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginArray();
			json.number(3.0f);
			json.number(0.2f);
			json.number(-2.5f);
			json.endArray();
			TEST_ASSERT_EQUAL_STRING("[3,0.2,-2.5]", buffer);
		}

		static void nonFiniteNumbersAreNull() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginArray();
			json.number(NAN);
			json.number(INFINITY);
			json.endArray();
			TEST_ASSERT_EQUAL_STRING("[null,null]", buffer);
		}

		static void failsWhenItDoesNotFit() {
			char buffer[8];
			JsonWriter json(buffer, sizeof(buffer));
			json.string("too long for this buffer");
			TEST_ASSERT_FALSE(json.ok());
			TEST_ASSERT_EQUAL_size_t(7, json.size());
			TEST_ASSERT_EQUAL_CHAR('\0', buffer[7]);
		}

		static void exactFitIsOk() {
			char buffer[3];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			json.endObject();
			TEST_ASSERT_TRUE(json.ok());
			TEST_ASSERT_EQUAL_STRING("{}", buffer);
		}

		static void failsIfNotClosed() {
			char buffer[16];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			TEST_ASSERT_FALSE(json.ok());
		}

		static void failsIfClosedTooManyTimes() {
			char buffer[16];
			JsonWriter json(buffer, sizeof(buffer));
			json.beginObject();
			json.endObject();
			json.endObject();
			TEST_ASSERT_FALSE(json.ok());
		}

		static void failsWhenNestedTooDeep() {
			char buffer[64];
			JsonWriter json(buffer, sizeof(buffer));
			for (int i = 0; i < 9; i++) json.beginArray();
			for (int i = 0; i < 9; i++) json.endArray();
			TEST_ASSERT_FALSE(json.ok());
		}
};

int main() {
	UNITY_BEGIN();
	TestJsonWriter::run();
	return UNITY_END();
}
