// Compile-time regression checks for the actual ESP reply validator (C++14+).
#if defined(MAGLEV_TEST_ESP32)
#include "esp32/MaglevWebESP32/json_reply.h"
#else
#include "esp8266/MaglevWeb/json_reply.h"
#endif

template <size_t N> constexpr bool valid(const char (&text)[N]) {
    return maglev::JsonReply::validObject(text, N - 1);
}

static_assert(valid("{}"), "empty object");
static_assert(valid(" {\"schema\":\"maglev-gap-v1\",\"valid\":true,\"position\":286} "), "telemetry");
static_assert(valid("{\"x\":[null,false,true,{},[],[1,2]],\"y\":-1.25e+3}"), "nested data and numbers");
static_assert(valid("{\"x\":\"a@b\"}"), "at sign inside JSON data");
static_assert(valid("{\"x\":\"\\\"\\\\\\/\\b\\f\\n\\r\\t\\u1234\"}"), "JSON escapes");
static_assert(!valid("{garbage}"), "reject malformed keys");
static_assert(!valid("{\"x\":}"), "reject missing value");
static_assert(!valid("{\"x\" 1}"), "reject missing colon");
static_assert(!valid("{\"x\":1,}"), "reject trailing object comma");
static_assert(!valid("{\"x\":[1,]}"), "reject trailing array comma");
static_assert(!valid("{\"x\":01}"), "reject leading zero");
static_assert(!valid("{\"x\":-}"), "reject incomplete number");
static_assert(!valid("{\"x\":1.}"), "reject missing fraction");
static_assert(!valid("{\"x\":1e+}"), "reject missing exponent");
static_assert(!valid("{\"x\":NaN}"), "reject non-JSON number");
static_assert(!valid("{\"x\":tru}"), "reject incomplete literal");
static_assert(!valid("{\"x\":truee}"), "reject extended literal");
static_assert(!valid("{\"x\":\"\\q\"}"), "reject unknown escape");
static_assert(!valid("{\"x\":\"\\u12xz\"}"), "reject invalid unicode escape");
static_assert(!valid("{\"x\":\"\\\0\"}"), "reject escaped NUL");
static_assert(!valid("{\"x\":\"unfinished}"), "reject unfinished string");
static_assert(!valid("{}{}"), "reject appended object");
static_assert(!valid("{} trailing"), "reject trailing junk");
static_assert(!valid("[]"), "require a telemetry object");
static_assert(!valid(""), "reject empty input");
static_assert(!valid("{\"x\":[[[[[[[[[[[[[[[[[[[[0]]]]]]]]]]]]]]]]]]]]}"), "bound nesting");
